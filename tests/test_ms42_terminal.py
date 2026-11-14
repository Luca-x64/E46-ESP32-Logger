import io
import os
from pathlib import Path
import sys
import json
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch
from contextlib import redirect_stdout

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from ms42_terminal import TerminalKeyboard
import ms42_dashboard


class LinuxTerminalTests(unittest.TestCase):
    def test_nonblocking_keys_and_restore_on_exception(self):
        termios = SimpleNamespace(tcgetattr=Mock(return_value=['original']), tcsetattr=Mock(), TCSANOW=0)
        tty = SimpleNamespace(setcbreak=Mock())
        select = SimpleNamespace(select=Mock(side_effect=[([], [], []), ([42], [], [])]))
        with patch.object(sys, 'platform', 'linux'), patch.object(sys, 'stdin', Mock(fileno=lambda: 42)), \
                patch.dict(sys.modules, termios=termios, tty=tty, select=select), \
                patch('os.read', return_value=b'N') as read:
            with self.assertRaises(KeyboardInterrupt):
                with TerminalKeyboard() as keyboard:
                    self.assertEqual(keyboard.read(), '')
                    read.assert_not_called()
                    self.assertEqual(keyboard.read(), 'n')
                    raise KeyboardInterrupt
        tty.setcbreak.assert_called_once_with(42, 0)
        termios.tcsetattr.assert_called_once_with(42, 0, ['original'])

    def test_restore_if_initialization_fails(self):
        termios = SimpleNamespace(tcgetattr=Mock(return_value=['original']), tcsetattr=Mock(), TCSANOW=0)
        tty = SimpleNamespace(setcbreak=Mock(side_effect=OSError('tty failure')))
        with patch.object(sys, 'platform', 'linux'), patch.object(sys, 'stdin', Mock(fileno=lambda: 42)), \
                patch.dict(sys.modules, termios=termios, tty=tty):
            with self.assertRaises(OSError):
                with TerminalKeyboard():
                    pass
        termios.tcsetattr.assert_called_once_with(42, 0, ['original'])

    def test_linux_requires_explicit_port_before_creating_session(self):
        with patch.object(sys, 'platform', 'linux'), patch.object(sys, 'argv', ['dashboard']), \
                patch('ms42_dashboard.RealtimeLog') as recorder, patch('sys.stderr', io.StringIO()):
            with self.assertRaises(SystemExit) as error:
                ms42_dashboard.main()
        self.assertEqual(error.exception.code, 2)
        recorder.assert_not_called()

    def test_demo_once_runs_on_linux_without_serial_or_terminal(self):
        with patch.object(sys, 'platform', 'linux'), \
                patch.object(sys, 'argv', ['dashboard', '--demo', '--once']), \
                patch.dict(sys.modules, serial=None), redirect_stdout(io.StringIO()) as output:
            self.assertEqual(ms42_dashboard.main(), 0)
        self.assertIn('DEMO', output.getvalue())

    def test_linux_dashboard_records_stops_and_reports_with_posix_keyboard(self):
        raw = '1226A002F10000000032628E6D5BB1027F08C65A3B8A78868C5990BEFEFE333310FF0507008E'
        frame = ('MS42_FRAME status=positive_frame_layout_unverified at=3534 raw=' + raw + '\n').encode()
        port = Mock(is_open=False, in_waiting=1)
        port.open.side_effect = lambda: setattr(port, 'is_open', True)
        port.read.side_effect = [frame, b'MS42_COMMAND accepted=yes state=stopped\n']
        port.write.side_effect = len
        serial = SimpleNamespace(Serial=Mock(return_value=port))
        termios = SimpleNamespace(tcgetattr=Mock(return_value=['original']), tcsetattr=Mock(), TCSANOW=0)
        tty = SimpleNamespace(setcbreak=Mock())
        select = SimpleNamespace(select=Mock(return_value=([42], [], [])))
        with tempfile.TemporaryDirectory() as temp, patch.object(sys, 'platform', 'linux'), \
                patch.object(sys, 'stdin', Mock(fileno=lambda: 42, isatty=lambda: True)), \
                patch.dict(sys.modules, serial=serial, termios=termios, tty=tty, select=select), \
                patch.object(sys, 'argv', ['dashboard', '--port', '/dev/ttyACM0', '--log-dir', temp]), \
                patch('os.read', return_value=b'q'), redirect_stdout(io.StringIO()) as output:
            self.assertEqual(ms42_dashboard.main(), 0)
            report, = Path(temp).glob('*/report.html')
            self.assertTrue(report.is_file())
            meta = json.loads(report.with_name('session.json').read_text())
            self.assertTrue(meta['stop_confirmed'])
            self.assertEqual(meta['samples'], 1)
            self.assertIn('Report HTML salvato in:', output.getvalue())
        self.assertEqual(port.port, '/dev/ttyACM0')
        port.write.assert_called_once_with(b'STOP_MS42\n')
        port.close.assert_called_once()
        termios.tcsetattr.assert_called_once_with(42, 0, ['original'])

    @unittest.skipIf(os.name == 'nt', 'Real POSIX terminal requires Linux/Unix')
    def test_real_pty_reads_without_enter_and_restores_settings(self):
        import pty
        import termios
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        before = termios.tcgetattr(slave)
        with patch.object(sys, 'stdin', SimpleNamespace(fileno=lambda: slave)):
            with TerminalKeyboard() as keyboard:
                self.assertEqual(keyboard.read(), '')
                os.write(master, b'q')
                import select
                self.assertTrue(select.select([slave], [], [], 1)[0])
                self.assertEqual(keyboard.read(), 'q')
        self.assertEqual(termios.tcgetattr(slave), before)


if __name__ == '__main__':
    unittest.main()
