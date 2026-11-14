"""Explicit timed LIVE capture with the same recording format as the dashboard.

The firmware must support LIVE_MS42. Start only after confirming vehicle state.
"""
import argparse
from pathlib import Path
import re
import time

from ms42_dashboard import Dashboard, stop_and_confirm
from ms42_recording import DEFAULT_LOG_DIR, RealtimeLog, send_command


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', default='COM5')
    parser.add_argument('--seconds', type=int, default=60, choices=range(1, 3601), metavar='1..3600')
    parser.add_argument('--log-dir', type=Path, default=DEFAULT_LOG_DIR)
    args = parser.parse_args()
    import serial
    dashboard = Dashboard()
    latest = {}
    recorder = port = None
    issued = complete = False
    error = None
    confirmed = None
    connection_changed = False

    def receive(strict_log=True):
        nonlocal connection_changed
        for line in recorder.receive(port.read(port.in_waiting or 1)):
            dashboard.feed(line, time.monotonic())
            if issued and line.startswith(('USB_DISCONNECTED', 'USB_CONNECTED', 'FTDI_CONFIGURING')):
                connection_changed = True
            for prefix in ('MS42_MONITOR state=', 'FTDI_STATUS '):
                if line.startswith(prefix):
                    latest[prefix] = line
            if line.startswith(('MS42_DATA ', 'MS42_COMMAND ')):
                print(line, flush=True)
        if strict_log:
            recorder.check()

    def pump(seconds, active=False):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            receive()
            if active and (connection_changed or dashboard.status.get('state') in ('fault', 'disconnected') or
                           dashboard.last_command.get('accepted') == 'no'):
                raise RuntimeError('Acquisition stopped: ' + dashboard.notice)

    try:
        recorder = RealtimeLog(args.log_dir, args.port, 'timed_capture')
        port = serial.Serial(port=None, baudrate=115200, timeout=.1, write_timeout=1)
        port.dtr = port.rts = False
        port.port = args.port
        port.open()
        pump(3)
        baseline = latest.get('MS42_MONITOR state=', '')
        if not re.search(r'state=(idle|stopped|limit) .*ready=yes ', baseline) or 'mode=bounded' not in baseline:
            raise RuntimeError('Expected idle compatible monitor with FTDI ready: ' + baseline)
        if not re.search(r'errors=0 malformed=0 dropped=0', latest.get('FTDI_STATUS ', '')):
            raise RuntimeError('Transport counters are not clean')
        recorder.event('capture_start', seconds=args.seconds)
        recorder.check()
        issued = True
        send_command(port, 'LIVE_MS42', recorder)
        pump(args.seconds, active=True)
        if not recorder.samples:
            raise RuntimeError('No valid frames captured')
        complete = True
    except (Exception, KeyboardInterrupt) as exc:
        error = repr(exc)
    finally:
        if port and port.is_open:
            if issued:
                try:
                    confirmed = stop_and_confirm(port, dashboard, lambda: receive(False),
                                                 seconds=5, recorder=recorder)
                    if not confirmed:
                        raise RuntimeError('STOP not confirmed')
                except Exception as exc:
                    error = repr(exc)
                    complete = False
            try:
                port.close()
            except OSError as exc:
                error = repr(exc)
                complete = False
        if recorder:
            recorder.event('capture_result', complete=complete, error=error)
            recorder.close(stop_confirmed=confirmed, error=error)
            print('Sessione salvata in:', recorder.directory)
            if recorder.report:
                print('Report HTML salvato in:', recorder.report)
            if recorder.report_error:
                print('Errore report HTML:', recorder.report_error)
                complete = False
            if recorder.error:
                print('Errore registrazione:', recorder.error)
        if error:
            print('Acquisizione fallita:', error)
    return 0 if complete and recorder and not recorder.error else 1


if __name__ == '__main__':
    raise SystemExit(main())
