#!/usr/bin/env python3
"""The boards of a chip for the server, from devices/*/device.yaml (devices/README.md).

  device-boards.py SOC [OUTPUT]   C++ initializers of nkos::device::Board (server-cpp/src/device/board.hpp)

Without OUTPUT it also checks that the chip of every device has a server part. A build of the server has only its own.

Reads the YAML these files use: nested mappings of plain scalars, and comments. The build machines need no PyYAML.
"""
import pathlib
import re
import sys

DEVICES = pathlib.Path(__file__).resolve().parent.parent / 'devices'
CHOICES = {
    'screen': ('oled', 'lcd'),
    'usb_port_power': ('none', 'board', 'shared', 'pro'),
    'atx_by_default': ('true', 'false'),
    'monitor': ('alpha', 'beta', 'pcie', 'pro'),
}
DEVICE = ('name', 'soc', 'screen', 'usb_port_power', 'atx_by_default', 'boards')
BOARD = ('version', 'monitor', 'atx')
ATX = ('power', 'reset', 'power_led', 'hdd_led')
LINE = re.compile(r'( *)([a-z0-9_-]+):(?: +([A-Za-z0-9][A-Za-z0-9 ._:-]*?))?(?: +#.*)?')


class Invalid(Exception):
    pass


def parse(text):
    root = {}
    stack = [(-1, root)]  # the indentation of each open mapping's key, and the mapping
    for number, line in enumerate(text.splitlines(), 1):
        if not line.strip() or line.lstrip().startswith('#'):
            continue
        m = LINE.fullmatch(line.rstrip())
        if not m:
            raise Invalid(f'line {number}: not "key: value"')
        indent, key, value = len(m[1]), m[2], m[3]
        while indent <= stack[-1][0]:
            stack.pop()
        parent = stack[-1][1]
        if indent != 2 * (len(stack) - 1):
            raise Invalid(f'line {number}: indent by two spaces')
        if key in parent:
            raise Invalid(f'line {number}: "{key}" is there twice')
        parent[key] = value if value is not None else {}
        if value is None:
            stack.append((indent, parent[key]))
    return root


def check(where, mapping, fields, optional=False):
    if not isinstance(mapping, dict):
        raise Invalid(f'{where} needs fields')
    if unknown := set(mapping) - set(fields):
        raise Invalid(f'{where}: unknown field {", ".join(sorted(unknown))}')
    if not optional and (missing := [f for f in fields if f not in mapping]):
        raise Invalid(f'{where}: missing field {", ".join(missing)}')
    for field, value in mapping.items():
        if not isinstance(value, dict if field in ('boards', 'atx') else str):
            raise Invalid(f'{where}: invalid value of {field}')
        if field in CHOICES and value not in CHOICES[field]:
            raise Invalid(f'{where}: {field} is {value}, not one of {", ".join(CHOICES[field])}')


def boards(soc, every_chip):
    out, seen, chips = [], {}, {p.parent.name for p in DEVICES.parent.glob('soc/*/server')}
    for path in sorted(DEVICES.glob('*/device.yaml')):
        try:
            device = parse(path.read_text())
            check('the device', device, DEVICE)
            if device['soc'] not in chips and (every_chip or device['soc'] == soc):
                raise Invalid(f'there is no soc/{device["soc"]}/server')
            if not device['boards']:
                raise Invalid('no boards')
            for board, fields in device['boards'].items():
                check(board, fields, BOARD)
                check(f'{board} atx', fields['atx'], ATX, optional=True)
                if board in seen:
                    raise Invalid(f'board {board} is also in {seen[board]}')
                seen[board] = path.parent.name
                if device['soc'] != soc:
                    continue
                atx = ', '.join(f'.{line} = "{fields["atx"].get(line, "")}"' for line in ATX)
                out.append(f'{{.id = "{board}", .model = "{device["name"]}", .version = "{fields["version"]}", '
                           f'.monitor = "{fields["monitor"]}", .port_power = "{device["usb_port_power"]}", '
                           f'.lcd = {str(device["screen"] == "lcd").lower()}, '
                           f'.atx_by_default = {device["atx_by_default"]}, {atx}}},\n')
        except Invalid as e:
            raise SystemExit(f'{path.relative_to(DEVICES.parent)}: {e}')
    if not out:
        raise SystemExit(f'no device in devices/ has soc: {soc}')
    return ''.join(out)


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    text = boards(sys.argv[1], every_chip=len(sys.argv) == 2)
    if len(sys.argv) == 3:
        pathlib.Path(sys.argv[2]).write_text(text)
    else:
        sys.stdout.write(text)
