#!/usr/bin/env python3
"""Pin the measured order of soc/sg2002/kernel/hot-text.lds to the offsets it had in a measured kernel.

The order alone does not hold the layout: when a call becomes short enough for linker relaxation, or a function
is compiled a few bytes shorter, every function after it moves, and the I-cache sets of the hot paths change.
This rewrites each entry of the list to start at the offset
from the first entry that it has in VMLINUX ('. = MAX(., __hot_list + OFFSET);'; MAX because ld also sizes the
sections before relaxation, when they are longer). A function that grows past its slot pushes the next one and
the layout must be measured again.

Entries from the first slot ('__hot_<name> = .;', placed by hand after the measured list) on are copied as
they are. Assembly objects ('*:path.o(.text)') take the address most of their symbols share."""
import argparse
import re
from pathlib import Path

from hotlist import Kernel


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--kbuild', type=Path, required=True, help='build directory (O=) of the measured kernel')
    ap.add_argument('--cross', required=True, help='toolchain prefix, e.g. .../riscv64-buildroot-linux-musl-')
    ap.add_argument('--list', type=Path, required=True, help='hot-text.lds to pin (unpinned or pinned)')
    ap.add_argument('--out', type=Path, required=True)
    a = ap.parse_args()

    where = Kernel(a.kbuild, a.cross).where

    text = a.list.read_text().splitlines()
    first = next(i for i, l in enumerate(text) if 'KEEP(' in l)
    # Retain the start of the list (its anchor and __hot_list) and the hand-placed slots verbatim.
    out = text[:first]
    if not any(l.strip() == '__hot_list = .;' for l in out):
        out.append('\t\t__hot_list = .;')
    base = last = None
    for i in range(first, len(text)):
        l = text[i]
        if re.match(r'\s*__hot_(?!list\b)\w+ = \.;$', l):
            out.extend(text[i:])
            break
        if re.match(r'\s*\. = (MAX\(\., __hot_list \+ 0x[0-9a-f]+\)|ALIGN\(\. \+ 62, 64\));$', l):
            continue
        if 'KEEP(' not in l:
            out.append(l)
            continue
        x = where(l)
        if base is None:
            base = last = x
        elif x is not None and x > last:
            out.append(f'\t\t. = MAX(., __hot_list + 0x{x - base:x});')
            last = x
        out.append(l)
    a.out.write_text('\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
