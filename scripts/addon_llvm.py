"""The add-ons' compiler: Clang and LLD of the LLVM release build, for the userspace of one chip.

What differs between chips is in soc/<chip>/addon_tools.py. The environment names the compiler: LLVM_ROOT (the LLVM
release), C906_ROOT (the nanokvm-llvm tool) and NANOKVM_LLVM_SDK (the sdk component of the chip's firmware: the musl
sysroot, compiler-rt and libc++; .github/actions/llvm-sdk).
"""

from collections.abc import Callable
from dataclasses import dataclass, field
import importlib.util
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import chips  # noqa: E402

# Each chip and its package directory (addon_packages.ARCHES).
CHIPS = {chip.name: chip.feed for chip in chips.chips().values()}


@dataclass
class Tools:
    cc: Path
    cxx: Path
    ar: str
    strip: str
    profdata: str
    # The code generation for the chip; Rust's linker driver (cc) works without them.
    cflags: list
    # Which patches of a recipe are for this chip only: those of its _CPU_patches.
    cpu: str
    rust_target: str
    rust_flags: list
    # record(output, flags): the compiler and the flags it compiled with, for the package (cpu-profile.json).
    record: Callable
    # check_static(path, image): refuses a static program with an unsuitable C library.
    check_static: Callable = field(default=lambda path, image: None)
    # The chip's recorded execution profiles (pgo/README.md), a directory for each component. None: the SG2002's, which
    # lie with the components.
    profiles: Path | None = None

    def profile(self, component, default):
        """The recorded profile of a component for this chip (of the SG2002: default), or None when it has none."""
        path = self.profiles / component / default.name if self.profiles else default
        return path if path.is_file() else None


def tools(directory, kind='openssl', chip='sg2002'):
    """Writes the drivers it needs into directory. kind: the flags of the SG2002's CPU profile."""
    if chip not in CHIPS:
        raise ValueError(f'Unknown chip: {chip}')
    spec = importlib.util.spec_from_file_location(f'addon_tools_{chip}', ROOT / 'soc' / chip / 'addon_tools.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    return Tools(**module.tools(directory, kind))
