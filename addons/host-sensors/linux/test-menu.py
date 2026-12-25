#!/usr/bin/env python3
"""The setup's menu in a terminal, driven as a user does: it installs a part,
shows it as installed, and removes it. On Linux the sensors, on a computer with
systemd, as a user who may use sudo without a password. On macOS the agent, as
the user of the desktop.
  test-menu.py SETUP"""
import os
import pty
import re
import select
import subprocess
import sys
import time

DOWN, SPACE, ENTER = '\x1b[B', ' ', '\r'


class Menu:
    def __init__(self, setup):
        # Without a desktop: no window, and nothing for its user.
        env = {name: value for name, value in os.environ.items() if name not in ('DISPLAY', 'WAYLAND_DISPLAY')}
        self.seen = ''
        self.pid, self.terminal = pty.fork()
        if not self.pid:
            os.execvpe('sh', ['sh', setup], dict(env, TERM='xterm', LC_ALL='C.UTF-8'))

    def wait(self, text, seconds=60):
        """Until the text is on the screen; what came until then."""
        end = time.time() + seconds
        while text not in self.seen:
            if time.time() > end:
                raise SystemExit(f'no {text!r} in {seconds} s: {self.seen!r}')
            if select.select([self.terminal], [], [], 0.2)[0]:
                try:
                    data = os.read(self.terminal, 65536)
                except OSError:
                    data = b''
                if not data:
                    raise SystemExit(f'the menu ended without {text!r}: {self.seen!r}')
                self.seen += re.sub(r'\x1b\[[0-9;?]*[A-Za-z]', '', data.decode(errors='replace'))
        seen, self.seen = self.seen, ''
        return seen

    def press(self, *keys):
        """Send the whole sequence before the next redraw."""
        os.write(self.terminal, ''.join(keys).encode())

    def end(self):
        while True:
            try:
                if not os.read(self.terminal, 65536):
                    break
            except OSError:
                break
        code = os.waitstatus_to_exitcode(os.waitpid(self.pid, 0)[1])
        if code:
            raise SystemExit(f'the menu ended with {code}')


MACOS = sys.platform == 'darwin'
# The first part of the menu, and how many parts there are.
PART, PARTS = ('Clipboard, files, terminal and sensors', 1) if MACOS else ('Sensors as a service', 2)


def runs():
    if MACOS:
        service = f'gui/{os.getuid()}/io.github.dormancygrace.nanokvm-agent'
        return 'state = running' in subprocess.run(['launchctl', 'print', service], capture_output=True, text=True).stdout
    return subprocess.run(['systemctl', 'is-active', '--quiet', 'nanokvm-sensors']).returncode == 0


setup = sys.argv[1]
menu = Menu(setup)
screen = menu.wait('q: close')
if f'[x] {PART}' not in screen or 'Remove' in screen:
    raise SystemExit(f'the first screen is wrong: {screen}')
# Off and on again, then past the other parts to Install, with the arrows in
# one go, as from a key held down.
menu.press(SPACE)
menu.wait(f'[ ] {PART}')
menu.press(SPACE, *[DOWN] * PARTS, ENTER)
menu.wait('Done.', 120)
menu.end()
if not runs():
    raise SystemExit(f'not running: {PART}')

menu = Menu(setup)
screen = menu.wait('q: close')
if not re.search(rf'\[x\] {PART} +\([0-9.]+\)', screen):
    raise SystemExit(f'it does not show what is installed: {screen}')
menu.press(*[DOWN] * (PARTS + 1), ENTER)
menu.wait('Removed.', 120)
menu.end()
if runs():
    raise SystemExit(f'still running: {PART}')
print('menu: ok')
