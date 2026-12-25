#!/usr/bin/env python3
"""Cut the power at every write of a migration from the stock Pro system.

  sudo test-migration.py BUSYBOX...

Small stand-ins for the partitions, the stock root file system on a loop
device, and the real tools/migrate-stage.py and bringup/nkos-migrate, run
by the static busybox of the initramfs (BUSYBOX may start with qemu-aarch64).
After each cut the device must start: with the whole stock
system in slot A before the commit, with whole boot images from then on. The
next boot must finish the job.
"""
from concurrent.futures import ProcessPoolExecutor
import hashlib
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent.parent
MIB = 1 << 20
BUSYBOX = sys.argv[1:]
APPLETS = 'awk cat cmp cut gunzip head mkdir mount sed sha256sum sync tail tar tr umount'
# Every program that changes the disk goes through this: number CUT stops
# half way ("half") or right after its work, and takes the script along.
WRAPPER = '''#!/bin/sh
run() { {busybox} {name} "$@"; }
case "{name} $*" in dd*of=*|tar*-xzf*) ;; *) run "$@"; exit ;; esac
n=$(($(cat {t}/count) + 1)); echo $n > {t}/count
[ $n = "${CUT%half}" ] || { run "$@"; exit; }
if [ $n = "$CUT" ]; then run "$@"
elif [ {name} = dd ]; then run "$@" count=1; fi
kill -9 $(cat {t}/pid)
'''


def sh(*command, **more):
    return subprocess.run([str(c) for c in command], check=True, stdout=subprocess.PIPE, **more).stdout


def digest(path, size=None):
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read(size) if size else f.read()).hexdigest()


class Device:
    slots = {3: 4, 5: 6, 10: 11, 12: 13, 14: 15}

    def __init__(self, t):
        self.t = t
        noise = random.Random(1)
        for name in 'bin', 'package', 'root', 'mnt', 'run':
            (t / name).mkdir()
        for name in APPLETS.split() + ['dd']:
            path = t / 'bin' / name
            path.write_text(WRAPPER.replace('{t}', str(t)).replace('{name}', name).replace('{busybox}', ' '.join(BUSYBOX)))
            path.chmod(0o755)
        script = (HERE / 'bringup/nkos-migrate').read_text()
        assert 'export PATH=/sbin:/bin\n' in script
        (t / 'script').write_text(script.replace('export PATH=/sbin:/bin\n', f'echo $$ > {t}/pid\nexport PATH={t}/bin:/bin\n'))
        # The new root partition, and a stock one with files all over the front.
        (t / 'fs/nkos').mkdir(parents=True)
        (t / 'fs/nkos/rootfs.img').write_bytes(noise.randbytes(3 * MIB))
        pack = t / 'package'
        sh('mke2fs', '-q', '-t', 'ext4', '-d', t / 'fs', pack / 'root.img', '24M')
        with open(pack / 'root.img.gz', 'wb') as out:
            subprocess.run(['gzip', '-nc', pack / 'root.img'], stdout=out, check=True)
        (pack / 'ROOTPART').write_text(''.join(
            f'{f.name} {f.stat().st_size} {digest(f)}\n' for f in (pack / 'root.img', pack / 'root.img.gz')))
        (pack / 'shadow').write_text('root:x:1:0:99999:7:::\nsshd:!:1:0:99999:7:::\n')
        (pack / 'first-settings').write_bytes((HERE.parent.parent / 'firmware/alpine/first-settings').read_bytes())
        (pack / 'migrate-stage.py').write_bytes((HERE / 'tools/migrate-stage.py').read_bytes())
        for part in 7, 8, 9, 16, *self.slots, *self.slots.values():
            self.p(part).write_bytes(noise.randbytes(MIB if part != 9 else 6 * MIB))
        sh('mke2fs', '-q', '-t', 'ext4', self.p(17), '96M', stderr=subprocess.DEVNULL)
        sh('mount', '-o', 'loop', self.p(17), t / 'root')
        for name, text in {
                'etc/network/interfaces': 'iface eth0 inet dhcp\n  hwaddress ether 48:DA:35:00:00:01\n',
                'etc/shadow': 'daemon:*:1:0:99999:7:::\nroot:$6$salt$hash:1:0:99999:7:::\n', 'etc/hostname': 'desk\n',
                'root/.ssh/authorized_keys': 'ssh-ed25519 AAAA\n', 'boot/eth.nodhcp': '10.0.0.2/24\n',
                'etc/ssh/ssh_host_rsa_key': 'KEY\n', 'etc/ssh/ssh_host_rsa_key.pub': 'PUB\n',
                'etc/wpa_supplicant.conf': 'network={\n  ssid="a b"\n  psk="se cret"\n}\n'}.items():
            path = t / 'root' / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        for command in 'stage', 'arm':
            sh(sys.executable, '-B', pack / 'migrate-stage.py', command, env={**os.environ, **self.env()})
        sh('umount', t / 'root')
        self.stock = {a: digest(self.p(a)) for a in self.slots}
        self.new = {a: digest(self.p(b)) for a, b in self.slots.items()}
        self.root = digest(self.p(17))
        self.saved = {p: self.p(p).read_bytes() for p in (7, 8, 9, 16, 17, *self.slots)}

    def p(self, number):
        return self.t / f'p{number}'

    def env(self):
        return {'NKOS_DEV': f'{self.t}/p', 'NKOS_MNT': f'{self.t}/mnt', 'NKOS_RUN': f'{self.t}/run',
                'NKOS_LOG': f'{self.t}/log', 'NKOS_LIB': str(HERE / 'bringup'), 'NKOS_ROOT': f'{self.t}/root'}

    def reset(self):
        for part, data in self.saved.items():
            self.p(part).write_bytes(data)

    def boot(self, cut=0, requested=True):
        """One boot of the initramfs; returns its status and the writes."""
        (self.t / 'count').write_text('0')
        status = subprocess.run([*BUSYBOX, 'sh', self.t / 'script', *['requested'] * requested], env={**self.env(), 'CUT': str(cut)},
                                stderr=subprocess.DEVNULL).returncode
        subprocess.run(['umount', self.t / 'mnt'], stderr=subprocess.DEVNULL)
        return status, int((self.t / 'count').read_text())

    def boots(self):
        """What the first stage can start: 'stock' or 'new'."""
        now = {a: digest(self.p(a)) for a in self.slots}
        assert all(digest(self.p(b)) == self.new[a] for a, b in self.slots.items()), 'slot B changed'
        if now == self.stock:
            assert digest(self.p(17)) == self.root, 'slot A starts a damaged stock system'
            return 'stock'
        header = self.p(5).read_bytes()[:1024]
        assert now == self.new or header == bytes(1024), 'slot A mixes both systems'
        return 'new'

    def migrated(self):
        assert self.boots() == 'new' and {a: digest(self.p(a)) for a in self.slots} == self.new
        for part in 7, 8, 9, 16:
            # A cut may leave the end of the plan, but no settings.
            assert not any(self.p(part).read_bytes()[128 << 10 if part == 9 else 0:6 * MIB]), f'p{part} is not empty'
        sh('mount', '-o', 'loop,ro', self.p(17), self.t / 'mnt')
        try:
            state = self.t / 'mnt/nkos/state'
            assert (state / 'boot/eth.mac').read_text() == '48:da:35:00:00:01\n'
            assert (state / 'files/etc/shadow').read_text().startswith('root:$6$salt$hash:1:0:')
            assert (state / 'files/etc/shadow').stat().st_mode & 0o777 == 0o600
            assert (state / 'etc/nkos/wifi.pass').read_text() == 'se cret'
            assert (state / 'etc/nkos/mdns_disabled').is_file() and (state / 'etc/nkos/usb/usb.disk0').is_file()
            assert (state / 'root-ssh').stat().st_mode & 0o777 == 0o700
            assert digest(self.t / 'mnt/nkos/rootfs.img') == digest(self.t / 'fs/nkos/rootfs.img')
        finally:
            sh('umount', self.t / 'mnt')


def cut_power(cuts):
    outcomes = []
    with tempfile.TemporaryDirectory(prefix='nkos-migration.') as t:
        device = Device(Path(t))
        for cut in cuts:
            device.reset()
            status, _ = device.boot(cut)
            assert status not in (0, 10), f'cut {cut} did not happen'
            outcomes.append(device.boots())
            status, _ = device.boot(requested=False)
            if outcomes[-1] == 'stock' and status == 10:
                assert device.boots() == 'stock'
                continue
            assert status == 0, f'the boot after cut {cut} failed: {status}'
            device.migrated()
    return outcomes


def stage(t, command):
    env = {**os.environ, 'NKOS_DEV': f'{t}/p', 'NKOS_ROOT': str(t)}
    done = subprocess.run([sys.executable, '-B', HERE / 'tools/migrate-stage.py', command], env=env,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    return done.returncode, done.stdout + done.stderr


def cancel():
    """Only what the installer made is removed, wherever it was interrupted."""
    logo, plan = b'BM stock logo'.ljust(6 * MIB, b'.'), b'NKOS-PRO-MIGRATION 1\n'.ljust(6 * MIB, b'.')
    cleared = bytes(128 * 1024 + 5 * MIB)
    for name, content, files, link, gone in (
            ('untouched', logo, None, None, False), ('a directory of someone else', logo, ['mine'], None, False),
            ('made the directory', logo, [], None, True), ('marked it', logo, [], 'NKOS-PRO-MIGRATION 1', True),
            ('wrote a part and a plan', plan, ['part0.0'], 'NKOS-PRO-MIGRATION 1', True),
            ('only a plan is left', plan, None, None, True), ('a plan, and a directory of someone else', plan, ['mine'], None, False)):
        with tempfile.TemporaryDirectory(prefix='nkos-migration.') as t:
            t, top = Path(t), Path(t) / 'nkos-migration'
            (t / 'p9').write_bytes(content)
            if files is not None:
                top.mkdir(mode=0o700)
                for file in files:
                    (top / file).write_text('data')
                if link:
                    (top / 'owner').symlink_to(link)
            ours = content == plan or gone
            assert stage(t, 'prepared') == (0, 'yes\n' if ours else ''), name
            status, message = stage(t, 'clear')
            assert status == 0, f'{name}: {message}'
            assert (t / 'p9').read_bytes() == (cleared + plan[len(cleared):] if content == plan else logo), name
            assert top.exists() == (files is not None and not gone), name
            if top.exists():
                assert (top / 'mine').read_text() == 'data'
                assert 'Move it away' in stage(t, 'settings')[1], f'{name}: a new migration took the directory'


def data_check():
    """tools/stock-emmc.sh finds every file in /data, or fails."""
    with tempfile.TemporaryDirectory(prefix='nkos-migration.') as t:
        os.chmod(t, 0o755)
        (Path(t) / 'stock-emmc.sh').write_bytes((HERE / 'tools/stock-emmc.sh').read_bytes())
        for number, (path, size, mode, found, good) in enumerate((
                (None, 0, 0, '', True), ('data/.testfile', 1, 0o755, '', True), ('data/empty', 0, 0o755, '', True),
                ('data/a/.testfile', 1, 0o755, '/data/a/.testfile', True), ('data/a b', 1, 0o755, '/data/a b', True),
                ('exfat.img', 1, 0o755, '/exfat.img', True), ('data/closed/file', 1, 0o700, '', False))):
            root = Path(t) / str(number)
            root.mkdir()
            if path:
                (root / path).parent.mkdir(parents=True, exist_ok=True)
                (root / path).write_bytes(bytes(size))
                (root / path).parent.chmod(mode)
            # Not as root, who can read everything.
            done = subprocess.run(['setpriv', '--reuid=65534', '--regid=65534', '--clear-groups', 'bash', '-c',
                                   '. "$1/stock-emmc.sh"; user_files "$2"', '-', t, root], text=True,
                                  stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            assert (done.stdout.strip().replace(str(root), ''), done.returncode == 0) == (found, good), (path, done)


def main():
    cancel()
    data_check()
    with tempfile.TemporaryDirectory(prefix='nkos-migration.') as t:
        device = Device(Path(t))
        assert device.boots() == 'stock'
        assert device.boot(requested=False)[0] == 10 and device.boots() == 'stock', 'started without a request'
        device.reset()
        status, writes = device.boot()
        assert status == 0
        device.migrated()
        assert device.boot()[0] == 0, 'a migrated device must just boot'
        # A damaged payload stops before anything changes.
        device.reset()
        with open(device.p(17), 'r+b') as f:
            start = next(int(line.split()[1]) for line in device.saved[9].split(b'\0')[0].decode().splitlines()
                         if line.startswith('extent'))
            assert start * 4096 >= 24 * MIB, 'the payload lies where the new system goes'
            f.seek(start * 4096)
            f.write(b'broken')
        device.root = digest(device.p(17))
        assert device.boot()[0] == 10 and device.boots() == 'stock'
        device.root = hashlib.sha256(device.saved[17]).hexdigest()
    cuts = [f'{n}{how}' for n in range(1, writes + 1) for how in ('half', '')]
    jobs = os.cpu_count()
    with ProcessPoolExecutor(jobs) as pool:
        parts = list(pool.map(cut_power, [cuts[i::jobs] for i in range(jobs)]))
        outcomes = [parts[i % jobs][i // jobs] for i in range(len(cuts))]
        assert outcomes == sorted(outcomes, reverse=True) and 'new' in outcomes
        print(f'{len(outcomes)} power cuts: {outcomes.count("stock")} kept the stock system, {outcomes.count("new")} resumed')


if __name__ == '__main__':
    main()
