# SPDX-License-Identifier: GPL-3.0-only
"""Execution profiles of one recorded scenario each, and their weighted merge (pgo/README.md).

Each is an LLVM text profile (llvm-profdata merge --text of the .profraw files).

A scenario's counters grow with how long it ran and how busy the program was, so they are first brought to the
same total (the sum of all its counters), then multiplied by the scenario's weight: a weight is the share of the
device's running time the scenario stands for, whatever it took to record it.
"""

import os
import shutil
import subprocess
from pathlib import Path

def llvm_stats(proftext):
    """{'functions', 'functions_ran', 'total'} of an LLVM text profile."""
    stats = {'functions': 0, 'functions_ran': 0, 'total': 0}
    lines = Path(proftext).read_text().splitlines()
    i = 0
    while i < len(lines):
        line = lines[i]
        if line.startswith('# Num Counters:'):
            n = int(lines[i + 1])
            # '# Counter Values:' follows
            values = [int(v) for v in lines[i + 3:i + 3 + n]]
            stats['functions'] += 1
            stats['functions_ran'] += any(values)
            stats['total'] += sum(values)
            i += 3 + n
            continue
        i += 1
    return stats


def tool(kind, name):
    """The path of llvm-profdata: LLVM_PROFDATA, on PATH, or rustup's llvm-tools."""
    path = os.environ.get('LLVM_PROFDATA') or shutil.which('llvm-profdata')
    if not path:
        found = sorted(Path.home().glob('.rustup/toolchains/*/lib/rustlib/*/bin/llvm-profdata'))
        path = str(found[-1]) if found else None
    if not path:
        raise SystemExit('llvm-profdata: set LLVM_PROFDATA or add rustup\'s llvm-tools component')
    return path


def factors(weights, totals):
    """Each scenario's counter multiplier: its weight over its total, so that each scenario's share of the merged
    counts is its weight's share, however many counts it recorded. The smallest multiplier is 1: counters are only
    ever scaled up, so a branch that ran once in some scenario keeps a count (scaling down rounds it to 0, and it
    would then be compiled as never run). The totals are a few 10^9 and the multipliers small: far inside 64
    bits."""
    shares = {name: weights[name] / totals[name] for name in weights if weights[name] > 0 and totals[name] > 0}
    if not shares:
        raise SystemExit('no scenario recorded any counts')
    least = min(shares.values())
    return {name: share / least for name, share in shares.items()}


def merge_llvm(scenarios, weights, output):
    """Merges the LLVM text profiles {name: file} with weights {name: w} into the text profile output (dense: the
    functions that never ran keep their zero counts)."""
    profdata = tool('llvm', 'llvm-profdata')
    totals = {name: llvm_stats(f)['total'] for name, f in scenarios.items()}
    scale = factors(weights, totals)
    # llvm-profdata takes whole-number weights (it multiplies, so nothing rounds to 0): the smallest is 100, which
    # keeps the ratios to 1 %.
    args = [f'--weighted-input={round(scale[name] * 100)},{scenarios[name]}' for name in sorted(scale)]
    subprocess.run([profdata, 'merge', '--text', '-o', str(output), *args], check=True)
    return totals, scale



