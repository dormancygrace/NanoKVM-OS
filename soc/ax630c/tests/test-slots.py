#!/usr/bin/env python3
"""Cut the power at every write of a kernel update of a Pro (rootfs/nkos-slots).

  sudo test-slots.py BUSYBOX...

Files stand in for the partitions, and the first stage's choice of a slot is
played here. After each cut the device must start a whole set of boot images
with the modules of its kernel, and end with one set in both slots.
"""
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor, wait
import fcntl
import hashlib
import importlib.util
import itertools
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

spec = importlib.util.spec_from_file_location('migration', Path(__file__).with_name('test-migration.py'))
migration = importlib.util.module_from_spec(spec)
spec.loader.exec_module(migration)
HERE, BUSYBOX = migration.HERE, migration.BUSYBOX
APPLETS = 'awk cat cmp cp cut dd flock head mkdir mv od readlink rm sed seq sha256sum stat sync tail tr'
PARTS = {'atf': 3, 'uboot': 5, 'optee': 10, 'dtb': 12, 'kernel': 14}
WRAPPER = migration.WRAPPER.replace('dd*of=*|', 'dd*of=*|cp*|mv*|rm*|')
# The register is a file: the slot that runs, and "+" once it is confirmed.
# "t" stands for the bit that says that slot B was asked for.
STUBS = {
    'nkos-boot-ok': 'case ${1:-} in --slot) cut -c1 {t}/reg ;; --try-b) echo B+t > {t}/reg ;; --tried) grep -q t {t}/reg ;; --end) sed -i s/t// {t}/reg ;;'
                    ' *) sed -i "s/^\\(.\\)+*/\\1+/" {t}/reg ;; esac',
    'nkos-optee': 'set -C; tail -c +69 "$1" > "$3"', 'uname': 'cat {t}/running',
    'netstat': '[ ! -e {t}/healthy ] || echo "tcp 0 0 :::80 :::* LISTEN 7/NanoKVM-Server"',
    'ip': '[ ! -e {t}/healthy ] || echo default', 'sleep': '', 'reboot': 'echo > {t}/reboot',
}


def release(version):
    """The kernel: "patched" has the one of "old" with other modules and images, "modules" with other modules only."""
    return 'old' if version in ('patched', 'modules') else version


class Device:
    def __init__(self, t, carrier=True, update='new'):
        self.t, self.nkos, self.carrier, self.update = t, t / 'nkos', carrier, update
        (t / 'bin').mkdir()
        for name in APPLETS.split():
            self.program(name, WRAPPER.replace('{name}', name).replace('{busybox}', ' '.join(BUSYBOX)))
        for name, body in STUBS.items():
            self.program(name, '#!/bin/sh\n' + body + '\n')
        script = (HERE / 'rootfs/nkos-slots').read_text()
        path = 'export PATH=/usr/sbin:/usr/bin:/sbin:/bin\n'
        assert path in script
        (t / 'script').write_text(script.replace(path, f'echo $$ > {t}/pid\nexport PATH={t}/bin:/bin\n'))
        self.reset()

    def program(self, name, text):
        path = self.t / 'bin' / name
        path.write_text(text.replace('{t}', str(self.t)))
        path.chmod(0o755)

    @staticmethod
    def image(name, version):
        """The kernel partition names the modules, so it always differs."""
        return f'{name} {"old" if version == "modules" and name != "kernel" else version} '.encode() * 900

    def reset(self):
        for name in 'nkos', 'modules', 'payload', 'run':
            shutil.rmtree(self.t / name, ignore_errors=True)
            (self.t / name).mkdir()
        if self.carrier:
            (self.nkos / 'carrier').touch()
        for name, part in PARTS.items():
            for number in part, part + 1:
                (self.t / f'p{number}').write_bytes(self.image(name, 'old').ljust(1 << 16, b'\0'))
        # Before "new" the modules were in a directory of the release.
        self.modules(f'modules/{"" if self.update == "new" else ".sets/"}old', 'old')
        self.package(self.update)
        (self.t / 'reg').write_text('A+' if self.carrier else 'B+')
        (self.t / 'running').write_text('old')
        (self.t / 'healthy').touch()

    def modules(self, where, version):
        """Each has a file that no other version has."""
        (self.t / where).mkdir(parents=True)
        for name in 'x', version:
            (self.t / where / f'{name}.ko').write_text(version)

    def package(self, version):
        """What apk leaves: only the files of the new package."""
        payload = self.t / 'payload'
        shutil.rmtree(payload)
        self.modules(f'payload/modules/{release(version)}', version)
        for name in PARTS:
            image = self.image(name, version)
            template = bytes(36) + hashlib.sha256(image).digest() + image
            (payload / (name + ('.template' if name == 'optee' else '.img'))).write_bytes(
                template if name == 'optee' else image)
        (payload / 'kernel.release').write_text(release(version) + '\n')
        for name in 'id', 'modules.id':
            (payload / name).write_text(version + '\n')

    def run(self, *command, cut=0):
        (self.t / 'count').write_text('0')
        (self.t / 'reboot').unlink(missing_ok=True)
        status = subprocess.run([*BUSYBOX, 'sh', self.t / 'script', *command], capture_output=True, env={
            'NKOS_DEV': f'{self.t}/p', 'NKOS_DIR': str(self.nkos), 'NKOS_LIB': str(HERE / 'bringup'),
            'NKOS_PAYLOAD': f'{self.t}/payload', 'NKOS_MODULES': f'{self.t}/modules', 'NKOS_RUN': f'{self.t}/run',
            'NKOS_LOCK': f'{self.t}/run/lock',
            'CUT': str(cut)}).returncode
        return status, int((self.t / 'count').read_text())

    def restart(self, power=False, selects=True):
        """The first stage: the slot it starts. One without a header resets into the other."""
        register = (self.t / 'reg').read_text().strip()
        slot, confirmed = ('A', True) if power else (register[0], '+' in register)
        if not confirmed:
            slot = 'AB'[slot == 'A']
        if not self.system(slot):
            slot = 'AB'[slot == 'A']
            assert self.system(slot), 'neither slot starts'
        (self.t / 'reg').write_text(slot + 't' * ('t' in register and not power))
        version = self.system(slot)
        (self.t / 'running').write_text(release(version))
        shutil.rmtree(self.t / 'run')
        (self.t / 'run').mkdir()
        if version != 'stock':
            # nkos_link_modules() in the initramfs
            link = self.t / 'modules' / release(version)
            if (self.t / 'modules/.sets' / version).is_dir() and not link.is_dir() or link.is_symlink():
                link.unlink(missing_ok=True)
                link.symlink_to(f'.sets/{version}')
            assert not selects or {p.name: p.read_text() for p in link.iterdir()} == {'x.ko': version, f'{version}.ko': version}
        return version

    def system(self, slot):
        """The version a slot starts, whole; None without U-Boot's header."""
        if slot == 'A' and not self.carrier:
            return 'stock'
        data = {name: (self.t / f'p{part + (slot == "B")}').read_bytes() for name, part in PARTS.items()}
        if not any(data['uboot'][:1024]):
            return None
        version = data['kernel'].split()[1].decode()
        for name in PARTS:
            image = self.image(name, version)
            assert data[name][:len(image)] == image, f'slot {slot} mixes two systems: {name}'
        return version

    def settle(self, power=False):
        """Start until the update is over; the version that is left."""
        for _ in range(7):
            version = self.restart(power)
            if version == 'stock':
                self.system('B')  # asserts that it is whole, if it starts at all
                return version
            self.run('confirm')
            assert self.run('boot')[0] == 0
            power = False
            if not (self.t / 'reboot').exists() and not (self.t / 'run/reboot-required').exists():
                break
        assert not (self.nkos / 'update-state').exists()
        assert self.system('B') == version and self.system('A') == (version if self.carrier else 'stock')
        assert self.restart() == version
        self.run('confirm')
        self.run('boot')
        assert {p.name for p in (self.t / 'modules').iterdir()} <= {release(version), '.sets'}
        assert {p.name for p in (self.t / 'modules/.sets').iterdir()} <= {version, (self.t / 'payload/id').read_text().strip()}
        assert not (self.t / 'run/reboot-required').exists() and not (self.nkos / 'update-state').exists()
        return version


def scenario(device, name, cut=0):
    """Returns the number of writes of the step that is cut, and the version left."""
    device.reset()
    if name in ('stage', 'fail'):
        status, writes = device.run('stage', cut=cut)
        assert status == 0 or cut
        if name == 'fail':
            (device.t / 'healthy').unlink()
        return writes, device.settle(power=bool(cut))
    assert device.run('stage')[0] == 0
    if name == 'undo':
        (device.t / 'healthy').unlink()
        assert device.restart() == device.update
        assert device.run('confirm')[0] == 0 and device.run('boot')[0] == 0 and (device.t / 'reboot').exists()
    assert device.restart() == ('old' if name == 'undo' else device.update)
    device.run('confirm')
    status, writes = device.run('boot', cut=cut)
    assert status == 0 or cut
    (device.t / 'healthy').touch()
    return writes, device.settle(power=True)


def again(device):
    """A second update before the restart, the way back to the running kernel, and no change at all."""
    device.reset()
    device.run('confirm')
    assert device.run('stage')[0] == 0
    device.package('newer')
    assert device.run('stage')[0] == 0 and device.system('B') == 'newer' and device.settle() == 'newer'
    # The one in between has the kernel of the running system with other modules.
    device.reset()
    device.run('confirm')
    device.package('patched')
    assert device.run('stage')[0] == 0
    device.package('newer')
    assert device.run('stage')[0] == 0
    (device.t / 'healthy').unlink()
    assert device.settle() == 'old'
    device.reset()
    device.run('confirm')
    assert device.run('stage')[0] == 0
    device.package('old')
    assert device.run('stage')[0] == 0 and device.settle() == 'old'
    device.reset()
    # A kept update that was interrupted does this at any time beside "boot".
    assert device.run('stage')[0] == 0 and device.run('boot')[0] == 0 and device.restart() == 'new'
    assert device.run('stage')[0] == 0 and device.system('B') == 'new'
    device.run('confirm')
    assert device.run('boot')[0] == 0 and device.system('A') == 'new'
    assert device.run('stage')[0] == 0 and not (device.t / 'run/reboot-required').exists()


def unselected(device):
    """The initramfs cannot select its modules: the set is gone, or a directory has the place of the link."""
    for update in 'new', 'modules':
        device.reset()
        device.package(update)
        assert device.run('stage')[0] == 0
        if update == 'new':
            shutil.rmtree(device.t / 'modules/.sets/new')
        assert device.restart(selects=False) == update
        device.run('confirm')
        assert device.run('boot')[0] == 0 and (device.t / 'reboot').exists() and device.system('A') == 'old'
        assert device.settle() == 'old' and (device.nkos / 'update-result').read_text().startswith('failed ')


def busy(device, healthy):
    device.reset()
    assert device.run('stage')[0] == 0 and device.restart() == 'new' and device.run('confirm')[0] == 0
    if not healthy:
        (device.t / 'healthy').unlink()
    with ThreadPoolExecutor(1) as pool, (device.t / 'run/lock').open('w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        boot = pool.submit(device.run, 'boot')
        # Synchronize on the kernel's waiter for this file.
        st = os.fstat(lock.fileno())
        key = f' {os.major(st.st_dev):02x}:{os.minor(st.st_dev):02x}:{st.st_ino} '
        while not boot.done() and not any('-> FLOCK' in row and key in row for row in Path('/proc/locks').read_text().splitlines()):
            wait([boot], 0.02)
        assert not boot.done() and device.system('A') == 'old' and not (device.t / 'reboot').exists()
    assert boot.result()[0] == 0 and device.system('A') == ('new' if healthy else 'old')
    assert (device.t / 'reboot').exists() != healthy


def cut_power(name, carrier, update, cuts):
    with tempfile.TemporaryDirectory(prefix='nkos-slots.') as t:
        device = Device(Path(t), carrier, update)
        return [scenario(device, name, cut)[1] for cut in cuts]


def main():
    with tempfile.TemporaryDirectory(prefix='nkos-slots.') as t:
        again(device := Device(Path(t)))
        unselected(device)
        for healthy in True, False:
            busy(device, healthy)
    # A power cut before the restart: the start after it asks for another one.
    allowed = {('stage', True): True, ('finish', True): True, ('undo', True): False, ('fail', True): False,
               ('stage', False): False, ('finish', False): False}
    with ProcessPoolExecutor(os.cpu_count()) as pool:
        for update, ((name, carrier), updated) in itertools.product(('new', 'modules'), allowed.items()):
            left = {'old', update} if updated else {'old'} if carrier else {'stock'}
            with tempfile.TemporaryDirectory(prefix='nkos-slots.') as t:
                writes, version = scenario(Device(Path(t), carrier, update), name)
            assert version == ('stock' if not carrier and name != 'stage' else 'old' if name in ('undo', 'fail') else update), (name, version)
            cuts = [f'{n}{how}' for n in range(1, writes + 1) for how in ('half', '')]
            jobs = os.cpu_count()
            results = [v for part in pool.map(cut_power, [name] * jobs, [carrier] * jobs, [update] * jobs,
                                              [cuts[i::jobs] for i in range(jobs)]) for v in part]
            assert set(results) <= left, (name, carrier, update, set(results))
            assert name != 'finish' or not carrier or update in results
            print(f'{update}: {name}{"" if carrier else " beside stock"}: {len(cuts)} power cuts, left ' +
                  ', '.join(f'{results.count(v)} {v}' for v in sorted(set(results))))


if __name__ == '__main__':
    main()
