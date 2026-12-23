#!/usr/bin/env python3
"""Sign the update of the Pro (soc/ax630c/build-update.sh) with the release key.

The build job runs third-party code, so the archive is read as data: exactly the
members of an update for this release, whose checksums are made anew here. The
device verifies the signature of the checksums and every member against them.
"""
import argparse
import hashlib
import io
from pathlib import Path
import subprocess
import tarfile

MEMBERS = ['release', 'atf.img', 'dtb.img', 'kernel.img', 'optee.template', 'rootfs', 'rootfs.img.gz', 'uboot.img']
LIMIT = 256 << 20  # what the web interface of the device takes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('key', type=Path)
    parser.add_argument('version')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    with tarfile.open(args.archive, 'r:') as tar:
        members = tar.getmembers()
        if [m.name for m in members] != MEMBERS + ['SHA256SUMS'] or not all(m.isreg() for m in members):
            parser.error('unexpected members in the Pro update')
        data = {m.name: tar.extractfile(m).read() for m in members}
    if data['release'].decode() != f'nanokvm-pro 1\n{args.version}\n':
        parser.error('the Pro update is of another release')
    sums = ''.join(f'{hashlib.sha256(data[name]).hexdigest()}  {name}\n' for name in MEMBERS).encode()
    if sums != data['SHA256SUMS']:
        parser.error('the Pro update is damaged')
    data['SHA256SUMS.sig'] = subprocess.run(['openssl', 'dgst', '-sha256', '-sign', args.key], input=sums,
                                            stdout=subprocess.PIPE, check=True).stdout
    with tarfile.open(args.output, 'w', format=tarfile.USTAR_FORMAT) as tar:
        for name, content in data.items():
            info = tarfile.TarInfo(name)
            info.size = len(content)
            tar.addfile(info, io.BytesIO(content))
    if args.output.stat().st_size > LIMIT:
        parser.error('the Pro update exceeds the 256 MiB upload limit')


if __name__ == '__main__':
    main()
