#!/usr/bin/env python3
"""Rank moves into a gap in a pinned C906 layout using ordered release text addresses."""
import argparse
import csv
import sys
from collections import defaultdict
from copy import copy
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

    def moved(self, start, length, target):
        """Place a previously unmoved function. Keep the original tags as event IDs."""
        child = copy(self)
        child.sets = self.sets.copy()
        child.cost = self.cost.copy()
        affected = set()
        for line in range(start, start + length):
            if line not in self.lines:
                continue
            src, dst = line % SETS, (target + line - start) % SETS
            if src == dst:
                continue
            child.sets[src] = [e for e in child.sets[src] if e[1] != line]
            child.sets[dst] = sorted(child.sets[dst] + self.lines[line])
            affected.update((src, dst))
        for index in affected:
            child.cost[index] = misses(child.sets[index])
        return child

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


def extensions(traces, functions, gap, count, moves, previous, baseline):
    used = {name for name, _ in moves}
    occupied = [(target, target + functions[name][1]) for name, target in moves]
    for name, (start, length) in functions.items():
        if name in used:
            continue
        targets = [t for t in range(gap[0], gap[1] - length + 1)
                   if all(t + length <= lo or t >= hi for lo, hi in occupied)]
        if not targets:
            continue
        changes = [t.deltas(start, length, targets) for t in traces]
        for target, change in zip(targets, zip(*changes)):
            if not any(change):
                continue
            delta = tuple(a + b for a, b in zip(previous, change))
            scores = delta
            if baseline:
                scores = [round(d * 1_000_000 / max(1, b)) for d, b in zip(delta, baseline)]
            totals = [sum(scores[i:i + count]) for i in range(0, len(scores), count)]
            layout = tuple(sorted((*moves, (name, target))))
            yield max(0, max(delta)), max(totals), layout, delta


def search(traces, functions, gap, count, depth, width, relative=False):
    """Retain the best placement per function group, then extend the best groups."""
    baseline = [sum(t.cost) for t in traces] if relative else None
    beam = [((), (0,) * len(traces), traces)]
    for level in range(depth):
        best = {}
        for moves, previous, state in beam:
            for row in extensions(state, functions, gap, count, moves, previous, baseline):
                if depth == 1:
                    yield row
                    continue
                group = tuple(name for name, _ in row[2])
                if group not in best or row < best[group]:
                    best[group] = row
        if not best:
            break
        ranked = sorted(best.values())
        yield from ranked[:width]
        if level + 1 == depth:
            break
        beam = []
        for _, _, moves, delta in ranked[:width]:
            state = traces
            for name, target in moves:
                state = [t.moved(*functions[name], target) for t in state]
            beam.append((moves, delta, state))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kbuild', type=Path, required=True)
    parser.add_argument('--cross', required=True)
    parser.add_argument('--list', type=Path, required=True)
    parser.add_argument('--after', required=True, help='pinned function immediately before the gap')
    parser.add_argument('traces', type=Path, nargs='+', help='one release PC in hex per line, in execution order')
    parser.add_argument('--variant', type=Path, nargs='+', action='append', default=[],
                        help='alternate projection of the same traces, in the same order (repeatable)')
    parser.add_argument('--moves', type=int, default=1, help='maximum number of functions placed together')
    parser.add_argument('--beam', type=int, default=6, help='distinct function groups retained at each depth')
    parser.add_argument('--relative', action='store_true', help='sum relative changes in parts per million')
    args = parser.parse_args()
    if args.moves < 1 or args.beam < 1:
        parser.error('moves and beam must be positive')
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
    rows = search(traces, functions, gap, count, args.moves, args.beam, args.relative)
    writer = csv.writer(sys.stdout)
    columns = ['function', 'offset']
    for i in range(2, args.moves + 1):
        columns.extend((f'function_{i}', f'offset_{i}'))
    score = 'worst_total_ppm' if args.relative else 'worst_total_delta'
    writer.writerow(['worst_increase', score, *columns, *paths])
    for worst, total, layout, delta in sorted(rows):
        pins = [field for name, target in layout for field in (name, hex(target * LINE - base))]
        writer.writerow([worst, total, *pins, *[''] * (len(columns) - len(pins)), *delta])


if __name__ == '__main__':
    main()
