#!/usr/bin/env python3
"""The chips and what the package build, the repository and the releases need to know of each.

  chips.py list            the chips, one per line, the SG2002 first
  chips.py addon NAME      those that the add-on is built for (addon_inputs), as a JSON list
  chips.py inputs CHIP NAME  the files of the chip that the add-on is built from
  chips.py feeds           the package directories, each with its architecture
  chips.py publish NAME    a JSON list for the matrix of a job that publishes the add-on: chip, arch (the package
                           directory) and prefix (in the name of the candidate, pages_store.py)
  chips.py shell CHIP      the facts of one as shell variables (chip_arch=...), for eval

They are in soc/<chip>/chip.toml: a chip whose system is built from our packages has one. What works on the packages of
every chip asks here instead of naming one.
"""
from dataclasses import dataclass, field
import json
from pathlib import Path
import re
import shlex
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]


# What follows from the architecture: e_machine and class of its programs, qemu's name of it, its name in the
# output of file(1), and Alpine's root file system of it in platform/sources.lock.
@dataclass(frozen=True)
class Arch:
    elf_machine: str
    elf_class: int
    qemu: str
    file: str
    minirootfs: str


ARCHES = {
    'riscv64': Arch('f3', 64, 'riscv64', 'RISC-V', 'alpine'),
    'aarch64': Arch('b7', 64, 'aarch64', 'ARM aarch64', 'alpine-aarch64'),
    'armv7': Arch('28', 32, 'arm', 'ARM, EABI5', 'alpine-armv7'),
}
# The packages of every chip and the payload directory of each (platform/packages.list). nanokvm-release, which names
# the versions of the others, is the last.
COMMON = {
    'nanokvm-keys': 'keys',
    'nanokvm-base': 'base',
    'nanokvm-kernel': 'kernel',
    'nanokvm-firmware': 'firmware',
    'nanokvm': 'app',
    'nanokvm-web': 'web',
    'nanokvm-zlib': 'zlib',
    'nanokvm-openssl3': 'openssl',
}
RELEASE = {'nanokvm-release': 'release'}
# The first chip: file names and catalogs from before there was a second one do not name it.
FIRST = 'sg2002'


@dataclass(frozen=True)
class Chip:
    name: str
    arch: str              # Alpine's name of the architecture (ARCHES): that of the packages
    feed: str              # the directory of its packages in the repository; two chips of one architecture differ
    qemu_cpu: str = 'max'  # what qemu's user emulation offers its programs in the package and image steps
    cpu: str = 'max'       # qemu's model of its processor, to run what was built for it
    compiler_check: str = ''       # the code generation that nanokvm-llvm's build/check verifies; empty for all
    sdk_output: str = ''           # the output directory of its build in CI, below RUNNER_TEMP
    sdk_executables: tuple = ()    # SDK tools that the build must be able to run
    alpine_groups: tuple = ()      # required package lists in the chip's alpine.sh
    sdk_files: tuple = ()          # what the sdk component must have there
    addon_inputs: dict = field(default_factory=dict)  # add-on: the files of this chip it is built from besides the SDK
    addon_feeds: tuple = ()        # where its add-ons are served, the current directory first
    addons_list: str = ''          # the file of its image that names the add-on repository
    packages: dict = field(default_factory=dict)  # besides COMMON
    base_depends: str = ''         # what nanokvm-base requires besides, where the chip has its shared recipe
    release_depends: str = ''      # what nanokvm-release requires besides; ${V_name} is a version (build-alpine-packages.sh)

    @property
    def all_packages(self):
        return {**COMMON, **self.packages, **RELEASE}

    @property
    def facts(self):
        return ARCHES[self.arch]

    @property
    def infix(self):
        """In the names of its files and artifacts of a release."""
        return '' if self.name == FIRST else self.feed + '-'


def load(path):
    data = tomllib.loads(path.read_text())
    name = path.parent.name
    try:
        chip = Chip(name=name, **{k: tuple(v) if isinstance(v, list) else v for k, v in data.items()})
    except TypeError as error:
        raise ValueError(f'{path}: {error}') from None
    if chip.arch not in ARCHES:
        raise ValueError(f'{path}: unknown architecture {chip.arch!r} (scripts/chips.py, ARCHES)')
    if not re.fullmatch(r'[a-z0-9][a-z0-9_-]*', chip.feed):
        raise ValueError(f'{path}: invalid name {chip.feed!r}')
    if set(chip.packages) & {*COMMON, *RELEASE}:
        raise ValueError(f'{path}: packages lists one that every chip has')
    if not chip.addon_feeds:
        object.__setattr__(chip, 'addon_feeds', (f'addons/{chip.feed}',))
    return chip


def chips(root=ROOT):
    found = [load(path) for path in sorted(Path(root).glob('soc/*/chip.toml'))]
    if not found:
        raise ValueError(f'{root}: no soc/*/chip.toml')
    if len({c.feed for c in found}) != len(found):
        raise ValueError('soc/*/chip.toml: two chips have one package directory')
    return {c.name: c for c in sorted(found, key=lambda c: (c.name != FIRST, c.name))}


def feeds(root=ROOT):
    return {c.feed: c for c in chips(root).values()}


def shell(chip):
    values = {
        'arch': chip.arch, 'feed': chip.feed, 'infix': chip.infix, 'minirootfs': chip.facts.minirootfs,
        'elf_machine': chip.facts.elf_machine, 'elf_class': chip.facts.elf_class, 'file': chip.facts.file,
        'qemu': chip.facts.qemu, 'qemu_cpu': chip.qemu_cpu, 'cpu': chip.cpu, 'compiler_check': chip.compiler_check,
        'sdk_output': chip.sdk_output, 'sdk_files': ' '.join(chip.sdk_files),
        'sdk_executables': ' '.join(chip.sdk_executables),
        'addons_list': chip.addons_list, 'base_depends': chip.base_depends, 'release_depends': chip.release_depends,
        'packages': ' '.join(f'{name}:{payload}' for name, payload in chip.all_packages.items()),
    }
    return ''.join(f'chip_{key}={shlex.quote(str(value))}\n' for key, value in values.items())


def main(args):
    known = chips()
    if args == ['list']:
        print('\n'.join(known))
    elif args == ['feeds']:
        print('\n'.join(f'{c.feed} {c.arch}' for c in known.values()))
    elif len(args) == 2 and args[0] == 'addon':
        print(json.dumps([c.name for c in known.values() if args[1] in c.addon_inputs]))
    elif len(args) == 2 and args[0] == 'publish':
        print(json.dumps([{'chip': c.name, 'arch': c.feed, 'prefix': c.infix}
                          for c in known.values() if args[1] in c.addon_inputs]))
    elif len(args) in (2, 3) and args[0] in ('shell', 'inputs') and args[1] not in known:
        sys.exit(f'chips: no soc/{args[1]}/chip.toml')
    elif len(args) == 2 and args[0] == 'shell':
        print(shell(known[args[1]]), end='')
    elif len(args) == 3 and args[0] == 'inputs':
        print('\n'.join(known[args[1]].addon_inputs[args[2]]))
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main(sys.argv[1:])
