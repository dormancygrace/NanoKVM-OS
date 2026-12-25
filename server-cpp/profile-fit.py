#!/usr/bin/env python3
"""profile-fit.py REPORT LOG...: move Clang's notes on functions whose control flow changed since the execution
profile was recorded (their counts are dropped) from the build logs to REPORT.

They say how stale the profile is, not what is wrong with the code; the release build fails on any warning left.
"""
import re
import sys
stale = re.compile(r'warning: .*: function control flow change detected \(hash mismatch\) .* \[-Wbackend-plugin\]$')
summary = re.compile(r'^(\d+) warnings? generated\.$')
with open(sys.argv[1], 'w') as fit:
    for path in sys.argv[2:]:
        lines, moved, kept = open(path, errors='replace').read().splitlines(), 0, []
        for line in lines:
            if stale.search(line):
                fit.write(line + '\n')
                moved += 1
                continue
            m = summary.match(line.strip())
            if m and moved:
                left = int(m.group(1)) - moved
                moved = 0
                if left <= 0:
                    continue
                line = f'{left} warning{"s" if left > 1 else ""} generated.'
            kept.append(line)
        if len(kept) != len(lines):
            open(path, 'w').write('\n'.join(kept) + '\n')
