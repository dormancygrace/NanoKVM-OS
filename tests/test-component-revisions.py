#!/usr/bin/env python3
"""Cross-channel package identities during and after migration to short revisions."""
import copy
import json
import re
import runpy
import sys
import tempfile
from pathlib import Path
from unittest import TestCase, main
from unittest.mock import patch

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


class KernelUpdateProposal(TestCase):
    def test_new_linux_resets_package_and_kernel_revisions(self):
        with patch.object(sys, 'path', [str(ROOT / 'scripts'), *sys.path]):
            proposal = runpy.run_path(str(ROOT / 'scripts/propose-kernel-update.py'))
        recipes = [f'firmware/alpine/packages/nanokvm-{part}/APKBUILD' for part in ('kernel', 'kmod')]
        paths = ['.github/upstream-watch.json', 'platform/sources.lock', 'firmware/sources.json',
                 'platform/build.sh', 'platform/kernel/config', 'platform/kernel/config-debug.fragment',
                 'README.md', 'platform/README.md', *recipes]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for name in paths:
                dest = root / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                text = (ROOT / name).read_text()
                if name in recipes:
                    text = re.sub(r'^pkgrel=\d+$', 'pkgrel=3', text, flags=re.MULTILINE)
                dest.write_text(re.sub(r'-nanokvm-os-r\d+', '-nanokvm-os-r8', text))
            current = json.loads((root / 'firmware/sources.json').read_text())['linux']['version']
            major, minor, point = proposal['kernel_version'](current).split('.')
            latest = f'{major}.{minor}.{int(point) + 1}'
            feed = json.dumps({'releases': [{'version': latest, 'released': {'isodate': '2026-01-01'}}]})
            sums = 'a' * 64 + f'  linux-{latest}.tar.xz'
            with patch.object(proposal['upstream'], 'request', side_effect=[feed, sums]):
                files = proposal['prepare'](root)['files']
            for name in recipes:
                self.assertIn('pkgrel=0', files[name].splitlines())
            self.assertIn(f'release={latest}-nanokvm-os-r0', files['platform/build.sh'].splitlines())
            self.assertIn('CONFIG_LOCALVERSION="-nanokvm-os-r0"', files['platform/kernel/config'].splitlines())
            self.assertIn('CONFIG_LOCALVERSION="-nanokvm-os-r0-debug"',
                          files['platform/kernel/config-debug.fragment'].splitlines())
            self.assertIn(f'{latest}-nanokvm-os-r0', files['platform/README.md'])


if __name__ == '__main__':
    main()
