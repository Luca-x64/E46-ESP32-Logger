import csv
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from ms42_recording import RealtimeLog, decode_frame, send_command
from ms42_dashboard import Dashboard, stop_and_confirm
import ms42_dashboard
import ms42_live_capture

# First real frame of the 2026-11-12 23:17 capture, with CLI reference values.
RAW = '1226A002F10000000032628E6D5BB1027F08C65A3B8A78868C5990BEFEFE333310FF0507008E'
FRAME = ('MS42_FRAME status=positive_frame_layout_unverified reason=none at=3534 '
         'echo=yes raw=' + RAW + '\r\n').encode()


class RecordingTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.log = RealtimeLog(self.temp.name)
        self.addCleanup(self.log.close)

    def rows(self):
        with (self.log.directory / 'samples.csv').open(newline='', encoding='utf-8') as stream:
            return list(csv.DictReader(stream))

    def metadata(self):
        return json.loads((self.log.directory / 'session.json').read_text())

    def test_decoded_values_match_cpp_reference(self):
        expected = dict(rpm=753, speed_kph=0, coolant_c=58.50, intake_c=25.50,
                        oil_candidate_c=38.773, radiator_candidate_c=20.25,
                        battery_v=13.663, maf_g_s=12.5 / 3.6,
                        stft_b1_pct=4.823, stft_b2_pct=6.540, injection_ms=2.556,
                        ignition_deg=5.625, idle_actuator_pct=3.43, idle_duty_pct=35.25,
                        load_mg_stroke=92.218, pedal_pct=0, throttle_pct=0, fan_raw=0,
                        heater_pre_b1_pct=99.22, heater_pre_b2_pct=99.22,
                        heater_post_b1_pct=19.92, heater_post_b2_pct=19.92)
        values = decode_frame(RAW)
        self.assertEqual(values.keys(), expected.keys())
        for key, value in expected.items():
            self.assertAlmostEqual(values[key], value, delta=.006, msg=key)

    def test_chunked_input_is_flushed_before_close_with_timestamps(self):
        data = b'USB_CONNECTED\r\n' + FRAME + b'MS42_DATA rpm=753\r\npartial'
        self.assertEqual(self.metadata()['status'], 'open')
        for pos in range(0, len(data), 7):
            self.log.receive(data[pos:pos + 7])
        self.assertEqual((self.log.directory / 'console.log').read_bytes(), data)
        rows = self.rows()
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]['device_at_ms'], '3534')
        self.assertEqual(rows[0]['raw_hex'], RAW)
        self.assertTrue(rows[0]['received_utc'].endswith('+00:00'))
        self.assertGreaterEqual(float(rows[0]['elapsed_s']), 0)
        self.log.close(stop_confirmed=True)
        self.assertEqual(self.metadata()['samples'], 1)
        self.assertEqual(self.metadata()['status'], 'closed')
        self.assertTrue(self.metadata()['stop_confirmed'])

    def test_repeats_are_deduplicated_but_reconnect_allows_same_timestamp(self):
        self.log.receive(FRAME + b'MS42_DATA rpm=753\n' + FRAME)
        self.assertEqual(self.log.samples, 1)
        self.log.receive(b'USB_DISCONNECTED\nUSB_CONNECTED\n' + FRAME)
        self.assertEqual(self.log.samples, 2)
        self.assertNotEqual(self.rows()[0]['connection_epoch'], self.rows()[1]['connection_epoch'])

    def test_rejects_corrupt_layout_checksum_and_timestamp(self):
        for frame in (FRAME.replace(RAW.encode(), RAW[:-2].encode() + b'00'),
                      FRAME.replace(RAW.encode(), b'1226A0'),
                      FRAME.replace(b'positive_frame_layout_unverified', b'error'),
                      FRAME.replace(b'at=3534', b'at=-1'),
                      FRAME.replace(b'at=3534', b'at=4294967296'),
                      FRAME.replace(RAW.encode(), b'ZZ')):
            self.log.receive(frame)
        self.assertEqual(self.log.rejected, 6)
        self.assertEqual(self.rows(), [])

    def test_overlong_line_does_not_turn_its_suffix_into_a_frame(self):
        self.log.receive(b'x' * 9000)
        self.log.receive(FRAME)
        self.assertEqual(self.rows(), [])
        self.log.receive(FRAME)
        self.assertEqual(len(self.rows()), 1)

    def test_sessions_do_not_overwrite(self):
        other = RealtimeLog(self.temp.name)
        self.addCleanup(other.close)
        self.assertNotEqual(other.directory, self.log.directory)

    def test_disk_failure_blocks_live_but_allows_stop_and_ack_parsing(self):
        self.log.raw.close()  # Simulates a failed output stream.
        self.log.receive(FRAME)
        with self.assertRaises(OSError):
            self.log.check()
        port = Mock()
        port.write.side_effect = len
        with self.assertRaises(OSError):
            send_command(port, 'LIVE_MS42', self.log)
        port.write.assert_not_called()
        dashboard = Dashboard()
        def receive():
            for line in self.log.receive(b'MS42_COMMAND accepted=yes state=stopped\n'):
                dashboard.feed(line, 0)
        self.assertTrue(stop_and_confirm(port, dashboard, receive, recorder=self.log))
        port.write.assert_called_once_with(b'STOP_MS42\n')
        self.log.close(stop_confirmed=True)
        self.assertEqual(self.metadata()['status'], 'closed_with_error')

    def test_serial_partial_write_is_reported_and_command_intent_saved(self):
        port = Mock()
        port.write.return_value = 2
        with self.assertRaises(OSError):
            send_command(port, 'LIVE_MS42', self.log)
        events = [json.loads(line) for line in (self.log.directory / 'events.jsonl').read_text().splitlines()]
        self.assertEqual(events[-2]['event'], 'tx_request')
        self.assertEqual(events[-2]['command'], 'LIVE_MS42')
        self.assertEqual(events[-1]['bytes_written'], 2)

    def test_dashboard_main_records_automatically_and_starts_passively(self):
        port = Mock(is_open=False, in_waiting=1)
        port.open.side_effect = lambda: setattr(port, 'is_open', True)
        port.read.side_effect = [FRAME, b'MS42_COMMAND accepted=yes state=stopped\n']
        port.write.side_effect = len
        serial = SimpleNamespace(Serial=Mock(return_value=port), SerialException=OSError)
        keyboard = SimpleNamespace(kbhit=lambda: True, getwch=lambda: 'q')
        with patch.dict(sys.modules, serial=serial, msvcrt=keyboard), \
                patch.object(sys, 'argv', ['dashboard', '--log-dir', self.temp.name]), \
                patch.object(sys, 'platform', 'win32'), \
                patch.object(sys.stdin, 'isatty', return_value=True), \
                patch('ctypes.windll', SimpleNamespace(kernel32=Mock()), create=True), \
                redirect_stdout(io.StringIO()):
            self.assertEqual(ms42_dashboard.main(), 0)
        # No LIVE/READ/status requests, only STOP on explicit exit.
        port.write.assert_called_once_with(b'STOP_MS42\n')
        port.close.assert_called_once()
        sessions = [p for p in Path(self.temp.name).iterdir() if p != self.log.directory]
        self.assertEqual(len(sessions), 1)
        meta = json.loads((sessions[0] / 'session.json').read_text())
        self.assertEqual(meta['samples'], 1)
        self.assertTrue(meta['stop_confirmed'])
        self.assertTrue((sessions[0] / 'console.log').read_bytes().startswith(FRAME))

    def test_timed_capture_records_open_failure_without_sending_commands(self):
        port = Mock(is_open=False)
        port.open.side_effect = OSError('COM unavailable')
        serial = SimpleNamespace(Serial=Mock(return_value=port))
        with patch.dict(sys.modules, serial=serial), \
                patch.object(sys, 'argv', ['capture', '--log-dir', self.temp.name]), \
                redirect_stdout(io.StringIO()):
            self.assertEqual(ms42_live_capture.main(), 1)
        port.write.assert_not_called()
        sessions = [p for p in Path(self.temp.name).iterdir() if p != self.log.directory]
        meta = json.loads((sessions[0] / 'session.json').read_text())
        self.assertEqual(meta['status'], 'closed_with_error')
        self.assertIn('COM unavailable', meta['error'])


if __name__ == '__main__':
    unittest.main()
