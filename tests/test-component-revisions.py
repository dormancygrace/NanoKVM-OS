#!/usr/bin/env python3
"""Cross-channel package identities during and after migration to short revisions."""
import copy
import runpy
import shutil
import tempfile
from pathlib import Path
from unittest import TestCase, main

ROOT = Path(__file__).resolve().parents[1]
versions = runpy.run_path(str(ROOT / 'scripts/package-versions.py'))


class ComponentRevisions(TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.payloads = Path(scratch.name) / 'payloads'
        self.recipes = Path(scratch.name) / 'recipes'
        shutil.copytree(ROOT / 'firmware/alpine/packages', self.recipes)
        self.payloads.mkdir()
        for name in versions['PACKAGES'].values():
            (self.payloads / name).mkdir()

    def select(self, previous=None, peer=None):
        return versions['select'](self.payloads, self.recipes, '5.0.1', previous, peer)

    def test_old_revision_resets_once(self):
        fresh = self.select()
        old = copy.deepcopy(fresh)
        for name in ('nanokvm-kernel', 'nanokvm-kmod', 'nanokvm-exfatprogs1', 'nanokvm-openssl3'):
            old[name]['pkgrel'] = 5000000000
        beta = {'release': '5.0.0_beta', 'packages': old}
        result = self.select(None, beta)
        self.assertEqual(result['nanokvm-kernel']['pkgrel'], 0)
        self.assertTrue(result['nanokvm-kernel']['changed'])
        self.assertFalse(result['nanokvm-musl']['changed'])
        signed = {'release': '5.0.1', 'component_revision_scheme': 'recipe', 'packages': result}
        self.assertFalse(self.select(signed, beta)['nanokvm-kernel']['changed'])
        (self.payloads / 'kmod/module').write_text('changed')
        with self.assertRaisesRegex(ValueError, 'bump pkgrel'):
            self.select(signed)
        for name in ('nanokvm-kernel', 'nanokvm-kmod'):
            recipe = self.recipes / name / 'APKBUILD'
            recipe.write_text(recipe.read_text().replace('pkgrel=0', 'pkgrel=1'))
        result = self.select(signed, beta)
        for name in ('nanokvm-kernel', 'nanokvm-kmod'):
            self.assertEqual(result[name]['pkgrel'], 1)
            self.assertTrue(result[name]['changed'])


if __name__ == '__main__':
    main()
