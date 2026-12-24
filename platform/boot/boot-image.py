#!/usr/bin/env python3
"""Make the boot image of a chip whose kernel and device tree are all of it.

usage: boot-image.py --arch ARCH --load ADDRESS [--compression gzip] KERNEL.lz4 DTB OUTPUT.sd

A FIT with the data inside, as fit-layout.py takes apart. U-Boot checks the
kernel with CRC32, which finds the errors of a card sooner than SHA-256; the
device tree has the SHA-256 that compose-fit puts there for the board.
Needs dtc. The output depends on the inputs only."""
import argparse
import hashlib
import pathlib
import subprocess
import zlib

parser = argparse.ArgumentParser()
parser.add_argument('--arch', required=True)
parser.add_argument('--load', required=True, type=lambda value: int(value, 0), help='where the kernel is unpacked and starts')
parser.add_argument('--compression', default='lz4', choices=('lz4', 'gzip'))
parser.add_argument('kernel', type=pathlib.Path)
parser.add_argument('fdt', type=pathlib.Path)
parser.add_argument('output', type=pathlib.Path)
args = parser.parse_args()


def incbin(path):
    return f'/incbin/("{path.resolve()}")'


digest = hashlib.sha256(args.fdt.read_bytes()).hexdigest()
source = f'''/dts-v1/;
/ {{
    timestamp = <0>;
    description = "NanoKVM OS";
    #address-cells = <1>;
    images {{
        kernel-1 {{
            description = "NanoKVM OS Linux";
            data = {incbin(args.kernel)};
            type = "kernel";
            arch = "{args.arch}";
            os = "linux";
            compression = "{args.compression}";
            load = <{args.load:#x}>;
            entry = <{args.load:#x}>;
            hash-1 {{
                algo = "crc32";
                value = <{zlib.crc32(args.kernel.read_bytes()):#x}>;
            }};
        }};
        fdt-1 {{
            description = "NanoKVM OS board";
            data = {incbin(args.fdt)};
            type = "flat_dt";
            arch = "{args.arch}";
            compression = "none";
            hash-1 {{
                algo = "sha256";
                value = [{digest}];
            }};
        }};
    }};
    configurations {{
        default = "config-1";
        config-1 {{
            kernel = "kernel-1";
            fdt = "fdt-1";
        }};
    }};
}};
'''
subprocess.run(['dtc', '-q', '-I', 'dts', '-O', 'dtb', '-o', str(args.output)], input=source.encode(), check=True)
