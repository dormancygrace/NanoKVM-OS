#!/usr/bin/env python3
"""Cut the power at every write of an installation from the card to the eMMC (rootfs/nkos-install-emmc).

  sudo test-install-emmc.py BUSYBOX...

Files stand in for the partitions and ext4 for F2FS. After each cut the eMMC either has no U-Boot header, or holds the
whole system; the card is as before, and the next installation ends well.
"""
from concurrent.futures import ProcessPoolExecutor
import os
from pathlib import Path
import random
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent.parent
BUSYBOX = [shutil.which(sys.argv[1]), *sys.argv[2:]]   # the script's PATH has only the wrappers
APPLETS = 'awk cat cmp cp cut dd du find grep head ls mkdir mount mv od rm sed seq sha256sum sort sync tail tr truncate umount wc xargs'
KIB = {1: 768, 2: 512, 3: 64, 5: 64, 7: 64, 8: 64, 9: 132, 10: 64, 12: 64, 14: 64, 16: 64}
KIB.update({n + 1: KIB[n] for n in (3, 5, 10, 12, 14)})
DATA = 61952 * 512   # what data_start() says for a system of 32 MiB
MAGIC = bytes(4) + b'\x22\x33\x54\x55'
EXFAT = b'\xeb\x76\x90EXFAT   '
# nkos-boot-from's look at the eMMC, in a file.
STARTS = '#define main tool\n#include "%s"\n#undef main\nint main(int c, char **v) { return c != 2 || !starts(v[1], 0); }\n'
# Every write to the eMMC goes through this; number CUT stops half way or right after its work, and takes the script along.
WRAPPER = '''#!/bin/sh
run() { {real} "$@"; }
case "{name} $*" in dd*of=*|cp*|mke2fs*|mkfs*) ;; *) run "$@"; exit ;; esac
n=$(($(cat {t}/count) + 1)); echo $n > {t}/count
[ $n = "${CUT%half}" ] || { run "$@"; exit; }
if [ $n = "$CUT" ]; then run "$@"; elif [ {name} = dd ]; then run "$@" count=1; fi
kill -9 $(cat {t}/pid)
'''


class Pro:
    def __init__(self, t):
        self.t, noise = t, random.Random(1)
        for name in ('bin', 'sys/card/device', 'sys/emmc/device', 'nkos/state/etc', 'root/lib/modules/.sets', 'root/usr/lib',
                     'root/etc', 'root/var/log', 'root/root', 'root/kvmapp', 'run'):
            (t / name).mkdir(parents=True)
        real = {name: ' '.join([*BUSYBOX, name]) for name in APPLETS.split()}
        real |= {'mke2fs': '/sbin/mke2fs', 'mkfs.f2fs': f'/bin/sh {t}/mkfs', 'flock': 'true', 'fsck.f2fs': 'true',
                 'nkos-boot-from': 'echo card; :', 'nkos-update': 'true'}
        (t / 'mkfs').write_text('for f; do :; done; exec /sbin/mke2fs -q -F -t ext4 "$f"\n')
        for name, command in real.items():
            (t / 'bin' / name).write_text(WRAPPER.replace('{real}', command).replace('{name}', name).replace('{t}', str(t)))
            (t / 'bin' / name).chmod(0o755)
        script = (HERE / 'rootfs/nkos-install-emmc').read_text()
        for old, new in {'export PATH=/usr/sbin:/usr/bin:/sbin:/bin\n': f'echo $$ > {t}/pid\nexport PATH={t}/bin\n',
                         ' 1835008K ': ' 24M ', 'truncate -s 1536M': 'truncate -s 8M', 'blank 16 131072': 'blank 16 64',
                         'blank 8 6144 && blank 9 6144': 'blank 8 64 && blank 9 132', 'mount -t f2fs': 'mount -t ext4',
                         # /data right behind the small file system.
                         'mib=2048': 'mib=32', 'mib=4096': 'mib=32'}.items():
            assert old in script, old
            script = script.replace(old, new)
        (t / 'script').write_text(script)
        (t / 'root/lib/modules/.sets/x.ko').write_bytes(noise.randbytes(50000))
        os.link(t / 'root/lib/modules/.sets/x.ko', t / 'root/usr/lib/x.ko')
        (t / 'root/etc/passwd').write_text('root')
        (t / 'root/.hidden').write_text('x')
        (t / 'nkos/state/etc/name').write_text('mine')
        (t / 'nkos/carrier').touch()
        for name, kind in ('card', 'SD'), ('emmc', 'MMC'):
            (t / f'sys/{name}/device/type').write_text(kind + '\n')
            (t / f'sys/{name}/size').write_text(f'{30 << 21}\n')
            for n in range(1, 18):
                (t / f'sys/{name}p{n}').mkdir()
                (t / f'sys/{name}p{n}/start').write_text('568832\n' if n == 17 else f'{n}\n')
                (t / f'sys/{name}p{n}/dev').write_text(f'999:{n}\n')
                (t / f'sys/{name}p{n}/uevent').write_text(f'PARTNAME=p{n}\n')
        spl = MAGIC + noise.randbytes((128 << 10) - 8)
        self.card = {n: MAGIC + noise.randbytes((kib << 10) - 8) for n, kib in KIB.items()}
        self.card[1] = (bytes(512) + spl[512:] + spl).ljust(768 << 10, b'\0')
        # U-Boot as axpack.py makes it: the sums of the payload and of the header.
        words = list(struct.unpack('<16384I', self.card[5]))
        words[3], words[5] = 63 << 10, sum(words[256:]) & 0xffffffff
        words[0] = sum(words[2:254]) & 0xffffffff
        self.card[5] = struct.pack('<16384I', *words)
        for n in 3, 5, 10, 12, 14:
            self.card[n + 1] = self.card[n]
        for n, data in self.card.items():
            (t / f'cardp{n}').write_bytes(data)
        self.first_stage = spl + spl
        (t / 'starts.c').write_text(STARTS % (HERE / 'rootfs/nkos-boot-from.c'))
        subprocess.run(['cc', '-o', t / 'starts', t / 'starts.c'], check=True)

    def reset(self, stock, volume=EXFAT, state=''):
        for n, kib in KIB.items():
            (self.t / f'emmcp{n}').write_bytes(MAGIC + bytes([n]) * ((kib << 10) - 8))
        last = self.t / 'emmcp17'
        last.write_bytes(bytes(40 << 20))
        (self.t / 'old' / ('etc' if stock else 'nkos/carrier')).mkdir(parents=True, exist_ok=True)
        if state:
            (self.t / 'old/nkos/data-state').write_text(state)
        subprocess.run(['/sbin/mke2fs', '-q', '-F', '-t', 'ext4', '-d', self.t / 'old', last, '16M'], check=True)
        subprocess.run(['rm', '-r', self.t / 'old'], check=True)
        with open(last, 'r+b') as f:
            f.seek(DATA)
            f.write(volume)

    def install(self, cut='0', *wipe):
        (self.t / 'count').write_text('0')
        t = str(self.t)
        rc = subprocess.run([*BUSYBOX, 'sh', t + '/script', 'install', *wipe], capture_output=True, env={
            'NKOS_CARD': t + '/card', 'NKOS_EMMC': t + '/emmc', 'NKOS_SYS': t + '/sys', 'NKOS_DIR': t + '/nkos',
            'NKOS_ROOT': t + '/root', 'NKOS_RUN': t + '/run', 'NKOS_LOCK': t + '/lock', 'NKOS_LIB': str(HERE / 'bringup'),
            'CUT': cut, 'PATH': '/bin'})
        for name in 'new', 'card', 'emmc':
            while subprocess.run(['umount', self.t / 'run' / name], capture_output=True).returncode == 0:
                pass
        return rc, int((self.t / 'count').read_text())

    def check(self, whole, stock):
        part = {n: (self.t / f'emmcp{n}').read_bytes() for n in KIB}
        disk = bytearray(4864 << 10)
        for n, at in (1, 0), (5, 1792 << 10), (6, 3328 << 10):
            disk[at:at + len(part[n])] = part[n]
        (self.t / 'disk').write_bytes(disk)
        starts = subprocess.run([self.t / 'starts', self.t / 'disk']).returncode == 0
        assert starts or not whole
        assert all((self.t / f'cardp{n}').read_bytes() == data for n, data in self.card.items()), 'the card changed'
        if not whole and not any(part[5][:512] + part[6][:512]):
            assert not starts
            return
        if not whole and part[5][8] == 5:   # the other header may be gone, and nothing else
            assert part[3][8] == 3 and part[9][8] == 9
            return
        for n in 3, 4, 10, 11, 12, 13, 14, 15:
            assert part[n] == self.card[n], n
        assert starts and part[5][512:] == part[6][512:] == self.card[5][512:] and part[1][:256 << 10] == self.first_stage and part[2] == self.card[2]
        assert not whole or part[5] == part[6] == self.card[5]
        assert not any(part[7] + part[8] + part[9] + part[16])
        with open(self.t / 'emmcp17', 'rb') as f:
            f.seek(DATA)
            assert (f.read(8)[3:] == b'EXFAT') == (not stock), f'the files in /data, stock {stock}'
        show = lambda image, path: subprocess.run(['/sbin/debugfs', '-R', f'cat {path}', image], capture_output=True).stdout
        subprocess.run(['/sbin/e2fsck', '-fn', self.t / 'emmcp17'], check=True, capture_output=True)
        assert show(self.t / 'emmcp17', '/nkos/state/etc/name') == b'mine' and show(self.t / 'emmcp17', '/nkos/data-state') == (b'new\n' if stock else b'keep\n')
        (self.t / 'image').write_bytes(show(self.t / 'emmcp17', '/nkos/rootfs.img'))
        subprocess.run(['/sbin/e2fsck', '-fn', self.t / 'image'], check=True, capture_output=True)
        assert show(self.t / 'image', '/usr/lib/x.ko') == (self.t / 'root/usr/lib/x.ko').read_bytes()
        assert show(self.t / 'image', '/etc/passwd') == b'root' and show(self.t / 'image', '/.hidden') == b'x'


def trial(job):
    stock, cut = job
    with tempfile.TemporaryDirectory() as t:
        pro = Pro(Path(t))
        pro.reset(stock)
        rc, writes = pro.install(cut)
        if cut != '0':
            assert rc.returncode, cut
            pro.check(False, stock)
            rc, _ = pro.install()
        assert rc.returncode == 0 and (Path(t) / 'run/state').read_text() == 'done\n', (cut, rc.stdout, rc.stderr)
        pro.check(True, stock)
        return writes


def volumes():
    """A volume that cannot be recognized stays as it is until it is to be erased; a blank one may be formatted."""
    with tempfile.TemporaryDirectory() as t:
        pro = Pro(Path(t))
        # The last: its first start was cut off while it made the volume.
        for volume, wipe, state, *old in (EXFAT[:8] + b'!  ', '', None), (bytes(600) + b'x', '', None), (bytes(11), '', b'new\n'), \
                (EXFAT[:8] + b'!  ', 'wipe', b'new\n'), (EXFAT, 'wipe', b'new\n'), (EXFAT, '', b'new\n', 'formatting'):
            pro.reset(False, volume, *old)
            before = (pro.t / 'emmcp17').read_bytes(), (pro.t / 'emmcp5').read_bytes()
            rc, writes = pro.install('0', wipe)
            if not state:
                assert (pro.t / 'run/state').read_text() == 'failed data\n' and not writes
                assert before == ((pro.t / 'emmcp17').read_bytes(), (pro.t / 'emmcp5').read_bytes())
                continue
            assert rc.returncode == 0, rc.stderr
            found = subprocess.run(['/sbin/debugfs', '-R', 'cat /nkos/data-state', pro.t / 'emmcp17'], capture_output=True).stdout
            assert found == state and not any((pro.t / 'emmcp17').read_bytes()[DATA:DATA + (1 << 20)])


if __name__ == '__main__':
    volumes()
    writes = trial((False, '0'))
    jobs = [(True, '0')] + [(n % 2 == 0, f'{n}{half}') for n in range(1, writes + 1) for half in ('', 'half')]
    with ProcessPoolExecutor() as pool:
        for job, _ in zip(jobs, pool.map(trial, jobs)):
            pass
    print(f'{len(jobs)} installations, {writes} writes each: ok')
