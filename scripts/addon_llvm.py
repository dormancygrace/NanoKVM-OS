"""The add-ons' compiler: Clang and LLD of the LLVM release build, for the C906 userspace ABI.

The environment names it as for soc/sg2002/llvm/nanokvm_llvm.py: LLVM_ROOT (the LLVM release), C906_ROOT (the
nanokvm-llvm tool) and NANOKVM_LLVM_SDK (an output directory of soc/sg2002/llvm with at least the steps up to
runtimes: the musl sysroot, compiler-rt and libc++; .github/actions/llvm-sdk).
"""

from dataclasses import dataclass
from pathlib import Path
import shlex
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'soc/sg2002/llvm'))
import nanokvm_llvm  # noqa: E402


@dataclass
class Tools:
    cc: Path
    cxx: Path
    ar: str
    strip: str
    cflags: list
    toolchain: nanokvm_llvm.Toolchain

    def record(self, output, flags, kind='openssl'):
        """The compiler and the flags it compiled with, for the package (cpu-profile.json)."""
        self.toolchain.record(Path(output), flags, kind)


def tools(directory, kind='openssl'):
    """Writes cc and c++ (Clang for the target, its musl sysroot, compiler-rt, libc++ and LLD) into directory.
    cflags: the C906 code generation of the profile kind; the drivers do not add it, so a linker that only links
    (Rust's) gets none."""
    toolchain = nanokvm_llvm.Toolchain()
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    drivers = {}
    for name, cpp in (('cc', False), ('c++', True)):
        path = directory / name
        # As soc/sg2002/llvm's own drivers: the link options do not warn when a command only compiles.
        path.write_text('#!/bin/sh\nexec ' + ' '.join(map(shlex.quote, toolchain.link(cpp) + ['-Qunused-arguments']))
                        + ' "$@"\n')
        path.chmod(0o755)
        drivers[name] = path
    return Tools(drivers['cc'], drivers['c++'], toolchain.tool('ar'), toolchain.tool('strip'),
                 nanokvm_llvm.target_flags(kind), toolchain)
