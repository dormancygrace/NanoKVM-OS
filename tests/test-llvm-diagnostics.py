#!/usr/bin/env python3
"""Exercise the payload diagnostic gate without a cross compiler."""

import contextlib
import io
from pathlib import Path
import runpy
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
check = runpy.run_path(str(ROOT / 'platform/llvm/check-warnings.py'))['check']


class Diagnostics(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.log = self.root / 'boardbuild/server/out/deps/transmission.build.log'
        self.log.parent.mkdir(parents=True)
        self.log.touch()
        (self.log.parent.parent / 'server.log').touch()
        (self.root / 'server.log').write_text('Warn about single parameter bb_xx_msg calls (WARN_SIMPLE_MSG) [N/y/?] n\n')

    def test_exclude_probe_transcript(self):
        (self.root / 'config.log').write_text('error: configure probe failed\n')
        with contextlib.redirect_stdout(io.StringIO()):
            check(self.root, ['server'])

    def test_missing_dependency_logs(self):
        self.log.unlink()
        with self.assertRaisesRegex(SystemExit, 'Missing server'):
            check(self.root, ['server'])

    def test_nested_diagnostic(self):
        for message in ('Warning: missing parameter', '\033[32mwarning:\033[0m old profile',
                        'CMake Deprecation Warning at build.cmake', 'fatal: missing tree',
                        'llvm-objdump: error: not a dynamic object', '2 warnings generated.',
                        'WARNING: bad relocations', 'Warning (address_cells): bad size',
                        '[WARN] lockfile', 'not a recognized feature', '[-Wunused-value]'):
            with self.subTest(message=message):
                self.log.write_text('building\n' + message + '\n')
                with contextlib.redirect_stderr(io.StringIO()) as errors:
                    with self.assertRaisesRegex(SystemExit, 'diagnostic'):
                        check(self.root, ['server'])
                self.assertIn('deps/transmission.build.log:2: ' + message, errors.getvalue())


if __name__ == '__main__':
    unittest.main()
