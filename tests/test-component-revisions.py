#!/usr/bin/env python3
"""Cross-channel package identities during and after migration to short revisions."""
import copy
import runpy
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
        for name, payload in versions['PACKAGES'].items():
            (self.payloads / payload).mkdir(parents=True)
            recipe = self.recipes / name / 'APKBUILD'
            recipe.parent.mkdir(parents=True)
            recipe.write_text('pkgrel=0\n')

    def select(self, previous=None, peer=None):
        return versions['select'](self.payloads, self.recipes, '5.0.1', previous, peer)

    def test_old_revision_resets_once(self):
        fresh = self.select()
        old = copy.deepcopy(fresh)
        del old['nanokvm-musl']
        for name in ('nanokvm-kernel', 'nanokvm-kmod', 'nanokvm-exfatprogs1', 'nanokvm-openssl3'):
            old[name]['pkgrel'] = 4003002999
        bridge = {'release': '4.3.2', 'packages': old}
        result = self.select(bridge)
        self.assertEqual(result['nanokvm-kernel']['pkgrel'], 0)
        self.assertTrue(result['nanokvm-kernel']['changed'])
        self.assertTrue(result['nanokvm-musl']['changed'])
        signed = {'release': '5.0.1', 'component_revision_scheme': 'recipe', 'packages': result}
        self.assertFalse(self.select(signed, bridge)['nanokvm-kernel']['changed'])
        (self.payloads / 'kmod/module').write_text('changed')
        with self.assertRaisesRegex(ValueError, 'bump pkgrel'):
            self.select(signed)
        for name in ('nanokvm-kernel', 'nanokvm-kmod'):
            recipe = self.recipes / name / 'APKBUILD'
            recipe.write_text('pkgrel=1\n')
        result = self.select(signed, bridge)
        for name in ('nanokvm-kernel', 'nanokvm-kmod'):
            self.assertEqual(result[name]['pkgrel'], 1)
            self.assertTrue(result[name]['changed'])


if __name__ == '__main__':
    main()
