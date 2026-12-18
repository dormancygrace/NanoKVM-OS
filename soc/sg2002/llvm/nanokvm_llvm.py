"""Clang and LLD for the C906 userspace ABI and C906L firmware."""
import hashlib
import json
import os
from pathlib import Path
import subprocess

import nanokvm_cpu_profile as cpu


class Toolchain:
    def __init__(self):
        self.llvm = Path(os.environ['LLVM_ROOT']).resolve()
        self.driver = Path(os.environ['C906_ROOT']).resolve() / 'bin'
        self.sdk = Path(os.environ['NANOKVM_LLVM_SDK']).resolve()
        self.sysroot = self.sdk / 'sysroot'
        self.triple = 'riscv64-unknown-linux-musl'
        for path in (self.driver / 'clang', self.driver / 'clang++', self.driver / 'ld.lld',
                     self.llvm / 'bin/llvm-strip', self.sysroot / 'usr/lib/libclang_rt.builtins.a'):
            if not path.is_file():
                raise FileNotFoundError(path)

    def tool(self, name):
        return str(self.llvm / 'bin' / ('llvm-' + name))

    def compile(self, cpp):
        args = [str(self.driver / ('clang++' if cpp else 'clang')),
                '--target=' + self.triple, '--sysroot=' + str(self.sysroot),
                '-resource-dir=' + str(self.sdk / 'res')]
        if cpp:
            args.extend(['-nostdinc++', '-isystem', str(self.sysroot / 'usr/include/c++/v1')])
        return args

    def link(self, cpp=True):
        args = self.compile(cpp) + ['-fuse-ld=lld', '-rtlib=compiler-rt']
        if cpp:
            args.extend(['-stdlib=libc++', '-unwindlib=libunwind'])
        return args

    def record(self, out, flags, kind='userspace'):
        cc = self.driver / 'clang'
        effective = target_flags(kind)
        if not all(option in flags for option in effective):
            raise ValueError(f'Incomplete {kind} profile')
        with cc.open("rb") as source:
            digest = hashlib.file_digest(source, "sha256").hexdigest()
        data = {
            'schema': 1, 'profile': cpu.PROFILE['name'], 'kind': kind,
            'compiler_family': 'clang', 'lto': 'none',
            'compiler_target': self.triple,
            'compiler_version': subprocess.check_output([cc, '--version'], text=True).splitlines()[0],
            'compiler_sha256': digest,
            'flags': flags,
        }
        out.write_text(json.dumps(data, indent=2) + '\n')


def target_flags(kind='userspace'):
    if kind not in ('userspace', 'smallcore', 'openssl'):
        raise ValueError(f'Unqualified Clang profile {kind}')
    # GCC's own options leave: TSO fences, its vectorizer switches, and the OpenSSL profile's string and branch
    # alignment options (Clang has no string strategy and ignores jump and label alignment).
    gcc_only = ('-mno-fence-tso', '-fno-tree-vectorize', '-fno-tree-slp-vectorize', '-mstringop-strategy=scalar',
                '-falign-jumps=4', '-falign-labels=4')
    args = [flag for flag in cpu.flags(kind) if flag not in gcc_only]
    return args + ['-fno-vectorize', '-fno-slp-vectorize']
