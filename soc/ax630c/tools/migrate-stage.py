#!/usr/bin/env python3
"""The parts of migrate.sh that need more than a shell: the settings of the
stock system, the new root partition in the free space of the old one, and the
transaction in logo_b that bringup/nkos-migrate carries out.

  migrate-stage.py settings            collect the settings, report what stays
  migrate-stage.py stage               write everything; the state stays empty
  migrate-stage.py arm                 let slot B start the migration
  migrate-stage.py status              what became of the last one
  migrate-stage.py prepared            print "yes" if there is something to clear
  migrate-stage.py clear               forget it and remove its files
"""
import errno
import fcntl
import hashlib
import io
import mmap
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tarfile

ROOT = Path(os.environ.get('NKOS_ROOT', '/'))
DEV = os.environ.get('NKOS_DEV', '/dev/mmcblk0p')
HERE = Path(__file__).resolve().parent
STAGE = ROOT / 'nkos-migration'
# In STAGE: a symlink, because a power cut leaves all of it or nothing.
OWNER, MAGIC = STAGE / 'owner', 'NKOS-PRO-MIGRATION 1'
BLOCK = 4096
CHUNK = 16 << 20
# The layout of logo_b, as in bringup/nkos-migrate.
PLAN_MAX, STATE_AT, SETTINGS_AT, SETTINGS_MAX = 64 << 10, 64 << 10, 128 << 10, 5 << 20
# What musl's crypt() can check: MD5, bcrypt, SHA-256 and SHA-512.
CRYPT = re.compile(r'\$(1|2[abxy]|5|6)\$[^:]+')


class Stop(Exception):
    pass


def need(ok, message):
    if not ok:
        raise Stop(message)


def sha256(data):
    return hashlib.sha256(data).hexdigest()


# ------------------------------------------------------------------ settings
class Settings:
    """The tree that becomes /nkos/state (rootfs/etc/init.d/nkos-state)."""

    def __init__(self):
        self.entries, self.notes = {}, []

    def add(self, name, data, mode=0o644):
        for parent in reversed(Path(name).parents[:-1]):
            private = str(parent) in ('root-ssh', 'var/lib/tailscale')
            self.entries.setdefault(str(parent), self.info(str(parent), tarfile.DIRTYPE, 0o700 if private else 0o755))
        info = self.info(name, tarfile.REGTYPE, mode)
        info.size = len(data)
        self.entries[name] = (info, data)

    @staticmethod
    def info(name, kind, mode):
        info = tarfile.TarInfo(name)
        info.type, info.mode = kind, mode
        return info if kind == tarfile.REGTYPE else (info, None)

    def copy(self, source, name, mode=0o644):
        """A small regular file of the stock system, if it is there."""
        path = ROOT / source
        if path.is_symlink() or not path.is_file():
            return False
        need(path.stat().st_size <= 1 << 20, f'/{source} is too large to carry over.')
        self.add(name, path.read_bytes(), mode)
        return True

    def tree(self, top):
        """The settings a slot B installation has kept."""
        total = 0
        for folder, dirs, files in os.walk(top):
            for item in sorted(dirs + files):
                path = Path(folder, item)
                name, stat = str(path.relative_to(top)), path.lstat()
                if path.is_symlink():
                    kind = tarfile.SYMTYPE
                elif path.is_dir():
                    kind = tarfile.DIRTYPE
                elif path.is_file():
                    kind = tarfile.REGTYPE
                else:
                    continue
                info = tarfile.TarInfo(name)
                info.type, info.mode = kind, stat.st_mode & 0o7777
                info.uid, info.gid, info.mtime = stat.st_uid, stat.st_gid, int(stat.st_mtime)
                data = None
                if kind == tarfile.SYMTYPE:
                    info.linkname = os.readlink(path)
                elif kind == tarfile.REGTYPE:
                    total += stat.st_size
                    need(total <= 64 << 20, '/nkos/state is too large to carry over.')
                    data = path.read_bytes()
                    info.size = len(data)
                self.entries[name] = (info, data)

    def archive(self):
        out = io.BytesIO()
        with tarfile.open(fileobj=out, mode='w:gz', format=tarfile.GNU_FORMAT) as tar:
            for name in sorted(self.entries):
                info, data = self.entries[name]
                tar.addfile(info, None if data is None else io.BytesIO(data))
        need(out.tell() <= SETTINGS_MAX, 'The settings are too large to carry over.')
        return out.getvalue()


def text(path):
    try:
        return (ROOT / path).read_text(errors='replace')
    except OSError:
        return ''


def output(*command):
    try:
        return subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=15,
                              universal_newlines=True).stdout
    except (OSError, subprocess.TimeoutExpired):
        return ''


def mac_address():
    """The address of the factory, which only the stock root file system has."""
    match = re.search(r'^\s*hwaddress\s+ether\s+(\S+)', text('etc/network/interfaces'), re.M)
    for value in (match.group(1) if match else '', text('sys/class/net/eth0/address').strip()):
        value = value.lower()
        if (re.fullmatch(r'[0-9a-f]{2}(:[0-9a-f]{2}){5}', value) and not int(value[:2], 16) & 1
                and value != '00:00:00:00:00:00'):
            return value
    raise Stop('The Ethernet address of the device is unknown.')


def shadow(state):
    """The image's shadow file with the stock password of root."""
    stock = [line.split(':') for line in text('etc/shadow').splitlines() if line.startswith('root:')]
    need(len(stock) == 1 and len(stock[0]) == 9, 'Cannot read the password of root.')
    password = stock[0][1]
    if not CRYPT.fullmatch(password):
        # Locked for passwords only: keys work, and the first password change
        # in the web interface sets it.
        password = '*'
        state.notes.append('SSH takes no password until you change the web password: '
                           'NanoKVM OS cannot check the stock one.')
    lines = (HERE / 'shadow').read_text().splitlines()
    roots = [i for i, line in enumerate(lines) if line.startswith('root:')]
    need(len(roots) == 1, 'The package has no valid shadow file.')
    fields = lines[roots[0]].split(':')
    fields[1] = password
    lines[roots[0]] = ':'.join(fields)
    return ('\n'.join(lines) + '\n').encode()


def wifi(state):
    """The network in the supplicant configuration the stock script writes."""
    networks = re.findall(r'^\s*network\s*=\s*\{(.*?)^\s*\}', text('etc/wpa_supplicant.conf'), re.M | re.S)
    if not networks:
        return
    ssid = re.search(r'^\s*ssid\s*=\s*"(.+)"\s*$', networks[-1], re.M)
    password = re.search(r'^\s*psk\s*=\s*"(.+)"\s*$', networks[-1], re.M)
    if ssid and (password or re.search(r'^\s*key_mgmt\s*=\s*NONE\s*$', networks[-1], re.M)):
        state.add('etc/nkos/wifi.ssid', ssid.group(1).encode(), 0o600)
        state.add('etc/nkos/wifi.pass', password.group(1).encode() if password else b'', 0o600)
    else:
        state.notes.append('The Wi-Fi network is not carried over; connect again in the new system.')


def tailscale(state):
    """The node's keys and login. The marker has the new system install
    Tailscale (server-cpp/src/extensions/tailscale.cpp) if it is connected."""
    if state.copy('var/lib/tailscale/tailscaled.state', 'var/lib/tailscale/tailscaled.state', 0o600):
        if re.search(r'"BackendState":\s*"Running"', output('tailscale', 'status', '--json')):
            state.add('etc/nkos/tailscale.restore', b'')


def wireguard():
    """Whether the stock system has a tunnel, by its interface or its configuration."""
    return (any('DEVTYPE=wireguard' in text(path.relative_to(ROOT)) for path in ROOT.glob('sys/class/net/*/uevent'))
            or any(ROOT.glob('etc/wireguard/*.conf')))


def collect():
    state = Settings()
    kept = ROOT / 'nkos/state'
    if kept.is_dir() and not kept.is_symlink() and kept.stat().st_uid == 0:
        state.tree(kept)
        state.notes.append('The settings of the slot B installation are carried over.')
    else:
        name = text('etc/hostname').strip()
        if re.fullmatch(r'[A-Za-z0-9]([A-Za-z0-9-]{0,61}[A-Za-z0-9])?', name):
            state.add('files/etc/hostname', name.encode() + b'\n')
        zone = re.search(r'/zoneinfo/([A-Za-z0-9_+/-]+)$', os.path.realpath(ROOT / 'etc/localtime'))
        if zone:
            state.add('files/etc/localtime', (ROOT / 'etc/localtime').read_bytes())
            state.add('files/etc/timezone', zone.group(1).encode() + b'\n')
        for kind in 'ed25519', 'rsa', 'ecdsa':
            key = f'etc/ssh/ssh_host_{kind}_key'
            if (ROOT / (key + '.pub')).is_file() and state.copy(key, 'files/' + key, 0o600):
                state.copy(key + '.pub', f'files/{key}.pub')
        for name in 'eth.nodhcp', 'hostname':
            state.copy('boot/' + name, 'boot/' + name)
        # As a new installation starts, except that SSH stays as it is.
        ssh = re.search('^enabled', output('systemctl', 'is-enabled', 'ssh.service', 'ssh.socket'), re.M)
        for name in (HERE / 'first-settings').read_text().split():
            if name != 'ssh_stop' or not ssh:
                state.add('etc/nkos/' + name, b'')
        if not ssh:
            state.notes.append('SSH is off, as in the stock system.')
        wifi(state)
        tailscale(state)
        if wireguard():
            state.notes.append('WireGuard is not carried over. Do not rely on that tunnel to reach the device '
                               'after the migration; import its configuration again in the new system.')
    if 'boot/eth.mac' not in state.entries:
        state.add('boot/eth.mac', mac_address().encode() + b'\n')
    if 'root-ssh/authorized_keys' not in state.entries:
        state.copy('root/.ssh/authorized_keys', 'root-ssh/authorized_keys', 0o600)
    state.add('files/etc/shadow', shadow(state), 0o600)
    return state


# ------------------------------------------------------------------- payload
def extents(fd):
    """(logical, physical, length, flags) of an open file, in bytes."""
    found, start = [], 0
    while True:
        request = bytearray(struct.pack('=QQIIII', start, 2 ** 64 - 1 - start, 1, 0, 128, 0) + bytes(56 * 128))
        fcntl.ioctl(fd, 0xC020660B, request)  # FS_IOC_FIEMAP, FIEMAP_FLAG_SYNC
        for i in range(struct.unpack_from('=I', request, 20)[0]):
            logical, physical, length, _, _, flags = struct.unpack_from('=QQQQQI', request, 32 + 56 * i)
            found.append((logical, physical, length, flags))
        if not found or found[-1][3] & 1 or start == found[-1][0] + found[-1][2]:  # FIEMAP_EXTENT_LAST
            return found
        start = found[-1][0] + found[-1][2]


def direct(path, ranges):
    """Read ranges of a device past the page cache."""
    fd = os.open(path, os.O_RDONLY | os.O_DIRECT)
    try:
        with mmap.mmap(-1, 1 << 20) as buffer:
            for start, length in ranges:
                while length:
                    view = memoryview(buffer)[:min(length, 1 << 20)]
                    count = os.preadv(fd, [view], start)
                    need(count > 0 and count % 512 == 0, f'Cannot read {path}.')
                    yield bytes(view[:count])
                    view.release()
                    start, length = start + count, length - count
    finally:
        os.close(fd)


def place(source, size, limit):
    """Copy source into files whose blocks all lie behind limit, the part of
    the partition that the migration writes. Space in front of it is held until
    the copy is complete, so the file system has to look further back."""
    held, runs, done = [], [], 0
    with open(source, 'rb') as data:
        while done < size:
            path = STAGE / f'part{len(held)}.{done // CHUNK}'
            length = min(CHUNK, (size - done + BLOCK - 1) // BLOCK * BLOCK)
            with open(path, 'xb') as part:
                try:
                    os.posix_fallocate(part.fileno(), 0, length)
                except OSError as error:
                    need(error.errno != errno.ENOSPC, 'Not enough free space on the root partition.')
                    raise
                if any(physical < limit for _, physical, _, _ in extents(part.fileno())):
                    held.append(path)
                    continue
                part.write(data.read(length).ljust(length, b'\0'))
                part.flush()
                os.fsync(part.fileno())
                at = 0
                for logical, physical, count, flags in extents(part.fileno()):
                    # Only LAST and MERGED: written, plain, aligned blocks.
                    need(logical == at and not flags & ~0x1001 and physical >= limit
                         and not (physical | count) % BLOCK, 'Unexpected file layout on the root partition.')
                    count = min(count, length - at)
                    if runs and sum(runs[-1]) == physical:
                        runs[-1][1] += count
                    else:
                        runs.append([physical, count])
                    at += count
                need(at == length, 'Unexpected file layout on the root partition.')
            done += length
    for path in held:
        path.unlink()
    os.sync()
    return runs


def package():
    """The root partition of the package: name -> (size, SHA-256)."""
    lines = [line.split() for line in (HERE / 'ROOTPART').read_text().splitlines()]
    return {name: (int(size), digest) for name, size, digest in lines}


# --------------------------------------------------------------- transaction
def write(at, data):
    fd = os.open(DEV + '9', os.O_WRONLY)
    try:
        while data:
            count = os.pwrite(fd, data, at)
            at, data = at + count, data[count:]
        os.fsync(fd)
    finally:
        os.close(fd)


def read(at, length):
    return b''.join(direct(DEV + '9', [(at, length)]))


def record():
    return read(STATE_AT, 512).rstrip(b'\0').decode(errors='replace').strip()


def set_state(value):
    data = value.encode().ljust(512, b'\0')
    write(STATE_AT, data)
    need(read(STATE_AT, 512) == data, 'The migration record does not read back.')


def planned():
    """Whether logo_b holds our transaction, a half written one included, and
    not the stock logo."""
    return read(0, 512).startswith(MAGIC.encode() + b'\n')


def staged():
    """Whether STAGE is ours. An empty one is what a power cut leaves."""
    if STAGE.is_symlink() or not STAGE.is_dir():
        return False
    if OWNER.is_symlink():
        return os.readlink(OWNER) == MAGIC
    stat = STAGE.stat()
    return not os.listdir(STAGE) and (stat.st_uid, stat.st_mode & 0o7777) == (0, 0o700)


def usable():
    need(staged() or not os.path.lexists(STAGE), f'/{STAGE.name} is not from this installer. Move it away.')


def clear():
    if planned():
        # The first line goes last: until then this can run again.
        write(512, bytes(SETTINGS_AT + SETTINGS_MAX - 512))
        write(0, bytes(512))
    if staged():
        for part in STAGE.glob('part*'):
            part.unlink()
        for other in set(os.listdir(STAGE)) - {OWNER.name}:
            raise Stop(f'/{STAGE.name}/{other} is not from this installer. Move it away.')
        OWNER.unlink(missing_ok=True)
        STAGE.rmdir()


def begin():
    """Mark the directory and logo_b as ours before anything else goes there."""
    usable()
    clear()
    STAGE.mkdir(mode=0o700)
    OWNER.symlink_to(MAGIC)
    os.sync()
    write(0, MAGIC.encode() + b'\n' + bytes(511 - len(MAGIC)))
    write(512, bytes(SETTINGS_AT + SETTINGS_MAX - 512))


def stage():
    parts = package()
    (size, digest), (packed, packed_digest) = parts['root.img'], parts['root.img.gz']
    settings = collect().archive()
    begin()
    runs = place(HERE / 'root.img.gz', packed, size)
    copy, left = hashlib.sha256(), packed
    for data in direct(DEV + '17', runs):
        copy.update(data[:left])
        left -= min(left, len(data))
    need(not left and copy.hexdigest() == packed_digest, 'The staged system does not read back.')
    lines = [MAGIC, f'carrier {size} {digest}', f'payload {packed} {packed_digest}',
             f'settings {len(settings)} {sha256(settings)}',
             *(f'extent {start // BLOCK} {length // BLOCK}' for start, length in runs)]
    plan = ('\n'.join(lines) + '\n').encode()
    plan += f'end {sha256(plan)}\n'.encode()
    need(len(plan) <= PLAN_MAX, 'The free space of the root partition is too fragmented.')
    write(SETTINGS_AT, settings)
    write(0, plan)
    padded = (len(settings) + BLOCK - 1) // BLOCK * BLOCK
    need(read(0, PLAN_MAX) == plan.ljust(PLAN_MAX, b'\0')
         and read(SETTINGS_AT, padded) == settings.ljust(padded, b'\0'), 'The migration plan does not read back.')


def arm():
    plan = read(0, PLAN_MAX).rstrip(b'\0').decode()
    set_state(plan.splitlines()[-1].replace('end', 'armed', 1))


def main():
    command = sys.argv[1] if len(sys.argv) == 2 else ''
    if command == 'settings':
        usable()
        state = collect()
        state.archive()
        print('\n'.join(state.notes) or 'All settings are carried over.')
    elif command == 'status':
        value = record()
        if value.startswith('failed '):
            print('The last migration stopped before it changed the stock system. ' + value[7:])
        elif value.startswith('armed '):
            print('A migration was prepared but did not start. Run --install again, or --cancel.')
        else:
            print('No migration is prepared.')
    elif command == 'prepared':
        if planned() or staged():
            print('yes')
    elif command in ('stage', 'arm', 'clear'):
        {'stage': stage, 'arm': arm, 'clear': clear}[command]()
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    try:
        main()
    except (Stop, OSError) as error:
        sys.exit(f'Migration stopped. {error}')
