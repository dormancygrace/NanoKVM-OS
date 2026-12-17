"""Verify the address used by fdt_find_separate() in the packaged image."""
from pathlib import Path
import subprocess
import sys

build = Path(sys.argv[1])
symbols = {}
for line in subprocess.check_output([sys.argv[2], "-n", build / "u-boot"], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3 and fields[2] in ("_start", "_end"):
        symbols[fields[2]] = int(fields[0], 16)
offset = symbols["_end"] - symbols["_start"]
binary = (build / "u-boot.bin").read_bytes()
dtb = (build / "dts/dt.dtb").read_bytes()
actual = (build / "u-boot-nodtb.bin").stat().st_size
if offset % 8 or actual != offset or not dtb.startswith(bytes.fromhex("d00dfeed")) or binary[offset:] != dtb:
    raise SystemExit(f"U-Boot FDT mismatch: _end offset {offset:#x}, payload length {actual:#x}")
print(f"Verified U-Boot FDT at _end offset {offset:#x} ({len(dtb)} bytes)")
