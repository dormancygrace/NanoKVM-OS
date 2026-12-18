#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""profile_fit.py COMPONENT PROFILE SHOWN LOG...: how well a GCC or Clang execution profile fits the sources a build compiled
(pgo/README.md, "When to record again"), as the JSON line of profile-fit.json.

From the compiler's warnings in the build logs (the build passes -Wmissing-profile and keeps coverage mismatches as
warnings): functions that lost their counts (their control flow changed), functions whose lines only moved (counts
kept) and units the recording did not run. The provenance is that of the manifest next to the profile when it names
this very file by its SHA-256, unknown otherwise. SHOWN is the profile's name in the report.
"""
import hashlib
import json
import re
import sys
from pathlib import Path


def fit(component, profile, shown, logs):
    text = ''.join(Path(p).read_text(errors='replace') for p in logs if Path(p).is_file())
    dropped = len(re.findall(r'does not match its profile data|profile data may be corrupted|profile for function .*? not found in profile data'
                             r'|function control flow change detected \(hash mismatch\)', text))
    moved = len(re.findall(r'source locations for function .* have changed', text))
    missing = len(re.findall(r'profile count data file not found', text))
    digest = hashlib.sha256(Path(profile).read_bytes()).hexdigest()
    try:
        rec = json.loads((Path(profile).parent / 'manifest.json').read_text()).get('recorded', {})
    except (FileNotFoundError, ValueError):
        rec = {}
    if rec.get('sha256') != digest:
        rec = {}
    ran = rec.get('functions_ran') or 0
    return {'component': component, 'profile': shown, 'profile_sha256': digest,
            'recorded': (rec.get('source') or 'unknown')[:10], 'dropped': dropped, 'moved': moved,
            'units_without_profile': missing, 'functions_ran': ran, 'stale': bool(ran) and dropped * 10 > ran}


if __name__ == '__main__':
    if len(sys.argv) < 5:
        raise SystemExit(__doc__)
    r = fit(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:])
    print(json.dumps(r))
    print(f"{r['component']} profile fit: {r['dropped']} functions without counts, {r['moved']} with moved lines, "
          f"{r['units_without_profile']} units without a profile", file=sys.stderr)
