"""Windows/Linux dashboard and automatic recording of the existing MS42 console."""
import argparse
import math
from pathlib import Path
import re
import sys
import time
from ms42_terminal import TerminalKeyboard
from ms42_recording import DEFAULT_LOG_DIR, RealtimeLog, close_console, console_port, save_session, send_command
from ms42_gear import GearEstimator
from display_config import DEFAULT_CONFIG, FIELDS, config_id, load_config, pages_id


class Dashboard:
    def __init__(self, config=None):
        self.config = config if config is not None else load_config()
        self.page_index = 0
        self.board_config = None
        self.board_pages = None
        self.status = {}
        self.values = {}
        self.status_at = None
        self.last_command = {}
        self.transport = {}
        self.recording = None
        self.saved_samples = 0
        self.gear_estimator = GearEstimator()
        self.gear_value = None
        self.gear_from_mcu = False
        self.notice = 'In attesa della scheda. Nessun avvio automatico.'

    def pages_match(self):
        if self.board_pages is not None:
            return self.board_pages == pages_id(self.config)
        return self.board_config == config_id(self.config)

    def feed(self, line, now):
        fields = dict(re.findall(r'(\w+)=([^\s;]+)', line))
        if line.startswith('UI_STATE '):
            self.board_config = fields.get('config')
            self.board_pages = fields.get('pages')
            if not self.pages_match():
                self.notice = 'Configurazione pagine diversa dalla scheda: ricompilare e caricare il firmware.'
                return
            for index, page in enumerate(self.config['pages']):
                if page['id'] == fields.get('page'):
                    self.page_index = index
                    break
        elif line.startswith('MS42_MONITOR state='):
            if not self.fresh(now):
                self.gear_estimator.reset()
                self.gear_value = None
            if fields.get('samples') != self.status.get('samples'):
                self.values.clear()
                self.gear_value = None
            self.status = fields
            self.status_at = now
            # New firmware publishes the exact estimate driving its physical digit.
            # Once seen, missing/invalid fields must not silently switch to PC estimation.
            self.gear_from_mcu = self.gear_from_mcu or 'gear' in fields
            if self.gear_from_mcu:
                raw_gear = fields.get('gear')
                self.gear_value = int(raw_gear) if self.fresh(now) and raw_gear in ('1', '2', '3', '4', '5') else None
            if not self.fresh(now):
                self.values.clear()
                self.gear_estimator.reset()
                self.gear_value = None
        elif line.startswith('MS42_DATA ') and self.fresh(now):
            for key in FIELDS:
                if key == 'gear' or key.startswith('ltft_'):
                    continue
                if key in fields:
                    try:
                        value = float(fields[key])
                        if math.isfinite(value):
                            self.values[key] = value
                        else:
                            self.values.pop(key, None)
                    except ValueError:
                        self.values.pop(key, None)
            if not self.gear_from_mcu and ('rpm' in fields or 'speed_kph' in fields):
                # Both values must come from this same console line/sample.
                if not all(key in fields and key in self.values for key in ('rpm', 'speed_kph')):
                    self.gear_estimator.reset()
                    self.gear_value = None
                else:
                    try:
                        sample_id = int(self.status['samples'])
                        if sample_id <= 0:
                            raise ValueError('Missing sample')
                        sample_time = self.status_at - float(self.status['age_ms']) / 1000
                        self.gear_value = self.gear_estimator.update(
                            self.values['rpm'], self.values['speed_kph'], sample_id, sample_time)
                    except (KeyError, ValueError):
                        self.gear_estimator.reset()
                        self.gear_value = None
        elif line.startswith('FTDI_STATUS '):
            self.transport = fields
        elif line.startswith('MS42_COMMAND '):
            self.last_command = fields
            if fields.get('accepted') == 'yes' and 'state' in fields:
                self.status['state'] = fields['state']
            self.notice = ('Comando accettato' if fields.get('accepted') == 'yes'
                           else 'Comando rifiutato: controllare stato e collegamento')
        elif line.startswith(('USB_DISCONNECTED', 'USB_CONNECTED', 'FTDI_CONFIGURING')):
            self.status = {}
            self.status_at = None
            self.values.clear()
            self.transport = {}
            self.gear_estimator.reset()
            self.gear_value = None
            self.gear_from_mcu = False
            self.notice = 'Collegamento cambiato; attendere FTDI pronto.'

    def next_page(self, port, recorder):
        if self.board_config is not None:
            if not self.pages_match():
                self.notice = 'Pagine non sincronizzate: aggiornare il firmware prima di navigare.'
                return
            send_command(port, 'n', recorder)
        else:
            # Firmware without page synchronization: local navigation, no vehicle command.
            self.page_index = (self.page_index + 1) % len(self.config['pages'])
    def render_page(self, page, title, fresh):
        lines = [title]
        cells = []
        notes = {}
        compact = page['layout'] == 'grid'
        for key in page['fields']:
            label, unit, decimals, note = FIELDS[key]
            number = None
            if fresh and not key.startswith('ltft_'):
                number = self.gear_value if key == 'gear' else self.values.get(key)
            value = '--' if number is None else f'{number:.{decimals}f}' + (f' {unit}' if unit else '')
            if compact:
                cells.append(f'{label:<18} {value:>13}' + (' *' if note else '  '))
                if note:
                    notes.setdefault(note, []).append(label)
            else:
                cells.append(f'  {label:<17}{value:>20}' + (f'  {note}' if note else ''))
        if compact:
            lines.extend('  ' + ' | '.join(cells[i:i + 2]) for i in range(0, len(cells), 2))
            lines.extend('  * ' + ', '.join(labels) + ': ' + note for note, labels in notes.items())
        else:
            lines.extend(cells)
        return '\n'.join(lines)

    def fresh(self, now):
        if self.status_at is None or self.status.get('ready') != 'yes' or self.status.get('data') != 'fresh':
            return False
        try:
            elapsed = max(0, now - self.status_at)
            age = float(self.status['age_ms'])
            return math.isfinite(age) and age >= 0 and elapsed < 2.5 and age + elapsed * 1000 <= 3000
        except (KeyError, ValueError):
            return False

    def render(self, now):
        fresh = self.fresh(now)
        connected = self.status_at is not None and now - self.status_at < 2.5
        state = self.status.get('state', 'in attesa') if connected else 'console non disponibile'
        data = 'aggiornati' if fresh else 'non disponibili / scaduti'
        pages = self.config['pages']
        page = pages[self.page_index]
        title = f'Pagina {self.page_index + 1}/{len(pages)} - {page["title"]}'
        overview = dict(layout='grid', fields=FIELDS)
        return '\n'.join([
            'BMW E46 - MS42',
            f'Stato: {state} | Dati: {data}',
            '',
            self.render_page(overview, 'RIEPILOGO GENERALE - tutti i dati', fresh),
            '',
            'PAGINA SELEZIONATA - pulsante / N / Spazio',
            self.render_page(page, title, fresh),
            '',
            f'Campioni: {self.status.get("samples", "--")} | salvati: {self.saved_samples} | aggiornamento circa 1 s',
            'USB: ' + (' | '.join(f'{key}={self.transport.get(key, "--")}'
                                  for key in ('rx', 'tx', 'errors', 'dropped')) if connected else '--'),
            f'Log: {self.recording or "in attesa"}',
            '[N / Spazio] Pagina successiva  [L] Avvia letture  [S] Stop  [Q] Stop ed esci',
            ('Pagine: configurazione MCU diversa' if self.board_config is not None and not self.pages_match()
             else 'Pagine: sincronizzate con ESP32' if self.board_config else 'Pagine: locali; pulsante richiede firmware aggiornato'),
            'Marcia: ' + ('ESP32' if self.gear_from_mcu else 'calcolo PC (firmware precedente)'),
            self.notice,
        ])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', default='COM5' if sys.platform == 'win32' else None)
    parser.add_argument('--list-ports', action='store_true', help='Elenca le seriali senza aprirle')
    parser.add_argument('--log-dir', type=Path, default=DEFAULT_LOG_DIR,
                        help='Automatic session folder (default: logs/realtime)')
    parser.add_argument('--pages', type=Path, default=DEFAULT_CONFIG, help='Page and wiring JSON configuration')
    args = parser.parse_args()
    if args.list_ports:
        from serial.tools.list_ports import comports
        for port_info in comports():
            print(f'{port_info.device}: {port_info.description} [{port_info.hwid}]')
        return 0
    if not args.port:
        parser.error('Specificare --port /dev/ttyACM0 (o la porta mostrata da --list-ports)')
    try:
        dashboard = Dashboard(load_config(args.pages))
    except (OSError, ValueError, TypeError) as exc:
        parser.error(str(exc))
    if not sys.stdin.isatty():
        parser.error('Aprire in un terminale interattivo.')
    port, recorder = None, None
    session_error = None

    def receive(strict_log=True):
        for line in recorder.receive(port.read(port.in_waiting or 1)):
            dashboard.feed(line, time.monotonic())
        dashboard.saved_samples = recorder.samples
        if strict_log:
            recorder.check()

    with TerminalKeyboard() as keyboard:
        try:
            port = console_port(args.port, timeout=.05)
            recorder = RealtimeLog(args.log_dir, args.port, 'dashboard')
            dashboard.recording = str(recorder.directory.relative_to(DEFAULT_LOG_DIR.parent.parent)) if recorder.directory.is_relative_to(DEFAULT_LOG_DIR.parent.parent) else str(recorder.directory)
            port.open()  # Passive startup: no LIVE or reset commands.
            print('\x1b[2J\x1b[?25l', end='')
            last_render = 0
            while True:
                receive()
                key = keyboard.read()
                if key:
                    if key in ('q', '\x03'):
                        break
                    if key in ('n', ' '):
                        dashboard.next_page(port, recorder)
                    if key in ('l', 's'):
                        command = 'LIVE_MS42' if key == 'l' else 'STOP_MS42'
                        send_command(port, command, recorder)
                        dashboard.notice = 'Avvio richiesto...' if key == 'l' else 'STOP richiesto...'
                now = time.monotonic()
                if now - last_render > .2:
                    screen = dashboard.render(now)
                    print('\x1b[H' + '\n'.join(line + '\x1b[K' for line in screen.splitlines()) + '\x1b[J', end='', flush=True)
                    last_render = now
        except KeyboardInterrupt:
            pass
        except OSError as exc:
            session_error = str(exc)
            dashboard.notice = str(exc)
            print('\nErrore collegamento:', exc)
        finally:
            print('\x1b[?25h\n', end='', flush=True)
            confirmed, session_error = close_console(
                port, dashboard, lambda: receive(False), recorder, stop_timeout=3, error=session_error,
            )
            saved = save_session(recorder, stop_confirmed=confirmed, error=session_error)
    return int(session_error is not None or not saved)


if __name__ == '__main__':
    raise SystemExit(main())
