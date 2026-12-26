#!/usr/bin/env python3
"""Pick the previous public stable release and diff its APK inventory."""
import argparse
import base64
import hashlib
import io
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

import chips
from addon_packages import ADDONS, ARCHES
from pages_store import a, inventory
from release_assets import OS_TAG, pro_names

RECORD = re.compile(r'([a-z0-9][a-z0-9+_.-]*)=([0-9][A-Za-z0-9+_.~-]*)')
STATE_FILE = re.compile(r'installed-db[.](?:0|[1-9][0-9]*)')
MAX_BUNDLE = 256 * 1024 * 1024
MAX_STATE = 256 * 1024
KEYS = Path(__file__).resolve().parents[1] / 'firmware/alpine/keys'


def bundle_name(tag, chip='riscv64'):
    return f'NanoKVM-OS-{tag}-' + chips.feeds()[chip].infix + 'offline.tar'


def packages(data, tag):
    if len(data) > 256 * 1024:
        raise ValueError('Oversized package inventory')
    result = {}
    for line in data.decode('ascii').splitlines():
        match = RECORD.fullmatch(line)
        if not match or match[1] in result:
            raise ValueError(f'Invalid installed package record: {line!r}')
        result[match[1]] = match[2]
    expected = tag[1:].replace('-beta', '_beta').replace('_beta.', '_beta')
    if not re.fullmatch(re.escape(expected) + r'-r[0-9]+', result.get('nanokvm-release', '')):
        raise ValueError(f'Installed nanokvm-release differs from {tag}')
    return result


def supported_bases(releases, target, minimum=None):
    match = OS_TAG.fullmatch(target)
    if not match:
        raise ValueError(f'Invalid target tag: {target!r}')
    if int(match[1]) < 5 or match[4]:
        return []
    eligible = sorted((r for r in releases if not r['draft'] and r.get('published_at')
                       and (m := OS_TAG.fullmatch(r['tag_name'])) and int(m[1]) >= 5
                       and not a.is_beta(r) and a.order(r) < a.order({'tag_name': target})), key=a.order)
    if minimum is None:
        # The first release of a major follows the last one of the major before.
        return eligible[-1:]
    for i, release in enumerate(eligible):
        if release['tag_name'] == minimum:
            return eligible[i:]
    raise ValueError(f'{target}: minimum {minimum!r} must be an earlier published Stable release (5.x or newer)')


def public_checksums(release):
    name = a.public_checksum_name(release['tag_name'])
    if not any(asset['name'] == name for asset in release['assets']):
        name = 'SHA256SUMS'
    return a.checksums(a.asset(release, name).decode())


def signed_states(release, filename, work):
    asset = next(x for x in release['assets'] if x['name'] == filename)
    if not 0 < asset['size'] <= MAX_BUNDLE:
        raise ValueError('Invalid published offline bundle size')
    sums = public_checksums(release)
    data = a.checked(release, filename, sums, size=asset['size'])
    with tarfile.open(fileobj=io.BytesIO(data), mode='r:') as archive:
        files = {}
        for item in archive:
            if item.name not in ('SHA256SUMS', 'SHA256SUMS.sig', 'installed-db') and not STATE_FILE.fullmatch(item.name):
                continue
            limit = 1024 * 1024 if item.name == 'SHA256SUMS' else MAX_STATE
            if item.name in files or not item.isreg() or not 0 < item.size <= limit:
                raise ValueError(f'Invalid prior bundle metadata: {item.name!r}')
            files[item.name] = archive.extractfile(item).read()
    for name in ('SHA256SUMS', 'SHA256SUMS.sig'):
        (work / name).write_bytes(files[name])
    if not any(subprocess.run(['openssl', 'dgst', '-sha256', '-verify', key, '-signature',
                               work/'SHA256SUMS.sig', work/'SHA256SUMS'], capture_output=True).returncode == 0
               for key in KEYS.glob('*-ec-*.pub')):
        raise ValueError('Prior bundle manifest is not signed by a release key')
    manifest = a.checksums(files['SHA256SUMS'].decode())
    numbered = {name for name in manifest if STATE_FILE.fullmatch(name)}
    if numbered != {name for name in files if STATE_FILE.fullmatch(name)}:
        raise ValueError('Prior bundle lacks signed solver states')
    # Older bundles stored their only solver state directly in installed-db.
    names = [f'installed-db.{i}' for i in range(len(numbered))] or ['installed-db']
    states = []
    for name in names:
        data = files[name]
        if manifest.get(name) != hashlib.sha256(data).hexdigest():
            raise ValueError(f'Prior inventory differs from its signed manifest: {name}')
        states.append(data)
    return states



# Package and solver fields only. File records, scripts and paths from the
# installed database must never become inputs to the signing job.
FIELDS = 'CPVADpikrqSIsf'


def compact_db(data):
    result = {}
    for paragraph in data.decode('ascii', errors='surrogateescape').strip().split('\n\n'):
        fields = {}
        for line in paragraph.splitlines():
            if len(line) > 2 and line[1] == ':' and line[0] in FIELDS:
                if line[0] in fields:
                    raise ValueError('Repeated package field')
                fields[line[0]] = line[2:]
        if not RECORD.fullmatch(fields['P'] + '=' + fields['V']) or fields['P'] in result:
            raise ValueError('Invalid package identity in the installed database')
        result[fields['P']] = fields
    return result


def db_text(records):
    return ''.join(''.join(f'{k}:{fields[k]}\n' for k in FIELDS if k in fields) + '\n'
                   for _, fields in sorted(records.items()))


def encode_state(world, records):
    data = (world.strip() + '\n\n' + db_text(records)).encode('ascii')
    if len(data) > MAX_STATE:
        raise ValueError('Oversized package solver state')
    return data


def installed_state(root):
    """What a new image of the Pro starts with (build-rootfs.sh)."""
    return encode_state((root / 'etc/apk/world').read_text(),
                        compact_db((root / 'lib/apk/db/installed').read_bytes()))


def bootstrap_pro(release):
    # The first Pro baseline is the stock migration package. Read the
    # package inventory without installing the Debian package or running its scripts.
    tag = release['tag_name']
    name, _ = pro_names(tag)
    asset = next((item for item in release['assets'] if item['name'] == name), None)
    if asset is None:
        return None
    if not 0 < asset['size'] <= 2 * MAX_BUNDLE:
        raise ValueError('Invalid Pro migration package size')
    raw = a.checked(release, name, public_checksums(release), size=asset['size'])
    deb = f'nanokvm_pro_{tag[1:]}/pikvm_{tag[1:]}_arm64.deb'
    with tarfile.open(fileobj=io.BytesIO(raw), mode='r|gz') as archive:
        for member in archive:
            if member.name != deb:
                continue
            if not member.isreg() or not 0 < member.size <= 2 * MAX_BUNDLE:
                raise ValueError('Invalid Pro migration carrier')
            with tempfile.TemporaryDirectory() as tmp, tempfile.TemporaryFile() as control:
                carrier = Path(tmp) / 'pikvm.deb'
                with carrier.open('wb') as output:
                    shutil.copyfileobj(archive.extractfile(member), output)
                subprocess.run(['dpkg-deb', '--ctrl-tarfile', carrier], check=True, stdout=control)
                control.seek(0)
                with tarfile.open(fileobj=control, mode='r:') as files:
                    for item in files:
                        if item.name in ('./package-state', 'package-state'):
                            if not item.isreg() or not 0 < item.size <= MAX_STATE:
                                raise ValueError('Invalid Pro package state')
                            return files.extractfile(item).read()
            break
    raise ValueError(f'{tag}: missing Pro package state in {name}')


def bootstrap(release):
    # The migration archive contains the exact installed riscv64 database and
    # world of the shipped image, including virtual providers from old Alpine
    # versions no longer offered by the current repositories.
    version = release['tag_name'][1:].split('-')[0]
    filename = f'nanokvm_{version}.tar.gz'
    asset = next((item for item in release['assets'] if item['name'] == filename), None)
    if not asset or not 0 < asset['size'] <= MAX_BUNDLE:
        raise ValueError(f'{release["tag_name"]} has no usable migration archive for the initial offline base')
    sums = public_checksums(release)
    raw = a.checked(release, filename, sums, size=asset['size'])
    with tarfile.open(fileobj=io.BytesIO(raw), mode='r|gz') as outer:
        for item in outer:
            if item.name != f'nanokvm_{version}/migration/alpine-rootfs.tar.gz':
                continue
            if not item.isreg() or not 0 < item.size <= MAX_BUNDLE:
                raise ValueError('Invalid migration root filesystem')
            files = {}
            with tarfile.open(fileobj=outer.extractfile(item), mode='r|gz') as root:
                for member in root:
                    path = member.name.removeprefix('./')
                    if path in ('etc/apk/world', 'lib/apk/db/installed'):
                        if path in files or not member.isreg() or not 0 < member.size <= 4 * 1024 * 1024:
                            raise ValueError(f'Invalid migration package metadata: {path}')
                        files[path] = root.extractfile(member).read()
            return encode_state(files['etc/apk/world'].decode('ascii'), compact_db(files['lib/apk/db/installed']))
    raise ValueError('Migration archive lacks the root filesystem')


def component_minimums(target):
    # Image add-on versions are snapshots. APK enforces their actual dependency
    # constraints even when a device has a different, compatible revision.
    return {p: {'P': p, 'V': v} for p, v in target.items()
            if (p == 'nanokvm' or p.startswith('nanokvm-')) and p not in ADDONS}


def roots_for(base, target):
    return sorted(f'{name}={version}' for name, version in target.items()
                  if (name == 'nanokvm' or name.startswith('nanokvm-'))
                  and base.get(name, {}).get('V') != version)


def alpine_series(version):
    match = re.fullmatch(r'([0-9]+[.][0-9]+)[.][0-9]+-r[0-9]+', version)
    if not match:
        raise ValueError(f'Invalid alpine-release package version: {version!r}')
    return match[1]


def prepare(target, installed, output, chip='riscv64'):
    minimums = json.loads((KEYS.parent / 'offline-minimums.json').read_text()) if chip == 'riscv64' else {}
    bases = supported_bases(inventory(), target, minimums.get(target))
    if not bases:
        print(f'{target}: no compatible public baseline; skipping offline delta')
        return
    target_packages = packages(installed.read_bytes(), target)
    target_series = alpine_series(target_packages['alpine-release'])
    count = 0
    for release in bases:
        tag = release['tag_name']
        assets = {item['name'] for item in release['assets']}
        filename = bundle_name(tag, chip)
        states = []
        if filename in assets:
            with tempfile.TemporaryDirectory() as temp:
                states = signed_states(release, filename, Path(temp))
        # A clean SD image can have different providers from an upgraded system.
        if chip != 'riscv64':
            # The installer of the Pro is the only one of these chips.
            if chip == 'ax630c' and (state := bootstrap_pro(release)):
                states.append(state)
        elif not states or f'nanokvm_{tag[1:]}.tar.gz' in assets:
            states.append(bootstrap(release))
        for state in dict.fromkeys(states):
            records = compact_db(state.split(b'\n\n', 1)[1])
            base_series = alpine_series(records['alpine-release']['V'])
            if base_series != target_series:
                if minimums.get(target) == tag:
                    raise ValueError(f'{target}: offline minimum {tag} uses Alpine {base_series}, expected {target_series}')
                print(f'{tag}: skipping Alpine {base_series} baseline for Alpine {target_series}')
                continue
            directory = output / 'bases' / str(count)
            directory.mkdir(parents=True)
            base_version = prepare_base(state, tag, target, target_packages, directory)
            if count == 0:
                (output / 'minimum-version').write_text(base_version + '\n')
            count += 1
    if count:
        (output / 'installed-db').write_text(db_text(component_minimums(target_packages)))
    else:
        print(f'{target}: no Alpine {target_series} baseline; skipping offline delta')


def prepare_base(state, tag, target, target_packages, output):
    world, body = state.split(b'\n\n', 1)
    if len(state) > MAX_STATE or any(v.startswith(b'-') for v in world.splitlines()):
        raise ValueError('Invalid offline baseline')
    records = compact_db(body)
    base = packages(''.join(f'{p}={r["V"]}\n' for p, r in records.items()).encode(), tag)
    roots = roots_for(records, target_packages)
    if not any(x.startswith('nanokvm-release=') for x in roots):
        raise ValueError('Missing target release package in delta')
    (output / 'world').write_bytes(world + b'\n')
    (output / 'installed').write_text(db_text(records))
    (output / 'roots').write_text('\n'.join(roots) + '\n')
    print(f'{tag} -> {target}: {len(roots)} changed NanoKVM packages')
    return base['nanokvm-release']


ACTION = re.compile(r'^\(\s*\d+/\s*\d+\) (Installing|Upgrading) ([^ ]+) \(([^()]*)\)$')


def plan_changes(plan):
    changes = {}
    for line in plan.read_text().splitlines():
        if not line.startswith('('):
            continue
        match = ACTION.fullmatch(line)
        if not match:
            raise ValueError(f'Unsupported APK transaction: {line}')
        _, name, versions = match.groups()
        version = versions.split(' -> ')[-1]
        if not RECORD.fullmatch(name + '=' + version) or name in changes:
            raise ValueError(f'Invalid APK transaction: {line}')
        changes[name] = version
    return changes


def index_record(package):
    # APK's text installed database encodes a v3 SHA256 identity as its first
    # 160 bits plus the S flag. v2 packages use the original SHA1 identity.
    digest = bytes.fromhex(package['hashes'])
    if len(digest) not in (20, 32):
        raise ValueError('Unsupported package identity')
    record = {'C': 'Q1' + base64.b64encode(digest[:20]).decode(),
              'P': package['name'], 'V': package['version'], 'A': package['arch']}
    for key, field in [('installed-size', 'I'), ('file-size', 'S'), ('depends', 'D'),
                       ('provides', 'p'), ('install-if', 'i'), ('provider-priority', 'k')]:
        value = package.get(key)
        if value is not None:
            record[field] = ' '.join(value) if isinstance(value, list) else str(value)
    if len(digest) == 32:
        record['f'] = 'S'
    return record


def plan(directory):
    union = set()
    for base in (directory / 'bases').iterdir():
        changed = plan_changes(base / 'plan')
        coordinates = {f'{p}={v}' for p, v in changed.items()}
        roots = set((base / 'roots').read_text().splitlines())
        if not roots <= coordinates:
            raise ValueError(f'Changes missing from APK plan: {sorted(roots - coordinates)}')
        union.update(coordinates)
    (directory / 'fetch').write_text(''.join(x + '\n' for x in sorted(union)))


def finish(directory):
    index = [index_record(p) for p in json.loads((directory/'selected.json').read_text())['packages']]
    records = {(r['P'], r['V']): r for r in index}
    if {f'{p}={v}' for p, v in records} != set((directory/'fetch').read_text().splitlines()):
        raise ValueError('APK files differ from the planned package union')
    states = set()
    for base in sorted((directory / 'bases').iterdir(), key=lambda path: int(path.name)):
        changes = plan_changes(base/'offline-plan')
        if plan_changes(base/'plan') != changes:
            raise ValueError(f'Offline APK upgrade differs from the dependency plan for {base.name}')
        baseline = compact_db((base/'installed').read_bytes())
        for name, version in changes.items():
            baseline[name] = records[name, version]
        state = encode_state((base/'world').read_text(), baseline)
        if state not in states:
            (directory / f'installed-db.{len(states)}').write_bytes(state)
            states.add(state)



if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='cmd', required=True)
    prepare_parser = commands.add_parser('prepare')
    prepare_parser.add_argument('target')
    prepare_parser.add_argument('installed', type=Path)
    prepare_parser.add_argument('output', type=Path)
    prepare_parser.add_argument('--chip', choices=tuple(ARCHES), default='riscv64')
    state_parser = commands.add_parser('state', help='the package state of a root file system, for the Pro installer')
    state_parser.add_argument('root', type=Path)
    for command in ('plan', 'finish'):
        commands.add_parser(command).add_argument('directory', type=Path)
    args = parser.parse_args()
    if args.cmd == 'prepare':
        prepare(args.target, args.installed, args.output, args.chip)
    elif args.cmd == 'state':
        sys.stdout.buffer.write(installed_state(args.root))
    elif args.cmd == 'plan':
        plan(args.directory)
    else:
        finish(args.directory)
