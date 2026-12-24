#!/usr/bin/env python3
"""The capture library's functions, from its header.

  libkvm.py stub kvm_vision.h                    C source that defines them, to link the server against
  libkvm.py check kvm_vision.h SERVER LIBKVM     every one the server calls is in this libkvm.so
"""
from pathlib import Path
import re
import subprocess
import sys


def functions(header):
    text = re.sub(r'/\*.*?\*/|//[^\n]*', '', Path(header).read_text(), flags=re.S)
    names = re.findall(r'^(?!typedef)[a-z][\w ]*[ *](\w+)\(', text, re.M)
    if not names:
        sys.exit(f'{header}: no functions')
    return sorted(set(names))


def symbols(library, defined):
    table = subprocess.check_output(['readelf', '-W', '--dyn-syms', library], text=True)
    rows = [row.split() for row in table.splitlines()]
    return {row[7].split('@')[0] for row in rows if len(row) > 7 and row[4] in ('GLOBAL', 'WEAK') and
            (row[6] != 'UND') == defined}


def main():
    names = functions(sys.argv[2])
    if sys.argv[1] == 'stub':
        print('\n'.join(f'void {name}(void) {{}}' for name in names))
        return
    called = symbols(sys.argv[3], False) & set(names)
    missing = called - symbols(sys.argv[4], True)
    if missing or not called:
        sys.exit(f'{sys.argv[4]} lacks {sorted(missing)}, which {sys.argv[3]} calls')


if __name__ == '__main__':
    main()
