"""Explicit timed LIVE capture with the same recording format as the dashboard.

The firmware must support LIVE_MS42. Start only after confirming vehicle state.
"""
import argparse
from pathlib import Path
import time

from ms42_dashboard import Dashboard
from ms42_recording import DEFAULT_LOG_DIR, RealtimeLog, close_console, console_port, save_session, send_command


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', default='COM5')
    parser.add_argument('--seconds', type=int, default=60, choices=range(1, 3601), metavar='1..3600')
    parser.add_argument('--log-dir', type=Path, default=DEFAULT_LOG_DIR)
    args = parser.parse_args()
    dashboard = Dashboard()
    recorder = port = None
    issued = complete = False
    error = None
    connection_changed = False

    def receive(strict_log=True):
        nonlocal connection_changed
        for line in recorder.receive(port.read(port.in_waiting or 1)):
            dashboard.feed(line, time.monotonic())
            if issued and line.startswith(('USB_DISCONNECTED', 'USB_CONNECTED', 'FTDI_CONFIGURING')):
                connection_changed = True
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
        port = console_port(args.port, timeout=.1)
        recorder = RealtimeLog(args.log_dir, args.port, 'timed_capture')
        port.open()
        pump(3)
        status = dashboard.status
        if (status.get('state') not in ('idle', 'stopped', 'limit') or
                status.get('ready') != 'yes' or status.get('mode') != 'bounded'):
            raise RuntimeError(f'Expected idle compatible monitor with FTDI ready: {status}')
        if any(dashboard.transport.get(key) != '0' for key in ('errors', 'malformed', 'dropped')):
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
        confirmed, error = close_console(
            port, dashboard, lambda: receive(False), recorder, stop_timeout=5 if issued else None, error=error,
        )
        complete = complete and error is None
        if recorder:
            recorder.event('capture_result', complete=complete, error=error)
        saved = save_session(recorder, stop_confirmed=confirmed, error=error)
        if error:
            print('Acquisizione fallita:', error)
    return int(not (complete and saved))


if __name__ == '__main__':
    raise SystemExit(main())
