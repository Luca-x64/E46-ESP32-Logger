"""PC-side recording and decoding of already received MS42 console data."""
import csv
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import time
from uuid import uuid4
from ms42_gear import GearEstimator

DEFAULT_LOG_DIR = Path(__file__).resolve().parents[1] / 'logs' / 'realtime'
VALUE_FIELDS = (
    'rpm', 'speed_kph', 'coolant_c', 'intake_c', 'oil_candidate_c',
    'radiator_candidate_c', 'battery_v', 'maf_g_s', 'stft_b1_pct', 'stft_b2_pct',
    'pedal_pct', 'throttle_pct', 'ignition_deg', 'injection_ms', 'load_mg_stroke',
    'idle_actuator_pct', 'idle_duty_pct', 'heater_pre_b1_pct', 'heater_pre_b2_pct',
    'heater_post_b1_pct', 'heater_post_b2_pct', 'fan_raw',
)
CSV_FIELDS = ('received_utc', 'elapsed_s', 'connection_epoch', 'device_at_ms',
              *VALUE_FIELDS, 'gear_estimated', 'gear_reason', 'raw_hex')


def console_port(name, timeout):
    import serial

    port = serial.Serial(port=None, baudrate=115200, timeout=timeout, write_timeout=1)
    port.dtr = port.rts = False
    port.port = name
    return port


def decode_frame(raw):
    """Same ADX layout as include/ms42_analog.h; no I/O or ECU requests."""
    frame = bytes.fromhex(raw)
    if len(frame) != 38 or frame[:3] != bytes((0x12, 38, 0xa0)):
        raise ValueError('Invalid MS42 response layout')
    checksum = 0
    for byte in frame:
        checksum ^= byte
    if checksum:
        raise ValueError('Invalid MS42 response checksum')
    d = frame[3:-1]
    def word(offset):
        return int.from_bytes(d[offset:offset + 2], 'big')
    result = dict(zip(VALUE_FIELDS, (
        word(0), d[2], d[8] * .75 - 48, d[7] * .75 - 48,
        d[9] * .796078431 - 48, d[10] * .75 - 48, d[20] * .10196078,
        word(5) * .25 / 3.6, word(21) * .0015258789 - 50, word(23) * .0015258789 - 50,
        d[3] * 100 / 256, d[4] * 100 / 256, -d[11] * .375 + 72,
        word(12) * .004, word(29) * .021194781,
        word(14) * .0015258789, word(16) * .0015258789,
        *(d[i] * 100 / 256 for i in range(25, 29)), d[33],
    )))
    return result


class RealtimeLog:
    """Append/flush as data arrives; a partial session survives an unclean exit.

    Disk errors latch, but parsing continues so STOP can still be acknowledged.
    Call check() in the normal receive loop to stop acquisition on such an error.
    """
    def __init__(self, directory=DEFAULT_LOG_DIR, port='COM5', source='dashboard'):
        self.started = time.monotonic()
        self.error = None
        self.closed = False
        self.report = None
        self.report_error = None
        self.samples = self.rejected = self.rx_bytes = self.epoch = 0
        self.pending = b''
        self.discard_line = False
        self.last_sample = None
        self.gear_estimator = GearEstimator()
        self.raw = self.events = self.csv_file = None
        stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
        self.directory = Path(directory) / (stamp + '-' + uuid4().hex[:6])
        self.directory.mkdir(parents=True, exist_ok=False)
        self.metadata = {
            'schema': 2, 'started_utc': self.utc(), 'port': port, 'source': source,
            'gear_estimation': self.gear_estimator.configuration(),
            'status': 'open', 'stop_confirmed': None,
            'interpretation': 'MS42_ADX_reference; oil/radiator candidates unvalidated',
            'timing': 'received_utc is PC receipt; device_at_ms is MCU millis, may wrap/reset',
            'files': ['console.log', 'events.jsonl', 'samples.csv', 'session.json'],
        }
        try:
            self.raw = (self.directory / 'console.log').open('xb')
            self.events = (self.directory / 'events.jsonl').open('x', encoding='utf-8')
            self.csv_file = (self.directory / 'samples.csv').open('x', newline='', encoding='utf-8')
            self.writer = csv.DictWriter(self.csv_file, fieldnames=CSV_FIELDS)
            self.writer.writeheader()
            self.csv_file.flush()
            self._metadata()
            self.event('session_open')
            self.check()
        except Exception:
            for stream in (self.raw, self.events, self.csv_file):
                if stream:
                    stream.close()
            raise

    @staticmethod
    def utc():
        return datetime.now(timezone.utc).isoformat(timespec='milliseconds')

    def _metadata(self):
        temporary = self.directory / 'session.json.tmp'
        temporary.write_text(json.dumps(self.metadata, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
        temporary.replace(self.directory / 'session.json')

    def _write(self, operation):
        if self.error or self.closed:
            return False
        try:
            operation()
            return True
        except (OSError, ValueError) as exc:
            self.error = str(exc)
            return False

    def event(self, kind, **details):
        entry = {'utc': self.utc(), 'elapsed_s': time.monotonic() - self.started,
                 'event': kind, **details}
        def write():
            self.events.write(json.dumps(entry, ensure_ascii=False) + '\n')
            self.events.flush()
        self._write(write)

    def check(self):
        if self.error:
            raise OSError('Registrazione dati fallita: ' + self.error)

    def _line(self, line):
        self.event('rx_line', line=line)
        if line.startswith(('USB_CONNECTED', 'USB_DISCONNECTED')):
            self.epoch += 1
            self.last_sample = None
            self.gear_estimator.reset()
        if not line.startswith('MS42_FRAME '):
            return
        fields = dict(re.findall(r'(\w+)=([^\s;]+)', line))
        try:
            if fields.get('status') != 'positive_frame_layout_unverified':
                raise ValueError('Firmware rejected frame')
            at = int(fields['at'])
            if not 0 <= at <= 0xffffffff:
                raise ValueError('Invalid device timestamp')
            raw = fields['raw'].upper()
            values = decode_frame(raw)
        except (KeyError, ValueError) as exc:
            self.gear_estimator.reset()
            self.rejected += 1
            self.event('frame_rejected', reason=str(exc))
            return
        key = (self.epoch, at, raw)
        if key == self.last_sample:
            self.event('duplicate_frame', device_at_ms=at)
            return
        gear = self.gear_estimator.update(values['rpm'], values['speed_kph'], key, at / 1000)
        row = {'received_utc': self.utc(), 'elapsed_s': time.monotonic() - self.started,
               'connection_epoch': self.epoch, 'device_at_ms': at,
               **values, 'gear_estimated': gear, 'gear_reason': self.gear_estimator.reason,
               'raw_hex': raw}
        def write():
            self.writer.writerow(row)
            self.csv_file.flush()
        if self._write(write):
            self.samples += 1
            self.last_sample = key

    def receive(self, data):
        """Save exact incoming bytes, then return complete bounded console lines."""
        if not data:
            return []
        self.rx_bytes += len(data)
        def write():
            self.raw.write(data)
            self.raw.flush()
        self._write(write)
        self.pending += data
        lines = []
        while b'\n' in self.pending:
            raw, self.pending = self.pending.split(b'\n', 1)
            if self.discard_line or len(raw) > 8192:
                self.discard_line = False
                self.event('line_rejected', reason='overlong_console_line')
                continue
            line = raw.decode('utf-8', 'replace').strip()
            self._line(line)
            lines.append(line)
        if len(self.pending) > 8192:
            self.pending = b''
            self.discard_line = True
        return lines

    def close(self, *, stop_confirmed=None, error=None):
        if self.closed:
            return
        self.event('session_close', stop_confirmed=stop_confirmed, error=error or self.error)
        self.metadata.update(status='closed_with_error' if error or self.error else 'closed',
                             ended_utc=self.utc(), stop_confirmed=stop_confirmed,
                             error=error or self.error, samples=self.samples,
                             rejected_frames=self.rejected, rx_bytes=self.rx_bytes)
        try:
            self._metadata()
        except OSError as exc:
            self.error = self.error or str(exc)
        finally:
            for stream in (self.raw, self.events, self.csv_file):
                try:
                    stream.close()
                except OSError as exc:
                    self.error = self.error or str(exc)
            self.closed = True
        if self.samples:
            # Import after recording has finished; plotting reuses this module's decoder.
            try:
                from ms42_plot import write_report
                output = (DEFAULT_LOG_DIR.parent / 'charts' / (self.directory.name + '.html')
                          if self.directory.parent.resolve() == DEFAULT_LOG_DIR.resolve()
                          else self.directory / 'report.html')
                self.report = Path(write_report(self.directory, output)['output'])
            except Exception as exc:
                # Report failure must not hide the acquisition/STOP outcome.
                self.report_error = str(exc)


def send_command(port, command, recorder=None):
    # Record intent before LIVE, but a disk error must never prevent STOP.
    if recorder:
        recorder.event('tx_request', command=command)
        if command != 'STOP_MS42':
            recorder.check()
    payload = (command + '\n').encode('ascii')
    written = port.write(payload)
    port.flush()
    if recorder:
        recorder.event('tx_complete', command=command, bytes_written=written)
    if written is not None and written != len(payload):
        raise OSError('Incomplete console command write')


def _stop_and_confirm(port, dashboard, receive, recorder, timeout):
    send_command(port, 'STOP_MS42', recorder)
    # Do not accept a status left over from before STOP.
    dashboard.status = {}
    dashboard.last_command = {}
    stopped = ('stopped', 'limit', 'fault', 'disconnected')
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        receive()
        state = dashboard.last_command.get('state')
        if dashboard.last_command.get('accepted') == 'yes' and (
            state in stopped or (state == 'stopping' and dashboard.status.get('state') in stopped)
        ):
            return True
    return False


def close_console(port, dashboard, receive, recorder, *, stop_timeout, error):
    """Close the port after an optional STOP. Pass None to close without sending it."""
    confirmed = None
    if port is None or not port.is_open:
        return confirmed, error

    try:
        if stop_timeout is not None:
            confirmed = _stop_and_confirm(port, dashboard, receive, recorder, stop_timeout)
            if confirmed:
                print('STOP confermato.')
            else:
                print('STOP inviato ma non confermato: verificare la scheda.')
                error = error or 'STOP non confermato'
    except (Exception, KeyboardInterrupt) as exc:
        error = str(exc) or type(exc).__name__
        print('Impossibile confermare STOP:', error)
    finally:
        try:
            port.close()
        except (Exception, KeyboardInterrupt) as exc:
            error = str(exc) or type(exc).__name__
            print('Errore chiusura seriale:', error)
    return confirmed, error


def save_session(recorder, *, stop_confirmed, error):
    if recorder is None:
        return True
    recorder.close(stop_confirmed=stop_confirmed, error=error)
    print('Sessione salvata in:', recorder.directory)
    if recorder.report:
        print('Report HTML salvato in:', recorder.report)
    if recorder.report_error:
        print('Errore report HTML:', recorder.report_error)
    if recorder.error:
        print('Errore registrazione:', recorder.error)
    return not (recorder.report_error or recorder.error)
