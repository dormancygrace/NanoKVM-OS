#!/usr/bin/env python3
"""Keep EIP-130 firmware on the device and reproduce the signed BL32 exactly."""

import argparse
import hashlib
from pathlib import Path
import struct
import sys

from axpack import FormatError, HDR_SIZE, SPL_FW, decode, need, pack, split_image

FW_SIZE = 78528


def digest(data):
    return hashlib.sha256(data).digest()


def assemble(template, fw):
    offset, expected_fw, expected_image = struct.unpack_from('<I32s32s', template)
    header = template[68:68 + HDR_SIZE]
    raw = bytearray(template[68 + HDR_SIZE:])
    need(len(fw) == FW_SIZE and digest(fw) == expected_fw,
         'Unsupported EIP-130 firmware in stock SPL')
    need(raw[offset:offset + FW_SIZE] == bytes(FW_SIZE), 'Invalid BL32 template')
    raw[offset:offset + FW_SIZE] = fw
    image = header + pack(bytes(raw))
    need(digest(image) == expected_image, 'BL32 does not match the signed build')
    return image


def prepare(image, fw):
    header, payload = split_image(image)
    raw = bytearray(decode(payload))
    need(header and len(fw) == FW_SIZE and raw.count(fw) == 1,
         'Expected exactly one EIP-130 member in signed BL32')
    offset = raw.index(fw)
    raw[offset:offset + FW_SIZE] = bytes(FW_SIZE)
    template = struct.pack('<I32s32s', offset, digest(fw), digest(image)) + header + raw
    need(fw not in template and assemble(template, fw) == image, 'BL32 round trip failed')
    return template


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prepare', type=Path, metavar='SDK_FIRMWARE')
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = args.source.read_bytes()
    if args.prepare:
        result = prepare(data, args.prepare.read_bytes())
    else:
        with open('/dev/mmcblk0p1', 'rb') as spl:
            spl.seek(SPL_FW)
            result = assemble(data, spl.read(FW_SIZE))
    with args.output.open('xb') as out:
        out.write(result)


if __name__ == '__main__':
    try:
        main()
    except (OSError, FormatError, struct.error) as exc:
        sys.exit(f'BL32 preparation failed. {exc}')
