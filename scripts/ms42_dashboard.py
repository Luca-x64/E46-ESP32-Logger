"""Four-field Windows terminal for the existing MS42 monitor firmware."""
import argparse
import math
from pathlib import Path
import re
import sys
import time


class Dashboard:
    def __init__(self):
        self.status = {}
        self.values = {}
        self.status_at = None
        self.last_command = {}
        self.notice = 'In attesa della scheda. Nessun avvio automatico.'

    def feed(self, line, now):
        fields = dict(re.findall(r'(\w+)=([^\s;]+)', line))
        if line.startswith('MS42_MONITOR state='):
            if fields.get('samples') != self.status.get('samples'):
                self.values.clear()
            self.status = fields
            self.status_at = now
            if fields.get('data') != 'fresh' or fields.get('ready') != 'yes':
                self.values.clear()
        elif line.startswith('MS42_DATA ') and self.fresh(now):
            for key in ('rpm', 'speed_kph', 'coolant_c'):
                if key in fields:
                    try:
                        value = float(fields[key])
                        if math.isfinite(value):
                            self.values[key] = value
                        else:
                            self.values.pop(key, None)
                    except ValueError:
                        self.values.pop(key, None)
        elif line.startswith('MS42_COMMAND '):
            self.last_command = fields
            if fields.get('accepted') == 'yes' and 'state' in fields:
                self.status['state'] = fields['state']
            self.notice = ('Comando accettato' if fields.get('accepted') == 'yes'
                           else 'Comando rifiutato: controllare stato e collegamento')
        elif line.startswith(('USB_DISCONNECTED', 'USB_CONNECTED', 'FTDI_CONFIGURING')):
            self.status = {}
            self.values.clear()
            self.notice = 'Collegamento cambiato; attendere FTDI pronto.'

    def fresh(self, now):
        if self.status_at is None or self.status.get('ready') != 'yes' or self.status.get('data') != 'fresh':
            return False
        try:
            elapsed = max(0, now - self.status_at)
            return elapsed < 2.5 and float(self.status['age_ms']) + elapsed * 1000 <= 3000
        except (KeyError, ValueError):
            return False

    def render(self, now, demo=False):
        fresh = self.fresh(now)
        def value(key, unit, decimals=0):
            return (f'{self.values[key]:.{decimals}f} {unit}'
                    if fresh and key in self.values else '--')
        connected = self.status_at is not None and now - self.status_at < 2.5
        state = self.status.get('state', 'in attesa') if connected else 'console non disponibile'
        data = 'aggiornati' if fresh else 'non disponibili / scaduti'
        return '\n'.join([
            'BMW E46 - MS42' + ('  [DEMO: nessun collegamento]' if demo else ''),
            '',
            f'  Giri motore       {value("rpm", "rpm"):>20}',
            f'  Velocita          {value("speed_kph", "km/h"):>20}',
            f'  Temperatura acqua {value("coolant_c", "C", 2):>20}',
            '  Temperatura olio       --  non validata',
            '',
            f'Stato: {state} | Dati: {data}',
            f'Campioni: {self.status.get("samples", "--")} | aggiornamento circa 1 s',
            '',
            '[L] Avvia letture  [S] Stop  [Q] Stop ed esci',
            self.notice,
        ])


def stop_and_confirm(port, dashboard, receive, seconds=3):
    port.write(b'STOP_MS42\n')
    port.flush()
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
    parser.add_argument('--port', default='COM5')
    parser.add_argument('--demo', action='store_true', help='Preview only: never opens a serial port')
    parser.add_argument('--once', action='store_true', help='Print one demo screen and exit')
    args = parser.parse_args()
    if args.once and not args.demo:
        parser.error('--once requires --demo')
    dashboard = Dashboard()
    if args.demo:
        dashboard.feed('MS42_MONITOR state=running ready=yes samples=1 data=fresh age_ms=0 mode=live', time.monotonic())
        dashboard.feed('MS42_DATA rpm=753 speed_kph=0 coolant_c=58.50', time.monotonic())
        dashboard.notice = 'Esempio dai dati registrati; non sono letture attuali.'
        if args.once:
            print(dashboard.render(time.monotonic(), demo=True))
            return 0
    if sys.platform != 'win32' or not sys.stdin.isatty():
        parser.error('Aprire in un terminale Windows interattivo; --demo --once funziona anche senza terminale.')
    import ctypes
    from ctypes import wintypes
    import msvcrt
    import serial
    kernel = ctypes.windll.kernel32
    kernel.GetStdHandle.restype = wintypes.HANDLE
    kernel.GetConsoleMode.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    kernel.SetConsoleMode.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    handle = kernel.GetStdHandle(-11)
    mode = ctypes.c_ulong()
    if kernel.GetConsoleMode(handle, ctypes.byref(mode)):
        kernel.SetConsoleMode(handle, mode.value | 4)
    port, pending = None, b''

    def receive():
        nonlocal pending
        pending += port.read(port.in_waiting or 1)
        while b'\n' in pending:
            raw, pending = pending.split(b'\n', 1)
            dashboard.feed(raw.decode('utf-8', 'replace').strip(), time.monotonic())
        # Bound memory even if the serial stream never terminates a line.
        if len(pending) > 8192:
            pending = b''
            dashboard.values.clear()

    exit_code = 0
    try:
        if not args.demo:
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
            if msvcrt.kbhit():
                key = msvcrt.getwch().lower()
                if key in ('q', '\x03'):
                    break
                if port and key in ('l', 's'):
                    command = b'LIVE_MS42\n' if key == 'l' else b'STOP_MS42\n'
                    port.write(command)
                    port.flush()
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
    except (OSError, serial.SerialException) as exc:
        dashboard.notice = str(exc)
        print('\nErrore collegamento:', exc)
        exit_code = 1
    finally:
        print('\x1b[?25h\n', end='', flush=True)
        if port and port.is_open:
            try:
                confirmed = stop_and_confirm(port, dashboard, receive)
                print('STOP confermato.' if confirmed else 'STOP inviato ma non confermato: verificare la scheda.')
                if not confirmed:
                    exit_code = 1
            except (OSError, serial.SerialException) as exc:
                print('Impossibile confermare STOP:', exc)
                exit_code = 1
            port.close()
    return exit_code


if __name__ == '__main__':
    raise SystemExit(main())
