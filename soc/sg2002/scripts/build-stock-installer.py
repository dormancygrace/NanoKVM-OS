#!/usr/bin/env python3
"""Build the stock offline package (also used by the GitHub SSH installer).

Uses completed platform outputs; no signing keys, device access or root needed.
"""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile

REPO = Path(__file__).resolve().parents[3]
VERSION = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+(?:-beta(?:\.[1-9][0-9]*)?)?")
BOOT_BYTES = 64 * 1024 * 1024


def digest(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def run(*args, **kwargs):
    return subprocess.run([str(a) for a in args], check=True, **kwargs)


def compress(source, target):
    with Path(source).open('rb') as src, Path(target).open('wb') as dst:
        with gzip.GzipFile(filename='', mode='wb', fileobj=dst, mtime=0, compresslevel=9) as gz:
            shutil.copyfileobj(src, gz)


def archive_root_size(path, version):
    with tarfile.open(path, 'r:gz') as tar:
        members = tar.getmembers()
        names = {m.name.removeprefix('./'): m for m in members}
        for name in ('etc/alpine-release', 'kvmapp/version', 'bin/busybox', 'etc/init.d/nanokvm-app'):
            if name not in names or not names[name].isreg():
                raise ValueError(f'root archive lacks {name}')
        with tar.extractfile(names['kvmapp/version']) as stream:
            if stream.read(128).decode().strip().removeprefix('v') != version:
                raise ValueError('root archive belongs to a different application version')
        for member in members:
            if member.name.startswith('/') or '..' in Path(member.name).parts:
                raise ValueError('unsafe root archive member')
        # Per-file block rounding plus filesystem metadata/headroom is checked
        # by install.sh against the planned root size before activation.
        return sum((m.size + 4095) // 4096 * 4 for m in members if m.isreg())


def package_tree(directory, archive):
    def normalize(info):
        info.uid = info.gid = 0
        info.uname = info.gname = 'root'
        info.mtime = 0
        info.mode = 0o755 if info.isdir() or info.mode & 0o111 else 0o644
        return info
    with archive.open('wb') as dst:
        with gzip.GzipFile(filename='', mode='wb', fileobj=dst, mtime=0, compresslevel=9) as gz:
            with tarfile.open(fileobj=gz, mode='w', format=tarfile.USTAR_FORMAT) as tar:
                tar.add(directory, arcname=directory.name, filter=normalize)


def check_kernel_config(config):
    # Recovery never mounts the old ext4 root; all programs/drivers it does
    # need must be built in because the migration initramfs has no modules.
    for name in ('RD_LZ4', 'BLK_DEV_LOOP', 'F2FS_FS', 'EXFAT_FS', 'VFAT_FS', 'DEVTMPFS'):
        if f'CONFIG_{name}=y\n' not in config:
            raise ValueError(f'migration kernel requires CONFIG_{name}=y')


def host_tool(host, name):
    # stock-installer can run without a preceding toolchain step in this
    # shell. Do not depend on platform/build.sh having exported its PATH.
    for directory in (host, host.parent / 'sbin'):
        path = directory / name
        if path.is_file() and os.access(path, os.X_OK):
            return path
    path = shutil.which(name)
    if path:
        return Path(path)
    raise ValueError(f'missing host tool: {name}')


def recovery_dtb(source, destination, fdtget, fdtput):
    shutil.copyfile(source, destination)
    node = '/reserved-memory/mmode_resv0@80000000'
    def cells(path, prop):
        return [int(word, 16) for word in subprocess.check_output(
            [str(fdtget), '-t', 'x', str(destination), path, prop], text=True).split()]
    address_cells = cells('/reserved-memory', '#address-cells')[0]
    size_cells = cells('/reserved-memory', '#size-cells')[0]
    if address_cells not in (1, 2) or size_cells not in (1, 2):
        raise ValueError('unsupported reserved-memory cell widths')
    reg = cells(node, 'reg')
    if len(reg) != address_cells + size_cells:
        raise ValueError('invalid OpenSBI reservation')
    address = int.from_bytes(b''.join(v.to_bytes(4, 'big') for v in reg[:address_cells]), 'big')
    size = int.from_bytes(b''.join(v.to_bytes(4, 'big') for v in reg[address_cells:]), 'big')
    if address != 0x80000000:
        raise ValueError('unexpected OpenSBI reservation address')
    # The stock SDK reserves 512 KiB for OpenSBI. Its riscv.fwsz parameter is
    # vendor-only; reserve the range explicitly in this recovery-only DTB.
    size = max(size, 0x80000)
    values = ([0] if address_cells == 2 else []) + [address]
    values += ([0] if size_cells == 2 else []) + [size]
    run(fdtput, '-t', 'x', destination, node, 'reg', *(f'{value:x}' for value in values))
    run(fdtput, destination, node, 'no-map')


def recovery_its(template):
    # Stock SDK mars-asic.h selects config-${CVICHIP}_${CVIBOARD}, which is
    # sg2002_licheervnano_sd. Also retain our loader's *_sd_minimal selection.
    stock = """        config-sg2002_licheervnano_sd {
            description = "NanoKVM OS recovery with stock Sipeed loader";
            kernel = "kernel-1";
            ramdisk = "ramdisk-1";
            fdt = "fdt-sg2002_licheervnano_sd_minimal";
        };
"""
    selection = '        config-sg2002_licheervnano_sd_minimal {\n'
    if template.count(selection) != 1:
        raise ValueError('unexpected boot FIT template')
    return (template.replace('Image.lz4', 'Image.gz')
            .replace('compression = "lz4"', 'compression = "gzip"')
            .replace(selection, stock + selection))


def build(build_root, output, version):
    version = version.removeprefix('v')
    if not VERSION.fullmatch(version):
        raise ValueError('expected X.Y.Z or X.Y.Z-beta.N')
    source = REPO / 'soc/sg2002/stock-install'
    images = build_root / 'images'
    if (build_root / '.llvm-build').is_file():
        host = Path('/usr/bin')
        cc = build_root.parent / 'bb-clang'
        tools = Path(os.environ['LLVM_ROOT']) / 'bin'
        strip, readelf = tools / 'llvm-strip', tools / 'llvm-readelf'
        mkimage = build_root / 'uboot/build/tools/mkimage'
    else:
        host = build_root / 'buildroot-output/host/bin'
        cc = host / 'riscv64-buildroot-linux-musl-gcc'
        strip = host / 'riscv64-buildroot-linux-musl-strip'
        readelf = host / 'riscv64-buildroot-linux-musl-readelf'
        mkimage = host / 'mkimage'
    rootfs = build_root / 'release/alpine-rootfs.tar.gz'
    # These immutable exports accompany images/Image on both fresh and cached
    # component builds; kernel/build need not exist after a cache hit.
    kernel = build_root / 'component-support/kernel'
    required = [rootfs, images / 'Image', images / 'dtb/detect.dtb',
                images / 'boot-fit/detect.sd', images / 'fip.bin',
                kernel / 'gen_init_cpio', cc, strip, readelf, mkimage]
    for file in required:
        if not file.is_file():
            raise ValueError(f'missing platform output: {file}')
    check_kernel_config((kernel / '.config').read_text())
    tools = {name: host_tool(host, name) for name in ('lz4', 'mkfs.fat', 'mcopy', 'fdtget', 'fdtput')}
    root_kib = archive_root_size(rootfs, version)
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.stock-build-', dir=output) as temporary:
        work = Path(temporary)
        stock_version = version.split('-', 1)[0]
        package = work / f'nanokvm_{stock_version}'
        payload = package / 'migration'
        payload.mkdir(parents=True)
        (package / 'version').write_text(stock_version + '\n')
        (payload / 'target-version').write_text(version + '\n')
        for name in ('install.sh', 'offline-run.sh'):
            shutil.copy2(source / name, payload / name)
        entry = package / 'system/init.d/S95nanokvm'
        entry.parent.mkdir(parents=True)
        shutil.copy2(source / 'S95nanokvm', entry)
        # Stock 2.5.1 and newer start the package's S95nanokvm. Older stock
        # restarts its own /etc/init.d/S95nanokvm copy, which runs these two
        # programs instead (so does a boot before the handover): kvm_system
        # then puts the stock application back, once the copy has started.
        stubs = {
            'server/NanoKVM-Server': '#!/bin/sh\necho "NanoKVM OS migration package; use S95nanokvm" >&2\nexit 1\n',
            'kvm_system/kvm_system': '''#!/bin/sh
[ -f /kvmapp/migration/offline-run.sh ] && [ -x /root/old/system/init.d/S95nanokvm ] || exit 1
sleep 3
refused=$(mktemp -d /root/.nanokvm-stock-refused.XXXXXX) || exit 1
if ! mv /kvmapp "$refused/package"; then rmdir "$refused"; exit 1; fi
if ! mv /root/old /kvmapp; then mv "$refused/package" /kvmapp; exit 1; fi
rm -rf "$refused"
echo 'NanoKVM OS installation needs stock 2.5.1 or newer; stock application restored.' >/var/log/nanokvm-stock-install.log
exec /kvmapp/system/init.d/S95nanokvm restart
''',
        }
        for name, text in stubs.items():
            stub = package / name
            stub.parent.mkdir(parents=True)
            stub.write_text(text)
            stub.chmod(0o755)
        run(cc, '-Os', '-static', '-s',
            '-Wall', '-Wextra', '-Werror', '-march=rv64imafdc', '-mabi=lp64d',
            source / 'layout.c', '-o', payload / 'stock-layout')
        # The OLED progress: the player and its screens, for the recovery and
        # for install.sh's preparation on stock.
        run(cc, '-Os', '-static', '-s',
            '-Wall', '-Wextra', '-Werror', '-march=rv64imafdc', '-mabi=lp64d',
            source / 'oled.c', '-o', work / 'stock-oled')
        run(sys.executable, REPO / 'soc/sg2002/scripts/gen-stock-oled.py', work / 'oled')
        shutil.copy2(work / 'stock-oled', payload / 'stock-oled')
        for panel in ('wide', 'narrow'):
            for step in ('prepare', 'restart'):
                shutil.copyfile(work / 'oled' / f'{panel}-{step}.bin', payload / f'oled-{panel}-{step}.bin')
        # A fresh 64 MiB boot filesystem is written inside old p2. Its old FAT
        # filesystem stays bootable until the final partition-table commit.
        boot_img = work / 'boot.img'
        with boot_img.open('wb') as stream:
            stream.truncate(BOOT_BYTES)
        run(tools['mkfs.fat'], '--invariant', '-F', '16', '-S', '512', '-s', '4', '-R', '4',
            '-h', '0', '-n', 'boot', boot_img, stdout=subprocess.DEVNULL)
        boot_files = work / 'boot-files'
        boot_files.mkdir()
        for src, name in [(images / 'boot-fit/detect.sd', 'boot.sd'), (images / 'fip.bin', 'fip.bin')]:
            shutil.copyfile(src, boot_files / name)
        (boot_files / 'ver').write_text(f'NanoKVM OS v{version}\n')
        (boot_files / 'uEnv.txt').write_text('# NanoKVM OS boot overrides (uncomment to change).\n#bootdelay=-2\n#extraargs=\n')
        (boot_files / 'hostname.prefix').write_text('kvm')
        (boot_files / 'image.json').write_text(json.dumps({
            'image_version': 'stock-migration', 'bundled_application_version': version,
            'start_page': 'overview',
        }, indent=2) + '\n')
        for file in sorted(boot_files.iterdir()):
            os.utime(file, (315532800, 315532800))
            run(tools['mcopy'], '-m', '-i', boot_img, file, '::' + file.name)
        boot_raw_hash = digest(boot_img)
        compress(boot_img, payload / 'boot.img.gz')
        shutil.copyfile(rootfs, payload / 'alpine-rootfs.tar.gz')
        (payload / 'rootfs-kib').write_text(str(root_kib) + '\n')
        init = (source / 'init').read_text()
        for key, value in {'ROOT_HASH': digest(rootfs), 'BOOT_HASH': digest(payload / 'boot.img.gz'),
                           'BOOT_RAW_HASH': boot_raw_hash}.items():
            init = init.replace('@' + key + '@', value)
        if re.search(r'@[A-Z_]+@', init):
            raise ValueError('unexpanded recovery placeholder')
        (work / 'init').write_text(init)
        ram = work / 'ram'
        ram.mkdir()
        lines = ['dir /bin 755 0 0', 'dir /sbin 755 0 0', 'dir /lib 755 0 0',
                 'dir /dev 755 0 0', 'nod /dev/console 600 0 0 c 5 1', 'nod /dev/null 666 0 0 c 1 3',
                 f'file /init {work / "init"} 755 0 0',
                 f'file /sbin/stock-layout {payload / "stock-layout"} 755 0 0',
                 f'file /sbin/stock-oled {work / "stock-oled"} 755 0 0', 'dir /oled 755 0 0']
        lines += [f'file /oled/{image.name} {image} 644 0 0' for image in sorted((work / 'oled').iterdir())]
        # The recovery DTB does not enable XTheadVector under stock OpenSBI.
        # Buildroot's C906 tools can use XTheadVector (mkfs.f2fs SIGILLs while
        # parsing -l). Keep recovery tools and their loader/libraries together
        # from the portable Alpine rootfs that this package already installs.
        with tarfile.open(rootfs, 'r:gz') as root:
            members = {m.name.removeprefix('./'): m for m in root.getmembers()}
            # Alpine's libc name aliases its loader; preserve one musl copy.
            copied = {'/lib/libc.musl-riscv64.so.1'}
            lines.append('slink /lib/libc.musl-riscv64.so.1 ld-musl-riscv64.so.1 777 0 0')
            def copy_elf(name, destination):
                if destination in copied:
                    return
                copied.add(destination)
                if name not in members:
                    raise ValueError(f'root archive lacks recovery file {name}')
                file = ram / Path(destination).name
                with root.extractfile(members[name]) as src, file.open('wb') as dst:
                    shutil.copyfileobj(src, dst)
                run(strip, '--strip-unneeded', file)
                lines.append(f'file {destination} {file} 755 0 0')
                deps = subprocess.check_output([str(readelf), '-d', str(file)], text=True)
                for library in re.findall(r'\(NEEDED\).*?\[(.*?)\]', deps):
                    name = next((d + '/' + library for d in ('lib', 'usr/lib')
                                 if d + '/' + library in members), None)
                    if name is None:
                        raise ValueError(f'missing recovery library {library}')
                    copy_elf(name, '/lib/' + library)
            copy_elf('lib/ld-musl-riscv64.so.1', '/lib/ld-musl-riscv64.so.1')
            copy_elf('bin/busybox', '/busybox')
            copy_elf('usr/sbin/mkfs.f2fs', '/sbin/mkfs.f2fs')
        for applet in ('awk cat chmod cmp cp dd df echo grep gzip losetup mkdir mount mv reboot rm sha256sum sh sleep sync tar touch umount wc') .split():
            lines.append(f'slink /bin/{applet} ../busybox 777 0 0')
        listing = work / 'initramfs.list'
        listing.write_text('\n'.join(lines) + '\n')
        cpio = work / 'initramfs.cpio'
        with cpio.open('wb') as stream:
            run(kernel / 'gen_init_cpio', '-t', '0', listing, stdout=stream)
        run(tools['lz4'], '-q', '-f', '-l', '-12', cpio, work / 'initramfs.cpio.lz4')
        # Stock U-Boot must load the first FIT; gzip avoids relying on its LZ4
        # or Zstd configuration. Linux itself unpacks the LZ4 initramfs.
        compress(images / 'Image', work / 'Image.gz')
        recovery_dtb(images / 'dtb/detect.dtb', work / 'board.dtb', tools['fdtget'], tools['fdtput'])
        its = recovery_its((REPO / 'soc/sg2002/boot/boot.its').read_text())
        (work / 'boot.its').write_text(its)
        run(mkimage, '-f', 'boot.its', 'recovery.sd', cwd=work,
            env={**os.environ, 'SOURCE_DATE_EPOCH': '0'}, stdout=subprocess.DEVNULL)
        shutil.move(work / 'recovery.sd', payload / 'recovery.sd')
        if (payload / 'recovery.sd').stat().st_size >= 16 * 1024 * 1024:
            raise ValueError('recovery FIT does not fit a stock 16 MiB boot partition')
        (payload / 'SHA256SUMS').write_text(''.join(f'{digest(f)}  {f.name}\n' for f in sorted(payload.iterdir())))
        archive = output / (package.name + '.tar.gz')
        partial = archive.with_suffix(archive.suffix + '.partial')
        package_tree(package, partial)
        if partial.stat().st_size > 1024**3:
            raise ValueError('offline package exceeds Sipeed upload limit')
        partial.replace(archive)
        (output / 'SHA256SUMS').write_text(f'{digest(archive)}  {archive.name}\n')
        print(f'{archive}\nrecovery FIT: {(payload / "recovery.sd").stat().st_size} bytes; root: {root_kib} KiB')
    return archive


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-root', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--version', required=True)
    args = parser.parse_args()
    build(args.build_root.resolve(), args.output.resolve(), args.version)


if __name__ == '__main__':
    main()
