#!/usr/bin/env python3
"""The bootloader's APK trigger obeys the opt-out in the settings directory and at its former name."""
from pathlib import Path
import subprocess
import tempfile

SCRIPT = Path(__file__).parents[1] / 'firmware/alpine/packages/nanokvm-bootloader/activate-bootloader'
NEW, OLD = 'etc/nkos', 'etc/kvm'


def skipped(directories, link=False):
    """Runs the trigger in a root of its own; it ends at its lock, the first step of an update."""
    with tempfile.TemporaryDirectory() as root:
        for directory, marker in directories.items():
            Path(root, directory).mkdir(parents=True)
            if marker:
                Path(root, directory, 'bootloader-update.disabled').touch()
        if link:
            Path(root, OLD).symlink_to('nkos')
        payload = Path(root, 'usr/lib/nanokvm/bootloader/fip.bin')
        payload.parent.mkdir(parents=True)
        payload.write_bytes(b'fip')
        text = SCRIPT.read_text()
        for path in ('/etc/', '/usr/lib/nanokvm/', '/run'):
            text = text.replace(path, root + path)
        text, locks = text.replace('\nflock -x 9\n', '\nexit 42\n'), text.count('\nflock -x 9\n')
        assert locks == 1
        done = subprocess.run(['sh', '-c', text], capture_output=True, text=True)
        assert done.returncode in (0, 42), done.stderr
        assert (done.returncode == 0) == ('Bootloader update skipped' in done.stdout), done.stdout
        return done.returncode == 0


assert skipped({OLD: True}), 'before the move'
assert skipped({NEW: True}), 'after the move'
assert skipped({NEW: True, OLD: True}), 'both directories, both with the marker'
assert skipped({NEW: False, OLD: True}), 'both directories, the marker in the former one'
assert skipped({NEW: True, OLD: False}), 'both directories, the marker in the new one'
assert skipped({NEW: True}, link=True), 'the former name as a link'
assert not skipped({NEW: False}, link=True), 'the link, no marker'
assert not skipped({NEW: False, OLD: False}), 'both directories, no marker'
assert not skipped({}), 'neither directory'
print('bootloader opt-out: ok')
