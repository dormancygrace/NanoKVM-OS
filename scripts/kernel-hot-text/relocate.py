#!/usr/bin/env python3
"""Move the functions that grew past the next pin of soc/sg2002/kernel/hot-text.lds into the missing-name slot.

A function longer than the space before the next pin pushes every pinned function after it. Taken out of the
order and placed in the free space of the slot of stat() of a missing name (one I-cache way), it leaves every
other function at its offset, and the slot and the code after it keep their cache sets; only the moved
functions get new ones. KBUILD is a build of the new kernel with the current list (check.py names the
functions). The slot must have room for them, or the script stops. Measure the paths of the moved functions
before committing (docs/KERNEL-HOT-TEXT.md)."""
import argparse
import re
import sys
from pathlib import Path

from hotlist import FUNCTION, PIN, Kernel, pinned

SLOT_END = re.compile(r'\s*\. = MAX\(\., __hot_missing \+ (0x[0-9a-f]+)\);$')
COMMENT = ['\t\t/*',
           '\t\t * Functions of the order above that grew past the next pin there, moved here by',
           '\t\t * scripts/kernel-hot-text/relocate.py: the functions after them keep their offsets.',
           '\t\t */']


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--kbuild', type=Path, required=True, help='build directory (O=) of the new kernel')
    ap.add_argument('--cross', required=True, help='toolchain prefix, e.g. .../riscv64-buildroot-linux-musl-')
    ap.add_argument('--list', type=Path, required=True, help='soc/sg2002/kernel/hot-text.lds')
    ap.add_argument('--out', type=Path, required=True)
    a = ap.parse_args()

    k = Kernel(a.kbuild, a.cross)
    lines = a.list.read_text().splitlines()
    entries = [(i, pin, line) for i, pin, line in pinned(lines) if pin is not None]
    take = []
    for n, (i, pin, line) in enumerate(entries[:-1]):
        m = FUNCTION.search(line)
        if m and m[1] in k.size and pin + k.size[m[1]] > entries[n + 1][1]:
            take.append(i)
            print(f'{m[1]}: {k.size[m[1]]} bytes, {pin + k.size[m[1]] - entries[n + 1][1]} past the next pin')
    if not take:
        print('nothing grew past its next pin')
        a.out.write_text('\n'.join(lines) + '\n')
        return 0

    # The slot: from '__hot_missing = .;' to its closing '. = MAX(., __hot_missing + SIZE);', the last such line
    # (the first one sets the offset of its functions in the slot).
    start = next(i for i, l in enumerate(lines) if re.match(r'\s*__hot_missing = \.;$', l))
    end = max(i for i in range(start, len(lines)) if SLOT_END.match(lines[i]))
    size = int(SLOT_END.match(lines[end])[1], 16)
    slot = k.addr['__hot_missing']
    used = max(k.addr[m[1]] + k.size[m[1]] for l in lines[start:end]
               if (m := FUNCTION.search(l)) and m[1] in k.addr) - slot
    for i in take:
        used = (used + 63) // 64 * 64 + k.size[FUNCTION.search(lines[i])[1]]
    if used > size:
        sys.exit(f'the slot has {size:#x} bytes; with these functions it would need {used:#x}')
    print(f'slot use {used:#x} of {size:#x}')

    # Insert before the slot's assertion block (the assertion, its #if/#endif and comment), if any, else before
    # the slot's closing line; then drop the entries and their pins.
    at = end
    while at > start and lines[at - 1].strip().startswith(('ASSERT(', '#', '/*', '*')):
        at -= 1
    add = ([] if any('grew past the next pin' in l for l in lines[start:end]) else COMMENT) + [lines[i] for i in take]
    lines[at:at] = add
    drop = set(take) | {i - 1 for i in take if PIN.match(lines[i - 1])}
    lines = [l for i, l in enumerate(lines) if i not in drop]
    a.out.write_text('\n'.join(lines) + '\n')
    return 0


if __name__ == '__main__':
    sys.exit(main())
