"""Non-blocking keyboard input with terminal restoration on Windows and POSIX."""
import os
import sys


class TerminalKeyboard:
    def __enter__(self):
        self.saved = None
        if sys.platform == 'win32':
            import ctypes
            from ctypes import wintypes
            import msvcrt
            self.keyboard = msvcrt
            self.kernel = ctypes.windll.kernel32
            self.kernel.GetStdHandle.restype = wintypes.HANDLE
            self.kernel.GetConsoleMode.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
            self.kernel.SetConsoleMode.argtypes = [wintypes.HANDLE, wintypes.DWORD]
            self.handle = self.kernel.GetStdHandle(-11)
            mode = wintypes.DWORD()
            if self.kernel.GetConsoleMode(self.handle, ctypes.byref(mode)):
                self.saved = mode.value
                self.kernel.SetConsoleMode(self.handle, mode.value | 4)
        else:
            import termios
            import tty
            self.fd = sys.stdin.fileno()
            self.saved = termios.tcgetattr(self.fd)
            try:
                tty.setcbreak(self.fd, termios.TCSANOW)
            except BaseException:
                termios.tcsetattr(self.fd, termios.TCSANOW, self.saved)
                raise
        return self

    def read(self):
        if sys.platform == 'win32':
            return self.keyboard.getwch().lower() if self.keyboard.kbhit() else ''
        import select
        if select.select([self.fd], [], [], 0)[0]:
            value = os.read(self.fd, 1)
            if not value:
                raise OSError('Terminale chiuso')
            return value.decode('utf-8', 'ignore').lower()
        return ''

    def __exit__(self, *exc):
        if self.saved is not None:
            if sys.platform == 'win32':
                self.kernel.SetConsoleMode(self.handle, self.saved)
            else:
                import termios
                termios.tcsetattr(self.fd, termios.TCSANOW, self.saved)
