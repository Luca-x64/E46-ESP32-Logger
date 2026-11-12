"""Explicit LIVE capture on the monitor console; STOP on exit, no ECU commands.

The firmware must support LIVE_MS42. Start only after confirming vehicle state.
Closing a console alone does not stop firmware acquisition; this helper sends STOP.
"""
import argparse
from datetime import datetime
import json
from pathlib import Path
import re
import time

import serial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', default='COM5')
    parser.add_argument('--seconds', type=int, default=60, choices=range(1, 3601), metavar='1..3600')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    name = 'ms42-realtime-' + datetime.now().strftime('%Y%m%d-%H%M%S')
    record = {'log': name + '.txt', 'events': [], 'complete': False, 'error': None}
    start = time.monotonic()
    lines, pending = [], b''
    port = serial.Serial(port=None, baudrate=115200, timeout=.1, write_timeout=1)
    port.dtr = port.rts = False
    port.port = args.port
    issued = False
    log = (root / 'logs' / (name + '.txt')).open('wb')

    def command(value):
        record['events'].append({'elapsed_s': time.monotonic() - start, 'command': value})
        port.write((value + '\n').encode('ascii'))
        port.flush()

    def pump(seconds, active=False):
        nonlocal pending
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            data = port.read(port.in_waiting or 1)
            log.write(data)
            log.flush()
            pending += data
            while b'\n' in pending:
                raw, pending = pending.split(b'\n', 1)
                line = raw.decode('utf-8', 'replace').strip()
                lines.append(line)
                if line.startswith(('MS42_DATA ', 'MS42_COMMAND ')):
                    print(line, flush=True)
                if active and (line.startswith('USB_DISCONNECTED') or
                               'MS42_MONITOR state=fault' in line or
                               'MS42_COMMAND accepted=no' in line):
                    raise RuntimeError('Acquisition stopped: ' + line)

    def latest(prefix):
        return next((line for line in reversed(lines) if line.startswith(prefix)), '')

    try:
        port.open()
        pump(3)
        baseline = latest('MS42_MONITOR state=')
        record['baseline'] = baseline
        record['baseline_ftdi'] = latest('FTDI_STATUS ')
        if not re.search(r'state=(idle|stopped|limit) .*ready=yes ', baseline) or 'mode=bounded' not in baseline:
            raise RuntimeError('Expected idle compatible monitor with FTDI ready: ' + baseline)
        if not re.search(r'errors=0 malformed=0 dropped=0', record['baseline_ftdi']):
            raise RuntimeError('Transport counters are not clean')
        issued = True
        command('LIVE_MS42')
        pump(args.seconds, active=True)
        record['complete'] = True
    except (Exception, KeyboardInterrupt) as exc:
        record['error'] = repr(exc)
    finally:
        if port.is_open:
            if issued:
                try:
                    command('STOP_MS42')
                    pump(5)
                    if not re.search(r'state=(stopped|limit) ', latest('MS42_MONITOR state=')):
                        raise RuntimeError('STOP not confirmed')
                except Exception as exc:
                    record['stop_error'] = repr(exc)
                    record['complete'] = False
            port.close()
        log.close()
        record['final'] = latest('MS42_MONITOR state=')
        record['final_ftdi'] = latest('FTDI_STATUS ')
        record['elapsed_s'] = time.monotonic() - start
        record['frames'] = [line for line in lines if line.startswith('MS42_FRAME ')]
        if issued and not record['frames']:
            record['complete'] = False
            record['error'] = record['error'] or 'No frames captured'
        (root / 'tests' / 'data' / (name + '.json')).write_text(
            json.dumps(record, indent=2) + '\n', encoding='utf-8')
        print(json.dumps({k: v for k, v in record.items() if k != 'frames'}), flush=True)
    return 0 if record['complete'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
