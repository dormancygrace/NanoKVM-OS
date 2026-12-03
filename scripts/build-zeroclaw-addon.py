#!/usr/bin/env python3
"""Build the optional ZeroClaw APK (nanokvm-zeroclaw) from ZeroClaw's release.

Cross-compiles ZeroClaw's agent with only the features the recipe names (the
agent runtime and the Agent Client Protocol server on standard input and
output) for riscv64 musl. The Rust code generation, release profile (at
opt-level "s" here), toolchain and musl linking are those of the RustDesk add-on
(addons/rustdesk: Cargo.toml, .cargo/config.toml and rust-toolchain.toml); the C code of its crates (SQLite, ring) gets the
'openssl' flags of the CPU profile, as ZeroTier. The upstream archive is pinned
by the checksum in firmware/alpine/packages/nanokvm-zeroclaw/APKBUILD.
The APK must record root:root for every file: the script reads that back with
apk adbdump and discards a package that does not.
No device access, package installation, signing, publication or image changes.
"""
import argparse
import atexit
import hashlib
import json
import lzma
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import tomllib
import urllib.request

from nanokvm_cpu_profile import flags, record

ROOT = Path(__file__).resolve().parents[1]
PKG = ROOT / 'firmware/alpine/packages/nanokvm-zeroclaw'
NAME = 'nanokvm-zeroclaw'
TARGET = 'riscv64gc-unknown-linux-musl'
# Where the instrumented program (--pgo generate) writes its counters on the device.
PGO_DIR = '/var/tmp/nanokvm-zeroclaw-pgo'
RUSTDESK = ROOT / 'addons/rustdesk'

# Code that only the gateway, its web dashboard or its pairing brings in. The
# package is the agent on standard input and output; a feature that pulls any
# of these in fails the build.
EXCLUDED_MARKERS = (b'zeroclaw_gateway', b'/api/pair', b'axum')
# The protocol the NanoKVM server speaks to it.
REQUIRED_MARKERS = (b'session/prompt', b'session/request_permission')


def recipe():
    text = (PKG / 'APKBUILD').read_text()
    value = lambda key: re.search(r'^' + key + r'=(\S+)$', text, re.M).group(1)
    version = value('pkgver')
    features = value('_features').strip('"')
    archive = f'zeroclaw-{version}.tar.gz'
    sums = dict(reversed(line.split()) for line in
                re.search(r'^sha512sums="(.*?)"', text, re.M | re.S).group(1).split('\n') if line.strip())
    depends = re.search(r'^depends="([^"]*)"', text, re.M).group(1)
    return version, value('pkgrel'), features, archive, sums[archive], depends


def fetch(url, digest, path):
    if not path.exists():
        part = path.with_suffix('.part')
        with urllib.request.urlopen(url, timeout=300) as response, part.open('wb') as out:
            shutil.copyfileobj(response, out)
        part.rename(path)
    actual = hashlib.sha512(path.read_bytes()).hexdigest()
    if actual != digest:
        raise SystemExit(f'{path}: sha512 {actual} does not match the recipe')


def static_elf(path):
    """Whether path is an ELF program without an interpreter (statically
    linked): fakeroot cannot change the owners such a program sees."""
    with open(path, 'rb') as f:
        head = f.read(64)
        if head[:4] != b'\x7fELF' or head[4] != 2 or head[5] != 1:
            return False  # A script (as the workflow's wrapper) or not ELF64 LE.
        phoff = int.from_bytes(head[32:40], 'little')
        phentsize = int.from_bytes(head[54:56], 'little')
        phnum = int.from_bytes(head[56:58], 'little')
        f.seek(phoff)
        table = f.read(phentsize * phnum)
    return not any(int.from_bytes(table[i:i + 4], 'little') == 3  # PT_INTERP
                   for i in range(0, len(table), phentsize))


def owners(dump):
    """The user and group names of every ACL in an `apk adbdump`."""
    return re.findall(r'^\s+(?:user|group): (.*)$', dump, re.M)


def profile_coverage(proftext, messages):
    """The share of the crates the profile names whose code this build compiled.

    A v0-mangled Rust symbol names its crate as Cs<disambiguator>_<length><name>; the disambiguator hashes the
    crate's version, source and Cargo profile, so a crate built another way has other names and no counts. The
    crates of this build are its rlibs (cargo's compiler-artifact messages); their symbols carry the same
    tokens."""
    text = proftext.encode()
    wanted = {text[m.start():m.end() + int(m[1])] for m in re.finditer(rb'Cs[0-9A-Za-z]+_([0-9]+)', text)}
    if not wanted:
        return 0.0
    found = set()
    for line in messages.read_text().splitlines():
        message = json.loads(line)
        if message.get('reason') != 'compiler-artifact':
            continue
        for name in message.get('filenames', []):
            if name.endswith('.rlib'):
                data = Path(name).read_bytes()
                found |= {token for token in wanted - found if token in data}
    return len(found) / len(wanted)


def report_cargo_failure(log, messages):
    """Cargo's errors on standard error, for the job log: the compiler's rendered messages and the end of
    Cargo's own output (build scripts, the linker)."""
    print('::error::cargo failed; its errors follow', file=sys.stderr)
    if messages.exists():
        for line in messages.read_text(errors='replace').splitlines():
            try:
                msg = json.loads(line)
            except ValueError:
                continue
            if msg.get('reason') == 'compiler-message' and msg.get('message', {}).get('level') in ('error', 'error: internal compiler error'):
                print(msg['message'].get('rendered', ''), file=sys.stderr)
    if log.exists():
        print('--- end of Cargo output:', file=sys.stderr)
        print('\n'.join(log.read_text(errors='replace').splitlines()[-80:]), file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--linker', type=Path, required=True, help='riscv64 musl GCC (its ar is used too)')
    parser.add_argument('--apk', type=Path, required=True,
                        help='host apk-tools 3 with mkpkg, run as root or under fakeroot (dynamically linked)')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--archive', type=Path, help='the upstream archive, instead of downloading it')
    parser.add_argument('--package-revision', type=int, help='package revision; defaults to the recipe')
    parser.add_argument('--source-url', help='public URL of the Git tree this package revision is built from')
    parser.add_argument('--pgo', choices=('use', 'generate'), default='use',
                        help='use: optimize with the recorded profile (the package); generate: only build the '
                             'instrumented program that records one (README.md next to the recipe)')
    parser.add_argument('--pgo-profile', type=Path,
                        help='with --pgo use: another recording (.proftext.xz), a candidate to measure (pgo/README.md)')
    parser.add_argument('--opt-level', default='s', choices=('s', 'z', '1', '2', '3'),
                        help='the opt-level, for measuring another one (pgo/README.md, "The optimization level")')
    args = parser.parse_args()
    if args.source_url and not args.source_url.startswith('https://'):
        parser.error('--source-url must be an HTTPS URL')
    if args.package_revision is not None and args.package_revision < 0:
        parser.error('--package-revision must be nonnegative')

    version, revision, features, archive_name, digest, depends = recipe()
    apk = args.apk.resolve()
    # Before the build: under fakeroot, a static apk-tools would record the
    # build account as the owner of every file.
    if os.environ.get('FAKEROOTKEY') and static_elf(apk):
        parser.error(f'{apk} is statically linked, so fakeroot cannot give it root:root files; '
                     'run apk as root (the workflow runs it in a container) or use a dynamically linked apk-tools')
    if args.package_revision is not None:
        revision = str(args.package_revision)
    package_version = f'{version}-r{revision}'
    url = f'https://github.com/zeroclaw-labs/zeroclaw/archive/refs/tags/v{version}.tar.gz'

    # Not resolved: a Buildroot compiler is a symlink to its wrapper.
    linker = args.linker.absolute()
    if not str(linker).endswith('gcc'):
        parser.error('--linker must name a ...-gcc')
    ar = str(linker)[:-len('gcc')] + 'ar'

    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    apkfile = output / f'{NAME}-{package_version}.apk'
    if apkfile.exists():
        raise SystemExit(f'refusing to overwrite artifact: {apkfile}')

    work = ROOT / 'work/zeroclaw-dist'
    work.mkdir(parents=True, exist_ok=True)
    archive = args.archive.resolve() if args.archive else work / archive_name
    fetch(url, digest, archive)

    # A fresh root isolates the source from earlier builds; removed at exit.
    staging = tempfile.TemporaryDirectory(prefix=f'build-{package_version}-', dir=work)
    atexit.register(staging.cleanup)
    root = Path(staging.name)
    with tarfile.open(archive) as tar:
        tar.extractall(root, filter='data')
    tree = root / f'zeroclaw-{version}'
    if not (tree / 'Cargo.lock').exists():
        raise SystemExit(f'{archive}: not a ZeroClaw {version} source tree')
    # Crates from crates.io only: a git dependency has no checksum in Cargo.lock.
    if 'source = "git+' in (tree / 'Cargo.lock').read_text():
        raise SystemExit(f'{archive}: Cargo.lock has git dependencies')

    # The RustDesk add-on's compiler and code generation: one place for both.
    channel = tomllib.loads((RUSTDESK / 'rust-toolchain.toml').read_text())['toolchain']['channel']
    rust_flags = tomllib.loads((RUSTDESK / '.cargo/config.toml').read_text())['target'][TARGET]['rustflags']
    # Its release profile too (fat LTO, one codegen unit), at opt-level "s"
    # with the execution profile: measured against 2 and 3, each with a
    # profile recorded at its level (pgo/README.md, "The optimization
    # level"), it keeps 0.5-1.3 MB less resident (the code: 12.2 MB against
    # 12.9-13.4) for 2-4 % more CPU in screenshot and text turns; the agent
    # mostly waits for its provider. (Without a profile, "z" took about 30 %
    # more CPU than 2.) ZeroClaw's other settings (panic = "abort") stay.
    level = int(args.opt_level) if args.opt_level.isdigit() else args.opt_level
    rustdesk_profile = dict(tomllib.loads((RUSTDESK / 'Cargo.toml').read_text())['profile']['release'], **{'opt-level': level})
    profile = dict(tomllib.loads((tree / 'Cargo.toml').read_text())['profile']['release'], **rustdesk_profile)
    env = {k: v for k, v in os.environ.items()
           if k not in ('RUSTFLAGS', 'CARGO_ENCODED_RUSTFLAGS', 'CFLAGS', 'CXXFLAGS', 'RUSTUP_TOOLCHAIN')}
    env['RUSTUP_TOOLCHAIN'] = channel
    # The linker's musl (link-self-contained=no) needs Rust's libunwind.a in a
    # directory of its own, so rustup's older libc.a stays out of the search path.
    sysroot = Path(subprocess.check_output(['rustc', '--print', 'sysroot'], env=env, text=True).strip())
    unwind = root / 'rust-unwind'
    unwind.mkdir()
    shutil.copyfile(sysroot / 'lib/rustlib' / TARGET / 'lib/self-contained/libunwind.a', unwind / 'libunwind.a')
    cflags = flags('openssl') + ['-g0']
    target_env = TARGET.replace('-', '_')
    # Profile-guided optimization of the Rust code: what ran in the recorded
    # sessions is optimized for speed, the rest for size. Against opt-level 2
    # alone an agent session needs about 14 MB less memory at its peak and
    # 12 % less user CPU; the program is 4 MB smaller.
    if args.pgo == 'generate':
        pgo_flags = ['-C', f'profile-generate={PGO_DIR}']
        target_dir = ROOT / 'work/zeroclaw-target-pgo-generate'
    else:
        host = re.search(r'^host: (\S+)$', subprocess.check_output(['rustc', '-vV'], env=env, text=True), re.M).group(1)
        profdata = sysroot / 'lib/rustlib' / host / 'bin/llvm-profdata'
        if not profdata.exists():
            raise SystemExit(f'{profdata} is missing: rustup component add llvm-tools --toolchain {channel}')
        text = root / 'zeroclaw.proftext'
        with lzma.open(args.pgo_profile.resolve() if args.pgo_profile else PKG / 'zeroclaw.proftext.xz') as packed:
            text.write_bytes(packed.read())
        subprocess.run([str(profdata), 'merge', '-o', str(root / 'zeroclaw.profdata'), str(text)], check=True)
        pgo_flags = ['-C', f'profile-use={root / "zeroclaw.profdata"}']
        target_dir = ROOT / 'work/zeroclaw-target'
    env.update({
        # The target variable replaces .cargo/config.toml's flags for the
        # target; ZeroClaw's has none for it, and none for the host.
        'CARGO_TARGET_' + target_env.upper() + '_RUSTFLAGS': ' '.join(rust_flags + ['-C', f'link-arg=-L{unwind}'] + pgo_flags),
        'CARGO_TARGET_' + target_env.upper() + '_LINKER': str(linker),
        'CC_' + target_env: str(linker), 'AR_' + target_env: ar,
        'CFLAGS_' + target_env: ' '.join(cflags),
        'CARGO_TARGET_DIR': str(target_dir),
        # The archive has no .git; without this, ZeroClaw would describe the
        # repository the build runs in.
        'ZEROCLAW_BUILD_ID': f'v{version}',
    })
    for key, value in rustdesk_profile.items():
        env['CARGO_PROFILE_RELEASE_' + key.upper().replace('-', '_')] = str(value).lower() if isinstance(value, bool) else str(value)
    with (work / 'build.log').open('w') as log, (root / 'cargo-messages.json').open('w') as messages:
        # Every platform's crates: the offline build also needs the host's (build scripts, proc macros).
        fetched = subprocess.run(['cargo', 'fetch', '--locked'], cwd=tree, env=env,
                               stdout=log, stderr=subprocess.STDOUT)
        built = None
        if fetched.returncode == 0:
            built = subprocess.run(['cargo', 'build', '--locked', '--offline', '--release', '--target', TARGET,
                                    '--no-default-features', '--features', features, '--bin', 'zeroclaw',
                                    '--message-format=json-render-diagnostics'],
                                   cwd=tree, env=env, stdout=messages, stderr=log)
    if fetched.returncode != 0 or built.returncode != 0:
        report_cargo_failure(work / 'build.log', root / 'cargo-messages.json')
        sys.exit(1)
    binary = target_dir / TARGET / 'release/zeroclaw'
    if args.pgo == 'generate':
        shutil.copyfile(binary, output / 'zeroclaw-pgo-generate')
        (output / 'zeroclaw-pgo-generate').chmod(0o755)
        print(output / 'zeroclaw-pgo-generate')
        return
    coverage = profile_coverage(text.read_text(), root / 'cargo-messages.json')
    print(f'PGO: {coverage:.0%} of the crates the profile names are in this build')
    if coverage < 0.9:
        # A function of a crate that differs has no counts: compiled as without the profile.
        print(f'::warning::The ZeroClaw PGO profile matches {coverage:.0%} of its crates; record it again '
              '(firmware/alpine/packages/nanokvm-zeroclaw/README.md)')
    image = binary.read_bytes()
    # musl 1.2.6 rounds the new thread's stack down to 16 bytes before __clone
    # stores fn and arg (addons/rustdesk/.cargo/config.toml); refuse an older musl.
    sites = [m.start() for m in re.finditer(re.escape(bytes.fromhex('c11588e194e5')), image)]
    if not sites or any(image[i - 2:i] != bytes.fromhex('c199') for i in sites):
        raise SystemExit(f'{binary}: __clone does not align the thread stack (musl older than 1.2.6 linked)')
    for marker in EXCLUDED_MARKERS:
        if marker in image:
            raise SystemExit(f'{binary}: contains {marker.decode()}: more than the agent and ACP was built in')
    for marker in REQUIRED_MARKERS:
        if marker not in image:
            raise SystemExit(f'{binary}: no {marker.decode()}: not the ACP agent')

    payload = root / 'payload'

    def install(src, dest, mode=0o644):
        path = payload / dest
        path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, path)
        path.chmod(mode)

    install(binary, 'usr/bin/zeroclaw', 0o755)
    meta = f'usr/share/{NAME}'
    record(root / 'cpu-profile.json', linker, 'openssl', cflags)
    install(root / 'cpu-profile.json', f'{meta}/cpu-profile.json')
    source = {
        'upstream': url, 'upstream_sha512': digest, 'upstream_version': version,
        'modifications': 'none', 'features': features.split(','),
        'build': f'cargo build --locked --release --no-default-features --features {features} --bin zeroclaw',
        'cargo_profile': profile,
        'rustflags': rust_flags,
        # The profile this build read: a candidate (--pgo-profile) or the committed one.
        'pgo_profile_sha256': hashlib.sha256((args.pgo_profile.resolve() if args.pgo_profile else PKG / 'zeroclaw.proftext.xz').read_bytes()).hexdigest(),
        'pgo_crate_coverage': round(coverage, 3),
        'rustc': subprocess.check_output(['rustc', '-vV'], env=env, text=True),
        'libc': "the linker's musl (link-self-contained=no); __clone stack alignment checked",
        'packaging': args.source_url or 'local build', 'package_version': package_version,
        'binary_sha256': hashlib.sha256(image).hexdigest(),
    }
    (root / 'source.json').write_text(json.dumps(source, indent=2) + '\n')
    install(root / 'source.json', f'{meta}/source.json')

    command = [str(apk), 'mkpkg', '--files', str(payload), '--output', str(apkfile)]
    for value in [f'name:{NAME}', f'version:{package_version}', 'arch:riscv64', 'license:Apache-2.0 OR MIT',
                  'description:ZeroClaw AI agent for NanoKVM OS', 'depends:' + depends,
                  'url:https://github.com/zeroclaw-labs/zeroclaw']:
        command += ['--info', value]
    # mkpkg preserves filesystem ownership. Never ship a developer's UID:
    # run under fakeroot, or as root.
    for path in [payload, *payload.rglob('*')]:
        stat = path.lstat()
        if stat.st_uid != 0 or stat.st_gid != 0:
            try:
                os.lchown(path, 0, 0)
            except PermissionError:
                raise SystemExit('Payload is ready. Run this script with fakeroot for root:root APK ownership.')
    subprocess.run(command, check=True)
    # What apk recorded, not what this process sees: fakeroot's owners reach
    # only the programs it can intercept.
    try:
        dump = subprocess.run([str(apk), '--allow-untrusted', 'adbdump', str(apkfile)],
                              check=True, capture_output=True, text=True).stdout
        found = owners(dump)
        entries = 1 + sum(1 for _ in payload.rglob('*'))
        if len(found) != 2 * entries or set(found) != {'root'}:
            raise SystemExit(f'{apkfile}: {len(found)} owner records for {entries} entries, '
                             f'owners {sorted(set(found))}, not root:root; discarded')
    except BaseException:
        apkfile.unlink(missing_ok=True)
        raise
    print(apkfile)


if __name__ == '__main__':
    main()
