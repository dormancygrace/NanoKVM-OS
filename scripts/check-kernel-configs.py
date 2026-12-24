#!/usr/bin/env python3
"""Check that the kernel of every chip has what the system needs (platform/kernel/required.config).

A chip starts with the features of the others: one that is missing shows only when somebody uses it."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]


def enabled(path):
    return set(re.findall(r'^(CONFIG_\w+)=[ym]$', path.read_text(), re.M))


def main():
    required = [line for line in (ROOT / 'platform/kernel/required.config').read_text().splitlines()
                if line and not line.startswith('#')]
    configs = sorted(ROOT.glob('soc/*/kernel/config'))
    if not configs or not required:
        sys.exit('check-kernel-configs: nothing to check')
    failed = False
    for path in configs:
        have = enabled(path)
        for line in required:
            option, _, other = line.partition(' unless ')
            if option not in have and other not in have:
                print(f'{path.relative_to(ROOT)}: {option} is off (platform/kernel/required.config)')
                failed = True
    if failed:
        sys.exit(1)
    print(f'{len(configs)} kernel configurations have the {len(required)} required options')


if __name__ == '__main__':
    main()
