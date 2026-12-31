"""The Pro's side of the add-ons' compiler (scripts/addon_llvm.py)."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent


def tools(directory, kind):
    """The drivers of the firmware's sdk component (build-sdk.sh), which generate code for these cores themselves."""
    sdk = Path(os.environ['NANOKVM_LLVM_SDK']).resolve() / 'server/sdk'
    llvm = Path(os.environ['LLVM_ROOT']).resolve() / 'bin'
    for path in (sdk / 'cc', sdk / 'cxx', llvm / 'llvm-strip'):
        if not path.is_file():
            raise FileNotFoundError(path)
    target = re.search(r'^userspace_target=\((.*)\)$', (HERE / 'userspace-target.sh').read_text(), re.M)[1].split()

    def record(output, flags):
        clang = Path(re.search(r'^exec (\S+)', (sdk / 'cc').read_text(), re.M)[1])
        Path(output).write_text(json.dumps({
            'schema': 1, 'profile': 'ax630c', 'kind': 'userspace', 'compiler_family': 'clang', 'lto': 'none',
            'compiler_target': target[0].removeprefix('--target='),
            'compiler_version': subprocess.check_output([clang, '--version'], text=True).splitlines()[0],
            'compiler_sha256': hashlib.sha256(clang.read_bytes()).hexdigest(),
            'flags': target + flags,
        }, indent=2) + '\n')

    return {'cc': sdk / 'cc', 'cxx': sdk / 'cxx', 'ar': str(llvm / 'llvm-ar'), 'strip': str(llvm / 'llvm-strip'),
            'profdata': str(llvm / 'llvm-profdata'), 'cflags': ['-O3', '-fstack-clash-protection'],
            'cpu': 'cortex-a53', 'rust_target': 'aarch64-unknown-linux-musl',
            'rust_flags': (HERE / 'rust-flags').read_text().split(), 'record': record,
            # The committed profiles are the SG2002's, which are not used in the Pro's place. The Pro's own are recorded
            # under emulation (pgo/README.md, "Without a device") and not used before they are measured on a Pro:
            # its programs are built without, as in the firmware (build-server.sh).
            'pgo': False}
