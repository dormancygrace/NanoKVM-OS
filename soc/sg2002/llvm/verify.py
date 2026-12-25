"""Check the packages built here separately from Alpine's installed dependencies."""
from pathlib import Path
import re
import subprocess
import sys

payloads = Path(sys.argv[1])
readelf = sys.argv[2]
# Build paths in a shipped ELF leak the builder's directories and make the output depend on them.
# A checkout at /src must not match llvm/libunwind/src/Registers.hpp.
# Also recognize absolute paths attached to compiler options such as -I/src.
build_dirs = {
    d: re.compile(rb"(?:(?<![\w./+-])|(?<=-[IL])|(?<=-isystem))" + re.escape(d.encode()) + rb"(?![\w.+-])")
    for d in sys.argv[3:]
}
forbidden = re.compile(r"lib(gcc|stdc\+\+|atomic|c\+\+|unwind)")
seen = set()
modules = 0
for path in sorted(payloads.rglob("*")):
    if path.is_symlink() or not path.is_file():
        continue
    with path.open("rb") as f:
        if f.read(4) != b"\x7fELF":
            continue
        data = f.read()
    leaked = [d for d, pattern in build_dirs.items() if d.encode() in data and pattern.search(data)]
    if leaked:
        raise SystemExit(f"Build path {leaked} in {path}")
    info = subprocess.check_output([readelf, "-W", "-h", "-d", path], text=True)
    if not re.search(r"Machine:\s+RISC-V", info) or "ELF64" not in info:
        raise SystemExit(f"Unexpected ELF machine in {path}")
    if path.suffix == ".ko":
        relocs = subprocess.check_output([readelf, "-Wr", path], text=True)
        if "R_RISCV_ALIGN" in relocs:
            raise SystemExit(f"Unsupported R_RISCV_ALIGN in {path}")
    needed = re.findall(r"NEEDED.*?\[(.*?)\]", info)
    if any(forbidden.match(name) for name in needed):
        raise SystemExit(f"Unexpected runtime dependency in {path}: {needed}")
    seen.add(path.relative_to(payloads))
    modules += path.suffix == ".ko"
    print(path.relative_to(payloads), *needed)

required = {"NanoKVM-Server", "kvm_system", "nanokvm-ocr", "nanokvm-screen",
            "ovpn.ko", "usb_f_uvc.ko", "uvcvideo.ko", "libcrypto.so.3"}
missing = required.difference(p.name for p in seen)
if missing:
    raise SystemExit(f"Missing executables or modules: {sorted(missing)}")
print(f"Checked {len(seen)} RISC-V ELFs including {modules} kernel modules")
