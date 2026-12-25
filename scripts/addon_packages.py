#!/usr/bin/env python3
"""Validate independent add-ons while assembling the signed Pages repository.

Pages verifies retained add-on objects and incoming production candidates
against their checksums. Legacy release URLs are accepted only for import. Its generated addons.json records those checks for index signing;
OS builds neither consume nor produce an add-on version snapshot.
"""
import hashlib
import json
import re
import subprocess

import chips


# Add-ons published apart from NanoKVM OS, with NAME-VERSION-rN version tags: RustDesk by the RustDesk add-on
# workflow, ZeroTier by the ZeroTier add-on workflow (zerotier.yml), ZeroClaw by the ZeroClaw add-on workflow
# (zeroclaw.yml), the others by the add-on workflow (addon.yml). Pages indexes
# them without an OS release; BASE below are part of every NanoKVM OS. No published release pins one from the
# archived NanoKVM-OS-packages repository.
ADDONS = ('nanokvm-rustdesk', 'nanokvm-model-ocr', 'nanokvm-model-ocr-latin',
          'nanokvm-model-ocr-cyrillic', 'nanokvm-model-ocr-chinese', 'nanokvm-model-screen',
          'nanokvm-host-sensors', 'nanokvm-zerotier', 'nanokvm-zeroclaw')
# Packages that an OS package provides and replaces, and that are no longer
# built. Pages keeps serving their last releases: a device on a release whose
# OS packages lack them installs them from there, and a rollback to such a
# release needs them when its world names them.
RETIRED = ('nanokvm-ipmi',)
RELEASES = 'https://github.com/dormancygrace/NanoKVM-OS/releases/download/'
SOURCES = tuple(RELEASES + name + '-' for name in ADDONS + RETIRED)
# A release tag, which is also the APK's name without .apk.
TAG = re.compile('(' + '|'.join(map(re.escape, ADDONS + RETIRED)) + r')-(\d+\.\d+\.\d+)-r(\d+)')


# The add-ons nanokvm-release depends on: part of every NanoKVM OS, off until
# switched on, but built and published by their own workflows like the others,
# so that each keeps its version until its sources change. Devices and the
# image build install them from the add-on repository; the OS indexes offer
# them too (assemble-apk-repo.py), for devices without that repository line.
BASE = ('nanokvm-rustdesk', 'nanokvm-host-sensors', 'nanokvm-model-screen')
MODEL_ADDONS = tuple(name for name in ADDONS if name.startswith('nanokvm-model-'))
# The add-ons addon.yml builds; RustDesk, ZeroTier and ZeroClaw have workflows of their own.
BUILD_ADDONS = tuple(name for name in ADDONS if name not in ('nanokvm-rustdesk', 'nanokvm-zerotier', 'nanokvm-zeroclaw'))


def selected_builds(paths, changed_pins=()):
    """Add-on CI targets for repository paths and changed sources.lock entries."""
    selected = set()
    common = {'.github/workflows/addon.yml', 'scripts/build-addon.py',
              'scripts/addon_packages.py', 'scripts/next-addon-revision.py', 'scripts/check.sh', 'LICENSE'}
    calibration = {'det': 'ocr', 'latin': 'ocr-latin', 'latin-sure': 'ocr-latin',
                   'cyrillic': 'ocr-cyrillic', 'chinese': 'ocr-chinese',
                   'chinese-sure': 'ocr-chinese', 'screen': 'screen'}
    for path in paths:
        if path in common:
            selected.update(BUILD_ADDONS)
        elif path.startswith('addons/host-sensors/') or path == 'firmware/services/nanokvm-serial-console.sh':
            selected.add('nanokvm-host-sensors')
        elif path.startswith('addons/model-'):
            name = 'nanokvm-' + path.split('/')[1]
            if name in MODEL_ADDONS:
                selected.add(name)
        elif path.startswith('soc/sg2002/tpu/models/calibration/') and path.endswith('.cali') and path.rsplit('/', 1)[1][:-5] in calibration:
            selected.add('nanokvm-model-' + calibration[path.rsplit('/', 1)[1][:-5]])
        elif path.startswith(('soc/sg2002/tpu/models/screen/', 'parts/models/screen/')):
            selected.add('nanokvm-model-screen')
        elif path == 'parts/models/latin_head.py':
            selected.add('nanokvm-model-ocr-latin')
        elif path == 'soc/sg2002/tpu/models/fold_affine.py':
            selected.add('nanokvm-model-ocr-cyrillic')
        elif path == 'parts/models/LICENSE.PaddleOCR':
            selected.update(name for name in MODEL_ADDONS if '-ocr' in name)
        elif path.startswith('soc/sg2002/tpu/models/') or path == 'soc/sg2002/tpu/helpers/cvimodel-dmabuf.c':
            selected.update(MODEL_ADDONS)
    if 'tpu-runtime' in changed_pins:
        selected.update(MODEL_ADDONS)
    return sorted(selected)


def addon(filename):
    """The add-on name of an add-on APK file name, or None."""
    match = TAG.fullmatch(filename.removesuffix('.apk'))
    return match[1] if match and filename.endswith('.apk') else None


# The package directories, one per chip (soc/*/chip.toml), and the APK architecture of the
# packages in each. The SG2002 keeps the name it had as the only one. Two chips
# of one architecture have different packages under the same file names.
ARCHES = {chip.feed: chip.arch for chip in chips.chips().values()}


def architecture(value):
    if value not in ARCHES:
        raise ValueError(f'Unsupported package directory: {value!r}')
    return value


def manifest(data, arch='riscv64'):
    architecture(arch)
    packages = json.loads(data)['packages']
    for name, item in packages.items():
        if not re.fullmatch(r'[a-z0-9][a-z0-9+_.-]*[.]apk', name):
            raise ValueError(f'Invalid add-on filename: {name}')
        if not (item['url'].startswith(SOURCES) or re.fullmatch(
                r'https://dormancygrace[.]github[.]io/NanoKVM-OS/(?:package-store/objects/[a-f0-9]{64}|addons/(?:v[0-9.]+/)?' + arch + r')/'
                + re.escape(name), item['url'])):
            raise ValueError(f'Invalid add-on source: {name}')
        if not re.fullmatch(r'[a-f0-9]{64}', item['sha256']):
            raise ValueError(f'Invalid add-on SHA256: {name}')
        if not isinstance(item['size'], int) or item['size'] <= 0:
            raise ValueError(f'Invalid add-on size: {name}')
    return packages


def checked(name, item, fetch, size=None):
    if size is not None and size != item['size']:
        raise ValueError(f'{name}: add-on size differs from its index')
    data = fetch(item['url'])
    if len(data) != item['size'] or hashlib.sha256(data).hexdigest() != item['sha256']:
        raise ValueError(f'{name}: add-on differs from its pinned size or SHA256')
    return data


# What an add-on package may declare: its files, dependencies and lifecycle
# scripts. Everything else is refused. install-if would install it on devices
# that never chose it, provides or replaces would let it stand in for a core
# package, and triggers would run on changes of other packages.
SECTIONS = {'info', 'paths', 'scripts'}
INFO_FIELDS = {'name', 'version', 'hashes', 'description', 'arch', 'license', 'origin', 'maintainer',
               'url', 'repo-commit', 'build-time', 'installed-size', 'file-size', 'depends'}
SCRIPTS = {'pre-install', 'post-install', 'pre-upgrade', 'post-upgrade', 'pre-deinstall', 'post-deinstall'}


def metadata(dump, filename, arch='riscv64'):
    """The info fields of the add-on APK filename, from its `apk adbdump`,
    after checking that its name, version and arch are those of its file name
    and that it declares nothing else (see SECTIONS)."""
    match = TAG.fullmatch(filename.removesuffix('.apk'))
    if not match or not filename.endswith('.apk'):
        raise ValueError(f'Not an add-on APK: {filename}')
    def refuse(what):
        raise ValueError(f'Add-on {filename} declares {what}')
    section = field = None
    description_block = False
    info = {}
    for line in dump.splitlines():
        if not line.strip() or line.startswith('#'):
            continue
        top = re.fullmatch(r'([a-z-]+):.*', line)
        if top:
            section = top[1]
            if section not in SECTIONS:
                refuse(section)
            continue
        if section == 'info':
            entry = re.fullmatch(r'  ([a-z-]+):(?: (.*))?', line)
            if entry:
                field = entry[1]
                if field not in INFO_FIELDS:
                    refuse(field)
                description_block = field == 'description' and entry[2] == '|'
                info[field] = '' if field == 'depends' or description_block else entry[2] or ''
                continue
            # apk-tools renders long descriptions as YAML literal blocks.
            # Only that descriptive field may consume indented free text.
            if description_block and line.startswith('    '):
                info[field] += ('\n' if info[field] else '') + line[4:]
                continue
            item = re.fullmatch(r"    - '?([^']+)'?", line)
            if field != 'depends' or not item:
                refuse(f'an unexpected info line: {line.strip()}')
            # A conflict could make an upgrade remove a core package.
            if item[1].startswith('!'):
                refuse(f'a conflict with {item[1][1:]}')
            info['depends'] = (info['depends'] + ' ' + item[1]).strip()
        elif section == 'scripts':
            script = re.fullmatch(r'  ([a-z-]+):.*', line)
            if script and script[1] not in SCRIPTS:
                refuse(f'the script {script[1]}')
        elif section is None:
            refuse(f'an unexpected line: {line.strip()}')
    fields = {key: info[key] for key in ('name', 'version', 'arch') if key in info}
    if fields != {'name': match[1], 'version': match[2] + '-r' + match[3], 'arch': ARCHES[architecture(arch)]}:
        raise ValueError(f'Add-on metadata mismatch: {filename}: {fields}')
    return info


def verify_repository(output, apk='apk', keys=None, mirrored=None, arch='riscv64'):
    """Verify signatures except for explicitly pinned, byte-verified add-ons."""
    entries = manifest((output / 'addons.json').read_bytes(), arch)
    for name, item in entries.items():
        checked(name, item, lambda url: (output / name).read_bytes())
    for package in sorted(output.glob('*.apk')):
        command = [apk]
        package_keys = (mirrored or {}).get(package.name, keys)
        if package_keys is not None:
            command += ['--keys-dir', str(package_keys)]
        if package.name in entries:
            command += ['--allow-untrusted']
        subprocess.run(command + ['verify', str(package)], check=True)
