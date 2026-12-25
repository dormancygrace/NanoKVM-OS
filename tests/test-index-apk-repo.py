#!/usr/bin/env python3
"""Index inventory and signature-boundary regression tests."""
import importlib.util
import io
import json
import tarfile
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
spec = importlib.util.spec_from_file_location('indexer', ROOT / 'scripts/index-apk-repo.py')
m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
# `apk adbdump` of the published nanokvm-rustdesk-0.5.5-r0.apk, most file
# entries left out.
FIXTURE = (ROOT / 'tests/fixtures/nanokvm-rustdesk-0.5.5-r0.adbdump').read_text()

class IndexTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(); self.addCleanup(self.tmp.cleanup)
        self.repo = Path(self.tmp.name)
        (self.repo / 'APKINDEX.tar.gz').write_bytes(b'legacy')
        self.addon = 'nanokvm-rustdesk-0.6.0-r0.apk'
        self.calls = []
    def run_index(self, wrong=False, inventory=False, unsigned_core=False, addons_only=True, pins=None, records=None):
        def call(command, **kwargs):
            self.calls.append(command)
            if unsigned_core and 'verify' in command:
                raise subprocess.CalledProcessError(1, command)
            if 'adbdump' in command:
                if command[-1].endswith(self.addon):
                    dump = FIXTURE.replace('version: 0.5.5-r0', 'version: 0.6.0-r0')
                    return dump.replace('name: nanokvm-rustdesk\n', 'name: nanokvm\n', 1) if wrong else dump
                core = '' if addons_only else '  - name: nanokvm\n    version: 3.3.1-r0\n    arch: riscv64\n'
                if records:
                    return ''.join('  - name: ' + p['P'] + '\n    version: ' + p['V'] + '\n    arch: riscv64\n' for p in records) + '  - name: i2c-tools\n    version: 4.4-r3\n    arch: riscv64\n'
                return core + ('' if inventory else '  - name: nanokvm-rustdesk\n    version: 0.6.0-r0\n    arch: riscv64\n')
            return ''
        pins = {self.addon: {}} if pins is None else pins
        with mock.patch.object(m.addon_packages, 'verify_repository'), mock.patch.object(m.addon_packages, 'manifest', return_value=pins), mock.patch.object(m.assembler, 'index_records', return_value=records or [{'P': 'nanokvm', 'V': '3.3.1-r0', 'S': '42'}]) as core, mock.patch.object(m.subprocess, 'check_output', side_effect=call):
            (self.repo / 'addons.json').write_text('{}')
            result = m.build_index(self.repo, self.repo / 'keys', addons_only=addons_only)
            self.core_read = core.called
            return result
    def test_the_addon_index_has_the_pinned_addons_only(self):
        self.assertEqual(self.run_index(), [self.addon])
        self.assertFalse(self.core_read)
        self.assertFalse(any('verify' in c for c in self.calls))
        mk = next(c for c in self.calls if 'mkndx' in c)
        self.assertEqual(mk[-1:], [str(self.repo / self.addon)])
        self.assertIn('NanoKVM OS add-ons', mk)
    def test_the_os_index_has_the_current_core_packages(self):
        def call_inventory():
            return self.run_index(addons_only=False, pins={}, inventory=True)
        self.assertEqual(call_inventory(), ['nanokvm-3.3.1-r0.apk'])
        self.assertTrue(self.core_read)
        mk = next(c for c in self.calls if 'mkndx' in c)
        self.assertEqual(mk[-1:], [str(self.repo / 'nanokvm-3.3.1-r0.apk')])
        self.assertIn('NanoKVM OS packages', mk)
    def test_direct_dependency_indexes_alpine_i2c_without_a_forwarder(self):
        with mock.patch.object(m, 'alpine_i2c') as download:
            result = self.run_index(addons_only=False, pins={}, records=[
                {'P': 'nanokvm-release', 'V': '5.0.1-r0', 'D': 'i2c-tools'}])
        download.assert_called_once_with(self.repo)
        self.assertEqual(result, [m.I2C_APK, 'nanokvm-release-5.0.1-r0.apk'])
    def test_addon_cannot_impersonate_core_package(self):
        with self.assertRaisesRegex(ValueError, 'metadata mismatch'): self.run_index(wrong=True)
        self.assertFalse(any('mkndx' in c for c in self.calls))
    def test_unsigned_os_index_rejected_before_regeneration(self):
        with self.assertRaises(subprocess.CalledProcessError): self.run_index(unsigned_core=True, addons_only=False)
        self.assertFalse(any('mkndx' in c for c in self.calls))
    def test_selecting_addon_is_rejected_before_regeneration(self):
        global FIXTURE
        saved = FIXTURE
        FIXTURE = FIXTURE.replace('paths:', '  install-if: # 1 items\n    - nanokvm\npaths:', 1)
        try:
            with self.assertRaisesRegex(ValueError, 'install-if'): self.run_index()
        finally:
            FIXTURE = saved
        self.assertFalse(any('mkndx' in c for c in self.calls))
    def test_index_missing_new_addon_is_rejected(self):
        with self.assertRaisesRegex(ValueError, 'inventory'): self.run_index(inventory=True)

class MetadataTests(unittest.TestCase):
    name = 'nanokvm-rustdesk-0.5.5-r0.apk'
    def test_published_addon_is_accepted(self):
        info = m.addon_packages.metadata(FIXTURE, self.name)
        self.assertEqual((info['name'], info['version'], info['arch']), ('nanokvm-rustdesk', '0.5.5-r0', 'riscv64'))
        self.assertEqual(info['depends'].split()[-1], 'openrc')
    def refused(self, dump, what):
        with self.assertRaisesRegex(ValueError, what): m.addon_packages.metadata(dump, self.name)
    def test_selection_and_replacement_fields_are_refused(self):
        # As apk mkpkg --info writes them: install-if would select the add-on
        # on every device, provides/replaces let it stand in for a core package.
        for field in ('install-if', 'provides', 'replaces', 'recommends', 'provider-priority', 'layer'):
            self.refused(FIXTURE.replace('paths:', f'  {field}: # 1 items\n    - nanokvm\npaths:', 1), field)
    def test_conflicts_triggers_and_unknown_scripts_are_refused(self):
        self.refused(FIXTURE.replace("    - openrc\n", "    - openrc\n    - '!nanokvm'\n", 1), 'conflict with nanokvm')
        self.refused(FIXTURE + 'triggers: # 1 items\n  - /usr/lib/*\n', 'triggers')
        self.refused(FIXTURE.replace('  pre-upgrade: |', '  pre-fetch: |', 1), 'script pre-fetch')
        self.refused(FIXTURE.replace('  installed-size:', '  installed-size: 1\n    - x\n  installed-size:', 1), 'unexpected info line')

class TrustTests(unittest.TestCase):
    def test_pro_addon_requires_matching_name_and_architecture(self):
        import pages_store as s
        tag = 'nanokvm-rustdesk-1.1.0-r1'
        pro = 'pages-candidate-ax630c-' + tag
        for arch in ({}, {'arch': 'riscv64'}):
            with self.assertRaises(ValueError):
                s.check_addon_artifact(pro, dict(tag=tag, **arch))
            for suffix in ('nanokvm-rustdesk', tag):
                s.check_addon_artifact('pages-candidate-' + suffix, dict(tag=tag, **arch))
        s.check_addon_artifact(pro, dict(tag=tag, arch='ax630c'))
        for name in ('pages-candidate-' + tag, pro + '0'):
            with self.assertRaises(ValueError):
                s.check_addon_artifact(name, dict(tag=tag, arch='ax630c'))

    def test_addon_candidates_come_only_from_production_runs(self):
        import pages_store as s
        run = lambda workflow, **change: {'path': '.github/workflows/' + workflow, 'event': 'workflow_dispatch',
                                          'head_repository': {'full_name': s.a.REPOSITORY}, 'head_branch': 'main', **change}
        for workflow in ('rustdesk.yml', 'addon.yml', 'zerotier.yml'):
            self.assertTrue(s.trusted_run(run(workflow), 'addon'), workflow)
            self.assertFalse(s.trusted_run(run(workflow), 'os'), workflow)
            for change in ({'event': 'pull_request'}, {'event': 'workflow_run'}, {'head_branch': 'feature'},
                           {'head_repository': {'full_name': 'someone/NanoKVM-OS'}}):
                self.assertFalse(s.trusted_run(run(workflow, **change)), (workflow, change))
        self.assertFalse(s.trusted_run(run('ci.yml')))

    def test_documentation_keeps_a_site_from_before_the_new_addon_address(self):
        import pages_store as s
        with tempfile.TemporaryDirectory() as tmp:
            site = Path(tmp)
            old = 'addons/v3.24/riscv64/Packages.adb'
            for name in ('index.html', s.CATALOG, 'docs/index.html', 'alpine/v3.24/riscv64/Packages.adb', old):
                (site / name).parent.mkdir(parents=True, exist_ok=True)
                (site / name).touch()
            s.check_pages(site, True, carried=True)
            with self.assertRaisesRegex(ValueError, 'lacks addons/riscv64/Packages.adb'):
                s.check_pages(site, True)
            (site / 'addons/riscv64').mkdir()
            with self.assertRaisesRegex(ValueError, 'lacks addons/riscv64/Packages.adb'):
                s.check_pages(site, True, carried=True)
            (site / 'addons/riscv64').rmdir()
            (site / old).unlink()
            with self.assertRaisesRegex(ValueError, 'lacks ' + old):
                s.check_pages(site, True, carried=True)


class ChannelRepositoryTests(unittest.TestCase):
    def test_bridge_and_isolated_feeds_across_release_history(self):
        import pages_store as store
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            site = root / 'site'
            catalog = store.Store(root / 'cache')
            published = {}
            sha = 'a' * 40

            def add(tag, public=True, alpine_branch='3.24', arch='riscv64'):
                version = tag[1:].replace('-beta', '_beta')
                apk = f'nanokvm-release-{version}-r0.apk'
                data = (tag + arch).encode()
                record = f'P:nanokvm-release\nA:{arch}\nV:{version}-r0\nS:{len(data)}\n'.encode()
                index = io.BytesIO()
                with tarfile.open(fileobj=index, mode='w:gz') as archive:
                    member = tarfile.TarInfo('APKINDEX')
                    member.size = len(record)
                    archive.addfile(member, io.BytesIO(record))
                files = {name: catalog.put(name, payload) for name, payload in {
                    apk: data, 'Packages.adb': data, 'APKINDEX.tar.gz': index.getvalue(),
                    'packages.json': json.dumps({'release': version, 'alpine_branch': alpine_branch}).encode()
                }.items()}
                catalog.add('os', tag, files, sha, alpine_branch=alpine_branch, arch=arch)
                if public:
                    published[tag] = {'tag_name': tag, 'assets': [
                        {'name': f'NanoKVM-OS-{tag}-source.tar.xz'}]}

            with mock.patch.object(store, 'tag_commit', return_value=sha):
                add('v4.3.1')
                add('v5.0.1', public=False)
                catalog.render(site, published)
                self.assertFalse((site / 'stable').exists())
                self.assertFalse((site / 'testing').exists())
                self.assertNotIn('os/v5.0.1', catalog.snapshots)
                self.assertFalse(any('5.0.1' in p.name for p in site.rglob('*')))
                tags = ['v4.3.2', 'v4.4.0', 'v4.5.0', 'v4.6.0', 'v5.0.1',
                        'v5.1.0', 'v5.2.0-beta', 'v5.2.0-beta.2']
                for tag in tags:
                    add(tag)
                catalog.render(site, published)
                for feed, head in {'': '4.3.2', 'legacy': '4.6.0',
                                   'stable': '5.1.0'}.items():
                    repo = site / feed / 'alpine' / 'v3.24' / 'riscv64'
                    self.assertEqual(json.loads((repo / 'packages.json').read_text())['release'], head)
                    self.assertTrue((repo / f'nanokvm-release-{head}-r0.apk').exists())
                    self.assertTrue(all(apk.name.startswith('nanokvm-release-' + head[0])
                                        for apk in repo.glob('*.apk')))
                self.assertNotIn('os/v5.2.0-beta', catalog.snapshots)
                self.assertIn('os/v5.2.0-beta.2', catalog.snapshots)
                beta = site / 'beta/alpine/v3.24/riscv64'
                self.assertEqual([p.name for p in beta.glob('*.apk')], ['nanokvm-release-5.2.0_beta.2-r0.apk'])
                self.assertNotIn('os/v5.0.1', catalog.snapshots)
                self.assertFalse((site / 'testing').exists())
                self.assertNotIn('os/v4.3.1', catalog.snapshots)
                self.assertIn('os/v4.3.2', catalog.snapshots)
                add('v5.2.0', alpine_branch='3.25')
                catalog.render(site, published)
                self.assertFalse((site / 'beta').exists())
                self.assertNotIn('os/v5.2.0-beta.2', catalog.snapshots)
                for feed, heads in {
                    'stable': {'3.24': '5.1.0', '3.25': '5.2.0'},
                }.items():
                    for branch, head in heads.items():
                        repo = site / feed / 'alpine' / ('v' + branch) / 'riscv64'
                        self.assertEqual(json.loads((repo / 'packages.json').read_text())['release'], head)
                        files = {apk.name for apk in repo.glob('*.apk')}
                        self.assertIn(f'nanokvm-release-{head}-r0.apk', files)
                        other = next(v for b, v in heads.items() if b != branch)
                        self.assertNotIn(f'nanokvm-release-{other}-r0.apk', files)
                self.assertTrue((site / 'addons/riscv64').is_dir())
                self.assertFalse((site / 'legacy/alpine/v3.25').exists())
                self.assertFalse(list(site.rglob('ax630c')))
                add('v5.2.0', alpine_branch='3.25', arch='ax630c')
                for arch in ('riscv64', 'ax630c'):
                    tag = 'nanokvm-rustdesk-1.1.0-r1'
                    name = tag + '.apk'
                    catalog.add('addon', tag, {name: catalog.put(name, arch.encode())}, sha, arch=arch)
                catalog.render(site, published)
                for arch, old in (('riscv64', 'v3.24'), ('ax630c', '')):
                    repo = site / 'stable/alpine/v3.25' / arch
                    self.assertEqual((repo / 'nanokvm-release-5.2.0-r0.apk').read_text(), 'v5.2.0' + arch)
                    self.assertEqual((repo / name).read_text(), arch)
                    for feed in {'', old}:
                        self.assertEqual((site / 'addons' / feed / arch / name).read_text(), arch)
                add('v5.3.0', alpine_branch='3.25')
                catalog.render(site, published)
                self.assertIn('os/ax630c/v5.2.0', catalog.snapshots)
                self.assertNotIn('os/v5.2.0', catalog.snapshots)
                self.assertFalse(list((site / 'legacy').rglob('ax630c')))
                for arch in ('riscv64', 'ax630c'):
                    add('v5.4.0-beta.1', alpine_branch='3.25', arch=arch)
                for tag in ('v5.4.0-beta.2', 'v5.4.0'):
                    add(tag, alpine_branch='3.25')
                    catalog.render(site, published)
                    self.assertIn('os/ax630c/v5.4.0-beta.1', catalog.snapshots)
                    self.assertTrue((site / 'beta/alpine/v3.25/ax630c/nanokvm-release-5.4.0_beta.1-r0.apk').exists())
                add('v5.4.0', alpine_branch='3.25', arch='ax630c')
                catalog.render(site, published)
                self.assertFalse((site / 'beta').exists())
                # A later major reaches the devices of 5.x through the same feeds.
                for arch in ('riscv64', 'ax630c'):
                    add('v6.0.0-beta', alpine_branch='3.25', arch=arch)
                catalog.render(site, published)
                for arch in ('riscv64', 'ax630c'):
                    for feed, head in (('stable', '5.4.0'), ('beta', '6.0.0_beta')):
                        repo = site / feed / 'alpine/v3.25' / arch
                        self.assertTrue((repo / f'nanokvm-release-{head}-r0.apk').exists(), (feed, arch))
                previous = '5.4.0'
                for tag in ('v6.0.0', 'v29.1.3'):
                    for arch in ('riscv64', 'ax630c'):
                        add(tag, alpine_branch='3.25', arch=arch)
                    catalog.render(site, published)
                    self.assertFalse((site / 'beta').exists())
                    for arch in ('riscv64', 'ax630c'):
                        repo = site / 'stable/alpine/v3.25' / arch
                        self.assertEqual([p.name for p in repo.glob('nanokvm-release-*.apk')],
                                         [f'nanokvm-release-{tag[1:]}-r0.apk'])
                        self.assertNotIn(store.identity('os', 'v' + previous, arch), catalog.snapshots)
                    previous = tag[1:]
                for feed, head in {'': '4.3.2', 'legacy': '4.6.0', 'stable': '5.1.0'}.items():
                    repo = site / feed / 'alpine/v3.24/riscv64'
                    self.assertEqual(json.loads((repo / 'packages.json').read_text())['release'], head)


if __name__ == '__main__': unittest.main()
