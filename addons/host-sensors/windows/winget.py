#!/usr/bin/env python3
"""Stage the Windows setup on Pages and prepare a separate winget-pkgs tree."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

PACKAGE = 'NanoKVM.Agent'
SETUP = 'NanoKVM-OS-Agent-Setup-Windows.exe'
BASE = 'https://dormancygrace.github.io/NanoKVM-OS'
PROJECT = 'https://github.com/dormancygrace/NanoKVM-OS'
SCHEMA = '1.28.0'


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

    # Keep unsubmitted versions available for retries after APK rotation.
    for name in published:
        setup = site / name
        manifests(output, setup.parent.name, setup)
    catalog.write_text(json.dumps(data, sort_keys=True) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--site', type=Path)
    source.add_argument('--setup', type=Path)
    parser.add_argument('--version')
    args = parser.parse_args()
    if args.site:
        stage(args.site, args.output)
    elif args.version:
        manifests(args.output, args.version, args.setup)
    else:
        parser.error('--setup needs --version')
