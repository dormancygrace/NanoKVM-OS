# AX630C (NanoKVM Pro)

The Sipeed NanoKVM Pro is built on the Axera AX630C (two Cortex-A53 cores,
1 GiB DDR, 32 GB eMMC). This directory holds the mainline kernel for it and
the tools to boot that kernel from the stock loader chain. The video path
(HDMI receiver, capture and encoder) is not part of it yet, and there is no
NanoKVM OS root filesystem for the Pro yet: the kernel carries a bring-up
initramfs.

| Path | Contents |
|---|---|
| `kernel/` | Patches for Linux 7.3.9 (applied after `platform/kernel/`) and the kernel `config` |
| `bringup/` | The bring-up `/init`, its DHCP script and `initramfs.sh`, which stages the initramfs |
| `tools/axpack.py` | Packs a file into a GZIPD payload and signs it into an Axera boot image |
| `build-kernel.sh` | Builds the kernel, the dtb and both boot images |

## Kernel

The SoC drivers come from [open-nanokvm-pro](https://github.com/GoogleBot42/open-nanokvm-pro),
which brought mainline Linux up on the Pro: the clock and reset controller,
pin controller, GPIO, watchdog, Ethernet (stmmac) and USB (DWC3) glue, the
eMMC controller integration, PWM, I2S, the panel and the HDMI receiver's
management driver, the device tree and the bring-up `/init`. They are GPL-2.0
and taken unchanged; patches 0001-0013 and 0015 keep their author.

On top of them:

- `0014` adds the Axera platform to `arch/arm64/Kconfig.platforms`.
- `0016`-`0017` are the Cadence SD4HC command queue (CQE) support posted to
  linux-mmc (v4), and `0018` fixes its review findings. CQE is only used
  when the device tree names a `cqhci` register range; the Pro's device tree
  does not (see Status).
- `0019` adds `ax630c-nanokvm-pro-stock.dts` for the stock loader chain:
  U-Boot replaces its bootargs from the environment, the HDMI capture path
  stays off, and the eMMC runs HS400 with enhanced strobe at 200 MHz.

The config starts from arm64 `allnoconfig` with the SoC-independent options
of the SG2002 kernel, the AX630C drivers and ext4. All drivers are built in.

## Boot chain

The stock chain is SPL, TF-A and U-Boot 2020.04 on two slots (A and B). For
each slot U-Boot reads the kernel and the dtb raw from their partitions
(`kernel`/`kernel_b`, `dtb`/`dtb_b`), decompresses them with the GZIPD
hardware block and boots the Image. A partition holds an image in Axera's
format:

- a 1 KiB header: a word sum over words 2..253 at offset 0, the magic
  0x55543322, the capability word 0x54FAFE, the payload size, a word sum of
  the payload, the RSA public key and a PKCS#1 v1.5 SHA-256 signature of the
  payload. The signature is only checked when secure boot is fused, which it
  is not on the Pro; `axpack.py sign` uses the SDK's `imgsign/private.pem`,
  the key of the stock images.
- the GZIPD payload: a 16-byte header (`"20"`, block count, output size,
  input size, CRC-32/MPEG-2 of the rest), then blocks.

A GZIPD block is a 16-byte header (data length, CRC of the data, output end
in 8-byte units, CRC of the output), 720 bytes of Huffman tables and the
bit stream. The format is close to DEFLATE with fixed-layout canonical
tables: 512 literal/length symbols (256 literals, match lengths 3-258), code
lengths up to 21, DEFLATE distance codes up to 14 bits, codes read MSB first.
`axpack.py` writes tables that give every symbol a code, so no escape codes
are needed. The hardware adds three rules, found on a Pro:

- a 20-bit table field counts the block's 4096-token groups minus one; the
  block decodes that many whole groups, so a block that is not the last must
  hold an exact multiple of 4096 tokens;
- the window is 4095 bytes: a match at distance 4096 decodes wrong;
- history carries across blocks.

`axpack.py` therefore packs the whole kernel into one block (7.4 MB for a
13.7 MiB Image). U-Boot ignores the GZIPD result and boots whatever comes
out, so check a new payload on the device first: decompress it with the
GZIPD block from the stock system and compare its sha256 with the input.

## Booting slot B

The stock system arms slot B for one boot; its SPL clears the request, so
the boot after it is slot A again. This makes slot B a safe test slot:

1. Save `kernel_b` and `dtb_b` (partitions 15 and 13; check the names in
   `/sys/block/mmcblk0/mmcblk0p*/uevent`).
2. Write `kernel.img` to `kernel_b` and `dtb.img` to `dtb_b`, then read
   them back and compare.
3. `devmem 0x0239002C 32 0x1FFF000` (clear the bring-up milestone bits),
   `/etc/init.d/S99checkboot systemB`, check that `devmem 0x02390024`
   reads 0x38, then `reboot` in the foreground.
4. The kernel boots with the bring-up `/init`: it mounts the stock root
   file system read-only to take the MAC address, root's password hash and
   `authorized_keys`, brings up eth0 with DHCP and starts dropbear. It
   keeps the watchdog fed for 300 s (an hour after `touch /run/keepalive`),
   then reboots into slot A.
5. Back on the stock system, `devmem 0x02390024` shows the milestone bits
   12-24, and the kernel log is in the ramoops console zone at 0x480d8000
   and in the `/init` log copy at 0x480e8000.
6. Write the saved partitions back.

## Build

```
soc/ax630c/build-kernel.sh -o OUT -s SYSROOT -k private.pem
```

LLVM 23 and dtc come from PATH. SYSROOT is an Alpine 3.25 aarch64 root for
the initramfs, for example:

```
apk.static --arch aarch64 --root SYSROOT --initdb --keys-dir /etc/apk/keys \
  -X https://dl-cdn.alpinelinux.org/alpine/v3.25/main \
  -X https://dl-cdn.alpinelinux.org/alpine/v3.25/community \
  add alpine-baselayout busybox-static dropbear musl-dev compiler-rt linux-headers
```

`busybox --list` runs the aarch64 busybox through `qemu-aarch64` or binfmt.

## Status

Measured on one Pro booted from slot B:

| | |
|---|---|
| eMMC | HS400 enhanced strobe, 200 MHz, 1.8 V, 8-bit: 210 MB/s sequential read, about 11,800 random 4 KiB reads/s at queue depth 1; two reads of 1 GiB give the same sha256. The 50 MHz HS200 node of the board file reads at 42.6 MB/s. Writes were not tested. |
| Ethernet | RTL8211F, 1 Gbit/s full duplex, DHCP; TCP 113 MB/s in, 118 MB/s out |
| USB | DWC3 device controller with a HID keyboard gadget bound; not yet checked against a host |
| Watchdog | WDT0 adopted from U-Boot and fed by the kernel |
| SSH | dropbear from the initramfs, key login |

CQE is not enabled. With the `cqhci` range (0x01b40400) in the device tree
the engine reports version 5.10 and enables, but under a sequential read the
host reports interrupts outside the queue, a task stays pending and the
halt in the recovery fails. HRS30 says the controller supports CQE.
