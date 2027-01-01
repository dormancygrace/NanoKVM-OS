# SPDX-License-Identifier: GPL-3.0-only
"""Check each archive contributed live counters before exporting a candidate."""
import hashlib
import json
import lzma
import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from compare import read
from profiles import llvm_stats

work, zsrc, dest = map(Path, sys.argv[1:])
keys = dict(line.split() for line in (work / 'keys').read_text().splitlines())
if set(keys) != {'musl', 'openssl', 'zlib', 'qemu'}:
    raise SystemExit('incomplete component keys')
if str(zsrc) == '--check':
    manifest = json.loads((dest / 'manifest.json').read_text())
    if manifest['chip'] != os.environ['CHIP'] or manifest['components'] != keys:
        raise SystemExit('wrong chip or stale library profile')
    if manifest['sha256'] != hashlib.sha256((dest / 'libs.proftext.xz').read_bytes()).hexdigest():
        raise SystemExit('profile checksum mismatch')
    print('Library profile matches the component keys')
    sys.exit(0)

profile = work / 'traffic.txt'
text = profile.read_text().replace(str(zsrc) + '/', '@ZLIB@/')
if str(work) in text:
    raise SystemExit('unexpected build directory in profile')
active = {name for (name, _), counts in read(profile).items() if any(counts)}
for function in ('snprintf', 'free', 'SSL_read', 'EVP_CipherUpdate', 'compress2', 'inflate', 'vfscanf',
                 '__floatscan'):
    if function not in active:
        raise SystemExit(f'no activity in {function}')

profile.write_text(text)
subprocess.run(['llvm-profdata', 'merge', str(profile), '-o', str(work / 'check.profdata')], check=True)
data = lzma.compress(text.encode())
manifest = {
    'chip': os.environ['CHIP'],
    'commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], text=True).strip(),
    'components': keys,
    'stats': llvm_stats(profile),
    'sha256': hashlib.sha256(data).hexdigest(),
}
dest.mkdir(parents=True, exist_ok=True)
(dest / 'libs.proftext.xz').write_bytes(data)
(dest / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
print(manifest['chip'], manifest['stats'])
