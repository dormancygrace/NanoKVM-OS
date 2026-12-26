#!/usr/bin/env python3
"""Publish OS downloads only. Signed package candidates are transported to Pages."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import chips
from release_assets import digest, image_versions, is_current, newer_public_os, pro_names, public_checksum_name


def gh(*args):
    return subprocess.check_output(['gh', *args], text=True)


def releases(repository):
    # The by-tag REST endpoint is for published releases. List releases with
    # the publisher's write access so interrupted uploads/private drafts are
    # found too; authentication or API failures must never mean "missing".
    pages = json.loads(gh('api', '--paginate', '--slurp',
                          f'repos/{repository}/releases?per_page=100'))
    return [r for page in pages for r in page]


def validate(directory, version):
    files = {p.name: p for p in directory.iterdir()}
    manifests = {public_checksum_name(version), 'SHA256SUMS'} & files.keys()
    if not files.keys() - manifests:
        raise ValueError(f'{version} has no public downloads; include an SD image, stock migration package or Pro installer')
    if not manifests:
        raise ValueError('Missing checksum manifest')
    contents = set()
    for name in manifests:
        path = files[name]
        if path.is_symlink() or not path.is_file():
            raise ValueError(f'Invalid asset: {path}')
        contents.add(path.read_bytes())
    if len(contents) != 1:
        raise ValueError('Checksum manifests disagree')
    manifest = contents.pop()
    sums = {name: sha for sha, name in
            (line.split(None, 1) for line in manifest.decode().splitlines())}
    if set(sums) != files.keys() - manifests:
        raise ValueError(f'Incomplete checksums in {directory}')
    for name, sha in sums.items():
        if not files[name].is_file() or files[name].is_symlink() or digest(files[name]) != sha:
            raise ValueError(f'Invalid asset: {files[name]}')
    return files


def upload_asset(tag, path):
    """GitHub display labels leave the names used by updaters and checksums intact."""
    if not is_current(tag) or int(tag[1:].split('.')[0]) < 6:
        return str(path)
    migration, card = pro_names(tag)
    classic = 'Lite, Cube, PCIe'
    labels = {
        migration: 'Pro · Replace factory OS · Erases /data',
        card: 'Pro · SD image' + (' · Untested on hardware' if tag == 'v6.0.0' else ''),
        f'nanokvm_{tag[1:].split("-")[0]}.tar.gz': f'{classic} · Replace factory OS · Erases /data',
        f'NanoKVM-OS-{tag}-offline.tar': f'{classic} · Offline update',
        f'NanoKVM-OS-{tag}-ax630c-offline.tar': 'Pro · Offline update',
    }
    if image_versions(path.name):
        labels[path.name] = f'{classic} · SD image'
    label = labels.get(path.name)
    return f'{path}#{label} ({path.name})' if label else str(path)


def stage(tag, current, directory, sha, title, flags):
    if current and not current['draft']:
        raise ValueError(f'Refusing to stage published release: {tag}')
    files = validate(directory, tag)
    validate_public_names(tag, files, require_versioned=True)
    if current is None:
        # Create without assets first; a failed upload remains a private draft.
        gh('release', 'create', tag, '--target', sha, '--draft', '--title', title, *flags)
    gh('release', 'upload', tag, '--clobber', *[upload_asset(tag, files[n]) for n in sorted(files)])
    # Only drafts are mutable. Clear stale files from an interrupted/rebuilt
    # draft, including assets left by the old all-in-one publication layout.
    if current:
        for asset in current['assets']:
            if asset['name'] not in files:
                gh('release', 'delete-asset', tag, asset['name'], '--yes')


def validate_public_names(version, names, *, require_versioned=False):
    required = {'SHA256SUMS', f'NanoKVM-OS-{version}-source.tar.xz'} & set(names)
    versioned = public_checksum_name(version)
    if require_versioned or versioned in names or 'SHA256SUMS' not in names:
        required.add(versioned)
    images = [n for n in names if (versions := image_versions(n)) and versions[1] == version]
    installer = {'nanokvm_' + version.removeprefix('v').split('-', 1)[0] + '.tar.gz'} & set(names)
    if is_current(version):
        installer |= set(pro_names(version)) & set(names)
    # An already published 5.4 release may still have the beta installer.
    if not require_versioned and version in ('v5.4.0', 'v5.4.0-beta', 'v5.4.0-beta.2'):
        number = version.partition('-beta')[2] or ('.3' if version == 'v5.4.0' else '')
        installer |= {f'5.4.0-pro-beta{number}.tar'} & set(names)
    offline = {f'NanoKVM-OS-{version}-{chip.infix}offline.tar' for chip in chips.chips().values()}
    if '-beta' not in version:
        required.update(offline.intersection(names))
    if (len(names) != len(set(names)) or any(Path(n).name != n for n in names)
            or len(images) > 1 or set(names) != required | set(images) | installer):
        raise ValueError(f'{version}: original public download set is incomplete or unexpected')


def verify_public_downloads(version, current, *, require_versioned=False):
    # A resumed release may have historical image names and only SHA256SUMS.
    names = [a['name'] for a in current['assets']]
    validate_public_names(version, names, require_versioned=require_versioned)
    with tempfile.TemporaryDirectory() as temporary:
        gh('release', 'download', version, '--pattern', '*', '--dir', temporary)
        try:
            if set(validate(Path(temporary), version)) != set(names):
                raise ValueError('downloaded asset inventory differs from GitHub')
        except (ValueError, KeyError, OSError, TypeError) as error:
            raise ValueError(f'{version}: cannot verify original public downloads: {error}') from error


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prepare', action='store_true',
                        help='upload and verify a draft before its package candidate is staged')
    args = parser.parse_args()
    env = os.environ
    version, repository = env['NANOKVM_VERSION'], env['GITHUB_REPOSITORY']
    public_list = releases(repository)
    current = next((r for r in public_list if r['tag_name'] == version), None)
    if current and current.get('target_commitish') != env['SHA']:
        raise ValueError('Existing OS release targets a different commit; use a new version')
    if args.prepare:
        if current and not current['draft']:
            raise ValueError('A published OS release requires its original package candidate')
        # The workflow calls this only when no package candidate exists yet.
        # An interrupted upload can then replace the whole draft with this
        # assembly's downloads before the matching packages become immutable.
        directory = Path(env['OUT']) / 'assets' / 'public'
        flags = ['--generate-notes']
        if '-beta' in version:
            flags += ['--prerelease', '--latest=false']
        elif newer_public_os(public_list, version):
            flags.append('--latest=false')
        if env.get('PREVIOUS'):
            flags += ['--notes-start-tag', env['PREVIOUS']]
        stage(version, current, directory, env['SHA'], f'NanoKVM OS {version}', flags)
        current = next((r for r in releases(repository) if r['tag_name'] == version), None)
    if current is None:
        raise ValueError('Prepare the OS draft before staging its package candidate')
    # After candidate upload, only the original complete pair may be reused.
    # Never fill gaps with downloads from a freshly signed assembly.
    verify_public_downloads(version, current, require_versioned=args.prepare)
    if not args.prepare and current['draft'] and env['DRAFT'] != 'true':
        flags = ['--latest=false'] if current['prerelease'] or newer_public_os(releases(repository), version) else []
        gh('release', 'edit', version, '--draft=false', *flags)


if __name__ == '__main__':
    main()
