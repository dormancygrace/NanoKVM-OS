#!/usr/bin/env python3
"""Download and run the NanoKVM OS stock installer over SSH (Python 3.8+).

By default, only download, verify and check compatibility. Use --yes for an
unattended migration and reboot, or confirm the plan in --manual mode.
--check always stops before installation. --version vX.Y.Z selects a release.

The standard migration makes a 768 MiB system partition and ERASES /data.
--manual is a wizard: it asks for the sizes of the system partition and of /data,
or keeps /data with its files, shows the plan and starts after a typed confirmation.
--root-size, --data, --data-size and --without choose the same without questions.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tarfile
import tempfile
import urllib.error
import urllib.parse
import urllib.request

REPOSITORY = 'dormancygrace/NanoKVM-OS'
BASE = 'https://github.com/' + REPOSITORY + '/releases/download/'
MAX_PACKAGE = 1024**3
MAX_EXPANDED = 2 * 1024**3
VERSION = re.compile(r'v([0-9]+\.[0-9]+\.[0-9]+(?:-beta(?:\.[1-9][0-9]*)?)?)')


class HTTPSOnly(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if urllib.parse.urlsplit(newurl).scheme != 'https':
            raise ValueError('refusing a non-HTTPS download redirect')
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def fetch(url, limit, target=None):
    if urllib.parse.urlsplit(url).scheme != 'https':
        raise ValueError('downloads require HTTPS')
    opener = urllib.request.build_opener(HTTPSOnly())
    request = urllib.request.Request(url, headers={'User-Agent': 'NanoKVM-OS-stock-installer'})
    with opener.open(request, timeout=60) as response:
        size = response.headers.get('Content-Length')
        if size is not None and (not size.isdigit() or int(size) > limit):
            raise ValueError('download exceeds size limit')
        if target is not None and size is not None:
            if shutil.disk_usage(target.parent).free < int(size) + 128 * 1024**2:
                raise ValueError('not enough space to download the installer')
        result = bytearray()
        stream = target.open('xb') if target is not None else None
        received = 0
        try:
            while True:
                block = response.read(1024 * 1024)
                if not block:
                    break
                received += len(block)
                if received > limit:
                    raise ValueError('download exceeds size limit')
                if stream is None:
                    result.extend(block)
                else:
                    if shutil.disk_usage(target.parent).free < len(block) + 128 * 1024**2:
                        raise ValueError('download would exhaust the stock root filesystem')
                    stream.write(block)
            if size is not None and received != int(size):
                raise ValueError('truncated download')
        finally:
            if stream is not None:
                stream.close()
        return bytes(result)


def expected_hash(text, name):
    matches = []
    for line in text.splitlines():
        fields = line.split()
        if len(fields) == 2 and fields[1] == name:
            matches.append(fields[0])
    if len(matches) != 1 or not re.fullmatch('[0-9a-f]{64}', matches[0]):
        raise ValueError('release has no unique checksum for ' + name)
    return matches[0]


def verify(path, expected):
    value = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            value.update(block)
    if value.hexdigest() != expected:
        raise ValueError('installer package SHA256 mismatch')


def unpack(archive, destination, version):
    stock_version = version.split('-', 1)[0]
    root_name = 'nanokvm_' + stock_version
    with tarfile.open(archive, 'r:gz') as tar:
        members = []
        names = set()
        expanded = 0
        for member in tar:
            parts = PurePosixPath(member.name).parts
            if (not parts or parts[0] != root_name or member.name.startswith('/') or '..' in parts
                    or not (member.isdir() or member.isreg()) or member.name in names
                    or len(members) >= 100000 or member.size < 0):
                raise ValueError('unsafe or unsupported installer archive member')
            names.add(member.name)
            expanded += member.size
            if expanded > MAX_EXPANDED:
                raise ValueError('expanded package exceeds size limit')
            members.append(member)
        if shutil.disk_usage(destination).free < expanded + 128 * 1024**2:
            raise ValueError('not enough space to unpack the installer')
        # No tar.extractall: stock Python may predate extraction filters. Only
        # regular files and directories under this new private directory exist.
        for member in members:
            target = destination.joinpath(*PurePosixPath(member.name).parts)
            if member.isdir():
                target.mkdir(parents=True, exist_ok=True)
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            with tar.extractfile(member) as src, target.open('xb') as dst:
                shutil.copyfileobj(src, dst)
            target.chmod(0o755 if member.mode & 0o111 else 0o644)
    root = destination / root_name
    if (root / 'version').read_text().strip() != stock_version:
        raise ValueError('installer package version mismatch')
    for name in ('migration/install.sh', 'migration/SHA256SUMS', 'server/NanoKVM-Server',
                 'kvm_system/kvm_system', 'system/init.d/S95nanokvm'):
        if not (root / name).is_file():
            raise ValueError('installer package lacks ' + name)
    if (root / 'migration/target-version').read_text().strip() != version:
        raise ValueError('installer target version differs from the selected release')
    return root / 'migration'


GROUPS = {
    'network': 'Wi-Fi, addresses, DNS, hostname, MAC address',
    'ssh': 'root password, host and authorized keys, on or off',
    'usb': 'USB devices, identity and USB networking',
    'tailscale': 'the identity of the node',
}
MIN_ROOT_MIB = 768
MIN_DATA_MIB = 96
ALIGN = 8192  # sectors: new partitions start and end on 4 MiB, as on an SD image


def mib(text):
    """MiB from "4096", "4096M" or "4G", rounded down to the 4 MiB alignment, or "max"."""
    text = text.strip().lower()
    if text == 'max':
        return text
    match = re.fullmatch(r'([0-9]{1,7}(?:\.[0-9]{1,3})?)(?: ?([mg])(?:i?b)?)?', text)
    if match is None:
        raise argparse.ArgumentTypeError('expected max or a size such as 4096 (MiB) or 4G')
    return int(float(match.group(1)) * (1024 if match.group(2) == 'g' else 1)) // 4 * 4


def ask(question, default, accept):
    while True:
        answer = input(f'{question} [{default}]: ').strip().lower() or default
        try:
            value = accept(answer)
        except argparse.ArgumentTypeError as error:
            print(f'  {error}')
            continue
        if value is not None:
            return value
        print('  Please choose one of the answers above.')


def ask_size(question, default, least, most):
    def accept(text):
        size = mib(text)
        if size == 'max':
            return most
        if not least <= size <= most:
            raise argparse.ArgumentTypeError(f'expected {least} to {most} MiB')
        if text != str(size):
            print(f'  That is {size} MiB.')
        return size
    return ask(f'{question}: {least} to {most} MiB, a size such as 4G, or max', default, accept)


def show(rows):
    print('     partition         sector      size')
    for name, start, size in rows:
        print(f'     {name:<14} {start:>9} {size // 2048:>7} MiB')


def ask_options():
    """The wizard: the partitions and the settings, step by step."""
    block = Path('/sys/class/block')
    card = int((block / 'mmcblk0/size').read_text())
    old = {}
    for number in (1, 2, 3):
        old[number] = [int((block / f'mmcblk0p{number}' / key).read_text()) for key in ('start', 'size')]
    print(f'The card now, {card // 2048} MiB:')
    show([('1 boot', *old[1]), ('2 stock system', *old[2]), ('3 /data', *old[3])])
    if any(lun.read_text().strip() == '/dev/mmcblk0p3' for lun in
           Path('/sys/kernel/config/usb_gadget').glob('*/functions/mass_storage.*/lun.*/file')):
        # Stock mounted it read-only and does not see what the computer has written since.
        print('     /data is shared as a USB disk now. See on that computer what it holds.')
    else:
        try:
            print(f'     /data holds {shutil.disk_usage("/data").used // 1024**2} MiB of files.')
        except OSError:
            pass
    # As stock-layout plans it: a 64 MiB boot at a 4 MiB boundary in the old system partition, then the new one.
    boot = -(-old[2][0] // ALIGN) * ALIGN
    root = boot + 131072
    largest_root = (sum(old[2]) - root) // ALIGN * 4
    while True:
        print('\nStep 1 of 4. The files in /data, partition 3\n'
              '  keep   it stays where it is, with its files\n'
              '  erase  ALL ITS FILES ARE LOST; you choose the size of a new one')
        keep = ask('keep or erase', 'keep', {'keep': True, 'erase': False}.get)

        print('\nStep 2 of 4. The size of the system partition, /')
        if keep:
            print('  What it does not take of the old system partition stays unused: /data cannot move or grow.')
        root_mib = ask_size('Size of /', 'max' if keep else str(MIN_ROOT_MIB), MIN_ROOT_MIB, largest_root)
        end = root + root_mib * 2048

        print('\nStep 3 of 4. The size of /data')
        if keep:
            data, size = old[3]
            data_mib = None
            print(f'  It keeps its {size // 2048} MiB.')
            if data % ALIGN:
                print('  It does not start on a 4 MiB boundary, as new partitions do. Only erase can align it.')
        else:
            data = end
            data_mib = ask_size('Size of /data', 'max', MIN_DATA_MIB, (card - data) // ALIGN * 4)
            size = data_mib * 2048

        print('\nStep 4 of 4. The settings to carry over')
        yes_no = {'y': True, 'yes': True, 'n': False, 'no': False}
        carry = [group for group, text in GROUPS.items() if ask(f'  {group} ({text}), y or n', 'y', yes_no.get)]

        rows = [('1 boot', boot, 131072), ('2 system, /', root, root_mib * 2048), ('  unused', end, data - end),
                ('3 /data', data, size), ('  unused', data + size, card - data - size)]
        print('\nThe card after the migration:')
        show([row for row in rows if row[2] >= 2048])
        print('     /data: ' + ('kept with its files' if keep else 'NEW AND EMPTY, all files in it now are lost'))
        print('     Settings carried over: ' + (', '.join(carry) or 'none'))
        if ask('\nContinue with this? y, or n to choose again', 'y', yes_no.get):
            return 'keep' if keep else 'erase', root_mib, data_mib, carry


def confirm(erase):
    # The word for losing /data is not the one for the migration.
    word = 'erase data' if erase else 'migrate'
    print('\nThe device restarts and there is no way back to stock without a card reader.')
    return input(f'Type "{word}" to start, anything else to stop: ').strip().lower() == word


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--version', help='release tag, for example v3.7.0; default: latest stable')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true', help='compatibility check only (default)')
    mode.add_argument('--yes', action='store_true', help='replace stock OS and reboot after verification')
    parser.add_argument('--manual', action='store_true', help='choose the partitions and settings step by step, then confirm the plan')
    parser.add_argument('--root-size', type=mib, metavar='SIZE',
                        help='system partition: 768 MiB or more, such as 2048 or 2G, or max; default: 768, or max with --data keep')
    parser.add_argument('--data', choices=('erase', 'keep'), help='what happens to partition 3 and its files; default: erase')
    parser.add_argument('--data-size', type=mib, metavar='SIZE',
                        help='new /data: 96 MiB or more, or max; default: max, the rest of the card')
    parser.add_argument('--without', action='append', choices=tuple(GROUPS), default=[],
                        help='settings not to carry over; can be repeated')
    args = parser.parse_args()
    if args.manual and (args.yes or args.data or args.root_size is not None or args.data_size is not None or args.without):
        parser.error('--manual asks for the options and the confirmation itself; it combines only with --check and --version')
    if args.data == 'keep' and args.data_size is not None:
        parser.error('--data keep leaves partition 3 as it is; --data-size is for a new one')
    if os.geteuid() != 0:
        parser.error('run as root on the stock NanoKVM')
    if os.uname().machine != 'riscv64' or Path('/etc/alpine-release').exists():
        parser.error('this installer is for a stock SG2002 NanoKVM; use package updates on NanoKVM OS')
    tag = args.version
    if tag is None:
        metadata = json.loads(fetch('https://api.github.com/repos/' + REPOSITORY + '/releases/latest', 1024**2))
        tag = metadata['tag_name']
    match = VERSION.fullmatch(tag)
    if match is None:
        parser.error('unsupported release tag')
    version = match.group(1)
    options = []
    if args.manual:
        data, root, data_size, carry = ask_options()
    else:
        data, root, data_size = args.data, args.root_size, args.data_size
        carry = [group for group in GROUPS if group not in args.without]
    if data:
        options.append('--data=' + data)
    if root is not None:
        options.append(f'--root-mib={root}')
    if data_size is not None:
        options.append(f'--data-mib={data_size}')
    if len(carry) < len(GROUPS):
        options.append('--carry=' + ','.join(carry))
    filename = 'nanokvm_' + version.split('-', 1)[0] + '.tar.gz'
    cache = Path('/root/.cache')
    cache.mkdir(mode=0o700, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='nanokvm-stock-', dir=cache))
    detached = False
    try:
        try:
            sums = fetch(BASE + tag + '/SHA256SUMS.' + tag, 1024**2).decode('ascii')
        except urllib.error.HTTPError as error:
            if error.code != 404:
                raise
            sums = fetch(BASE + tag + '/SHA256SUMS', 1024**2).decode('ascii')
        expected = expected_hash(sums, filename)
        archive = work / filename
        print('Downloading ' + filename, flush=True)
        fetch(BASE + tag + '/' + filename, MAX_PACKAGE, archive)
        verify(archive, expected)
        payload = unpack(archive, work, version)
        archive.unlink()
        subprocess.run(['sh', str(payload / 'install.sh'), str(payload), '--check', *options], check=True)
        if args.manual and not args.check:
            if not confirm(data == 'erase'):
                print('Stopped. Nothing was changed.')
                return
        elif not args.yes:
            # Repeat the checked release and choices, even if the latest release changes.
            replay = ['--version', tag]
            if data:
                replay.extend(['--data', data])
            if root is not None:
                replay.extend(['--root-size', str(root)])
            if data_size is not None:
                replay.extend(['--data-size', str(data_size)])
            for group in GROUPS:
                if group not in carry:
                    replay.extend(['--without', group])
            print('Check passed. To install and reboot with these settings, run again with ' +
                  ' '.join(replay + ['--yes']))
            return
        worker = work / 'run.sh'
        worker.write_text('#!/bin/sh\nwork=$1\npayload=$2\nshift 2\n'
                          'sh "$payload/install.sh" "$payload" --yes "$@"\nstatus=$?\nrm -rf -- "$work"\nexit "$status"\n')
        log_path = '/var/log/nanokvm-stock-install.log'
        with open(log_path, 'wb') as log, open(os.devnull, 'rb') as stdin:
            subprocess.Popen(['sh', str(worker), str(work), str(payload), *options], stdin=stdin,
                             stdout=log, stderr=subprocess.STDOUT, start_new_session=True, close_fds=True)
        detached = True
        print('Installation started; it survives an SSH disconnect. Log: ' + log_path)
    finally:
        if not detached:
            shutil.rmtree(work)


if __name__ == '__main__':
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        raise SystemExit('\nStopped. Nothing was changed.')
    except (ValueError, OSError, KeyError, tarfile.TarError, subprocess.CalledProcessError) as error:
        raise SystemExit('NanoKVM OS installer: ' + str(error))
