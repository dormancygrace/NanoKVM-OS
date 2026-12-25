#!/usr/bin/env python3
"""Unpack the release-build tar in the signing job, after checking it.

The build job runs third-party build code (npm packages,
Buildroot) and hands its outputs over as one tar. The signing job unpacks it
and signs the repository in it with the release key. So the tar may hold
only what the build job packs: the APK repository, the SD image and the
package lists of release/, as directories and
regular files. Anything else, a link included, is refused before anything
is written. The same parser that checks the members unpacks them.
"""
import argparse
from pathlib import Path, PurePosixPath
import tarfile

TREES = ('release/apk', 'release/image', 'release/stock-installer')
FILES = ('release/installed-packages.txt', 'release/installed-licenses.txt')
# The packages of the Pro, a second signed repository (scripts/sign-release.sh).
PRO = 'pro/'


def check(member):
    parts = PurePosixPath(member.name).parts
    if not parts or member.name.startswith('/') or '..' in parts:
        raise ValueError(f'Unsafe member name: {member.name!r}')
    name = '/'.join(parts)
    if name in ('release/pro-installer.tar', 'release/pro-migration.tar.gz', 'release/pro-sd.img.xz') and member.isreg():
        return
    trees = TREES
    if name.startswith(PRO):
        name, trees = name.removeprefix(PRO), ('release/apk',)
    if not (name == 'release' or name in FILES or name.startswith(tuple(t + '/' for t in trees)) or name in trees):
        raise ValueError(f'Unexpected member: {member.name}')
    if not (member.isreg() or member.isdir()):
        raise ValueError(f'Not a file or directory: {member.name}')


def unpack(archive, output):
    with tarfile.open(archive, 'r:') as tar:
        members = tar.getmembers()
        for member in members:
            check(member)
        tar.extractall(output, members=members, filter='tar')
    return [m.name for m in members]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    print(f'{len(unpack(args.archive, args.output))} members unpacked')


if __name__ == '__main__':
    main()
