# SPDX-License-Identifier: GPL-3.0-only
"""How close two execution profiles of a component are, in the terms the compiler uses them (pgo/README.md, "Without
a device"): pgo.py compare.

Clang and rustc take from a profile which blocks and functions are hot (their counts are among those that make up 99 %
of all) or cold (outside 99.9999 %) and, within a function, how often each branch goes which way. So:

  same code    of the reference's counts in hot functions, the share in functions the other build has too with the
               same control flow. The rest is code that changed between the two builds: it says nothing about the
               load, and the figures below leave it out
  hot found    the share in functions the other profile has hot too
  hot as cold  the share in functions the other profile has as cold or never run: compiled for size, the harm a
               wrong profile does
  branches     within the functions both ran, how alike the counters are divided (1: the same shares), weighted by
               the reference's counts
"""
import lzma
import re
import subprocess
from pathlib import Path

HOT, COLD = 0.99, 0.999999
# Two profiles are of the same load within these.
SAME_CODE, HOT_FOUND, AS_COLD, BRANCHES = 0.9, 0.95, 0.01, 0.9


def read(path):
    """{(function, control flow hash): counters} of an LLVM text profile, .xz or plain."""
    path = Path(path)
    # libc++ marks its functions with its version (B9nqe230107): another release's are the same functions. A static
    # function of a crate's C code has the path of Cargo's registry in its name.
    lines = re.sub(r'(?<=B9nqe)[0-9]{6}|(?m:^)/\S*?/registry/src/[^/]*/', '', (lzma.open(path, 'rt') if path.suffix == '.xz' else path.open()).read()).splitlines()
    records = [(lines[i - 1], lines[i + 1], [int(v) for v in lines[i + 5:i + 5 + int(lines[i + 3])]])
               for i, line in enumerate(lines) if line == '# Func Hash:']
    if not records:
        raise SystemExit(f'{path}: no functions')
    found = {}
    for name, (_, code, counters) in zip(plain([r[0] for r in records]), records, strict=True):
        same = found.setdefault((name, code), [0] * len(counters))
        found[name, code] = [a + b for a, b in zip(same, counters, strict=True)]
    return found


def plain(names):
    """The names without what differs between two builds of the same code: a Rust name holds hashes of its crates,
    and a local one's codegen unit another (scripts/rust_profile_rename.py). Those are demangled without them."""
    rust = [i for i, name in enumerate(names) if name.rpartition(';')[2].startswith('_R')]
    if not rust:
        return names
    text = '\n'.join(names[i].rpartition(';')[2] for i in rust) + '\n'
    out = subprocess.run(['c++filt'], input=text, capture_output=True, text=True, check=True).stdout.splitlines()
    names = list(names)
    for i, name in zip(rust, out, strict=True):
        names[i] = re.sub(r'\[[0-9a-f]{1,16}\]', '', name)
    return names


def thresholds(profile):
    """The smallest count that is hot and the largest that is cold (LLVM's ProfileSummary)."""
    counts = sorted((v for counters in profile.values() for v in counters if v), reverse=True)
    if not counts:
        raise SystemExit('no nonzero counters in the selected functions of a profile')
    total, so_far, hot, cold = sum(counts), 0, None, 0
    for v in counts:
        so_far += v
        if hot is None and so_far >= total * HOT:
            hot = v
        if so_far >= total * COLD:
            cold = v
            break
    return hot, cold


def compare(reference, other):
    r_hot, _ = thresholds(reference)
    o_hot, o_cold = thresholds(other)
    result = {'functions': len(reference), 'same': len(reference.keys() & other.keys())}
    total = hot = found = lost = alike = both = 0
    worst, changed = [], []
    for name, counters in reference.items():
        ran = sum(counters)
        if not ran:
            continue
        total += ran
        theirs = other.get(name)
        if max(counters) >= r_hot and theirs is None:
            changed.append((ran, 'not in the other build', name[0]))
        elif max(counters) >= r_hot:
            hot += ran
            most = max(theirs)
            if most >= o_hot:
                found += ran
            else:
                lost += ran * (most <= o_cold)
                worst.append((ran, 'cold' if most <= o_cold else 'neither hot nor cold', name[0]))
        if theirs and (other_total := sum(theirs)):
            both += ran
            alike += ran * sum(min(a / ran, b / other_total) for a, b in zip(counters, theirs, strict=True))
    if not hot:
        raise SystemExit('the two profiles have no hot function in common')
    gone = sum(n for n, _, _ in changed)
    result.update(same_code=hot / (hot + gone), hot_found=found / hot, hot_as_cold=lost / hot, branches=alike / both if both else 0,
                  worst=[(n / total, how, name) for found in (changed, worst)
                         for n, how, name in sorted(found, reverse=True)[:5]])
    return result


def report(reference, other, without=None):
    """The comparison both ways: what the reference has and the other lacks, and the reverse. without: leaves out the
    functions whose names have this expression."""
    if without:
        reference, other = ({k: v for k, v in p.items() if not re.search(without, k[0])} for p in (reference, other))
    rows = [('reference', compare(reference, other)), ('other', compare(other, reference))]
    print('| hot functions of | same code in the other | hot there | cold there | branches alike | functions, the same in both |')
    print('|---|---|---|---|---|---|')
    for name, r in rows:
        print(f'| {name} | {r["same_code"]:.1%} | {r["hot_found"]:.1%} | {r["hot_as_cold"]:.2%} | {r["branches"]:.1%} | '
              f'{r["functions"]}, {r["same"]} |')
    for name, r in rows:
        for share, how, function in r['worst']:
            print(f'- hot in {name} ({share:.2%} of its counts), {how} there: `{function[:120]}`')
    r = rows[0][1]
    # What only the other has in its build is a newer program, but a load of its own shows both ways.
    alike = (r['same_code'] >= SAME_CODE and r['branches'] >= BRANCHES
             and all(row['hot_found'] >= HOT_FOUND and row['hot_as_cold'] < AS_COLD for _, row in rows))
    print(f'\n{"The same load" if alike else "Not shown to be the same load"}'
          f'{f", without the functions {without}" if without else ""} '
          f'(the limits: hot there {HOT_FOUND:.0%} and cold there under {AS_COLD:.0%} both ways; for the reference '
          f'same code {SAME_CODE:.0%} and branches {BRANCHES:.0%}).')
    return r
