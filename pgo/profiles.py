# SPDX-License-Identifier: GPL-3.0-only
"""Execution profiles of one recorded scenario each, and their weighted merge (pgo/README.md).

Two kinds:
  gcc   a directory of .gcda files (GCC's -fprofile-generate counters, one file per object);
  llvm  an LLVM text profile (llvm-profdata merge --text of the .profraw files).

A scenario's counters grow with how long it ran and how busy the program was, so they are first brought to the
same total (the sum of all its counters), then multiplied by the scenario's weight: a weight is the share of the
device's running time the scenario stands for, whatever it took to record it.
"""

import os
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

GCDA_MAGIC = 0x67636461  # 'gcda'
TAG_FUNCTION = 0x01000000
TAG_ARCS = 0x01A10000


def gcda_stats(path):
    """(functions, functions that ran, sum of arc counters) of one .gcda file."""
    data = Path(path).read_bytes()
    if len(data) < 16:
        raise ValueError(f'{path}: too short for a .gcda file')
    magic, = struct.unpack_from('<I', data, 0)
    if magic != GCDA_MAGIC:
        raise ValueError(f'{path}: not a .gcda file of this byte order')
    pos, functions, ran, total = 16, 0, 0, 0
    in_function_sum = 0
    while pos + 8 <= len(data):
        tag, length = struct.unpack_from('<Ii', data, pos)
        pos += 8
        if tag == TAG_FUNCTION:
            if functions and in_function_sum:
                ran += 1
            functions += 1
            in_function_sum = 0
        size = abs(length)  # a negative length: counters that are all zero, not stored
        if tag == TAG_ARCS and length > 0:
            counts = struct.unpack_from(f'<{length // 4}I', data, pos)
            arcs = sum(counts[i] | counts[i + 1] << 32 for i in range(0, len(counts), 2))
            total += arcs
            in_function_sum += arcs
        if length > 0:
            pos += size
    if functions and in_function_sum:
        ran += 1
    return functions, ran, total


def gcc_stats(directory):
    """{'files', 'functions', 'functions_ran', 'total'} of a directory of .gcda files."""
    files = sorted(Path(directory).rglob('*.gcda'))
    stats = {'files': len(files), 'functions': 0, 'functions_ran': 0, 'total': 0}
    for f in files:
        functions, ran, total = gcda_stats(f)
        stats['functions'] += functions
        stats['functions_ran'] += ran
        stats['total'] += total
    return stats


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
    """The path of a profile tool. gcov-tool must be the cross toolchain's own (GCOV_TOOL, or
    riscv64-buildroot-linux-musl-gcov-tool on PATH: buildroot-output/host/bin of a platform build): another GCC's
    refuses the counters' format version. llvm-profdata: LLVM_PROFDATA, on PATH, or rustup's llvm-tools."""
    if name == 'gcov-tool':
        path = os.environ.get('GCOV_TOOL') or shutil.which('riscv64-buildroot-linux-musl-gcov-tool')
        if not path:
            raise SystemExit('the toolchain\'s gcov-tool: set GCOV_TOOL to OUTPUT/buildroot-output/host/bin/'
                             'riscv64-buildroot-linux-musl-gcov-tool of a platform build')
        return path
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


def merge_gcc(scenarios, weights, output, seconds=None):
    """Merges the .gcda directories {name: dir} with weights {name: w} into the directory output. seconds
    ({name: s}): each scenario's counters per second of it instead of per its total (a library many programs use:
    pgo/README.md, "Weights")."""
    gcov_tool = tool('gcc', 'gcov-tool')
    totals = {name: gcc_stats(d)['total'] for name, d in scenarios.items()}
    scale = factors(weights, seconds or totals)
    output = Path(output)
    if output.exists():
        shutil.rmtree(output)
    # gcov-tool rewrite -s takes a fractional factor; merge -w truncates its weights to whole numbers. So each
    # scenario is scaled on its own, then the scaled directories are added up with weight 1.
    with tempfile.TemporaryDirectory() as tmp:
        merged = None
        for n, name in enumerate(sorted(scale)):
            scaled = Path(tmp) / f's{n}'
            subprocess.run([gcov_tool, 'rewrite', '-s', f'{scale[name]:.9f}', '-o', str(scaled), str(scenarios[name])],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if merged is None:
                merged = scaled
                continue
            out = Path(tmp) / f'm{n}'
            subprocess.run([gcov_tool, 'merge', '-o', str(out), str(merged), str(scaled)], check=True,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            merged = out
        shutil.copytree(merged, output)
    return totals, scale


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



