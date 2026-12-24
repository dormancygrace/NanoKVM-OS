#!/usr/bin/env python3
"""The Linux setup's menu in a terminal, driven as a user does: it installs
the sensors, shows them as installed, and removes them. On a computer with
systemd, as a user who may use sudo without a password.
  test-menu.py SETUP.SH"""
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
        """One key at a time: the menu draws itself anew after each."""
        for key in keys:
            os.write(self.terminal, key.encode())
            time.sleep(0.5)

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


def runs():
    return subprocess.run(['systemctl', 'is-active', '--quiet', 'nanokvm-sensors']).returncode == 0


setup = sys.argv[1]
menu = Menu(setup)
screen = menu.wait('q: close')
if '[x] Sensors as a service' not in screen or 'Remove' in screen:
    raise SystemExit(f'the first screen is wrong: {screen}')
# Off and on again, then past the login console to Install, with two arrows
# in one go, as from a key held down.
menu.press(SPACE)
menu.wait('[ ] Sensors as a service')
menu.press(SPACE, DOWN + DOWN, ENTER)
menu.wait('Done.', 120)
menu.end()
if not runs():
    raise SystemExit('the sensors do not run')

menu = Menu(setup)
screen = menu.wait('q: close')
if not re.search(r'\[x\] Sensors as a service +\([0-9.]+\)', screen):
    raise SystemExit(f'it does not show the installed sensors: {screen}')
menu.press(DOWN, DOWN, DOWN, ENTER)
menu.wait('Removed.', 120)
menu.end()
if runs():
    raise SystemExit('the sensors stayed')
print('menu: ok')
