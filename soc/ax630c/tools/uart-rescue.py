#!/usr/bin/env python3
"""Rescue a NanoKVM Pro over its UART console, with nothing on the eMMC but a U-Boot of NanoKVM OS.

  uart-rescue.py PORT stop      stop U-Boot at its prompt when the device restarts, and leave it there
  uart-rescue.py PORT shell     the same, then start the kernel of a slot with a shell in RAM instead of
                                the installed system (--slot A|B, default: the slot that started)

Nothing here writes to the eMMC. Start it first, then restart the device. Close every other
program that reads the port. The shell is on the same port and has no password. It mounts nothing, so
partitions can be written from it:  wget -O /tmp/x http://SERVER/x && dd if=/tmp/x of=/dev/mmcblk0pN
Only the Python standard library is used.
"""
import argparse
import binascii
import os
import re
import select
import struct
import sys
import termios
import time

PROMPT = b'ax630c# '
AUTOBOOT = b'Press "stop" to stop autoboot'  # not the stock U-Boot, which any key may stop
INITRD = 0x64000000
FIT = 0x4a000000
PARTS = ('blkdevparts=mmcblk0:768K(spl),512K(ddrinit),256K(atf),256K(atf_b),1536K(uboot),1536K(uboot_b),1M(env),'
         '6M(logo),6M(logo_b),1M(optee),1M(optee_b),1M(dtb),1M(dtb_b),64M(kernel),64M(kernel_b),128M(boot),-(rootfs)')
READY = 'NKOS-RESCUE-READY'
INIT = f'''#!/bin/sh
export PATH=/sbin:/bin HOME=/root
mount -t proc p /proc; mount -t sysfs s /sys; mount -t devtmpfs d /dev 2>/dev/null
exec </dev/console >/dev/console 2>&1
watchdog -T 60 /dev/watchdog
echo 3 >/proc/sys/kernel/printk
(ip link set eth0 up; udhcpc -i eth0 -s /etc/udhcpc.script -t 20 -b) >/run/net.log 2>&1 &
echo; echo {READY}
while :; do setsid cttyhack sh; sleep 1; done
'''


def cpio(name, data):
    """One executable file as an uncompressed archive the kernel unpacks over its own initramfs."""
    out = b''
    for n, d, mode in ((name, data, 0o100755), ('TRAILER!!!', b'', 0)):
        head = [721, mode, 0, 0, 1, 0, len(d), 0, 0, 0, 0, len(n) + 1, 0]
        out += b'070701' + b''.join(b'%08X' % i for i in head) + n.encode() + b'\0'
        out += bytes(-len(out) % 4) + d
        out += bytes(-len(out) % 4)
    return out


def ramdisk(data):
    """The legacy image header: the U-Boot of a kernel with its initramfs inside takes no bare archive."""
    def header(crc):
        return struct.pack('>7I4B32s', 0x27051956, crc, 0, len(data), 0, 0, binascii.crc32(data),
                           5, 22, 3, 0, b'nkos-rescue')  # Linux, arm64, ramdisk, not compressed
    return header(binascii.crc32(header(0))) + data


class Port:
    def __init__(self, path, log):
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        self.log, self.seen = log, b''
        if os.isatty(self.fd):
            a = termios.tcgetattr(self.fd)
            a[0] = a[1] = a[3] = 0
            a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
            a[4] = a[5] = termios.B115200
            a[6][termios.VMIN], a[6][termios.VTIME] = 0, 0
            termios.tcsetattr(self.fd, termios.TCSANOW, a)

    def pump(self, seconds):
        if select.select([self.fd], [], [], seconds)[0]:
            try:
                data = os.read(self.fd, 4096)
            except BlockingIOError:
                return
            self.seen += data
            self.log.write(data)
            self.log.flush()
            sys.stdout.buffer.write(data)
            sys.stdout.flush()

    def send(self, data):
        while data:
            select.select([], [self.fd], [])
            data = data[os.write(self.fd, data[:16]):]

    def wait(self, pattern, seconds):
        end = time.time() + seconds
        while True:
            m = re.search(pattern, self.seen)
            if m:
                before, self.seen = self.seen[:m.start()], self.seen[m.end():]
                return before
            if time.time() > end:
                return None
            self.pump(0.05)

    def command(self, text, seconds=10):
        """Run one U-Boot command and check its status."""
        self.seen = b''
        self.send(text.encode() + b'; echo rc=$?\r')
        out = self.wait(rb'\nrc=(\d+)\s*\n?', seconds)
        if out is None:
            sys.exit(f'\nNo answer to: {text}')
        status = self.wait(re.escape(PROMPT), 5)
        if status is None:
            sys.exit('\nThe prompt did not come back')
        return out


def stop(port, seconds):
    print('Waiting for U-Boot. Restart the device now.', flush=True)
    if port.wait(re.escape(AUTOBOOT), seconds) is None:
        sys.exit('\nU-Boot did not start.')
    end = time.time() + 15
    while port.wait(re.escape(PROMPT), 0.05) is None:
        port.send(b'stop')
        if time.time() > end:
            sys.exit('\nU-Boot did not stop.')
    port.send(b'\x03')
    time.sleep(0.5)
    port.command('true')


def upload(port, data, at):
    data += bytes(-len(data) % 4)
    for i in range(0, len(data), 32):
        words = [f'mw.l {at + i + j:x} {int.from_bytes(data[i + j:i + j + 4], "little"):x}'
                 for j in range(0, len(data[i:i + 32]), 4)]
        port.command('; '.join(words))
    out = port.command(f'crc32 {at:x} {len(data):x}')
    if b'%08x' % binascii.crc32(data) not in out:
        sys.exit('\nThe upload is damaged. Nothing was started; run this again.')
    return len(data)


def load(port, lba, dst, most, blocks):
    port.command(f'setenv lba ${{{lba}}}; setenv dst {dst}; setenv max {most}; setenv maxblks {blocks}')
    if not succeeds(port, 'run axload'):
        sys.exit('\nThis slot has no good kernel. Try the other one with --slot.')


def succeeds(port, command):
    out = port.command(f'if {command}; then echo load-ok; else echo load-bad; fi', 30)
    return b'\nload-ok' in out.replace(b'\r', b'')


def load_system(port, slot, init):
    """What bootstock of U-Boot does, with init over the one of the slot; the command that starts the kernel."""
    if slot:
        port.command(f'setenv bootsystem {slot}')
    port.command('run bootslot')
    port.command('mmc dev 0')
    load(port, 'dlba', '${fdt_addr_r}', '100000', '800')
    load(port, 'klba', f'{FIT:x}', '2000000', '20000')
    if succeeds(port, f'imxtract {FIT:x} ramdisk-1 {INITRD:x}'):
        size = re.search(rb'\nsize=([0-9a-f]+)', port.command('echo size=${filesize}').replace(b'\r', b''))
        end = INITRD + (int(size[1], 16) + 3 & ~3)
        end += upload(port, init, end)
        start = f'bootm {FIT:x} {INITRD:x}:{end - INITRD:x} ${{fdt_addr_r}}'
    else:
        # An older system: the partition holds the kernel alone, with its initramfs inside.
        load(port, 'klba', '${kernel_addr_r}', '2000000', '20000')
        start = f'booti ${{kernel_addr_r}} {INITRD:x}:{upload(port, ramdisk(init), INITRD):x} ${{fdt_addr_r}}'
    port.command('fdt addr ${fdt_addr_r}; fdt resize 1000')
    port.command('setenv bootargs mem=824M console=ttyS0,115200n8 earlycon=uart8250,mmio32,0x4880000 loglevel=4 ' + PARTS)
    return start


def arm_watchdog(port):
    """Give the kernel the running watchdog it expects: a hang ends in a restart."""
    port.command('mw.l 0x04840030 61696370; mw.l 0x04840030 0; mw.l 0x04840000 1')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('port')
    p.add_argument('action', choices=['stop', 'shell'])
    p.add_argument('--slot', choices=['A', 'B'])
    p.add_argument('--keep-slot', action='store_true',
                   help='start this slot again after the shell; without it the loader changes to the other one')
    p.add_argument('--log', default='uart-rescue.log')
    p.add_argument('--wait', type=int, default=600, help='seconds to wait for U-Boot')
    args = p.parse_args()
    port = Port(args.port, open(args.log, 'ab'))
    stop(port, args.wait)
    port.command('mw.l 0x04840000 0')  # the watchdog would reset an open prompt after some minutes
    if args.action == 'stop':
        print('\nU-Boot waits at its prompt. "reset" starts the device again.')
        return
    if args.keep_slot:
        port.command('if test "${bootsystem}" = B; then mw.l 0x02390028 20; else mw.l 0x02390028 10; fi')
    start = load_system(port, args.slot, cpio('init', INIT.encode()))
    arm_watchdog(port)
    port.seen = b''
    port.send(f'{start}\r'.encode())
    if port.wait(READY.encode() + rb'\s', 90) is None:
        sys.exit('\nThe rescue shell did not start.')
    port.send(b'\r')
    if port.wait(rb'# ', 10) is None:
        sys.exit('\nNo shell prompt.')
    print('\nThe rescue shell runs on this port. "reboot -f" starts the device again.')


if __name__ == '__main__':
    main()
