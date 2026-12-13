#!/usr/bin/env python3
"""Estimate release instruction lines from C906 trace-pc return offsets for replay.py."""
import argparse
import bisect
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

from hotlist import run
from replay import LINE


def symbols(build, cross):
    text = []
    base = None
    for line in run(cross + 'nm', '-nS', str(build / 'vmlinux')).splitlines():
        fields = line.split()
        if fields and fields[-1] == '_stext':
            base = int(fields[0], 16)
        if len(fields) == 4 and fields[2] in ('T', 't'):
            text.append((int(fields[0], 16), int(fields[1], 16), fields[3]))
    if base is None or not text:
        sys.exit(f'{build}: missing text symbols')
    return base, text


def projection(debug, release, cross):
    base, source = symbols(debug, cross)
    _, target = symbols(release, cross)
    starts = [a for a, _, _ in source]
    src_count = Counter(n for _, _, n in source)
    dst_count = Counter(n for _, _, n in target)
    dest = {n: (a, z) for a, z, n in target if src_count[n] == dst_count[n] == 1 and z}
    calls = defaultdict(list)
    code = run(cross + 'objdump', '-d', '-j', '.text', '--no-show-raw-insn', str(debug / 'vmlinux'))
    for line in code.splitlines():
        if not line.endswith(' <__sanitizer_cov_trace_pc>'):
            continue
        address, op, *_ = line.split()
        if op not in ('jal', 'jalr'):
            continue
        pc = int(address.rstrip(':'), 16)
        index = bisect.bisect_right(starts, pc) - 1
        if index >= 0:
            a, size, name = source[index]
            if name in dest and pc < a + size:
                # A far call is AUIPC + JALR. Both forms end in a 4-byte instruction.
                calls[a, size, name].append((pc + 4, 8 if op == 'jalr' else 4))

    mapping = {}
    for (a, size, name), hooks in calls.items():
        start, length = dest[name]
        body = size - sum(width for _, width in hooks)
        if body <= 0:
            continue
        removed = 0
        positions = []
        for pc, width in hooks:
            removed += width
            offset = (pc - a - removed) * length // body
            positions.append(start + min(length - 1, max(0, offset)))
        positions[0] = start
        for (pc, _), x, y in zip(hooks, positions, positions[1:] + [start + length]):
            # Bound the fall-through estimate at the next site or two lines' worth of code.
            extra = range((x // LINE + 1) * LINE, min(y, x + 2 * LINE), LINE)
            mapping[pc - base] = (x, *extra)
    return mapping


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--debug', type=Path, required=True, help='instrumented kernel build')
    parser.add_argument('--kbuild', type=Path, required=True, help='release kernel build')
    parser.add_argument('--cross', required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('files', type=Path, nargs='+', help='little-endian u32 return offsets from _stext')
    args = parser.parse_args()
    mapping = projection(args.debug, args.kbuild, args.cross)
    args.out.mkdir(parents=True, exist_ok=True)
    for path in args.files:
        data = path.read_bytes()
        if not data or len(data) % 4:
            sys.exit(f'{path}: empty or incomplete trace')
        blocks = [mapping.get(pc) for pc, in struct.iter_unpack('<I', data)]
        missing = blocks.count(None)
        if missing:
            sys.exit(f'{path}: {missing}/{len(blocks)} unknown or ambiguous return sites')
        for suffix, limit in ('.one', 1), ('.hex', None):
            with (args.out / (path.name + suffix)).open('x') as out:
                for block in blocks:
                    for pc in block[:limit]:
                        print(f'{pc:x}', file=out)


if __name__ == '__main__':
    main()
