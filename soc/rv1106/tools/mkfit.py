#!/usr/bin/env python3
"""Pack a kernel and a device tree into the boot image of Rockchip's U-Boot.

usage: mkfit.py KERNEL DTB OUTPUT

The U-Boot of Luckfox's SDK (boot_fit) reads a FIT with external data from
the boot partition: a header of less than 4 KiB, then each image on a
512-byte boundary, which it reads straight to its load address. The load
addresses 0xffffff00 and 0xffffff01 stand for its fdt_addr_r and
kernel_addr_r. KERNEL is an uncompressed Image: U-Boot moves a zImage to a
4 MiB window below the device tree, which this kernel does not fit.

Needs dtc. The output depends on the two inputs only."""
import hashlib
import pathlib
import subprocess
import sys

HEADER = 0x800
BLOCK = 512

kernel, fdt, output = (pathlib.Path(a) for a in sys.argv[1:4])
images = [('fdt', fdt.read_bytes(), 'flat_dt', 0xffffff00),
          ('kernel', kernel.read_bytes(), 'kernel', 0xffffff01)]

nodes = []
payload = b''
for name, data, kind, load in images:
    digest = hashlib.sha256(data).hexdigest()
    value = ' '.join(digest[i:i + 2] for i in range(0, len(digest), 2))
    kernel_only = f'os = "linux";\n\t\t\tentry = <{load:#x}>;' if kind == 'kernel' else ''
    nodes.append(f'''
\t\t{name} {{
\t\t\tdata-size = <{len(data)}>;
\t\t\tdata-position = <{HEADER + len(payload)}>;
\t\t\ttype = "{kind}";
\t\t\tarch = "arm";
\t\t\tcompression = "none";
\t\t\tload = <{load:#x}>;
\t\t\t{kernel_only}
\t\t\thash {{
\t\t\t\talgo = "sha256";
\t\t\t\tvalue = [{value}];
\t\t\t}};
\t\t}};''')
    payload += data + bytes(-len(data) % BLOCK)

its = f'''/dts-v1/;
/ {{
\ttimestamp = <0>;
\tdescription = "NanoKVM OS: Linux kernel and device tree";
\t#address-cells = <1>;
\timages {{{''.join(nodes)}
\t}};
\tconfigurations {{
\t\tdefault = "conf";
\t\tconf {{
\t\t\tfdt = "fdt";
\t\t\tkernel = "kernel";
\t\t}};
\t}};
}};
'''
# -S fails if the header does not fit
header = subprocess.run(['dtc', '-q', '-I', 'dts', '-O', 'dtb', '-S', str(HEADER)],
                        input=its.encode(), stdout=subprocess.PIPE, check=True).stdout
if len(header) != HEADER:
    sys.exit(f'FIT header is {len(header)} bytes, not {HEADER}')
output.write_bytes(header + payload)
