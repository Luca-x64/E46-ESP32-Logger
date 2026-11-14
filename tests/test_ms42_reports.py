import csv
import io
import json
from pathlib import Path
import re
import shutil
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from ms42_recording import RealtimeLog
import ms42_plot

RAW = '1226A002F10000000032628E6D5BB1027F08C65A3B8A78868C5990BEFEFE333310FF0507008E'
FRAME = ('MS42_FRAME status=positive_frame_layout_unverified at=3534 raw=' + RAW + '\n').encode()


class ReportTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.base = Path(self.temp.name)
        self.log = RealtimeLog(self.base / 'realtime')
        self.addCleanup(self.log.close)

    def payload(self, html):
        return json.loads(re.search(r'<script id="data" type="application/json">(.*?)</script>', html, re.S)[1])

    def test_close_embeds_data_and_metadata_and_survives_removing_sources(self):
        self.log.receive(FRAME)
        self.log.close(stop_confirmed=True)
        self.assertIsNone(self.log.report_error)
        standalone = self.base / 'standalone.html'
        shutil.copyfile(self.log.report, standalone)
        shutil.rmtree(self.log.directory)
        html = standalone.read_text(encoding='utf-8')
        data = self.payload(html)
        self.assertEqual(len(data['samples']), 1)
        self.assertEqual(data['samples'][0]['values']['rpm'], 753)
        self.assertEqual(data['samples'][0]['raw_hex'], RAW)
        self.assertIn('gear_reason', data['samples'][0])
        self.assertTrue(data['metadata']['stop_confirmed'])
        self.assertEqual(data['metadata']['status'], 'closed')
        self.assertNotIn('__DATA_JSON__', html)
        self.assertNotRegex(html, r'<script[^>]+src=|<link[^>]+href=|fetch\(|XMLHttpRequest')

    def test_empty_sessions_do_not_generate_report(self):
        self.log.close()
        self.assertIsNone(self.log.report)
        self.assertFalse((self.log.directory / 'report.html').exists())

    def test_close_is_idempotent_and_reports_are_distinct(self):
        self.log.receive(FRAME)
        self.log.close()
        with patch.object(ms42_plot, 'write_report') as writer:
            self.log.close()
            writer.assert_not_called()
        other = RealtimeLog(self.base / 'realtime')
        other.receive(FRAME)
        other.close()
        self.assertNotEqual(self.log.report, other.report)
        self.assertTrue(other.report.exists())

    def test_default_log_directory_exports_to_charts(self):
        self.log.receive(FRAME)
        with patch('ms42_recording.DEFAULT_LOG_DIR', self.base / 'realtime'):
            self.log.close()
        self.assertEqual(self.log.report, (self.base / 'charts' / (self.log.directory.name + '.html')).resolve())

    def test_interrupted_acquisition_still_generates_report(self):
        self.log.receive(FRAME)
        self.log.close(stop_confirmed=False, error='Serial disconnected')
        data = self.payload(self.log.report.read_text(encoding='utf-8'))
        self.assertEqual(data['metadata']['status'], 'closed_with_error')
        self.assertFalse(data['metadata']['stop_confirmed'])

    def test_report_error_preserves_recording_and_stop_result(self):
        self.log.receive(FRAME)
        with patch.object(ms42_plot, 'write_report', side_effect=OSError('disk full')):
            self.log.close(stop_confirmed=True)
        self.assertEqual(self.log.report_error, 'disk full')
        self.assertIsNone(self.log.error)
        self.assertTrue(self.log.closed)
        self.assertTrue(json.loads((self.log.directory / 'session.json').read_text())['stop_confirmed'])
        self.assertTrue((self.log.directory / 'samples.csv').exists())

    def test_embedded_text_cannot_close_script_element(self):
        self.log.metadata['source'] = '</script><script>alert(1)</script>'
        self.log.receive(FRAME)
        self.log.close()
        html = self.log.report.read_text(encoding='utf-8')
        self.assertNotIn(self.log.metadata['source'], html)
        self.assertEqual(self.payload(html)['metadata']['source'], self.log.metadata['source'])

    def test_invalid_csv_does_not_overwrite_existing_report(self):
        self.log.receive(FRAME)
        self.log.close()
        before = self.log.report.read_bytes()
        path = self.log.directory / 'samples.csv'
        with path.open(encoding='utf-8', newline='') as f:
            reader = csv.DictReader(f)
            fields, rows = reader.fieldnames, list(reader)
        rows[0]['rpm'] = '12345'
        with path.open('w', encoding='utf-8', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=fields)
            writer.writeheader()
            writer.writerows(rows)
        with self.assertRaisesRegex(ValueError, 'CSV diverso dal frame'):
            ms42_plot.write_report(self.log.directory, self.log.report)
        self.assertEqual(before, self.log.report.read_bytes())

    def test_all_skips_empty_sessions_and_reports_each_recorded_session(self):
        self.log.receive(FRAME)
        self.log.close()
        empty = RealtimeLog(self.base / 'realtime')
        empty.close()
        other = RealtimeLog(self.base / 'realtime')
        other.receive(FRAME)
        other.close()
        with patch.object(sys, 'argv', ['plot', '--all', str(self.base / 'realtime')]), \
                patch.object(ms42_plot, 'ROOT', self.base), redirect_stdout(io.StringIO()):
            self.assertEqual(ms42_plot.main(), 0)
        self.assertEqual(len(list((self.base / 'logs/charts').glob('*.html'))), 2)


if __name__ == '__main__':
    unittest.main()
