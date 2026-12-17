"""soc/sg2002/kernel/hot-text.lds and a built kernel, for pin.py, check.py and relocate.py (docs/KERNEL-HOT-TEXT.md).

The list is a sequence of lines: entries (KEEP(*(.text.NAME)) for a function, KEEP(*:path.o(.text)) for an
assembly object), each optionally preceded by its pin ('. = MAX(., __hot_list + OFFSET);'), then the hand-placed
slots from the first '__hot_NAME = .;' on."""
import re
import subprocess
from pathlib import Path

PIN = re.compile(r'\s*\. = MAX\(\., __hot_list \+ (0x[0-9a-f]+)\);$')
FUNCTION = re.compile(r'KEEP\(\*\(\.text\.(.+?)\)\)$')
OBJECT = re.compile(r'KEEP\(\*:(\S+?)\(\.text\)\)$')
SLOT = re.compile(r'\s*__hot_(?!list\b)\w+ = \.;$')


def run(*cmd):
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout


def pinned(lines):
    """(line index, pin, entry line) for each entry before the first slot; pin is None for an unpinned entry."""
    out = []
    pin = None
    for i, line in enumerate(lines):
        if SLOT.match(line):
            break
        m = PIN.match(line)
        if m:
            pin = int(m[1], 16)
        elif 'KEEP(' in line:
            out.append((i, pin, line))
            pin = None
    return out


class Kernel:
    """The text symbols of a kernel build directory (O=): address and size of each name, lowest address first."""

    def __init__(self, kbuild, cross):
        self.kbuild, self.cross = Path(kbuild), cross
        self.addr, self.size = {}, {}
        for line in run(cross + 'nm', '-n', '-S', str(self.kbuild / 'vmlinux')).splitlines():
            f = line.split()
            if len(f) in (3, 4) and f[-2] in 'tT' and f[-1] not in self.addr:
                self.addr[f[-1]] = int(f[0], 16)
                self.size[f[-1]] = int(f[1], 16) if len(f) == 4 else 0

    def where(self, entry):
        """Address of an entry; an assembly object takes the address most of its symbols share."""
        m = FUNCTION.search(entry)
        if m:
            return self.addr.get(m[1])
        m = OBJECT.search(entry)
        if not m:
            return None
        found = []
        for line in run(self.cross + 'objdump', '-t', str(self.kbuild / m[1])).splitlines():
            f = line.split()
            if len(f) >= 6 and f[3] == '.text' and f[-1] in self.addr:
                found.append(self.addr[f[-1]])
        # a name can also be an alias of a C function elsewhere (memcpy of __memcpy)
        return min(set(found), key=lambda x: (-found.count(x), x)) if found else None
