#!/usr/bin/env python3
"""Cross-channel package identities during and after migration to short revisions."""
import copy
import json
import runpy
import shlex
import shutil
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

    def test_new_linux_resets_apk_and_kernel_revisions(self):
        with patch.object(sys, 'path', [str(ROOT / 'scripts'), *sys.path]):
            proposal = runpy.run_path(str(ROOT / 'scripts/propose-kernel-update.py'))
        root = self.recipes.parent
        (root / 'firmware/alpine').mkdir(parents=True)
        (root / 'platform').mkdir()
        (root / 'soc/sg2002/kernel').mkdir(parents=True)
        shutil.copyfile(ROOT / 'platform/sources.lock', root / 'platform/sources.lock')
        for path in ('.github', 'README.md', 'PRO_STATUS.md', 'platform/README.md', 'platform/build.sh',
                     'firmware/sources.json', 'soc/ax630c', 'soc/rv1106'):
            (root / path).symlink_to(ROOT / path)
        (root / 'firmware/alpine/packages').symlink_to(self.recipes)
        for name in versions['KERNEL']:
            (self.recipes / name / 'APKBUILD').write_text('pkgrel=3\n')

        current = versions['component_versions']()['nanokvm-kernel']
        config = f'# Linux/riscv {current} Kernel Configuration\nCONFIG_LOCALVERSION="-nanokvm-os-r8"\n'
        (root / 'soc/sg2002/kernel/config').write_text(config)
        (root / 'soc/sg2002/kernel/config-debug.fragment').write_text('CONFIG_LOCALVERSION="-nanokvm-os-r8-debug"\n')
        series, point = current.rsplit('.', 1)
        latest = f'{series}.{int(point) + 1}'
        releases = {'releases': [{'version': latest, 'released': {'isodate': '2026-01-01'}}]}
        sums = 'a' * 64 + f'  linux-{latest}.tar.xz'
        with patch.object(proposal['upstream'], 'request', side_effect=[json.dumps(releases), sums]):
            files = proposal['prepare'](root)['files']

        upstream = json.loads(files['firmware/sources.json'])['linux']['version']
        self.assertIn(f'# Linux/arm64 {latest} Kernel Configuration', files['soc/ax630c/kernel/config'])
        self.assertIn(f'# Linux/arm {latest} Kernel Configuration', files['soc/rv1106/kernel/config'])
        for name, suffix in (('config', ''), ('config-debug.fragment', '-debug')):
            fields = shlex.split(files[f'soc/sg2002/kernel/{name}'], comments=True)
            config = dict(field.split('=', 1) for field in fields)
            self.assertEqual(upstream + config['CONFIG_LOCALVERSION'], f'{latest}-nanokvm-os-r0{suffix}')
        for name in versions['KERNEL']:
            (self.recipes / name / 'APKBUILD').write_text(files[f'firmware/alpine/packages/{name}/APKBUILD'])
            package = {'version': upstream, 'pkgrel': versions['recipe_revision'](self.recipes, name)}
            self.assertEqual(versions['apk_name'](name, package), f'{name}-{latest}-r0.apk')


if __name__ == '__main__':
    main()
