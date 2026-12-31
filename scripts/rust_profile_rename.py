#!/usr/bin/env python3
"""Give the records of an LLVM text profile of Rust code the names of this build.

LLVM finds a function's counters by its symbol. A Rust (v0) symbol names each
crate with a hash of the crate's version and of the hashes of all its
dependencies, and a local function also carries the name of its codegen unit,
which holds the same hash. A new version of one crate therefore renames every
function of every crate that depends on it, although their code is the same.

The build reports each function it finds no counters for, with its symbol, its
codegen unit and the hash of its control flow ('-pgo-warn-missing-function').
A record of the profile is given such a function's name when both are the same
function apart from the crate hashes: the same demangled path with the hashes
left out, the same crates, the same codegen-unit crate and the same control
flow hash. Only one-to-one matches are renamed; where several records match
several functions (the same generic function instantiated for two crates of one
name, or identifiers told apart by a disambiguator that demangling leaves out),
the crate hash changes the one-to-one matches show are written into each
record's symbol, and a record is renamed only for the function whose symbol it
then is, when it is that function's only such record and the function its only
claimant (several codegen units of one crate claiming one local record decide by
the unit's name, or leave it). The result does not depend on the order of the
missing functions. A function whose code changed
keeps no counters, as before. A record that still has a function of this build
(all its crate hashes occur in the build, and a local one's codegen unit too:
the other version of a crate used in two versions, say) keeps its name. The
targets of indirect calls in the value profiles of all records are renamed with
the same map.

As a program: rename PROFILE (.proftext or .proftext.xz) after the warnings in
CARGO_LOG and write OUTPUT.
"""
import argparse
import json
import lzma
import re
import shutil
import subprocess
import sys
from pathlib import Path

MISSING = re.compile(r"^warning: (\S+?): no profile data available for function (\S+) Hash = (\d+)", re.M)
CRATE = re.compile(r"C(s[0-9A-Za-z]*_)?(\d+)")
HASH = re.compile(r"\[[0-9a-f]{1,16}\]")
# Terminal colors (CARGO_TERM_COLOR=always, --color always) around "warning:" and the message.
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")


def missing_functions(log_text):
    """(codegen unit, symbol, control flow hash) of each function the build found no counters for."""
    return sorted(set(MISSING.findall(ANSI.sub("", log_text))))


def _pairs(symbol):
    """(crate name, crate hash) of each crate a v0 symbol spells out."""
    pairs = []
    for m in CRATE.finditer(symbol):
        n = int(m.group(2))
        ident = symbol[m.end():m.end() + n]
        if n and len(ident) == n and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", ident):
            pairs.append((ident, m.group(1) or ""))
    return pairs


def _crates(symbol):
    """The crate names a v0 symbol spells out, sorted."""
    return tuple(sorted(name for name, _ in _pairs(symbol)))


UNIT = re.compile(r"\.([A-Za-z0-9_]+\.[0-9a-f]+-cgu\.\d+)\.rcgu\.o$")


def _tool(command):
    """The output of an LLVM tool; a file it cannot read stops the renaming."""
    run = subprocess.run([str(c) for c in command], capture_output=True, text=True)
    if run.returncode != 0:
        raise SystemExit(f"{' '.join(map(str, command))} failed ({run.returncode}): {run.stderr.strip()}")
    return run.stdout


def build_ids(rlibs, llvm_bin):
    """What this build has: the (crate name, crate hash) pairs its rlibs' symbols spell out, and its codegen units."""
    ids, units = set(), set()
    for rlib in rlibs:
        for symbol in _tool([llvm_bin / "llvm-nm", "--defined-only", "--format=just-symbols", rlib]).split():
            if symbol.startswith("_R"):
                ids.update(_pairs(symbol))
        for member in _tool([llvm_bin / "llvm-ar", "t", rlib]).split():
            m = UNIT.search(member)
            if m:
                units.add(m.group(1))
    return ids, units


def _demangle(symbols):
    """The demangled symbols, crate hashes left out (GNU c++filt reads Rust v0)."""
    out = subprocess.run(["c++filt"], input="\n".join(symbols) + "\n", capture_output=True, text=True, check=True).stdout
    lines = out.split("\n")[:len(symbols)]
    if len(lines) != len(symbols):
        raise SystemExit("c++filt returned fewer lines than it was given")
    return [HASH.sub("", line) for line in lines]


def _hash_changes(pairs):
    """(crate name, old hash) -> new hash, from (old symbol, new symbol) pairs of the same function; a hash seen
    changed to two hashes is left out."""
    seen = {}
    for old, new in pairs:
        a, b = _pairs(old), _pairs(new)
        if len(a) == len(b):
            for (name, x), (other, y) in zip(a, b):
                if name == other and x != y:
                    seen.setdefault((name, x), set()).add(y)
    return {k: v.pop() for k, v in seen.items() if len(v) == 1}


def _rewrite(symbol, changes):
    """The symbol with each crate hash of changes replaced; only by one as long (back references in a v0 symbol
    are offsets into it)."""
    out, pos = [], 0
    for m in CRATE.finditer(symbol):
        n = int(m.group(2))
        ident = symbol[m.end():m.end() + n]
        new = changes.get((ident, m.group(1) or ""))
        if m.group(1) and new and len(new) == len(m.group(1)):
            out += [symbol[pos:m.start(1)], new]
            pos = m.end(1)
    return "".join(out) + symbol[pos:]


def _live(unit, symbol, live):
    ids, units = live
    return set(_pairs(symbol)) <= ids and (not unit or unit in units)


def rename(text, missing, live=None):
    """The profile text with records renamed for the missing functions, and
    {'renamed', 'ambiguous', 'call_targets_renamed'}.

    live: (crate pairs, codegen units) of this build (build_ids()). A record that has a
    function of this build under its name keeps it.
    """
    lines = text.split("\n")
    n = 0
    while n < len(lines) and lines[n].startswith(("#", ":")):
        n += 1
    header, blocks = lines[:n], "\n".join(lines[n:]).split("\n\n")
    records = []
    for i, block in enumerate(blocks):
        b = block.split("\n")
        if len(b) > 2 and b[1] == "# Func Hash:":
            unit, _, symbol = b[0].rpartition(";")
            records.append((i, unit, symbol, b[2]))
    symbols = sorted({r[2] for r in records} | {m[1] for m in missing})
    demangled = dict(zip(symbols, _demangle(symbols))) if symbols else {}

    def key(unit_crate, symbol, flow):
        return unit_crate, demangled[symbol], _crates(symbol), flow

    old = {}
    for i, unit, symbol, flow in records:
        if live is not None and _live(unit, symbol, live):
            continue
        old.setdefault(key(unit.split(".", 1)[0], symbol, flow), []).append(i)
    wanted = {}
    for unit, symbol, flow in missing:
        local = key(unit.split(".", 1)[0], symbol, flow)
        if local in old:
            new_name, k = f"{unit};{symbol}", local
        elif key("", symbol, flow) in old:
            new_name, k = symbol, key("", symbol, flow)
        else:
            continue
        # (A global symbol missing in several codegen units is one name.)
        if new_name not in wanted.setdefault(k, []):
            wanted[k].append(new_name)
    names = {}
    for k, new_names in wanted.items():
        if len(new_names) == 1 and len(old[k]) == 1:
            names[blocks[old[k][0]].split("\n", 1)[0]] = new_names[0]
    # Several records for several functions: matched by their symbols with the crate hashes changed as above.
    changes = _hash_changes((old_name.rpartition(";")[2], new_name.rpartition(";")[2])
                            for old_name, new_name in names.items())
    where = {i: (unit, symbol) for i, unit, symbol, _ in records}
    ambiguous = 0
    for k, new_names in wanted.items():
        if len(new_names) == 1 and len(old[k]) == 1:
            continue
        rewritten = {i: _rewrite(where[i][1], changes) for i in old[k]}
        # Both ways: the records each function could take, and the functions that claim each record.
        candidates = {}
        for new_name in new_names:
            unit, _, symbol = new_name.rpartition(";")
            found = [i for i in old[k] if rewritten[i] == symbol]
            if len(found) > 1:
                found = [i for i in found if where[i][0] == unit]
            candidates[new_name] = found
        claimants = {}
        for new_name, found in candidates.items():
            for i in found:
                claimants.setdefault(i, []).append(new_name)
        for i, claim in claimants.items():
            if len(claim) > 1:
                claimants[i] = [n for n in claim if n.rpartition(";")[0] == where[i][0]]
        for new_name in new_names:
            found = candidates[new_name]
            if len(found) == 1 and claimants[found[0]] == [new_name]:
                names[blocks[found[0]].split("\n", 1)[0]] = new_name
            else:
                ambiguous += 1
    targets = 0
    for i, block in enumerate(blocks):
        b = block.split("\n")
        if b[0] in names:
            b[0] = names[b[0]]
        # Value profiles: '# ValueKind = IPVK_IndirectCallTarget:' sites list 'callee:count'.
        calls = False
        for j in range(1, len(b)):
            if b[j].startswith("# ValueKind ="):
                calls = b[j] == "# ValueKind = IPVK_IndirectCallTarget:"
            elif calls and not b[j].startswith("#"):
                callee, sep, count = b[j].rpartition(":")
                if sep and callee in names:
                    b[j] = f"{names[callee]}:{count}"
                    targets += 1
        blocks[i] = "\n".join(b)
    return "\n".join(header + ["\n\n".join(blocks)]), {"renamed": len(names), "ambiguous": ambiguous,
                                                       "call_targets_renamed": targets}


def available():
    return shutil.which("c++filt") is not None


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("profile", type=Path)
    p.add_argument("cargo_log", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--build", nargs=3, type=Path, metavar=("LLVM-BIN", "MESSAGES", "STD-DIRECTORY"),
                   help="the directory of llvm-nm and llvm-ar, what 'cargo build --message-format=json' printed (it "
                        "names this build's rlibs) and the standard library's directory: a record that still has a "
                        "function of the build keeps its name")
    a = p.parse_args()
    opener = lzma.open if a.profile.suffix == ".xz" else open
    with opener(a.profile, "rt") as f:
        text = f.read()
    live = None
    if a.build:
        llvm_bin, messages, std = a.build
        rlibs = [name for line in messages.read_text().splitlines() if line.startswith("{")
                 for name in json.loads(line).get("filenames") or [] if name.endswith(".rlib")]
        live = build_ids(rlibs + sorted(std.glob("*.rlib")), llvm_bin)
    new, stats = rename(text, missing_functions(a.cargo_log.read_text()), live)
    with (lzma.open(a.output, "wt", preset=9) if a.output.suffix == ".xz" else open(a.output, "w")) as f:
        f.write(new)
    print(f"{stats['renamed']} records renamed, {stats['call_targets_renamed']} indirect-call targets renamed, "
          f"{stats['ambiguous']} functions with more than one match left out", file=sys.stderr)


if __name__ == "__main__":
    main()
