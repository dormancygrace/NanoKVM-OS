#!/usr/bin/env python3
"""Shared flags for NanoKVM-owned C/C++ builds, not official Alpine packages.

Kernel ISA retains the already qualified Kbuild profile, including extensions
used by its architecture alternatives. It must not inherit userspace FP/vector
flags. The Go compiler and prebuilt vendor objects are outside this policy.
"""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]
PROFILE_FILE = ROOT / 'platform/cpu-profile.json'
PROFILE = json.loads(PROFILE_FILE.read_text())


def flags(kind='userspace'):
    # build-components.py checks the kinds a component's build asks for against those it fingerprints.
    log = os.environ.get('NANOKVM_PROFILE_KINDS')
    if log:
        with open(log, 'a') as file:
            file.write(kind + '\n')
    if kind not in ('userspace', 'kernel', 'bootloader', 'audio', 'openssl', 'smallcore', 'tpu', 'server', 'torrent', 'webrtc', 'jpeg'):
        raise ValueError('Unknown CPU build profile: ' + kind)
    if kind == 'kernel' and PROFILE.get('kernel_lto', 'none') != 'none':
        raise ValueError('Production GCC kernel requires kernel_lto=none')
    isa_kind = 'userspace' if kind in ('audio', 'openssl', 'smallcore', 'tpu', 'server', 'torrent', 'webrtc', 'jpeg') else kind
    isa = PROFILE[isa_kind + '_isa']
    if kind == 'smallcore':
        # The second C906 (C906L) has no vector unit. OpenSSL keeps
        # xtheadvector for its intrinsic code (ML-KEM); compiler vectorization
        # and vector stringops stay off below.
        isa = '_'.join(part for part in isa.split('_') if part != 'xtheadvector')
    result = [PROFILE.get(kind + '_optimization', PROFILE['optimization']),
              '-march=' + isa,
              '-mtune=' + PROFILE['tune'], '-mabi=' + PROFILE[isa_kind + '_abi']]
    if not PROFILE['fence_tso']:
        result.append('-mno-fence-tso')
    # The C906 performs misaligned loads and stores in hardware (the kernel's
    # boot probe measures them 4.3x faster than byte access). Kbuild adds
    # -mstrict-align for portable kernels; KCFLAGS come last and override it.
    if kind == 'kernel' and not PROFILE.get('kernel_strict_align', True):
        result.append('-mno-strict-align')
    # Kernel functions start on a 64-byte I-cache line. On the C906 (32 KiB
    # 2-way I-cache) this cut L1I misses about 7% and CPU time 3-7% under a
    # fixed kernel-heavy load; 16 and 32 did less, 128 raised jTLB misses.
    # Built-in code takes the same line alignment from the linker script
    # instead (kernel patch 0088, docs/KERNEL-HOT-TEXT.md); modules use this.
    if kind == 'kernel' and PROFILE.get('kernel_function_align'):
        result.append('-falign-functions=%d' % PROFILE['kernel_function_align'])
    # Keep handwritten/vendor RVV assembly; disable compiler autovectorization.
    result += ['-fno-tree-vectorize', '-fno-tree-slp-vectorize']
    if kind == 'openssl':
        # C906 memcpy and HTTPS measurements favor scalar inlining. Tree
        # vectorization flags alone do not control inline memory operations.
        result.append('-mstringop-strategy=scalar')
        # Part of the measured layout of the hot functions
        # (firmware/crypto/openssl-c906/README.md, "Function order").
        result += ['-falign-functions=4', '-falign-jumps=4', '-falign-loops=4', '-falign-labels=4']
    return result


def validate_flags(actual, kind='userspace'):
    """Reject conflicting CPU/optimization options before writing metadata."""
    expected = flags(kind)
    for prefix in ('-O', '-march=', '-mtune=', '-mabi='):
        selected = [f for f in actual if f.startswith(prefix)]
        required = [f for f in expected if f.startswith(prefix)]
        if not selected or any(f not in required for f in selected):
            raise ValueError(f'{kind}: conflicting or missing {prefix} option: {selected}')
    for option in expected:
        if option not in actual:
            raise ValueError(f'{kind}: missing {option}')
    forbidden = {'-mfence-tso'}
    if kind == 'openssl':
        forbidden |= {'-mstringop-strategy=' + value for value in ('auto', 'vector', 'libcall')}
    if '-mno-strict-align' in expected:
        forbidden.add('-mstrict-align')
    forbidden |= {'-ftree-vectorize', '-ftree-loop-vectorize', '-ftree-slp-vectorize'}
    if any(f.startswith('-flto') for f in actual):
        raise ValueError(f'{kind}: LTO is outside the GCC production profile')
    if forbidden.intersection(actual):
        raise ValueError(f'{kind}: contradictory compiler options')


def profile_use(archive, unpacked, source):
    """Unpack an execution profile archive (pgo/README.md) into UNPACKED; return the -fprofile-use flags.

    The archive names each counter file by its object's path in the source tree. The flags carry no absolute path:
    OpenSSL embeds its compiler flags in libcrypto, and cpu-profile.json records them, so both must come out the same
    from any build directory. Without -fprofile-prefix-path GCC looks for a counter file under the object's absolute
    path ('/' as '#'), so each file is renamed to that name here and found through a directory relative to SOURCE,
    where the compiler runs. -fprofile-use turns loop vectorization back on (-fno-tree-vectorize does not count for
    it); compiler vectorization stays off.
    """
    unpacked = Path(unpacked)
    unpacked.mkdir()
    with tarfile.open(archive) as tar:
        tar.extractall(unpacked, filter='data')
    prefix = str(Path(source).resolve()).replace('/', '#') + '#'
    for counters in list(unpacked.iterdir()):
        counters.rename(unpacked / (prefix + counters.name))
    return ['-fprofile-use', '-fprofile-dir=' + os.path.relpath(unpacked.resolve(), Path(source).resolve()),
            '-fno-tree-loop-vectorize']


def record(output, compiler, kind='userspace', effective_flags=None):
    """Record the actual flag list supplied by the caller and compiler identity."""
    actual = list(effective_flags if effective_flags is not None else flags(kind))
    validate_flags(actual, kind)
    path = Path(output)
    path.parent.mkdir(parents=True, exist_ok=True)
    data = {
        'schema': 1, 'profile': PROFILE['name'], 'kind': kind,
        'compiler_family': 'gcc', 'lto': 'none',
        'compiler_version': subprocess.check_output([str(compiler), '-dumpfullversion'], text=True).strip(),
        'compiler_target': subprocess.check_output([str(compiler), '-dumpmachine'], text=True).strip(),
        'flags': actual,
        'scope': 'NanoKVM-built source objects; excludes stock Alpine and prebuilt vendor objects'
    }
    path.write_text(json.dumps(data, indent=2) + '\n')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('kind', nargs='?', choices=('userspace', 'kernel', 'bootloader', 'audio', 'openssl', 'smallcore', 'tpu', 'server', 'torrent', 'webrtc', 'jpeg'))
    p.add_argument('--name', action='store_true', help='print the profile name, which the records carry')
    p.add_argument('--record', type=Path)
    p.add_argument('--compiler')
    args = p.parse_args()
    if args.name:
        print(PROFILE['name'])
        return
    if not args.kind:
        p.error('a kind is required')
    if args.record:
        if not args.compiler:
            p.error('--record requires --compiler')
        record(args.record, args.compiler, args.kind)
    else:
        print(shlex.join(flags(args.kind)))


if __name__ == '__main__':
    main()
