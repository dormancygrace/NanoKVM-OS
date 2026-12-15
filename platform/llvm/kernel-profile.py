"""Bind profile A's file-local IR names to this kernel source tree."""

import hashlib
import lzma
from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    source, output = map(Path, sys.argv[1:])
    archive = Path(__file__).with_name("kernel-a.proftext.xz").read_bytes()
    if hashlib.sha256(archive).hexdigest() != "fe1a06088f924e5be1ff5f774725bb9fbc59f16cea2bf592168a68e7b375ce98":
        raise SystemExit("kernel profile A checksum mismatch")
    # LLVM IR names for local functions are <translation unit>;<function>.
    # Their source prefix changes between the training host and CI.
    text = lzma.decompress(archive).replace(b"@KERNEL@/", bytes(source.resolve()) + b"/")
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        raw = Path(tmp) / "kernel.proftext"
        raw.write_bytes(text)
        indexed = Path(tmp) / "kernel.profdata"
        subprocess.run(["llvm-profdata", "merge", "-o", indexed, raw], check=True)
        indexed.replace(output)


if __name__ == "__main__":
    main()
