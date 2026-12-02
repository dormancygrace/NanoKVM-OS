"""Keep the currently pinned top-level files in the runner's downloads snapshot."""

from pathlib import Path
import sys

downloads = Path(sys.argv[1])
sources = Path('platform/sources.lock')
pinned = set()
for line in sources.read_text().splitlines():
    fields = line.split()
    if fields and not fields[0].startswith('#'):
        name, url = fields[:2]
        pinned.add(name + '.tar' if url.endswith('.git') else url.rsplit('/', 1)[1])

# Fetch has verified every pin. Refuse a partial directory or a different layout.
if not pinned or any(not (downloads / name).is_file() for name in pinned):
    sys.exit('Missing pinned downloads before cache save')

# Buildroot manages its own subdirectory, including sources for license bundles.
for path in downloads.iterdir():
    if path.is_file() and path.name not in pinned:
        print(f'Drop superseded download {path.name} ({path.stat().st_size} bytes)')
        path.unlink()
