#!/usr/bin/env python3
"""Pack a kernel Image as a gzip compressed U-Boot legacy image.

usage: mkuimage.py IMAGE OUTPUT

U-Boot's bootm unpacks such an image to its load address itself, which on
the RV1106 the decompression engine can do (the U-Boot patches under
uboot/), where a zImage unpacks itself with the CPU. IMAGE is the
uncompressed arch/arm/boot/Image, which runs at 0x8000, the start of the
memory plus the kernel's text offset.

The output depends on the input and on the zlib of this Python."""
import gzip
import pathlib
import struct
import sys
import zlib

MAGIC = 0x27051956
LOAD = 0x8000
OS_LINUX, ARCH_ARM, TYPE_KERNEL, COMP_GZIP = 5, 2, 2, 1

image, output = (pathlib.Path(a) for a in sys.argv[1:3])
data = gzip.compress(image.read_bytes(), 9, mtime=0)


def header(crc):
    return struct.pack('>7I4B32s', MAGIC, crc, 0, len(data), LOAD, LOAD, zlib.crc32(data),
                       OS_LINUX, ARCH_ARM, TYPE_KERNEL, COMP_GZIP, b'Linux')


output.write_bytes(header(zlib.crc32(header(0))) + data)
