"""Summarize successful execve(2) calls, including split strace lines."""
from collections import Counter
from pathlib import Path
import re
import sys

suspect = re.compile(r'(^|-)(gcc|g\+\+|cc|c\+\+|cc1|cc1plus|collect2|ld|ld\.bfd|ld\.gold|as|gcc-ar|gcc-nm|gcc-ranlib)(-\d+)?$')
bad = Counter()
total = Counter()
root = Path(sys.argv[1])
traces = sorted(root.glob("*.trace"))
missing = set(sys.argv[2:]) - {trace.stem for trace in traces}
if missing:
    raise SystemExit(f"Missing traces: {sorted(missing)}")
for trace in traces:
    tools = Counter()
    pending = {}
    for line in trace.read_text(errors='replace').splitlines():
        if 'execveat(' in line:
            raise SystemExit('Unexpected execveat, audit this trace manually')
        pid = line.partition(' ')[0]
        if '<... execve resumed>' in line:
            line = pending.pop(pid).replace('<unfinished ...>', '') + line
        if 'execve(' not in line:
            continue
        if '<unfinished ...>' in line:
            pending[pid] = line
            continue
        if not re.search(r'\)\s+= 0$', line):
            continue
        path = re.search(r'execve\("([^"]+)",', line)
        if not path:
            raise SystemExit(f'Incomplete execve path in {trace} for PID {pid}')
        name = Path(path[1]).name
        tools[name] += 1
        if suspect.search(name) and not re.fullmatch(r'llvm-as(-\d+)?', name):
            bad[(trace.stem, name)] += 1
    if pending or not tools:
        raise SystemExit(f'incomplete trace {trace}')
    total.update(tools)
    print(trace.stem, sum(tools.values()), {k:v for k,v in tools.items() if any(s in k for s in ('clang','llvm','lld'))})
print('Total', sum(total.values()), 'tool invocations')
if bad or not total:
    raise SystemExit(f'Failed: {bad}')
print('No GCC, G++, cc, c++, cc1, cc1plus, collect2 or gas executable observed. Plain ld is forbidden.')
