"""The C906 side of the add-ons' compiler (scripts/addon_llvm.py)."""
from pathlib import Path
import re
import shlex
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'soc/sg2002/llvm'))
import nanokvm_llvm  # noqa: E402

RUST_TARGET = 'riscv64gc-unknown-linux-musl'


def check_static(path, image):
    # musl 1.2.6 rounds the new thread's stack down to 16 bytes before __clone
    # stores fn and arg (addons/rustdesk/.cargo/config.toml); refuse an older musl.
    sites = [m.start() for m in re.finditer(re.escape(bytes.fromhex('c11588e194e5')), image)]
    if not sites or any(image[i - 2:i] != bytes.fromhex('c199') for i in sites):
        raise SystemExit(f'{path}: __clone does not align the thread stack (musl older than 1.2.6 linked)')


def tools(directory, kind):
    """cc and c++: Clang for the target, its musl sysroot, compiler-rt, libc++ and LLD. The drivers do not add the
    C906 code generation (cflags), so a linker that only links (Rust's) gets none."""
    toolchain = nanokvm_llvm.Toolchain()
    drivers = {}
    for name, cpp in (('cc', False), ('c++', True)):
        path = directory / name
        # As soc/sg2002/llvm's own drivers: the link options do not warn when a command only compiles.
        path.write_text('#!/bin/sh\nexec ' + ' '.join(map(shlex.quote, toolchain.link(cpp) + ['-Qunused-arguments']))
                        + ' "$@"\n')
        path.chmod(0o755)
        drivers[name] = path
    config = tomllib.loads((ROOT / 'addons/rustdesk/.cargo/config.toml').read_text())
    return {'cc': drivers['cc'], 'cxx': drivers['c++'], 'ar': toolchain.tool('ar'), 'strip': toolchain.tool('strip'),
            'profdata': toolchain.tool('profdata'), 'cflags': nanokvm_llvm.target_flags(kind), 'cpu': 'c906',
            'rust_target': RUST_TARGET, 'rust_flags': config['target'][RUST_TARGET]['rustflags'],
            'record': lambda output, flags: toolchain.record(Path(output), flags, kind), 'check_static': check_static}
