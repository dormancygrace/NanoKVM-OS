#!/usr/bin/env python3
"""Stage the Windows setup on Pages and prepare a separate winget-pkgs tree."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen

PACKAGE = 'NanoKVM.Agent'
SETUP = 'NanoKVM-OS-Agent-Setup-Windows.exe'
BASE = 'https://dormancygrace.github.io/NanoKVM-OS'
PROJECT = 'https://github.com/dormancygrace/NanoKVM-OS'
SCHEMA = '1.28.0'
LIMIT = 5


def manifests(root, version, setup):
    if not re.fullmatch(r'[0-9]+(?:\.[0-9]+){3}', version):
        raise ValueError('Expected a four-part Windows version')
    dest = root / 'manifests/n/NanoKVM/Agent' / version
    dest.mkdir(parents=True, exist_ok=True)

    def write(kind, suffix, body):
        (dest / f'{PACKAGE}{suffix}.yaml').write_text(
            f'# yaml-language-server: $schema=https://aka.ms/winget-manifest.{kind}.{SCHEMA}.schema.json\n\n'
            f'PackageIdentifier: {PACKAGE}\nPackageVersion: {version}\n'
            f'{body}ManifestType: {kind}\nManifestVersion: {SCHEMA}\n', encoding='utf-8')

    write('version', '', 'DefaultLocale: en-US\n')
    write('defaultLocale', '.locale.en-US', f"""PackageLocale: en-US
Publisher: NanoKVM OS
PublisherUrl: {PROJECT}
PublisherSupportUrl: {PROJECT}/issues
PackageName: NanoKVM OS Agent
PackageUrl: {PROJECT}/blob/main/docs/COMPUTER-AGENT.md
License: GPL-3.0-only
LicenseUrl: {PROJECT}/blob/main/LICENSE
ShortDescription: Share clipboard, files, a terminal and sensor readings with a connected NanoKVM.
Moniker: nanokvm-agent
""")
    write('installer', '.installer', f"""InstallerType: exe
Scope: machine
MinimumOSVersion: 10.0.17763.0
ElevationRequirement: elevationRequired
UpgradeBehavior: install
InstallerSwitches:
  Silent: winget-install
  SilentWithProgress: winget-install
  Interactive: setup
AppsAndFeaturesEntries:
- DisplayName: NanoKVM OS Agent
  Publisher: NanoKVM OS
  ProductCode: {PACKAGE}
Installers:
- Architecture: x64
  InstallerUrl: {BASE}/agent/windows/{version}/{SETUP}
  InstallerSha256: {hashlib.sha256(setup.read_bytes()).hexdigest().upper()}
""")


def version_key(version):
    return tuple(map(int, version.split('.')))


def github(path):
    req = Request('https://api.github.com/' + path, headers={'Authorization': 'Bearer ' + os.environ['GH_TOKEN']})
    with urlopen(req, timeout=30) as response:
        return json.load(response)


def protected(site):
    # Read on the runner, outside the APK container. Only version numbers
    # cross the boundary. A failed lookup must not evict a live installer.
    previous = json.loads((site / 'package-store/catalog.json').read_text())['winget']
    versions = {Path(name).parent.name for name in previous}
    candidates = {apk.stem.removeprefix('nanokvm-host-sensors-').replace('-r', '.')
                  for apk in (site / 'addons/riscv64').glob('nanokvm-host-sensors-*.apk')}
    if len(versions | candidates) <= LIMIT:
        return []
    try:
        # Read open PRs first so a merge between requests is also covered
        # by the subsequent catalog lookup.
        keep = set()
        prs = github('search/issues?q=repo:microsoft/winget-pkgs+is:pr+is:open+in:title+%22NanoKVM.Agent%22&per_page=100')
        if prs['incomplete_results'] or len(prs['items']) != prs['total_count']:
            raise ValueError('Incomplete WinGet search')
        for item in prs['items']:
            matches = re.findall(r'(?<![\d.])[0-9]+(?:\.[0-9]+){3}(?![\d.])', item['title'])
            if not matches:
                raise ValueError('Unknown WinGet PR version')
            keep.update(matches)
        try:
            entries = github('repos/microsoft/winget-pkgs/contents/manifests/n/NanoKVM/Agent')
        except HTTPError as error:
            if error.code != 404:
                raise
            entries = []  # Before the first submission is accepted.
        if len(entries) >= 1000:
            raise ValueError('Possibly truncated WinGet catalog')
        if entries:
            keep.add(max((e['name'] for e in entries if e['type'] == 'dir'), key=version_key))
        return sorted(versions & keep)
    except (URLError, TimeoutError, ValueError, KeyError, TypeError):
        print('::warning::Cannot verify WinGet retention. Keeping all existing installers.', file=sys.stderr)
        return sorted(versions)


def stage(site, output):
    # The assembler already restored and checked the previously published EXEs.
    catalog = site / 'package-store/catalog.json'
    data = json.loads(catalog.read_text())
    published = data.setdefault('winget', {})
    # The two feeds contain copies of the same APK. Use only the primary one.
    for apk in sorted((site / 'addons/riscv64').glob('nanokvm-host-sensors-*.apk')):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(['apk', 'extract', '--allow-untrusted', '--destination', tmp, str(apk)], check=True)
            share = Path(tmp) / 'usr/share'
            record = json.loads((share / 'nanokvm-host-sensors/source.json').read_text())
            version = record.get('windows_version')
            if version is None:  # Older setups cannot be managed by WinGet.
                continue
            if (not re.fullmatch(r'[0-9]+(?:\.[0-9]+){3}', version)
                    or apk.name != 'nanokvm-host-sensors-' + '-r'.join(version.rsplit('.', 1)) + '.apk'):
                raise ValueError(f'Windows version mismatch in {apk.name}')
            exe = share / 'nanokvm/host-sensors/nanokvm-sensors.exe'
            if exe.is_symlink() or not exe.is_file() or not exe.resolve().is_relative_to(share.resolve()):
                raise ValueError(f'Invalid setup in {apk.name}')
            name = f'agent/windows/{version}/{SETUP}'
            digest = hashlib.sha256(exe.read_bytes()).hexdigest()
            if name in published:
                if published[name] != digest:
                    raise ValueError(f'Cannot replace a published installer: {name}')
                continue
            (site / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(exe, site / name)
            published[name] = digest

    if len(published) > LIMIT:
        protected_versions = set(json.loads(os.environ['WINGET_KEEP']))
        newest = sorted(published, key=lambda name: version_key(Path(name).parent.name), reverse=True)
        keep = {name for name in published if Path(name).parent.name in protected_versions}
        if len(keep) > LIMIT:
            raise ValueError('More than five Windows installers are protected')
        for name in newest:
            if len(keep) < LIMIT:
                keep.add(name)
            if name not in keep:
                del published[name]
                (site / name).unlink()
                (site / name).parent.rmdir()
        if newest[0] not in keep:
            print('::warning::All five WinGet slots are reserved. Rerun APK repository after review.')

    # Keep unsubmitted versions available for retries after APK rotation.
    for name in published:
        setup = site / name
        manifests(output, setup.parent.name, setup)
    catalog.write_text(json.dumps(data, sort_keys=True) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, nargs='?')
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--protected', type=Path)
    source.add_argument('--site', type=Path)
    source.add_argument('--setup', type=Path)
    parser.add_argument('--version')
    args = parser.parse_args()
    if args.protected:
        print(json.dumps(protected(args.protected)))
    elif not args.output:
        parser.error('missing output directory')
    elif args.site:
        stage(args.site, args.output)
    elif args.version:
        manifests(args.output, args.version, args.setup)
    else:
        parser.error('--setup needs --version')
