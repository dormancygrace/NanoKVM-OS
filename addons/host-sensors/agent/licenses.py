#!/usr/bin/env python3
"""Write the licences of the crates that are in NanoKVM OS Agent's programs.

  licenses.py OUTPUT TARGET...

Each different text once, below the crates that carry it."""
import json
import subprocess
import sys
from pathlib import Path


def crates(target):
    """The packages that the program for TARGET links, by name and version."""
    data = json.loads(subprocess.check_output(
        ['cargo', 'metadata', '--format-version', '1', '--locked', '--filter-platform', target]))
    nodes = {node['id']: node for node in data['resolve']['nodes']}
    seen, queue = set(), [data['resolve']['root']]
    while queue:
        package = queue.pop()
        if package in seen:
            continue
        seen.add(package)
        queue += [dep['pkg'] for dep in nodes[package]['deps']
                  if any(kind['kind'] is None for kind in dep['dep_kinds'])]
    return {p['id']: p for p in data['packages'] if p['id'] in seen and p['id'] != data['resolve']['root']}


def main():
    packages = {}
    for target in sys.argv[2:]:
        packages.update(crates(target))
    texts, without = {}, []
    for p in sorted(packages.values(), key=lambda p: (p['name'], p['version'])):
        name = f"{p['name']} {p['version']} ({p['license']})"
        files = sorted(f for f in Path(p['manifest_path']).parent.iterdir()
                       if f.is_file() and f.name.upper().startswith(('LICENSE', 'LICENCE', 'COPYING', 'NOTICE', 'COPYRIGHT')))
        if not files:
            without.append(f"{name} {p['repository']}")
        for f in files:
            texts.setdefault(f.read_text(errors='replace').strip(), []).append(name)
    with open(sys.argv[1], 'w') as out:
        out.write('NanoKVM OS Agent contains these Rust libraries.\n')
        if without:
            out.write('\nWithout a licence text in their package:\n' + ''.join(f'  {line}\n' for line in without))
        for text, names in texts.items():
            out.write('\n' + '=' * 78 + '\n' + '\n'.join(dict.fromkeys(names)) + '\n' + '-' * 78 + '\n' + text + '\n')


if __name__ == '__main__':
    main()
