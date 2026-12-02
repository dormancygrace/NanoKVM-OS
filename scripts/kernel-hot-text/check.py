#!/usr/bin/env python3
"""Check that every pinned entry of platform/kernel/hot-text.lds starts at its offset in a built kernel.

A function that grows past the next pin pushes every function after it, and the measured cache placement of
their paths is lost without any other sign (docs/KERNEL-HOT-TEXT.md). platform/build.sh runs this after
linking a release kernel. It names the pinned functions that moved, the ones that grew past the next pin, and
the pinned names the kernel no longer has, and exits 1 if there are any."""
import argparse
import sys
from pathlib import Path

from hotlist import FUNCTION, Kernel, pinned


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--kbuild', type=Path, required=True, help='build directory (O=) of the kernel')
    ap.add_argument('--cross', required=True, help='toolchain prefix, e.g. .../riscv64-buildroot-linux-musl-')
    ap.add_argument('--list', type=Path, required=True, help='platform/kernel/hot-text.lds')
    a = ap.parse_args()

    k = Kernel(a.kbuild, a.cross)
    base = k.addr['__hot_list']
    # The first entry starts the list: pin.py writes no MAX for it, it is pinned at offset 0 all the same.
    entries = [(0 if n == 0 and pin is None else pin, line)
               for n, (_, pin, line) in enumerate(pinned(a.list.read_text().splitlines()))]
    entries = [(pin, line) for pin, line in entries if pin is not None]
    moved, missing, grown = [], [], []
    for n, (pin, line) in enumerate(entries):
        name = line.strip()
        x = k.where(line)
        if x is None:
            missing.append(name)
            continue
        if x - base != pin:
            moved.append(f'{name} at {x - base:#x}, pinned at {pin:#x}')
        m = FUNCTION.search(line)
        if m and n + 1 < len(entries) and pin + k.size.get(m[1], 0) > entries[n + 1][0]:
            grown.append(f'{m[1]} by {pin + k.size[m[1]] - entries[n + 1][0]} bytes')
    if not (moved or missing):
        print(f'hot-text.lds: all {len(entries)} pinned entries at their offsets')
        return 0
    if moved:
        print(f'hot-text.lds: {len(moved)} of {len(entries)} pinned entries are not at their offsets:', file=sys.stderr)
        print(''.join(f'  {s}\n' for s in moved), end='', file=sys.stderr)
    if grown:
        print('Grown past the next pin: ' + ', '.join(grown) + '. scripts/kernel-hot-text/relocate.py moves them '
              'into the missing-name slot; then rebuild and measure the moved paths.', file=sys.stderr)
    if missing:
        print('Pinned names this kernel does not have (give each the name it has now, or remove it): '
              + ', '.join(missing), file=sys.stderr)
    print('See docs/KERNEL-HOT-TEXT.md, "Changing the list".', file=sys.stderr)
    return 1


if __name__ == '__main__':
    sys.exit(main())
