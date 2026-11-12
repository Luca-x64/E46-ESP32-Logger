import sys
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
from ms42_dashboard import Dashboard, stop_and_confirm


class DashboardTests(unittest.TestCase):
    def fresh(self):
        d = Dashboard()
        d.feed('MS42_MONITOR state=running ready=yes samples=1 data=fresh age_ms=2000', 10)
        d.feed('MS42_DATA rpm=753 speed_kph=0 coolant_c=58.50', 10)
        return d

    def test_age_is_not_reset_by_repeated_console_data(self):
        d = self.fresh()
        self.assertIn('753 rpm', d.render(10))
        d.feed('MS42_DATA rpm=753 speed_kph=0 coolant_c=58.50', 10.9)
        self.assertNotIn('753 rpm', d.render(11.01))

    def test_console_loss_hides_values(self):
        d = self.fresh()
        d.status['age_ms'] = '0'
        self.assertFalse(d.fresh(12.51))

    def test_disconnect_and_reconnect_do_not_restore_snapshot(self):
        d = self.fresh()
        d.feed('USB_DISCONNECTED', 10.1)
        self.assertNotIn('753 rpm', d.render(10.1))
        d.feed('MS42_MONITOR state=idle ready=yes samples=1 data=disconnected_or_error age_ms=100', 10.2)
        self.assertFalse(d.fresh(10.2))

    def test_new_sample_waits_for_its_values(self):
        d = self.fresh()
        d.feed('MS42_MONITOR state=running ready=yes samples=2 data=fresh age_ms=20', 10.2)
        self.assertNotIn('753 rpm', d.render(10.2))
        d.feed('MS42_DATA rpm=760 speed_kph=0 coolant_c=59.25', 10.2)
        self.assertIn('760 rpm', d.render(10.2))

    def test_oil_candidate_is_not_presented_as_validated(self):
        d = self.fresh()
        d.feed('MS42_DATA oil_candidate_c=42.5', 10)
        self.assertIn('non validata', d.render(10))
        self.assertNotIn('42.5', d.render(10))

    def test_full_recorded_realtime_session(self):
        d = Dashboard()
        now = 0
        samples = set()
        for line in (ROOT / 'logs/ms42-realtime-20261112-231719.txt').read_text().splitlines():
            if line.startswith('MS42_MONITOR state='):
                now += 1
            d.feed(line, now)
            if d.fresh(now) and 'rpm' in d.values:
                samples.add(d.status['samples'])
                self.assertTrue(746 <= d.values['rpm'] <= 760)
        self.assertGreaterEqual(len(samples), 59)
        self.assertFalse(d.fresh(now))
        self.assertNotIn('rpm\n', d.render(now))

    def test_stop_waits_for_ack_and_pending_response_completion(self):
        class Port:
            sent = []
            def write(self, value): self.sent.append(value)
            def flush(self): pass
        d = Dashboard()
        port = Port()
        incoming = iter([
            'MS42_MONITOR state=limit ready=yes',  # Old queued status is not confirmation.
            'MS42_COMMAND accepted=yes state=stopping reads=1;',
            'MS42_MONITOR state=stopping ready=yes',
            'MS42_MONITOR state=stopped ready=yes',
        ])
        count = [0]
        def receive():
            count[0] += 1
            line = next(incoming)
            d.feed(line, 0)
        self.assertTrue(stop_and_confirm(port, d, receive))
        self.assertEqual(count[0], 4)
        self.assertEqual(port.sent, [b'STOP_MS42\n'])


if __name__ == '__main__':
    unittest.main()
