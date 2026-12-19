"""Read nanokvm-llvm's release pins as data without executing the backend."""

from pathlib import Path
import re
import sys


def kernel_version_code(version):
    major, minor, patch = map(int, version.split('.'))
    return major * 10000 + minor * 100 + patch


def release_pins(fetch):
    def one(pattern):
        matches = re.findall(pattern, fetch, re.MULTILINE)
        if len(matches) != 1:
            raise ValueError(f'Expected one LLVM release entry matching {pattern}')
        return matches[0]

    version = one(r'/releases/download/llvmorg-([0-9]+\.[0-9]+\.[0-9]+)/')
    source = f'llvm-project-{version}.src.tar.xz'
    sdk = f'LLVM-{version}-Linux-X64.tar.xz'
    source_sha = one(r'^get ' + re.escape(source) + r' ([0-9a-f]{64})$')
    sdk_sha = one(r'^get ' + re.escape(sdk) + r' ([0-9a-f]{64})$')
    one(r'^tar xf ' + re.escape(sdk) + r'$')
    lock = (f'LLVM_VERSION={version}\n'
            f'LLVM_VERSION_CODE={kernel_version_code(version)}\n'
            f'LLVM_SOURCE_SHA256={source_sha}\n'
            f'LLVM_SDK_SHA256={sdk_sha}\n')
    return version, {source: source_sha, sdk: sdk_sha}, lock


if __name__ == '__main__':
    _, _, lock = release_pins(Path(sys.argv[1]).read_text())
    print(lock, end='')
