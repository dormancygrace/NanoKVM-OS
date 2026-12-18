# SPDX-License-Identifier: GPL-3.0-only
"""The components pgo.py measures and, with KIND 'llvm', records an execution profile of: one module each
(pgo/README.md, "A component")."""

import importlib
from dataclasses import dataclass, field
from typing import Callable

NAMES = ('server', 'rustdesk', 'zeroclaw', 'libs', 'zerotier')


@dataclass
class Scenario:
    name: str
    weight: float     # the share of the device's running time it stands for (pgo/README.md, "Weights")
    needs: set        # what it needs besides the device: input, media, audio (USB hosts), image, agent, ...
    run: Callable     # run(context) -> what it saw, for the record; raises when the scenario did not work
    describe: str = ''
    seconds: float = field(default=0)


def load(name):
    if name not in NAMES:
        raise SystemExit(f'component {name}: one of {", ".join(NAMES)}')
    return importlib.import_module(f'components.{name}')
