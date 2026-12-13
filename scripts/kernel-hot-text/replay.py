#!/usr/bin/env python3
"""Rank moves into a gap in a pinned C906 layout using ordered release text addresses."""
import argparse
import csv
import sys
from collections import defaultdict
from pathlib import Path

from hotlist import FUNCTION, Kernel, pinned

LINE = 64
SETS = 256


def misses(events):
    """Two-way LRU, counting a second pass with the first pass's final state."""
    if not events:
        return 0
    first = events[-1][1]
    second = next((line for _, line in reversed(events) if line != first), None)
    total = 0
    for _, line in events:
        if line != first:
            total += line != second
            first, second = line, first
    return total


class Trace:
    def __init__(self, path, kernel):
        self.sets = [[] for _ in range(SETS)]
        self.lines = defaultdict(list)
        last = None
        for i, text in enumerate(path.read_text().splitlines(), 1):
            try:
                pc = int(text, 16)
            except ValueError:
                sys.exit(f'{path}:{i}: expected one hexadecimal address')
            if not kernel.addr['_stext'] <= pc < kernel.addr['_etext']:
                sys.exit(f'{path}:{i}: address outside release text')
            line = pc // LINE
            if line != last:
                self.sets[line % SETS].append((i, line))
                self.lines[line].append((i, line))
                last = line
        if last is None:
            sys.exit(f'{path}: empty trace')
        self.cost = [misses(s) for s in self.sets]

    def deltas(self, start, length, targets):
        """Remove the function first, then merge each line into its destination set.

        Within one way every line of the function maps to a distinct set. Tags retain
        their original identities throughout, even if the old and new sets overlap.
        """
        active = [line for line in range(start, start + length) if line in self.lines]
        if not active:
            return [0] * len(targets)
        fixed = self.sets.copy()
        cost = self.cost.copy()
        for line in active:
            s = line % SETS
            fixed[s] = [event for event in fixed[s] if event[1] != line]
            cost[s] = misses(fixed[s])
        result = [sum(cost) - sum(self.cost)] * len(targets)
        for line in active:
            for i, target in enumerate(targets):
                s = (target + line - start) % SETS
                result[i] += misses(sorted(fixed[s] + self.lines[line])) - cost[s]
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kbuild', type=Path, required=True)
    parser.add_argument('--cross', required=True)
    parser.add_argument('--list', type=Path, required=True)
    parser.add_argument('--after', required=True, help='pinned function immediately before the gap')
    parser.add_argument('traces', type=Path, nargs='+', help='one release PC in hex per line, in execution order')
    parser.add_argument('--variant', type=Path, nargs='+', action='append', default=[],
                        help='alternate projection of the same traces, in the same order (repeatable)')
    args = parser.parse_args()
    count = len(args.traces)
    if any(len(group) != count for group in args.variant):
        parser.error('each variant needs the same number of traces as the baseline')
    paths = args.traces + [p for group in args.variant for p in group]
    kernel = Kernel(args.kbuild, args.cross)
    base = kernel.addr['__hot_list']
    entries = pinned(args.list.read_text().splitlines())
    functions = {}
    gap = None
    for i, (_, pin, entry) in enumerate(entries[:-1]):
        match = FUNCTION.search(entry)
        end = entries[i + 1][1]
        if i == 0 and pin is None:
            pin = 0
        if not match or pin is None or end is None:
            continue
        name = match[1]
        size = kernel.size.get(name, 0)
        if not size or kernel.addr.get(name) != base + pin or pin + size > end:
            sys.exit(f'check the baseline pins before replay: {name}')
        if name == args.after:
            gap = (base + pin + size + LINE - 1) // LINE, (base + end) // LINE
        elif pin and (base + pin) % LINE == 0 and (base + end) % LINE == 0 and size <= LINE * SETS:
            functions[name] = ((base + pin) // LINE, (size + LINE - 1) // LINE)
    if not gap or gap[0] >= gap[1]:
        sys.exit('no full free line after the specified function')
    traces = [Trace(p, kernel) for p in paths]
    if any(gap[0] <= line < gap[1] for trace in traces for line in trace.lines):
        sys.exit('trace contains executed code in the destination gap')
    print('Baseline misses:', *(sum(t.cost) for t in traces), file=sys.stderr)
    rows = []
    for name, (start, length) in functions.items():
        targets = range(gap[0], gap[1] - length + 1)
        if not targets:
            continue
        changes = [t.deltas(start, length, targets) for t in traces]
        for target, delta in zip(targets, zip(*changes)):
            if any(delta):
                totals = [sum(delta[i:i + count]) for i in range(0, len(delta), count)]
                rows.append((max(0, max(delta)), max(totals), name, hex(target * LINE - base), *delta))
    writer = csv.writer(sys.stdout)
    writer.writerow(['worst_increase', 'worst_total_delta', 'function', 'offset', *paths])
    writer.writerows(sorted(rows))


if __name__ == '__main__':
    main()
