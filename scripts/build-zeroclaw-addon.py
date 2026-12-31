#!/usr/bin/env python3
"""Build the optional ZeroClaw APK (nanokvm-zeroclaw) from ZeroClaw's release.

Cross-compiles ZeroClaw's agent with only the features the recipe names (the
agent runtime and the Agent Client Protocol server on standard input and
output) for the musl of a chip. The Rust code generation, release profile (at
opt-level "s" here), toolchain and musl linking are those of the RustDesk add-on
(addons/rustdesk: Cargo.toml and rust-toolchain.toml; scripts/addon_llvm.py); the C code of its crates (SQLite, ring) gets
the flags of the chip's OpenSSL, as ZeroTier. The upstream archive is pinned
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

import addon_llvm
import addon_packages
import rust_profile_rename

ROOT = Path(__file__).resolve().parents[1]
PKG = ROOT / 'firmware/alpine/packages/nanokvm-zeroclaw'
NAME = 'nanokvm-zeroclaw'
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
    parser.add_argument('--chip', choices=tuple(addon_llvm.CHIPS), default='sg2002')
    parser.add_argument('--apk', type=Path,
                        help='host apk-tools 3 with mkpkg, run as root or under fakeroot (dynamically linked); '
                        'not needed with --pgo generate')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--archive', type=Path, help='the upstream archive, instead of downloading it')
    parser.add_argument('--package-revision', type=int, help='package revision; defaults to the recipe')
    parser.add_argument('--source-url', help='public URL of the Git tree this package revision is built from')
    parser.add_argument('--pgo', choices=('use', 'generate', 'none'),
                        help='use: optimize with the profile recorded for the chip (the default when the repository '
                             'has one); generate: only build the instrumented program that '
                             'records one (README.md next to the recipe); none: without a profile')
    parser.add_argument('--pgo-profile', type=Path,
                        help='with --pgo use: another recording (.proftext.xz), a candidate to measure (pgo/README.md)')
    parser.add_argument('--opt-level', choices=('s', 'z', '1', '2', '3'),
                        help='the opt-level, for measuring another one (pgo/README.md, "The optimization level")')
    args = parser.parse_args()
    if args.pgo != 'generate' and not args.apk:
        parser.error('--apk is needed to make the package')
    if args.source_url and not args.source_url.startswith('https://'):
        parser.error('--source-url must be an HTTPS URL')
    if args.package_revision is not None and args.package_revision < 0:
        parser.error('--package-revision must be nonnegative')

    version, revision, features, archive_name, digest, depends = recipe()
    apk = args.apk.resolve() if args.apk else None
    # Before the build: under fakeroot, a static apk-tools would record the
    # build account as the owner of every file.
    if apk and os.environ.get('FAKEROOTKEY') and static_elf(apk):
        parser.error(f'{apk} is statically linked, so fakeroot cannot give it root:root files; '
                     'run apk as root (the workflow runs it in a container) or use a dynamically linked apk-tools')
    if args.package_revision is not None:
        revision = str(args.package_revision)
    package_version = f'{version}-r{revision}'
    url = f'https://github.com/zeroclaw-labs/zeroclaw/archive/refs/tags/v{version}.tar.gz'

    # Clang with LLD and the musl of the LLVM build, for the C code of crates and the link (scripts/addon_llvm.py;
    # LLVM_ROOT, C906_ROOT, NANOKVM_LLVM_SDK in the environment).
    toolchain = addon_llvm.tools(ROOT / f'work/zeroclaw-llvm-{args.chip}', chip=args.chip)
    linker, ar, target = toolchain.cc, toolchain.ar, toolchain.rust_target
    recorded = toolchain.profile('zeroclaw', PKG / 'zeroclaw.proftext.xz')
    if args.pgo is None:
        args.pgo = 'use' if args.pgo_profile or recorded else 'none'
    if args.pgo == 'use' and not (args.pgo_profile or recorded):
        parser.error(f'no profile is recorded for {args.chip}: give --pgo-profile')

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
    rust_flags = toolchain.rust_flags
    # Its release profile too (fat LTO, one codegen unit), at opt-level "s"
    # with the execution profile: measured against 2 and 3, each with a
    # profile recorded at its level (pgo/README.md, "The optimization
    # level"), it keeps 0.5-1.3 MB less resident (the code: 12.2 MB against
    # 12.9-13.4) for 2-4 % more CPU in screenshot and text turns; the agent
    # mostly waits for its provider. (Without a profile, "z" took about 30 %
    # more CPU than 2, so a build without one keeps RustDesk's 2.)
    # ZeroClaw's other settings (panic = "abort") stay.
    rustdesk_profile = tomllib.loads((RUSTDESK / 'Cargo.toml').read_text())['profile']['release']
    level = args.opt_level or (rustdesk_profile['opt-level'] if args.pgo == 'none' else 's')
    rustdesk_profile['opt-level'] = int(level) if str(level).isdigit() else level
    profile = dict(tomllib.loads((tree / 'Cargo.toml').read_text())['profile']['release'], **rustdesk_profile)
    env = {k: v for k, v in os.environ.items()
           if k not in ('RUSTFLAGS', 'CARGO_ENCODED_RUSTFLAGS', 'CFLAGS', 'CXXFLAGS', 'RUSTUP_TOOLCHAIN')}
    env['RUSTUP_TOOLCHAIN'] = channel
    # Cargo runs in the extracted tree. Resolve a relative home once for Cargo and the profile.
    cargo_home = os.path.abspath(env.get('CARGO_HOME') or Path.home() / '.cargo')
    env['CARGO_HOME'] = cargo_home
    # The linker's musl (link-self-contained=no) needs Rust's libunwind.a in a
    # directory of its own, so rustup's older libc.a stays out of the search path.
    sysroot = Path(subprocess.check_output(['rustc', '--print', 'sysroot'], env=env, text=True).strip())
    unwind = root / 'rust-unwind'
    unwind.mkdir()
    shutil.copyfile(sysroot / 'lib/rustlib' / target / 'lib/self-contained/libunwind.a', unwind / 'libunwind.a')
    cflags = toolchain.cflags + ['-g0']
    target_env = target.replace('-', '_')
    # Profile-guided optimization of the Rust code: what ran in the recorded
    # sessions is optimized for speed, the rest for size. Against opt-level 2
    # alone an agent session needs about 14 MB less memory at its peak and
    # 12 % less user CPU; the program is 4 MB smaller.
    # The counters name a function by its v0 symbol, which hashes its crate's
    # version and those of the crates it depends on: after an update of one
    # crate, the functions of the build without counts that the profile has
    # under their old names get them renamed (scripts/rust_profile_rename.py),
    # and the build runs again with the renamed profile. Cargo builds registry
    # crates with --cap-lints allow, which silences LLVM's warnings of those
    # functions too: a wrapper caps their lints at warn.
    pgo_input = args.pgo_profile.resolve() if args.pgo_profile else recorded
    pgo_record = None
    if args.pgo != 'use':
        target_dir = ROOT / f'work/zeroclaw-target-pgo-{args.pgo}'
    else:
        host = re.search(r'^host: (\S+)$', subprocess.check_output(['rustc', '-vV'], env=env, text=True), re.M).group(1)
        llvm_bin = sysroot / 'lib/rustlib' / host / 'bin'
        profdata = llvm_bin / 'llvm-profdata'
        if not profdata.exists():
            raise SystemExit(f'{profdata} is missing: rustup component add llvm-tools --toolchain {channel}')
        if not rust_profile_rename.available():
            raise SystemExit("c++filt (GNU binutils) is missing: it demangles the profile's Rust symbols")
        with lzma.open(pgo_input, 'rt') as packed:
            text = packed.read()
        used_profile = pgo_input.read_bytes()
        pgo_record = {'profile': str(pgo_input.relative_to(ROOT)) if pgo_input.is_relative_to(ROOT) else str(pgo_input),
                      'input_sha256': hashlib.sha256(used_profile).hexdigest(),
                      'sha256': hashlib.sha256(used_profile).hexdigest(),
                      'functions': text.count('\n# Func Hash:\n')}
        wrapper = root / 'rustc-cap-lints-warn'
        wrapper.write_text('#!/bin/sh\n'
                           "# cargo's --cap-lints allow silences LLVM's profile warnings: warn instead\n"
                           'prev=\n'
                           'for a; do\n'
                           '    shift\n'
                           '    [ "$prev" = --cap-lints ] && [ "$a" = allow ] && a=warn\n'
                           '    set -- "$@" "$a"\n'
                           '    prev=$a\n'
                           'done\n'
                           'exec "$@"\n')
        wrapper.chmod(0o755)
        env['RUSTC_WRAPPER'] = str(wrapper)
        target_dir = ROOT / 'work/zeroclaw-target'

    def pgo_flags(name, profile_text=None):
        if args.pgo == 'none':
            return []
        if args.pgo == 'generate':
            return ['-C', f'profile-generate={PGO_DIR}']
        # ring's static C functions include the Cargo registry path. Localize only the compiler
        # input so a renamed profile saved for the repository keeps its original paths.
        profile_text = re.sub(r'^/\S+/registry/src/(?=[^/\s]+/\S+;)', lambda _: f'{cargo_home}/registry/src/',
                              profile_text, flags=re.M)
        (root / f'{name}.proftext').write_text(profile_text)
        subprocess.run([str(profdata), 'merge', '-o', str(root / f'{name}.profdata'), str(root / f'{name}.proftext')],
                       check=True)
        return ['-C', f'profile-use={root / (name + ".profdata")}', '-C', 'llvm-args=-pgo-warn-missing-function']

    env.update({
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
    log_path = work / 'build.log'
    messages_path = root / 'cargo-messages.json'
    with log_path.open('w') as log:
        # Every platform's crates: the offline build also needs the host's (build scripts, proc macros).
        fetched = subprocess.run(['cargo', 'fetch', '--locked'], cwd=tree, env=env,
                                 stdout=log, stderr=subprocess.STDOUT)
    if fetched.returncode != 0:
        report_cargo_failure(log_path, messages_path)
        sys.exit(1)

    def cargo_build(flags):
        """The build with these PGO flags; Cargo's log (the compiler's warnings rendered in it)."""
        # The target variable replaces .cargo/config.toml's flags for the
        # target; ZeroClaw's has none for it, and none for the host.
        env['CARGO_TARGET_' + target_env.upper() + '_RUSTFLAGS'] = ' '.join(
            rust_flags + ['-C', f'link-arg=-L{unwind}'] + flags)
        with log_path.open('w') as log, messages_path.open('w') as messages:
            # No colors: the log is parsed (CARGO_TERM_COLOR may say always).
            built = subprocess.run(['cargo', 'build', '--color', 'never', '--locked', '--offline', '--release', '--target', target,
                                    '--no-default-features', '--features', features, '--bin', 'zeroclaw',
                                    '--message-format=json-render-diagnostics'],
                                   cwd=tree, env=env, stdout=messages, stderr=log)
        if built.returncode != 0:
            report_cargo_failure(log_path, messages_path)
            sys.exit(1)
        return log_path.read_text(errors='replace')

    def built_rlibs():
        """The rlibs of the build just made (cargo's compiler-artifact messages) and the standard library's."""
        rlibs = [name for line in messages_path.read_text().splitlines() if line.startswith('{')
                 for name in json.loads(line).get('filenames') or [] if name.endswith('.rlib')]
        return rlibs + [str(f) for f in (sysroot / 'lib/rustlib' / target / 'lib').glob('*.rlib')]

    if args.pgo != 'use':
        cargo_build(pgo_flags('zeroclaw'))
    else:
        log_text = cargo_build(pgo_flags('zeroclaw', text))
        missing = rust_profile_rename.missing_functions(log_text)
        pgo_record['functions_without_counts_before_renaming'] = len(missing)
        if missing:
            renamed_text, stats = rust_profile_rename.rename(text, missing,
                                                             rust_profile_rename.build_ids(built_rlibs(), llvm_bin))
            pgo_record['records_renamed'] = stats['renamed']
            pgo_record['call_targets_renamed'] = stats['call_targets_renamed']
            print(f'PGO: {len(missing)} functions of this build without counts; {stats["renamed"]} records renamed '
                  f'for them ({stats["call_targets_renamed"]} indirect-call targets), {stats["ambiguous"]} left out '
                  'with more than one match')
            if stats['renamed']:
                used_profile = lzma.compress(renamed_text.encode(), preset=9)
                renamed = work / 'zeroclaw.renamed.proftext.xz'
                renamed.write_bytes(used_profile)
                pgo_record['sha256'] = hashlib.sha256(used_profile).hexdigest()
                print(f'renamed profile: {renamed} (commit it in the place of {pgo_input} to build once)')
                shutil.copyfile(log_path, work / 'build-before-renaming.log')
                log_text = cargo_build(pgo_flags('zeroclaw-renamed', renamed_text))
        pgo_record['functions_without_counts'] = len(rust_profile_rename.missing_functions(log_text))
        pgo_record['functions_changed'] = log_text.count('function control flow change detected')
        print(f'PGO: {pgo_record["functions"]} functions in the profile, {pgo_record["functions_without_counts"]} '
              f'of this build without counts, {pgo_record["functions_changed"]} changed since the recording')
        # A function whose control flow changed since the recording loses its counters too.
        if pgo_record['functions_without_counts'] + pgo_record['functions_changed'] > pgo_record['functions'] // 10:
            raise SystemExit(f'{pgo_input} does not fit this build (compiler, crates or ZeroClaw changed): record it '
                             f'again (firmware/alpine/packages/nanokvm-zeroclaw/README.md); log: {log_path}')
    binary = target_dir / target / 'release/zeroclaw'
    if args.pgo == 'generate':
        shutil.copyfile(binary, output / 'zeroclaw-pgo-generate')
        (output / 'zeroclaw-pgo-generate').chmod(0o755)
        print(output / 'zeroclaw-pgo-generate')
        return
    image = binary.read_bytes()
    toolchain.check_static(binary, image)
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
    toolchain.record(root / 'cpu-profile.json', cflags)
    install(root / 'cpu-profile.json', f'{meta}/cpu-profile.json')
    source = {
        'upstream': url, 'upstream_sha512': digest, 'upstream_version': version,
        'modifications': 'none', 'features': features.split(','),
        'build': f'cargo build --locked --release --no-default-features --features {features} --bin zeroclaw',
        'cargo_profile': profile,
        'rustflags': rust_flags,
        # The profile this build read (a candidate, --pgo-profile, or the committed one), and after a renaming
        # the renamed one it was built with (sha256). Null: built without one.
        'execution_profile': pgo_record,
        'rustc': subprocess.check_output(['rustc', '-vV'], env=env, text=True),
        'libc': "the linker's musl (link-self-contained=no)",
        'packaging': args.source_url or 'local build', 'package_version': package_version,
        'binary_sha256': hashlib.sha256(image).hexdigest(),
    }
    (root / 'source.json').write_text(json.dumps(source, indent=2) + '\n')
    install(root / 'source.json', f'{meta}/source.json')

    command = [str(apk), 'mkpkg', '--files', str(payload), '--output', str(apkfile)]
    for value in [f'name:{NAME}', f'version:{package_version}',
                  'arch:' + addon_packages.ARCHES[addon_llvm.CHIPS[args.chip]], 'license:Apache-2.0 OR MIT',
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
