#!/usr/bin/env python3
"""Expose the component builder's input identities and output ownership to CI."""
import argparse
from pathlib import Path
import runpy

builder = runpy.run_path(str(Path(__file__).with_name('build-components.py')))
components = builder['COMPONENTS']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest='mode', required=True)
    inputs = modes.add_parser('inputs')
    inputs.add_argument('out', type=Path)
    manifest = modes.add_parser('filter')
    manifest.add_argument('manifest', type=Path)
    manifest.add_argument('components', nargs='+', choices=list(components))
    args = parser.parse_args()
    if args.mode == 'inputs':
        for name, digest in builder['fingerprints'](builder['ROOT'], args.out).items():
            print(name, digest)
    else:
        roots = {path.removeprefix('images/') for name in args.components
                 for path in components[name][3] if path.startswith('images/')}
        for line in args.manifest.read_text().splitlines():
            _, name = line.split('  ', 1)
            if name in roots or any(parent.as_posix() in roots for parent in Path(name).parents):
                print(line)


if __name__ == '__main__':
    main()
