"""Check every runtime relocation in the static ELF64 little-endian C906 kernel."""

from pathlib import Path
import re
import struct
import subprocess
import sys

image = Path(sys.argv[1])
# LLD emits .rela.dyn without PT_DYNAMIC here, so objdump -R fails.
# --emit-relocs also leaves non-allocated sections for analysis.
sections = subprocess.check_output(["llvm-readelf", "-SW", image], text=True)
runtime = []
for line in sections.splitlines():
    match = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+(REL[A-Z]*)\s+(.*)", line)
    if not match:
        continue
    name, kind, details = match.groups()
    address, offset, size, entry, flags, *_ = details.split()
    if "A" in flags:
        runtime.append((name, kind, int(offset, 16), int(size, 16), int(entry, 16)))

if len(runtime) != 1 or runtime[0][:2] != (".rela.dyn", "RELA"):
    raise SystemExit(f"Unexpected runtime relocation sections: {runtime}")
_, _, offset, size, entry = runtime[0]
rela = struct.Struct("<QQq")
if entry != rela.size or not size or size % entry:
    raise SystemExit("Invalid .rela.dyn layout")
with image.open("rb") as f:
    if f.read(6) != b"\x7fELF\x02\x01":
        raise SystemExit("Expected ELF64 little-endian")
    f.seek(offset)
    payload = f.read(size)
if len(payload) != size:
    raise SystemExit("Truncated .rela.dyn")
for address, info, addend in rela.iter_unpack(payload):
    # R_RISCV_NONE and R_RISCV_RELATIVE, both with no symbol reference.
    if info not in (0, 3):
        raise SystemExit(f"Unexpected relocation at {address:#x}: r_info={info:#x}")
print(f"Checked {size // entry} runtime relocations")
