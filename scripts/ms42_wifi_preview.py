"""Replay an MS42 capture through the embedded dashboard on localhost."""
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import re
import secrets
from threading import Lock
from time import monotonic
from urllib.parse import parse_qs, urlsplit

from display_config import FIELDS, config_id, load_config
from ms42_gear import GearEstimator
from ms42_recording import decode_frame

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = ROOT / 'logs/reference/ms42-realtime-20261112-231719.txt'
HISTORY = 600_000
STALE = 3_000
PART_MS = 14_400_000
CAPACITY = 2_883_584
PAGE = 32


def capture_samples(path):
    estimator = GearEstimator()
    samples = []
    base = None
    pattern = re.compile(r'^MS42_FRAME status=positive_frame_layout_unverified .*?\bat=(\d+) .*?\braw=([0-9a-fA-F]{76})$', re.M)
    for match in pattern.finditer(path.read_text(encoding='utf-8')):
        at, raw = int(match[1]), match[2].lower()
        if base is None:
            base = at
        at -= base
        if samples and at <= samples[-1]['at']:
            continue
        data = decode_frame(raw)
        data['gear'] = estimator.update(data['rpm'], data['speed_kph'], at, at / 1000)
        samples.append({'at': at, 'raw': raw, 'v': [data.get(key) for key in FIELDS]})
    if not samples:
        raise ValueError('La cattura non contiene frame MS42 validi')
    return samples


class Replay:
    def __init__(self, captured, clock=monotonic):
        display = load_config()
        keys = list(FIELDS)
        self.config = {
            'token': secrets.token_hex(16), 'config': config_id(display),
            'staleMs': STALE, 'historyMs': HISTORY, 'partMs': PART_MS, 'archiveLimit': CAPACITY,
            'fields': [dict(zip(('key', 'label', 'unit', 'decimals', 'note'), (key, *value))) for key, value in FIELDS.items()],
            'pages': [{**p, 'fields': [keys.index(field) for field in p['fields']]} for p in display['pages']],
        }
        self.clock = clock
        self.epoch = clock()
        self.boot = secrets.token_hex(8)
        self.lock = Lock()
        self.source = captured
        self.saved = [self.saved_trip(1, captured[-1]['at'], captured)]
        self.history = []
        self.running = False
        self.run = self.sequence = self.position = self.started = 0

    @staticmethod
    def saved_trip(number, duration, rows):
        return {'id': str(number), 'duration': duration, 'count': len(rows), 'parts': 1, 'complete': True}, rows

    def now(self):
        return int((self.clock() - self.epoch) * 1000)

    def advance(self, now):
        if self.running:
            while self.position < len(self.source) and self.started + self.source[self.position]['at'] <= now:
                row = self.source[self.position]
                self.position += 1
                self.sequence += 1
                self.history.append({**row, 'at': self.started + row['at'], 'run': self.run, 'seq': self.sequence})
        self.history = [row for row in self.history if now - row['at'] <= HISTORY]

    def command(self, start, token):
        if token != self.config['token']:
            return 403, {'error': 'invalid_session'}
        now = self.now()
        self.advance(now)
        if start:
            if self.running:
                return 409, {'accepted': False}
            self.started, self.position, self.running = now, 0, True
            self.run += 1
            self.advance(now)
        elif self.running:
            self.running = False
            self.saved.append(self.saved_trip(len(self.saved) + 1, now - self.started, self.source[:self.position]))
        return 200, {'accepted': True}

    def recover(self, action, token):
        if token != self.config['token']:
            return 403, {'error': 'invalid_session'}
        if action == '/api/restart':
            self.command(False, token)
            self.boot = secrets.token_hex(8)
            self.config['token'] = secrets.token_hex(16)
            self.epoch = self.clock()
            self.history.clear()
            self.run = self.sequence = self.position = self.started = 0
        return self.command(True, self.config['token']) if not self.running else (200, {'accepted': True})

    def live(self, boot, after):
        now = self.now()
        self.advance(now)
        if self.boot != boot:
            after = 0
        rows = [row for row in self.history if row['seq'] > after]
        latest = self.history[-1] if self.history and now - self.history[-1]['at'] < STALE else None
        return {
            'boot': self.boot, 'now': now, 'state': 'running' if self.running else 'stopped' if self.run else 'idle',
            'reason': 'none', 'ready': True, 'running': self.running, 'waiting': False, 'locked': False,
            'ecuResponding': latest is not None, 'recovery': 'acquiring' if self.running else 'paused',
            'recoveryAttempt': 0, 'recoveryWaitMs': 0, 'lastFault': 0, 'restartWaitMs': 0,
            'reads': self.position, 'validFrames': self.sequence, 'rx': self.position * 38,
            'tx': self.position * 5, 'lineErrors': 0, 'malformed': 0, 'dropped': 0,
            'recording': 'recording' if self.running else 'idle', 'storageError': None, 'used': self.used(),
            'latest': latest, 'samples': rows[:PAGE], 'more': len(rows) > PAGE,
        }

    def used(self):
        return sum((len(rows) * 52 + 76 + 4095) // 4096 * 4096 for _, rows in self.saved)

    def trips(self, before):
        trips = [trip for trip, _ in reversed(self.saved) if not before or int(trip['id']) < before]
        return {'trips': trips[:12], 'more': len(trips) > 12, 'used': self.used()}

    def trip(self, trip_id, offset):
        for info, rows in self.saved:
            if info['id'] == trip_id:
                return 200, {'offset': offset, 'total': len(rows), 'samples': rows[offset:offset + PAGE]}
        return 404, {'error': 'trip_removed'}


def handler(replay):
    assets = {
        '/': ('ms42.html', 'text/html'), '/ms42.css': ('ms42.css', 'text/css'),
        '/ms42.js': ('ms42.js', 'text/javascript'),
    }

    class Handler(BaseHTTPRequestHandler):
        timeout = 2

        def send(self, status, body, media='application/json'):
            if not isinstance(body, bytes):
                body = json.dumps(body, separators=(',', ':')).encode('utf-8')
            self.send_response(status)
            self.send_header('Content-Type', media + '; charset=utf-8')
            self.send_header('Content-Length', str(len(body)))
            self.send_header('Cache-Control', 'no-store')
            self.send_header('Content-Security-Policy', "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self' data:")
            try:
                self.end_headers()
                self.wfile.write(body)
            except ConnectionError:
                pass

        def do_GET(self):
            request = urlsplit(self.path)
            if request.path in assets:
                file, media = assets[request.path]
                self.send(200, (ROOT / 'web' / file).read_bytes(), media)
                return
            args = parse_qs(request.query)
            arg = lambda key, default='': args.get(key, [default])[0]
            num = lambda key: int(arg(key, '0')) if arg(key, '0').isascii() and arg(key, '0').isdecimal() else 0
            with replay.lock:
                if request.path == '/api/config':
                    status, body = 200, replay.config
                elif request.path == '/api/live':
                    status, body = 200, replay.live(arg('boot'), num('after'))
                elif request.path == '/api/trips':
                    status, body = 200, replay.trips(num('before'))
                elif request.path == '/api/trip':
                    status, body = replay.trip(arg('id'), num('offset'))
                else:
                    status, body = 404, {'error': 'not_found'}
            self.send(status, body)

        def do_POST(self):
            if self.path not in ('/api/start', '/api/stop', '/api/retry', '/api/restart'):
                self.send(404, {'error': 'not_found'})
                return
            with replay.lock:
                token = self.headers.get('X-E46-Token')
                if self.path in ('/api/retry', '/api/restart'):
                    status, body = replay.recover(self.path, token)
                else:
                    status, body = replay.command(self.path == '/api/start', token)
            self.send(status, body)

        def log_message(self, *_):
            pass

    return Handler


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--capture', type=Path, default=CAPTURE, help='File console con righe MS42_FRAME')
    parser.add_argument('--port', type=int, default=8765)
    args = parser.parse_args()
    replay = Replay(capture_samples(args.capture))
    with ThreadingHTTPServer(('127.0.0.1', args.port), handler(replay)) as server:
        print(f'Anteprima MS42: http://127.0.0.1:{server.server_port} ({len(replay.source)} frame registrati)', flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == '__main__':
    main()
