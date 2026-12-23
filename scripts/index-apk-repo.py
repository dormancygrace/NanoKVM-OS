#!/usr/bin/env python3
"""Validate assembled packages and create the unsigned Pages v3 index.

Only current OS packages and, of each pinned add-on nanokvm-release depends
on, the newest version these OS packages satisfy enter an OS index; only the
pinned add-ons the add-on index (--addons). Old core files and the other
pinned versions stay downloadable for cached indexes, but cannot be selected
anew.
The signing job adds the ECDSA production signature after this read-only-key job.
"""
import argparse
import hashlib
import importlib.util
import json
import operator
from pathlib import Path
import re
import subprocess
import urllib.error
import urllib.request

import addon_packages

spec = importlib.util.spec_from_file_location('assemble_apk_repo', Path(__file__).with_name('assemble-apk-repo.py'))
assembler = importlib.util.module_from_spec(spec)
spec.loader.exec_module(assembler)


SUFFIXES = {'alpha': 0, 'beta': 1, 'pre': 2, 'rc': 3}
OPERATORS = {'=': operator.eq, '>=': operator.ge, '<=': operator.le, '>': operator.gt, '<': operator.lt}


def version_key(text):
    """APK version order for the forms NanoKVM packages use: X.Y.Z, a
    pre-release suffix below its release (4.3.0_beta1 < 4.3.0), -rN."""
    match = re.fullmatch(r'(\d+(?:\.\d+)*)(?:_(alpha|beta|pre|rc)(\d*))?(?:-r(\d+))?', text)
    if not match:
        raise ValueError(f'Unsupported version: {text}')
    return (tuple(map(int, match[1].split('.'))), SUFFIXES.get(match[2], len(SUFFIXES)),
            int(match[3] or 0), int(match[4] or 0))


def satisfied(depends, records):
    """Whether the OS packages of records (a v2 index) satisfy every NanoKVM
    dependency of an add-on: nanokvm-os>=VERSION, which nanokvm-release
    provides, and the capabilities of the server (nanokvm-rustdesk-bridge=2
    and so on). Alpine packages come from Alpine's repositories and the other
    add-ons from the same selection, so they are not checked here."""
    provided = {}
    for record in records:
        for entry in [record['P'] + '=' + record['V'], *record.get('p', '').split()]:
            name, _, version = entry.partition('=')
            provided.setdefault(name, []).append(version)
    for dependency in depends.split():
        match = re.fullmatch(r'([^=<>~]+)(?:(>=|<=|=|>|<)(.+))?', dependency)
        if not match:
            raise ValueError(f'Unsupported add-on dependency: {dependency}')
        name, op, version = match.groups()
        if not name.startswith('nanokvm-') or name in addon_packages.ADDONS:
            continue
        if not any(op is None or (have and OPERATORS[op](version_key(have), version_key(version)))
                   for have in provided.get(name, [])):
            return False
    return True


# Older updaters select nanokvm-i2c-tools by its concrete name during rollback,
# including on systems with only the OS and Alpine main repositories. Expose
# the unmodified community APK when the signed OS index carries the forwarder.
I2C_APK = 'i2c-tools-4.4-r3.apk'
I2C_SHA256 = '462c958a5271fddd54190c5efdd81f235461f6e94bca1519878c363dba899737'
ALPINE_KEYS = Path('/usr/share/apk/keys/riscv64')


def alpine_i2c(repo):
    path = repo / I2C_APK
    # Alpine can prune superseded package revisions. Reuse the verified bytes
    # from a previously published channel when they are no longer on its CDN.
    urls = ('https://dl-cdn.alpinelinux.org/alpine/v3.24/community/riscv64/',
            'https://dormancygrace.github.io/NanoKVM-OS/alpine/v3.24/riscv64/',
            'https://dormancygrace.github.io/NanoKVM-OS/legacy/alpine/v3.24/riscv64/')
    if path.exists():
        data = path.read_bytes()
    else:
        for base in urls:
            try:
                with urllib.request.urlopen(base + I2C_APK, timeout=30) as response:
                    data = response.read(68_370 + 1)
                break
            except urllib.error.HTTPError as error:
                if error.code != 404 and error.code < 500:
                    raise
            except (urllib.error.URLError, TimeoutError):
                continue
        else:
            raise ValueError(f'Cannot locate the pinned Alpine {I2C_APK}')
    if hashlib.sha256(data).hexdigest() != I2C_SHA256:
        raise ValueError(f'Unexpected SHA256 for {I2C_APK}')
    if not path.exists():
        path.write_bytes(data)


def build_index(repo, keys, apk='apk', addons_only=False, arch='riscv64'):
    apk_arch = addon_packages.ARCHES[addon_packages.architecture(arch)]
    repo, keys = Path(repo).resolve(), Path(keys).resolve()
    def run(*args):
        return subprocess.check_output([apk, '--keys-dir', str(keys), *args], text=True)
    core = {}
    if not addons_only:
        # Check the OS release's original indexes before replacing the v3 index.
        for name in assembler.INDEXES:
            run('verify', str(repo / name))
    mirrored = {}
    needs_i2c = False
    records = []
    if not addons_only:
        index = (repo / 'APKINDEX.tar.gz').read_bytes()
        # Retain the official file for cached indexes while the feed still
        # serves a release with the old package name. Seeding it on legacy
        # heads also makes the first transition independent of CDN retention.
        records = assembler.index_records(index)
        if any(r.get('A', apk_arch) not in (apk_arch, 'noarch') for r in records):
            raise ValueError(f'Wrong package architecture in {repo}')
        core = {f"{record['P']}-{record['V']}.apk" for record in records}
        manifest = repo / 'packages.json'
        branch = json.loads(manifest.read_text()).get('alpine_branch', '3.24') if manifest.is_file() else '3.24'
        needs_i2c = branch == '3.24' and any(p['P'] in ('nanokvm-release', 'nanokvm-i2c-tools')
                        and 'i2c-tools' in p.get('D', '').split() for p in records)
        # Alpine 3.25 images use community directly. Its APK has different bytes.
        if arch == 'riscv64' and branch == '3.24' and (needs_i2c or any(repo.glob('nanokvm-i2c-tools-*.apk'))):
            alpine_i2c(repo)
            mirrored[I2C_APK] = ALPINE_KEYS
    addon_packages.verify_repository(repo, apk, keys, mirrored, arch)
    addons = addon_packages.manifest((repo / 'addons.json').read_bytes(), arch)
    newest = {}
    for filename in addons:
        match = assembler.ADDON_TAG.fullmatch(filename.removesuffix('.apk'))
        if not match:
            raise ValueError(f'Unsupported add-on package: {filename}')
        info = addon_packages.metadata(run('--allow-untrusted', 'adbdump', str(repo / filename)), filename, arch)
        if addons_only:
            newest[filename] = (None, filename)
            continue
        # The OS folder keeps the retained versions of the BASE add-ons; its
        # index offers the newest one this release's OS packages satisfy, so
        # a channel whose head is older than an add-on's minimum keeps the
        # version that works with it.
        if satisfied(info.get('depends', ''), records):
            version = version_key(info['version'])
            if match[1] not in newest or version > newest[match[1]][0]:
                newest[match[1]] = (version, filename)
    selected = sorted(set(core) | ({I2C_APK} if needs_i2c else set()) | {filename for _, filename in newest.values()})
    pending = repo / 'Packages.pending.adb'
    description = 'NanoKVM OS add-ons' if addons_only else 'NanoKVM OS packages'
    run('--allow-untrusted', 'mkndx', '--description', description,
        '--output', str(pending), *[str(repo / name) for name in selected])
    # A missing/injected package must not silently enter the resulting index.
    dump = run('--allow-untrusted', 'adbdump', str(pending))
    actual = re.findall(r'^  - name: (.+)\n    version: (.+)$', dump, re.M)
    arches = re.findall(r'^    arch: (.+)$', dump, re.M)
    if len(arches) != len(actual) or any(value not in (apk_arch, 'noarch') for value in arches):
        raise ValueError(f'Generated index contains a missing or mismatched architecture: {repo}')
    if sorted(n + '-' + v + '.apk' for n, v in actual) != selected:
        raise ValueError('Generated index differs from selected package inventory')
    return selected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repo', type=Path, required=True)
    parser.add_argument('--keys', type=Path, required=True)
    parser.add_argument('--apk', default='apk')
    parser.add_argument('--addons', action='store_true', help='the add-on repository: no OS packages')
    args = parser.parse_args()
    print(json.dumps(build_index(args.repo, args.keys, args.apk, args.addons, args.repo.name)))


if __name__ == '__main__':
    main()
