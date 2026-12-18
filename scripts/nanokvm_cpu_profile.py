#!/usr/bin/env python3
"""Shared flags for NanoKVM-owned C/C++ builds, not official Alpine packages.

Kernel ISA retains the already qualified Kbuild profile, including extensions
used by its architecture alternatives. It must not inherit userspace FP/vector
flags. The Go compiler and prebuilt vendor objects are outside this policy.

The flags are written in GCC's spelling; the LLVM build translates them
(soc/sg2002/llvm/base llvm_flags, soc/sg2002/llvm/nanokvm_llvm.py).
"""
import argparse
import json
from pathlib import Path
import shlex

ROOT = Path(__file__).resolve().parents[1]
PROFILE_FILE = ROOT / 'soc/sg2002/cpu-profile.json'
PROFILE = json.loads(PROFILE_FILE.read_text())


def flags(kind='userspace'):
    if kind not in ('userspace', 'kernel', 'bootloader', 'audio', 'openssl', 'smallcore', 'tpu', 'server', 'torrent', 'webrtc', 'jpeg'):
        raise ValueError('Unknown CPU build profile: ' + kind)
    if kind == 'kernel' and PROFILE.get('kernel_lto', 'none') != 'none':
        raise ValueError('kernel_lto: the kernel LTO is set by soc/sg2002/kernel/config')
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
    if kind == 'kernel' and PROFILE.get('kernel_function_align'):
        result.append('-falign-functions=%d' % PROFILE['kernel_function_align'])
    # Keep handwritten/vendor RVV assembly; disable compiler autovectorization.
    result += ['-fno-tree-vectorize', '-fno-tree-slp-vectorize']
    if kind == 'openssl':
        # C906 memcpy and HTTPS measurements favor scalar inlining. Tree
        # vectorization flags alone do not control inline memory operations.
        result.append('-mstringop-strategy=scalar')
        # Part of the measured layout of the hot functions
        # (soc/sg2002/crypto/openssl-c906/README.md, "Function order").
        result += ['-falign-functions=4', '-falign-jumps=4', '-falign-loops=4', '-falign-labels=4']
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('kind', nargs='?', choices=('userspace', 'kernel', 'bootloader', 'audio', 'openssl', 'smallcore', 'tpu', 'server', 'torrent', 'webrtc', 'jpeg'))
    p.add_argument('--name', action='store_true', help='print the profile name, which the records carry')
    args = p.parse_args()
    if args.name:
        print(PROFILE['name'])
        return
    if not args.kind:
        p.error('a kind is required')
    print(shlex.join(flags(args.kind)))


if __name__ == '__main__':
    main()
