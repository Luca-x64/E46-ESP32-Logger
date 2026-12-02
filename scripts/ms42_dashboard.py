"""Windows/Linux dashboard and automatic recording of the existing MS42 console."""
import argparse
import math
from pathlib import Path
import re
import sys
import time
from ms42_terminal import TerminalKeyboard
from ms42_recording import DEFAULT_LOG_DIR, RealtimeLog, send_command
from ms42_gear import GearEstimator, DIFFERENTIAL_RATIO, GEAR_RATIOS
from display_config import DEFAULT_CONFIG, FIELDS, config_id, load_config, pages_id
from display_output import ConsolePageRenderer, JsonPageRenderer, page_view


class Dashboard:
    def __init__(self, config=None, renderer=None):
        self.config = config if config is not None else load_config()
        self.page_index = 0
        self.page_renderer = renderer or ConsolePageRenderer()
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

    def next_page(self, port=None, recorder=None):
        if port is not None and self.board_config is not None:
            if not self.pages_match():
                self.notice = 'Pagine non sincronizzate: aggiornare il firmware prima di navigare.'
                return
            send_command(port, 'n', recorder)
        else:
            # Demo / older firmware: local navigation, no vehicle command.
            self.page_index = (self.page_index + 1) % len(self.config['pages'])

    def view(self, now):
        return page_view(self.config['pages'][self.page_index], self.page_index,
                         len(self.config['pages']), self.values, self.fresh(now), self.gear_value)

    def overview(self, now):
        page = dict(id='overview', title='RIEPILOGO GENERALE - tutti i dati', layout='grid', fields=list(FIELDS))
        view = page_view(page, 0, 1, self.values, self.fresh(now), self.gear_value)
        view['overview'] = True
        return view

    def fresh(self, now):
        if self.status_at is None or self.status.get('ready') != 'yes' or self.status.get('data') != 'fresh':
            return False
        try:
            elapsed = max(0, now - self.status_at)
            age = float(self.status['age_ms'])
            return math.isfinite(age) and age >= 0 and elapsed < 2.5 and age + elapsed * 1000 <= 3000
        except (KeyError, ValueError):
            return False

    def render(self, now, demo=False):
        fresh = self.fresh(now)
        connected = self.status_at is not None and now - self.status_at < 2.5
        state = self.status.get('state', 'in attesa') if connected else 'console non disponibile'
        data = 'aggiornati' if fresh else 'non disponibili / scaduti'
        return '\n'.join([
            'BMW E46 - MS42' + ('  [DEMO: nessun collegamento]' if demo else ''),
            f'Stato: {state} | Dati: {data}',
            '',
            ConsolePageRenderer().render(self.overview(now)),
            '',
            'PAGINA SELEZIONATA - pulsante / N / Spazio',
            self.page_renderer.render(self.view(now)),
            '',
            f'Campioni: {self.status.get("samples", "--")} | salvati: {self.saved_samples} | aggiornamento circa 1 s',
            'USB: ' + (' | '.join(f'{key}={self.transport.get(key, "--")}'
                                  for key in ('rx', 'tx', 'errors', 'dropped')) if connected else '--'),
            f'Log: {self.recording or "disattivati (demo)"}',
            '[N / Spazio] Pagina successiva  [L] Avvia letture  [S] Stop  [Q] Stop ed esci',
            ('Pagine: configurazione MCU diversa' if self.board_config is not None and not self.pages_match()
             else 'Pagine: sincronizzate con ESP32' if self.board_config else 'Pagine: locali; pulsante richiede firmware aggiornato'),
            'Marcia: ' + ('ESP32' if self.gear_from_mcu else 'calcolo PC (demo o firmware precedente)'),
            self.notice,
        ])


def stop_and_confirm(port, dashboard, receive, seconds=3, recorder=None):
    send_command(port, 'STOP_MS42', recorder)
    # Do not accept a status left over from before STOP.
    dashboard.status = {}
    dashboard.last_command = {}
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        receive()
        accepted = dashboard.last_command.get('accepted') == 'yes'
        command_state = dashboard.last_command.get('state')
        stopped = ('stopped', 'limit', 'fault', 'disconnected')
        if accepted and (command_state in stopped or
                         (command_state == 'stopping' and dashboard.status.get('state') in stopped)):
            return True
    return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', default='COM5' if sys.platform == 'win32' else None)
    parser.add_argument('--list-ports', action='store_true', help='Elenca le seriali senza aprirle')
    parser.add_argument('--demo', action='store_true', help='Preview only: never opens a serial port')
    parser.add_argument('--demo-gear', type=int, choices=range(1, 6),
                        help='Simulate a forward gear at 2000 rpm (requires --demo)')
    parser.add_argument('--once', action='store_true', help='Print one demo screen and exit')
    parser.add_argument('--log-dir', type=Path, default=DEFAULT_LOG_DIR,
                        help='Automatic session folder (default: logs/realtime)')
    parser.add_argument('--pages', type=Path, default=DEFAULT_CONFIG, help='Page and wiring JSON configuration')
    parser.add_argument('--page', help='Initial page ID for offline preview')
    parser.add_argument('--output', choices=('console', 'json'), default='console', help='JSON page view is available with --demo --once')
    args = parser.parse_args()
    if args.list_ports:
        from serial.tools.list_ports import comports
        for port_info in comports():
            print(f'{port_info.device}: {port_info.description} [{port_info.hwid}]')
        return 0
    if not args.demo and not args.port:
        parser.error('Specificare --port /dev/ttyACM0 (o la porta mostrata da --list-ports)')
    if args.once and not args.demo:
        parser.error('--once requires --demo')
    if args.demo_gear and not args.demo:
        parser.error('--demo-gear requires --demo')
    if args.output == 'json' and not (args.demo and args.once):
        parser.error('--output json requires --demo --once')
    if args.page and not args.demo:
        parser.error('--page selects an offline preview; live navigation uses N or the button')
    try:
        dashboard = Dashboard(load_config(args.pages))
    except (OSError, ValueError, TypeError) as exc:
        parser.error(str(exc))
    if args.page:
        ids = [page['id'] for page in dashboard.config['pages']]
        if args.page not in ids:
            parser.error('Unknown page ID')
        dashboard.page_index = ids.index(args.page)
    if args.demo:
        rpm, speed, samples = 753, 0, 1
        if args.demo_gear:
            rpm, samples = 2000, 2
            speed = round(rpm * 60 * dashboard.gear_estimator.circumference_mm /
                          (GEAR_RATIOS[args.demo_gear - 1] * DIFFERENTIAL_RATIO * 1_000_000))
        now = time.monotonic()
        for sample in range(1, samples + 1):
            at = now - samples + sample
            dashboard.feed(f'MS42_MONITOR state=running ready=yes samples={sample} data=fresh age_ms=0 mode=live', at)
            dashboard.feed(f'MS42_DATA rpm={rpm} speed_kph={speed} coolant_c=58.50 oil_candidate_c=38.77', at)
            dashboard.feed('MS42_DATA intake_c=25.50 battery_v=13.663 maf_g_s=3.472 stft_b1_pct=4.823 stft_b2_pct=6.540', at)
        dashboard.notice = ('SIMULAZIONE marcia a 2000 rpm; nessuna misura attuale.' if args.demo_gear
                            else 'Esempio dai dati registrati; non sono letture attuali.')
        if args.once:
            print(JsonPageRenderer().render(dashboard.view(time.monotonic())) if args.output == 'json'
                  else dashboard.render(time.monotonic(), demo=True))
            return 0
    if not sys.stdin.isatty():
        parser.error('Aprire in un terminale interattivo; --demo --once funziona anche senza terminale.')
    if not args.demo:
        import serial
    port, recorder = None, None
    session_error, confirmed = None, None

    def receive(strict_log=True):
        for line in recorder.receive(port.read(port.in_waiting or 1)):
            dashboard.feed(line, time.monotonic())
        dashboard.saved_samples = recorder.samples
        if strict_log:
            recorder.check()

    exit_code = 0
    with TerminalKeyboard() as keyboard:
        try:
            if not args.demo:
                recorder = RealtimeLog(args.log_dir, args.port, 'dashboard')
                dashboard.recording = str(recorder.directory.relative_to(DEFAULT_LOG_DIR.parent.parent)) if recorder.directory.is_relative_to(DEFAULT_LOG_DIR.parent.parent) else str(recorder.directory)
                port = serial.Serial(port=None, baudrate=115200, timeout=.05, write_timeout=1)
                port.dtr = port.rts = False
                port.port = args.port
                port.open()  # Passive startup: no LIVE or reset commands.
            print('\x1b[2J\x1b[?25l', end='')
            last_render = 0
            while True:
                if port:
                    receive()
                else:
                    time.sleep(.05)
                key = keyboard.read()
                if key:
                    if key in ('q', '\x03'):
                        break
                    if key in ('n', ' '):
                        dashboard.next_page(port, recorder)
                    if port and key in ('l', 's'):
                        command = 'LIVE_MS42' if key == 'l' else 'STOP_MS42'
                        send_command(port, command, recorder)
                        dashboard.notice = 'Avvio richiesto...' if key == 'l' else 'STOP richiesto...'
                now = time.monotonic()
                if now - last_render > .2:
                    if args.demo:
                        dashboard.status_at = now
                    screen = dashboard.render(now, args.demo)
                    print('\x1b[H' + '\n'.join(line + '\x1b[K' for line in screen.splitlines()) + '\x1b[J', end='', flush=True)
                    last_render = now
        except KeyboardInterrupt:
            pass
        except OSError as exc:
            session_error = str(exc)
            dashboard.notice = str(exc)
            print('\nErrore collegamento:', exc)
            exit_code = 1
        finally:
            print('\x1b[?25h\n', end='', flush=True)
            if port and port.is_open:
                try:
                    confirmed = stop_and_confirm(port, dashboard, lambda: receive(False), recorder=recorder)
                    print('STOP confermato.' if confirmed else 'STOP inviato ma non confermato: verificare la scheda.')
                    if not confirmed:
                        exit_code = 1
                        session_error = session_error or 'STOP non confermato'
                except OSError as exc:
                    session_error = str(exc)
                    print('Impossibile confermare STOP:', exc)
                    exit_code = 1
                try:
                    port.close()
                except OSError as exc:
                    session_error = str(exc)
                    exit_code = 1
            if recorder:
                recorder.close(stop_confirmed=confirmed, error=session_error)
                print('Sessione salvata in:', recorder.directory)
                if recorder.report:
                    print('Report HTML salvato in:', recorder.report)
                if recorder.report_error:
                    print('Errore report HTML:', recorder.report_error)
                    exit_code = 1
                if recorder.error:
                    print('Errore registrazione:', recorder.error)
                    exit_code = 1
    return exit_code


if __name__ == '__main__':
    raise SystemExit(main())
