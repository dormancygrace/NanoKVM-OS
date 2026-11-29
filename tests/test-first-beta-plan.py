#!/usr/bin/env python3
"""Check the original 5.0.0-beta upgrade verifier with real on-device APK step formatting."""
from pathlib import Path
import subprocess
import tempfile
import unittest

PARSER = Path(__file__).resolve().parents[1] / 'scripts/upgrade-first-beta/check-plan.awk'


class FirstBetaPlan(unittest.TestCase):
    def test_padded_and_unpadded_steps(self):
        with tempfile.TemporaryDirectory() as temp:
            db = Path(temp) / 'installed'
            db.write_text('P:nanokvm-kernel\nV:7.3.6-r5000000000\n\nP:nanokvm-web\nV:5.0.0_beta-r0\n')
            target = 'nanokvm-kernel 7.3.6-r0\nnanokvm-musl 1.2.6-r0\nnanokvm-web 5.0.0_beta-r0'
            cmd = ['awk', '-v', 'targets=' + target, '-f', str(PARSER), str(db), '-']
            for first, final in [('( 2/15)', '(12/15)'), ('(1/2)', '(2/2)')]:
                plan = (f'{first} Installing nanokvm-musl (1.2.6-r0)\n'
                        f'{final} Downgrading nanokvm-kernel (7.3.6-r5000000000 -> 7.3.6-r0)\n')
                self.assertEqual(subprocess.run(cmd, input=plan, text=True).returncode, 0)
                bad = plan + '(15/15) Purging nanokvm-web (5.0.0_beta-r0)\n'
                self.assertNotEqual(subprocess.run(cmd, input=bad, text=True, capture_output=True).returncode, 0)

    def test_repair_only_reinstalls_the_requested_names(self):
        with tempfile.TemporaryDirectory() as temp:
            db = Path(temp) / 'installed'
            db.write_text('P:nanokvm-kmod\nV:7.3.6-r0\nf:f\n')
            cmd = ['awk', '-v', 'targets=nanokvm-kmod 7.3.6-r0', '-v', 'repair=nanokvm-kmod',
                   '-f', str(PARSER), str(db), '-']
            good = '(1/1) Reinstalling nanokvm-kmod (7.3.6-r0)\n'
            for plan, allowed in [(good, True), ('', False), (good + good, False),
                                  (good.replace('Reinstalling', 'Installing'), False),
                                  (good + '(2/2) Purging another-package (1-r0)\n', False)]:
                rc = subprocess.run(cmd, input=plan, text=True, capture_output=True).returncode
                self.assertEqual(rc == 0, allowed)


if __name__ == '__main__':
    unittest.main()
