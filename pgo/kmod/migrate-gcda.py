#!/usr/bin/env python3
"""pgo/kmod/migrate-gcda.py ARCHIVE OLD NEW OUTPUT: a kernel module profile (.gcda.tar.xz) for builds that name
the source files otherwise, with the same counters.

GCC identifies a static function in a profile by a hash of its file's name and checks a hash of its file's name
and line; the counters belong to its control flow, which the names do not change. OLD is the source directory
(SRC of pgo/build-kmods.sh) of an instrumented build made as the recorded one was, NEW one made as builds are now,
both with -ftest-coverage, which leaves each object's notes (.gcno) beside it. Each function of the profile is
found in OLD's notes by its identifier and checksums, and given the identifier and line checksum that NEW's notes
give the function of the same name and control-flow checksum. A function it cannot match one to one stops it.

GCOV_DUMP: the cross toolchain's gcov-dump (default: riscv64-buildroot-linux-musl-gcov-dump on PATH).
"""
import io
import os
import re
import struct
import subprocess
import sys
import tarfile
from pathlib import Path

FUNCTION = re.compile(r"FUNCTION ident=(\d+), lineno_checksum=0x([0-9a-f]+), cfg_checksum=0x([0-9a-f]+), `([^']*)'")
TAG_FUNCTION = 0x01000000


def notes(gcno):
    """[(name, ident, lineno_checksum, cfg_checksum)] of an object's notes."""
    dump = os.environ.get("GCOV_DUMP", "riscv64-buildroot-linux-musl-gcov-dump")
    out = subprocess.run([dump, "-l", str(gcno)], capture_output=True, text=True, check=True).stdout
    return [(m[3], int(m[0]), int(m[1], 16), int(m[2], 16)) for m in FUNCTION.findall(out)]


def migrate(data, old, new, where):
    """The .gcda bytes with each function record's identifier and line checksum those of NEW."""
    by_ident = {}
    for name, ident, lineno, cfg in old:
        by_ident.setdefault((ident, lineno, cfg), []).append(name)
    by_name = {}
    for name, ident, lineno, cfg in new:
        by_name.setdefault((name, cfg), []).append((ident, lineno))
    magic, = struct.unpack_from("<I", data, 0)
    if magic != 0x67636461:
        raise SystemExit(f"{where}: not a little-endian .gcda")
    out = bytearray(data)
    pos = 16  # magic, version, stamp, checksum
    changed = 0
    while pos + 8 <= len(data):
        tag, length = struct.unpack_from("<Ii", data, pos)
        if tag == TAG_FUNCTION and length == 12:
            ident, lineno, cfg = struct.unpack_from("<III", data, pos + 8)
            names = by_ident.get((ident, lineno, cfg), [])
            if len(names) != 1:
                raise SystemExit(f"{where}: function {ident} is {len(names)} functions of the old notes")
            targets = by_name.get((names[0], cfg), [])
            if len(targets) != 1:
                raise SystemExit(f"{where}: {names[0]} is {len(targets)} functions of the new notes")
            struct.pack_into("<II", out, pos + 8, *targets[0])
            changed += targets[0] != (ident, lineno)
        # All-zero counters are written as their negative length alone.
        pos += 8 + max(length, 0)
    if data[pos:] == bytes(4):  # the end mark
        pos += 4
    if pos != len(data):
        raise SystemExit(f"{where}: records end at {pos} of {len(data)} bytes")
    return bytes(out), changed


def main():
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    archive, old_dir, new_dir, output = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4])
    members = []
    changed = 0
    with tarfile.open(archive) as tar:
        for member in tar.getmembers():
            data = tar.extractfile(member).read() if member.isfile() else None
            if data is not None and member.name.endswith(".gcda"):
                rel = Path(member.name).name[:-len(".gcda")].replace("#", "/") + ".gcno"
                data, n = migrate(data, notes(old_dir / rel), notes(new_dir / rel), member.name)
                changed += n
            members.append((member, data))
    functions = 0
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w") as tar:
        for member, data in members:
            if data is not None:
                member.size = len(data)
                tar.addfile(member, io.BytesIO(data))
                if member.name.endswith(".gcda"):
                    functions += data.count(struct.pack("<II", TAG_FUNCTION, 12))
            else:
                tar.addfile(member)
    subprocess.run(["xz", "-9", "-T1", "-c"], input=buf.getvalue(), stdout=output.open("wb"), check=True)
    print(f"{archive.name}: {functions} functions, {changed} renamed", file=sys.stderr)


if __name__ == "__main__":
    main()
