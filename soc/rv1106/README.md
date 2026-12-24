# RV1106 (Luckfox PicoKVM Lite)

> [!WARNING]
> Nothing here has run on a board yet. The kernel and the boot loader build.
> Booting, Ethernet, USB and every other device are untested.

The Luckfox PicoKVM Lite and PicoKVM Base Lite are built on the Rockchip
RV1106G3 (one Cortex-A7, 256 MiB of DDR3L in the package). They have no eMMC
and boot from the microSD card. A Toshiba TC358743 receives HDMI over MIPI
CSI-2, up to 1920×1080 at 60 Hz. This directory holds the mainline kernel and
the boot loader for the board.

| Path | Contents |
|---|---|
| `kernel/` | Patches for the [pinned Linux kernel](../../platform/sources.lock) (applied after `platform/kernel/`) and the kernel `config` |
| `build-kernel.sh` | Builds `zImage`, `Image`, `uImage`, the dtb, the modules and `boot.img` |
| `uboot/` | Patches for the [pinned U-Boot](../../platform/sources.lock): the RV1106 and the board |
| `server/` | The chip's part of the server; the model is in [`devices/`](../../devices/README.md) |
| `build-uboot.sh` | Builds the SPL and U-Boot and packs the boot loader image |
| `sources.lock` | Pins Rockchip's DDR initialisation binary |
| `tools/mkfit.py` | Packs `boot.img` |
| `tools/mkuimage.py` | Packs `uImage`: the `Image` with gzip, for U-Boot to unpack |

## Kernel

Linux 7.4 already has the RV1106 clock controller, the pin controller and the
SARADC. The patches add what a KVM needs on top:

- `0001` registers the CRU's soft resets and adds their IDs. An ID counts
  reset lines from `PMUSOFTRST_CON00`, as in Rockchip's 5.10 tree.
- `0002` adds the RV1106 to `dwmac-rk`: RMII to the integrated 10/100 PHY.
  The gmac node points at the VO block of the GRF, because the driver holds
  GRF offsets in 16 bits. The PHY's band gap trim from the OTP is not
  applied.
- `0003` adds the RV1106 to the Innosilicon USB 2.0 PHY driver. The Tx
  pre-emphasis strength depends on the chip revision in Rockchip's tree and
  keeps its reset value here.
- `0004` adds `rv1106.dtsi`, the pin groups and
  `rv1106g3-luckfox-picokvm-lite.dts`. The SoC nodes are those of Rockchip's
  5.10 tree that have a mainline driver and binding. The board's pins come
  from Luckfox's `rv1106g-luckfox-pico-kvm.dts`. Each GPIO bank names the
  block of IO registers of its pins in `rockchip,grf`, which the mainline
  pin controller requires.
- `0005` adds the RV1106 to the Innosilicon CSI-2 D-PHY driver: the RK3568's
  PHY with its control bits in the VI block of the GRF, a GRF bit that hands
  the lanes to the MIPI host and a register that selects MIPI on the lanes'
  path.
- `0006` adds the RV1106 to `rkcif`. Its VICAP has the register layout of the
  RK3588's, with one MIPI interface. The frame sizes and line counts that
  the driver programs are untested on this chip.
- `0007` adds the D-PHY, the CSI-2 host (the RK3568's `dw-mipi-csi2rx`) and
  the VICAP to `rv1106.dtsi`, and connects the board's TC358743 to them.
- `0008` adds `rockchip-vepu540c`, a V4L2 memory-to-memory driver for the
  SoC's video encoder. It encodes baseline 4:2:0 JPEG from UYVY (what the
  TC358743 delivers), YUYV, NV12 or NV16, with
  `V4L2_CID_JPEG_COMPRESSION_QUALITY`. The driver writes the JPEG header and
  the hardware appends the scan. The registers are those of the `vepu540c`
  HAL of Rockchip's MPP, which names the RK3528 and RK3562; that the
  RV1106's block matches it is an assumption until a frame comes out.
- `0009` adds the encoder's node and turns it on for the board.
- `0010` makes the kernel wait for the root device.
- `0011` adds H.264 to the encoder driver: High profile, CABAC, an IDR frame
  followed by P frames with one reference, up to 3072 pixels wide. The
  driver writes the SPS and PPS in front of every IDR frame and the hardware
  writes the slices. The controls are `V4L2_CID_MPEG_VIDEO_BITRATE`,
  `V4L2_CID_MPEG_VIDEO_FRAME_RC_ENABLE`, `V4L2_CID_MPEG_VIDEO_GOP_SIZE`,
  `V4L2_CID_MPEG_VIDEO_FORCE_KEY_FRAME` and the H.264 I, P, minimum and
  maximum QP; `VIDIOC_S_PARM` on the raw queue gives the frame rate the
  bitrate refers to. The registers of a frame were compared word for word
  with what MPP's HAL programs for the same stream (I and P frames, with and
  without rate control, five sizes from 64x64 to 3072x1728), and ffmpeg
  parses the SPS and PPS. Whether the RV1106 produces a stream from them is
  untested.
- `0012` gives the SoC's true random number generator, the RK3588's, a
  compatible in `rockchip-rng`.
- `0013` adds its node, and the caches of the Cortex-A7 as the datasheet
  gives them (32 KiB of instructions, 32 KiB of data, 128 KiB second level).
- `0014` to `0016` are the binding, a driver (`rk3_crypto`) and the node for
  the SoC's cipher engine. The driver offers AES in the ECB, CBC, CTR, XTS
  and GCM modes and MD5, SHA-1, SHA-224 and SHA-256 with HMAC, as far as the
  block's capability registers list them. A request whose buffers the block
  can address runs in place, any other one through a 64 KiB bounce buffer,
  and what the block cannot do goes to the software implementation. The
  registers and the order of the writes are those of Rockchip's driver in
  their 5.10 tree. On the host the driver was run against a model of the
  block written from that same reading: some 20000 random requests gave
  OpenSSL's results, GCM with forged tags among them, and the model checked every descriptor list. Whether the RV1106
  agrees is untested. The big number unit (RSA, ECC) has no driver yet.
- `0017` and `0018` add the SoC's temperature sensor to mainline's Rockchip
  thermal driver: one channel with the RK3588's registers, and the
  conversion table and start-up sequence of Rockchip's 5.10 driver.
- `0019` and `0020` add the OTP to mainline's Rockchip OTP driver: 128
  bytes, read as the RK3568's are, behind six clocks.
- `0021` and `0022` are a driver for the SoC's real time clock
  (`rtc-rv1106`), written from Rockchip's 5.10 driver: time, one alarm, and
  the correction of its 32 kHz oscillator against the 24 MHz crystal. The
  kernel sets its clock from it at boot and writes the network time back.
  Whether the clock keeps counting with the board unplugged depends on a
  supply this port has not seen.
- `0023` adds the nodes: the sensor with a thermal zone that slows the CPU
  down from 85 degrees and powers off at 115, the OTP with the cells
  Rockchip documents (serial number, chip version, leakage, Ethernet PHY
  trims), the clock, and the CPU's operating points (408, 600, 816 and
  1104 MHz, no voltages).
- `0024` to `0028` add the SoC's RGA2 to mainline's RGA driver: the
  registers of the RK3399's, no MMU, so it works on contiguous buffers by
  their bus addresses, and packed YUV 4:2:2 as an input, which is what the
  capture delivers. Two of the patches are fixes the RV1106 needs and the
  other SoCs get too: chroma addresses that were left unset, and the full
  range matrix for full range input.
- `0029` to `0031` are the HDMI sound. The TC358743 sends it over I2S and
  drives both clocks; mainline's driver for the bridge already turns that
  output on. The patches give the SoC's I2S controller its own compatible
  (it needs none of the RV1126's registers outside its own) and describe a
  sound card of the controller and a receiver without controls that stands
  for the bridge, as Luckfox's tree does. Its ALSA name is `TC358743`.
- `0032` and `0033` add H.265 to the encoder driver. `0032` only renames
  and moves what the two codecs share (references, group of pictures, rate
  control, most of a frame's registers); the H.264 path writes the same
  registers and parameter sets after it as before. `0033` is the codec: Main
  profile, coding tree blocks of 32 by 32, sample adaptive offset, an IDR
  frame followed by P frames with one reference, up to 3072 pixels wide.
  The driver writes the VPS, SPS and PPS in front of every IDR frame and the
  hardware writes the slices. The H.265 I, P, minimum and maximum QP have
  controls of their own; the other controls serve both codecs. The
  reference is MPP itself: its encoder test ran on the build host with a
  preloaded library in place of the kernel, as an RK3528 (MPP has no entry
  for the RV1106, and the RK3528 is the SoC it drives this encoder's H.265
  on), and the registers it would have written were recorded. The driver's
  registers for I and P frames equal them word for word in 16 cases: sizes
  from 64x64 to 3072x1728, NV12, NV16, UYVY and YUYV input, fixed QP,
  variable and constant bitrate. The parameter sets equal MPP's byte for
  byte except the level, which MPP leaves at 4 and the driver takes from the
  size, the frame rate and the bitrate. That the RV1106's encoder takes
  the RK3528's H.265 settings, the 32 by 32 tree block among them, is an
  assumption until a frame comes out.
- `0034` adds the encoder's on-screen display: up to eight regions of 32 bit
  pixels with alpha, which the hardware blends into the picture before it
  codes it, for JPEG, H.264 and H.265 alike. A region is a control of the
  driver (`V4L2_CID_USER_VEPU540C_BASE`, a dynamic array: left, top, width,
  height, then the pixels as `0xAARRGGBB` words). The driver keeps the
  pixels in a buffer of its own and frees a replaced one after the frame
  that may show it. Userspace MPP has no on-screen display for this
  encoder, so the registers were read from another place: the Luckfox SDK
  ships Rockchip's kernel MPP for the RV1106 as compiler listings, and the
  layout `vepu540c_set_osd` fills there equals the one MPP has for the
  VEPU511. In the host harness the region registers hold what that layout
  asks for, and without a region all registers are as before (equal to
  MPP's). Whether the encoder draws a region has not been seen.
- `0035` to `0037` add what else the encoder does to a picture before it
  codes it. Nothing in the image uses these yet; they are there for whoever
  needs them, checked against MPP the way H.265 was.
  - `0035`, regions of interest for H.264 and H.265: up to eight rectangles
    with a quantiser of their own, absolute or relative, optionally coded
    as intra blocks only. One driver control, six words a region. With the
    two regions of MPP's encoder test the registers equal MPP's.
  - `0036`, `V4L2_CID_HFLIP`, `V4L2_CID_VFLIP` and `V4L2_CID_ROTATE`. A
    quarter turn exchanges the sides of the coded picture, so the rotation
    changes only while no buffers are allocated. Registers and parameter
    sets equal MPP's in 20 H.265 cases, and the H.264 registers MPP changes
    for a turn were compared by hand. MPP does not mirror JPEG; the driver
    sets the same bit there. That 90 turns clockwise is an assumption.
  - `0037`, RGB input: `RGB24`, `BGR24`, `XBGR32`, `XRGB32`, `RGBX32` and
    `BGRX32`, converted by the encoder to BT.601 or BT.709, limited or full
    range, as the raw format says (a JPEG is always full range BT.601).
    The H.265 registers equal MPP's in 18 cases; the byte order of each
    format follows MPP's format table and has not met a real picture. The
    TC358743 can send RGB, which would spare the 4:2:2 subsampling before
    the encoder; the capture path here still asks it for UYVY.
- `0038` to `0040` add the NPU to mainline's open driver for Rockchip's
  NPUs, `rocket` (`drivers/accel/rocket`, `/dev/accel/accel0`), which knew
  the RK3588 only. The RV1106 has one core, two clocks, one register range,
  sixteen bits of task count and no IOMMU. Without an IOMMU the buffers are
  contiguous memory from the CMA, cached, and a buffer reports its bus
  address; nothing then keeps a job inside the buffers of its file, so
  opening the device takes `CAP_SYS_RAWIO`. How a job is started was read
  against Rockchip's `rknpu` driver and its RV1106 settings. It is a module
  (`rocket`, with `drm` under it) and nothing in the image uses it yet.
  The user space for this driver is Mesa's Teflon delegate, which writes
  the register programs of the RK3588's core; whether those suit this core
  is not known, and Rockchip's own runtime speaks to its own driver, not to
  this one.

The board file turns on the console (UART2, 115200), the microSD slot,
Ethernet, the USB device port, I2C3 (expansion connector) and I2C4, the three
LEDs, the CST816 touch controller, the SARADC and the watchdog. It reserves
64 MiB of CMA for capture and encoder buffers.

```sh
soc/rv1106/build-kernel.sh -o /abs/path/out
```

The compiler is [nanokvm-llvm](../sg2002/llvm/README.md), as for the other
SoCs: put its `clang`, `ld.lld` and `llvm-*` first in `PATH`, then the LLVM
release it is built on. It changes the RISC-V and AArch64 code generators;
the ARM one is the release's. `kernel/config` is the configuration that
compiler resolves, and the script fails if `olddefconfig` changes a line of
it. CI builds the kernel, U-Boot, the server, the root file system and the
card image in the `PicoKVM Lite card image` job.

What the configuration does for speed on this chip: the kernel is Thumb-2
at `-O2` tuned for the Cortex-A7, with VFP and NEON, also in kernel mode, so
the library ciphers WireGuard uses (ChaCha20, Poly1305, Curve25519) and the
SHA and BLAKE2s code are the NEON or ARM assembly versions. Swap goes to
zram with LZ4, as on the other boards. The CPU's clock follows the load
(`ondemand`) between 408 and 1104 MHz; the board supplies the CPU with one
fixed voltage, so this saves heat and no step is faster than before.
`cpufreq.off=1` on the kernel command line keeps the CPU at the rate the
boot loader left.

The SoC's decompressor (`decompress@ff520000` in Rockchip's tree, off by
default there too) only unpacks: one gzip, zlib or deflate stream from one
contiguous buffer into another. Rockchip uses it to unpack the kernel and
the RAM disk at boot. Nothing here has such a stream at run time: zram
needs both directions, the web server compresses, the root file system is
ext4. It could shorten the boot by the fraction of a second the kernel
takes to unpack itself, in U-Boot, and has no driver here.

The cipher engine's driver is the module `rk3_crypto`. The image has no
udev, so the `nkos-crypto` service loads it at boot, in the background. The
kernel is built with the crypto self-tests, which run every algorithm the
driver registers against the kernel's test vectors at that moment and take
a failing one out of use; `dmesg` and `/proc/crypto` show the result.

Who uses it:

- OpenVPN's kernel data channel (`ovpn`, built as a module, as on the other
  boards; `openvpn` is in the image). It asks the crypto API for `gcm(aes)`
  and gets the engine's, which has the higher priority.
- Kernel TLS (`tls`, a module). Alpine's OpenSSL is built with it, but a
  program has to ask for it with `SSL_OP_ENABLE_KTLS`; NanoKVM-Server does
  not yet, so its HTTPS still runs the cipher in user space.
- `AF_ALG` sockets (`algif_skcipher`, `algif_hash`), which OpenSSL's `afalg`
  engine uses for AES-CBC only, and which are the way to measure the block
  against the NEON code.

WireGuard and Tailscale use ChaCha20-Poly1305, which the engine does not
have.

The SoC's decompressor (`decompress@ff520000` in Rockchip's tree, off by
default there too) only unpacks: one gzip, zlib or deflate stream from one
contiguous buffer into another. Rockchip uses it to unpack the kernel and
the RAM disk at boot. Nothing here has such a stream at run time: zram
needs both directions, the web server compresses, the root file system is
ext4. It could shorten the boot by the fraction of a second the kernel
takes to unpack itself, in U-Boot, and has no driver here.

The cipher engine's driver is the module `rk3_crypto`. The image has no
udev and nothing in the kernel asks for AES or SHA from the crypto API, so
the module is not loaded at boot: `modprobe rk3_crypto` loads it. The kernel
is built with the crypto self-tests, which run every algorithm the driver
registers against the kernel's test vectors at that moment and take a
failing one out of use; `dmesg` and `/proc/crypto` show the result. The
`algif_skcipher` and `algif_hash` modules give user space the algorithms
through `AF_ALG` sockets, which is also how to measure the block against
the NEON code.

## Boot loader

U-Boot is the pinned mainline release with the patches in `uboot/`, built
with nanokvm-llvm like the kernel (U-Boot has clang call the assembler of
`binutils-arm-linux-gnueabihf`). Mainline has no RV1106, so the patches add
it on the pattern of the RK3506:

- `0001` is Rockchip's clock driver on mainline's clock and reset interfaces.
- `0002` is the pin controller, with the per-bank IO registers of the Linux
  binding.
- `0003` reports the memory size: what the DDR binary leaves in `OS_REG2` of
  the PMU GRF, or a measurement if that is not 64 to 256 MiB. Where the
  binary leaves the size is an assumption.
- `0004` is the SoC: the boot image header for `mkimage`, the SPL's start-up
  (firewalls open, watchdog reset armed, as in Rockchip's SPL), the timer and
  the memory layout.
- `0005` is the board. Its device tree is the kernel's: `build-uboot.sh`
  takes `rv1106*.dts*` from the kernel patches, and the patch adds the
  `-u-boot.dtsi` files that mark what the SPL needs.
- `0006` adds the RV1106 to the Rockchip random number driver: it has the
  RK3588's TRNG.
- `0007` has U-Boot read 64 bytes from the TRNG and pass them to Linux in
  `/chosen/rng-seed`, which the kernel credits to its pool before any driver
  loads. 32-bit ARM Linux has no address space randomisation of the kernel
  itself, so the seed has no such use here. `rng` at the U-Boot prompt reads
  the TRNG by hand.
- `0008` and `0009` are the SoC's decompression engine, a block that unpacks
  a gzip, zlib or LZ4 stream from memory to memory. `0008` has `gunzip()`
  ask a driver first; `0009` is the driver, written after the one in
  Rockchip's U-Boot. It takes streams of 64 KiB and more whose length is
  known, flushes the cache over source and destination, and accepts the
  result only if the block reports completion and the length the gzip
  stream ends with. Anything else, a timeout of three seconds included,
  prints a warning and leaves the stream to the CPU as before.

  The engine has work only if U-Boot unpacks the kernel, and a `zImage`
  unpacks itself. So the image carries the kernel a second time, as
  `/boot/uImage` (the `Image` with gzip in a U-Boot legacy image, which
  `bootm` unpacks to 0x8000), and the boot menu has a second entry for it,
  `nanokvm-uimage`. The first entry and default is still the `zImage`:
  the engine has never run, and the default should not depend on it. To
  try it, pick the second entry on the serial console while the menu
  waits (one second, `timeout 10` in `extlinux.conf`), or make it the
  `default` there. If it works and is faster, the default can move.

  Linux gets no driver for the block. It unpacks one whole stream between
  two physically contiguous buffers; the kernel's users of deflate
  (squashfs, btrfs, zram, zswap, the crypto API) either call zlib directly
  or want raw deflate in pieces, with compression as well. Rockchip's own
  kernel uses it for one thing, unpacking a ramdisk at boot.

```sh
soc/rv1106/build-uboot.sh -o /abs/path/out
```

The boot ROM first runs a program that sets up the memory controller, from
the SoC's SRAM, and then loads the SPL into the memory. That first program
is Rockchip's DDR initialisation binary, `rv1106_ddr_924MHz_v1.15.bin`, the
release the board ships with. Rockchip publishes no source for it. It is
the only part of the boot chain that is not built here: `sources.lock` pins
it by SHA-256, the script downloads it and it is not in this repository. The
SPL, U-Boot and everything after them are built from source. There is no
trusted firmware: Linux starts in the secure state, and Rockchip's OP-TEE
binary of the stock card is not used. An open DDR initialisation is a
separate step, and needs a board with a serial console.

| Sector | Offset | What |
|---|---|---|
| 64 | 32 KiB | `idbloader.img`: the boot ROM's header, the DDR binary, the SPL |
| 16384 | 8 MiB | `u-boot.img`: U-Boot and its device tree, a FIT |
| 32768 | 16 MiB | The first partition |

`u-boot-rockchip.bin` is the first two with the gap between them:

```sh
dd if=u-boot-rockchip.bin of=/dev/sdX bs=512 seek=64 conv=fsync
```

U-Boot then looks for `extlinux/extlinux.conf` on the card's partitions
(`bootflow scan`), in `/` and in `/boot`, on FAT or ext4. The image's is
`rootfs/boot/extlinux/extlinux.conf`. U-Boot loads the `zImage` at 32 MiB and
the device tree at 30 MiB; the kernel unpacks itself to 0x8000.

## Server

    soc/rv1106/build-server.sh -o OUT

builds NanoKVM-Server and its helpers for armv7 with nanokvm-llvm
(`userspace-target.sh`: Cortex-A7, NEON, Thumb-2, hard float) against an
Alpine 3.25 armv7 sysroot that `apk.static` installs from the pinned
release's keys (`alpine.sh`, `sources.lock`). OpenSSL and libcurl are
Alpine's own packages, which the image installs too; OpenSSL picks its NEON
code at run time. zlib is zlib-ng with its NEON code compiled in, built here
and installed in the image in place of Alpine's zlib, as on the other boards. The server's
sources are the other boards'; they needed a name for the architecture and
a replacement for one use of a 128-bit integer, which armv7 does not have.

What the server asks about the chip is answered in `server/`
([`soc.hpp`](../../server-cpp/src/device/soc.hpp)), and the model is described in
[`devices/luckfox-picokvm-lite`](../../devices/luckfox-picokvm-lite/device.yaml).
The server finds the board by the `compatible` of its device tree. It names no
ATX lines, offers no choice of monitor profile and refuses the standby that
releases the card. Its updates would come from a repository `rv1106`, which
does not exist.

`rootfs/kvm_rv1106.c` is this board's `libkvm.so`, the capture library the
server loads:

- It finds the capture pipeline through the media controller of `rkcif`:
  from the TC358743 along the enabled links to the video node. The mode of
  the HDMI source is the bridge's detected DV timings; a capture start sets
  them, puts UYVY at the source's size on every pad on the way and starts
  the VICAP with four buffers.
- The encoder (`rockchip-vepu540c`) reads those buffers over DMA-BUF. The
  CPU does not copy or touch a picture. One open file of the encoder is the
  MJPEG stream, another the H.264 or H.265 stream.
- The encoder does not scale. A stream the client wants smaller than the
  HDMI input goes through the RGA2 (`rockchip-rga`) first: it reads the same
  capture buffers and writes an NV12 picture, the input fitted into the
  size asked for, which the encoder then reads over DMA-BUF. A JPEG at the
  input's size is 4:2:2, a scaled one 4:2:0. If the RGA2 does not start or
  does not answer, the streams go back to the input's size until the server
  restarts.
- The RGA2 also makes the pictures for the screen reader (OCR): packed BGR,
  converted as a JPEG decoder converts the stream (full range BT.601),
  which the library takes apart into planes. These are the only pictures
  the CPU reads. A side under 34 pixels or a reduction beyond 16 times is
  refused.
- The HDMI sound reaches the browser the way it does on the AX630C: the
  server starts `usb-audio-capture --hdmi` on the bridge's ALSA card, which
  encodes Opus on the CPU. The AX630C's receiver reports the rate of the
  source's sound in a file; there is no such file here, so the helper opens
  the card at 48 kHz, and a source that sends another rate is heard at the
  wrong pitch. The setting that turns the HDMI sound off works as there.
- The watermark is drawn by the encoder's on-screen display (`0034`) into
  the MJPEG and the video stream: each block is scaled to the stream's
  size and placed as on the other boards, in a region whose place and size
  are multiples of 16 with transparent padding. A stream that is open shows
  a changed watermark from its next picture on. The screen reader's
  pictures carry no watermark.
- There is no change map for tiled MJPEG, and the H.264
  stream is High profile. H.265 is Main profile; a change of codec starts
  a new stream with a key frame.

The server starts under `qemu-arm` with this library. On the host the
library was run against models of the capture, the RGA2 and the encoder
that check every buffer it queues: streams at the input's size and smaller,
both streams side by side, a change of codec, the screen reader's pictures, a new input size,
a lost signal and a scaler that stops answering. Nothing of it has run on
the board.

## Root file system and card image

    soc/rv1106/build-rootfs.sh -o OUT -k KERNEL -v SERVER
    soc/rv1106/build-image.sh -o OUT -u UBOOT -r ROOTFS

`build-rootfs.sh` makes an ext4 image of Alpine 3.25 for armv7. It has no
packages of its own yet, unlike the Pro's: the packages of `alpine.sh` installed by the release's
own `apk` under `qemu-arm` in a user namespace, then the server, the web UI,
`libkvm.so`, the kernel with its modules, and the scripts and services the
other boards use for the network, the USB gadget, SSH, mDNS and time. What
is this board's own is in `rootfs/`:

- `boot/extlinux/extlinux.conf`: the kernel, the device tree and
  `root=PARTUUID=6e6b6f73-01`, the first partition of the card whose disk
  identifier `build-image.sh` writes. The console is UART2 (`ttyS2`,
  115200), with a login.
- `nkos-root` grows the partition and the file system to the end of the card
  on the first boot.
- `nkos-state` runs `nkos-update settings-boot`: a queued restore or reset, and
  the settings in `/etc/nkos` with their copies elsewhere
  ([SETTINGS-RECOVERY.md](../../docs/SETTINGS-RECOVERY.md)).
- `nkos-video` loads the capture and encoder modules by name (the image runs
  no udev) and installs the monitor profile. The TC358743 keeps its EDID in
  RAM and holds hot-plug detect low without one, so `nanokvm_update_edid`
  (`rootfs/nanokvm_update_edid.c`) gives the driver the saved profile, or the
  default one (Full HD, the other boards' stock profile), at every boot.
- `nkos-usb`, `nkos-policy`, `nkos-watchdog` and `nkos-server` are the Pro's
  without its boot confirmation, which this card has no second slot for.

Settings live in the root file system itself. `/data` is a directory of it.
root's password is `root`, as on the other boards.

`build-image.sh` puts the pieces on a card (sectors of 512 bytes):

| Sector | Content |
| --- | --- |
| 0 | MBR, disk identifier `6e6b6f73`, one bootable Linux partition |
| 64 | `idbloader.img` |
| 16384 | `u-boot.img` |
| 32768 | the root file system (512 MiB in the image) |

`tools/check-image.sh` compares an image with the pieces and looks in the
root file system for what the boot needs. To write a card:

    xz -dc nanokvm-picokvm-lite-sd.img.xz | sudo dd of=/dev/sdX bs=4M conv=fsync

There is no update path yet: a new image is written over the card. One needs
the system in packages, as the Pro has it (`soc/ax630c/packages.list`).

## Booting with the stock loader

A stock card's loader (Rockchip's DDR binary and SPL, Luckfox's U-Boot) can
start the same kernel, which tells a fault of the kernel from a fault of
the boot loader. That U-Boot
reads a FIT with external data from the `boot_a` partition, 2 MiB into the
card (`boot_b` at 34 MiB), and takes the partitions and the root device from
its environment at the start of the card. `boot.img` is such a FIT with the
uncompressed `Image` and the dtb:

```sh
dd if=boot.img of=/dev/sdX bs=1M seek=2 conv=fsync    # boot_a of a stock card
```

Read from Luckfox's U-Boot sources, not tried:

- U-Boot puts the kernel at 0x8000 and the device tree at 12 MiB. The script
  fails if the kernel with its bss reaches the device tree. A `zImage` goes
  to a 4 MiB window below the device tree instead, and this one is larger.
- U-Boot is built with `CONFIG_USING_KERNEL_DTB_V2`: it also configures its
  own drivers from the kernel's device tree. Whether it accepts a mainline
  one is the first thing to see on the serial console.
- The stock root file system (`system_a`) should come up to a shell with
  this kernel; its vendor modules and its applications will not work.

## Sources

| What | Where |
|---|---|
| Luckfox's SDK: Linux 5.10, U-Boot, the DDR binary, the board's dts and defconfig | [luckfox-eng29/luckfox-pico](https://github.com/luckfox-eng29/luckfox-pico), branch `kvm-develop` |
| Luckfox's video daemon (Rockit `RK_MPI_VENC`) | [luckfox-eng29/kvm_video](https://github.com/luckfox-eng29/kvm_video) |
| Luckfox's application, a JetKVM fork: GPIO and LED numbers | [LuckfoxTECH/kvm](https://github.com/LuckfoxTECH/kvm) |
| JetKVM's system for the same SoC and receiver | [jetkvm/rv1106-system](https://github.com/jetkvm/rv1106-system) |
| Encoder register layout (VEPU540C) | `mpp_rkvenc2.c` in [rockchip-linux/kernel](https://github.com/rockchip-linux/kernel) and the `vepu540c` HAL in [rockchip-linux/mpp](https://github.com/rockchip-linux/mpp) |

Rockit (`librockit`) and the encoder's kernel modules (`kmpp`, `rockit`) are
published as binaries and assembly only. NanoKVM OS uses neither.

## Status

- [x] Kernel 7.4 builds with nanokvm-llvm for ARMv7 (Thumb-2), without warnings
- [x] Device tree compiles without `W=1` warnings
- [ ] First boot to the serial console
- [ ] microSD, Ethernet, USB gadget, I2C, LEDs, watchdog on hardware
- [x] `boot.img` for the stock U-Boot (not tried)
- [x] SPL and U-Boot build with nanokvm-llvm, reproducibly, and pack into a
      boot loader image with Rockchip's DDR binary
- [ ] The SPL and U-Boot start on hardware
- [ ] An open DDR initialisation in place of Rockchip's binary
- [x] The card image is assembled and checked in CI
- [ ] The card boots to the login prompt and the web UI
- [x] NanoKVM-Server and its helpers build for armv7 and start under qemu
- [x] `libkvm.so` for the RV1106 compiles: V4L2 capture into the encoder
- [ ] A stream in the browser from the board
- [x] Capture path compiles: TC358743, CSI-2 D-PHY, CSI-2 host, `rkcif`
- [ ] A frame from the TC358743 on hardware
- [x] VEPU540C driver compiles: JPEG
- [ ] A JPEG frame from the encoder on hardware
- [x] VEPU540C driver compiles: H.264, registers equal to MPP's
- [ ] An H.264 stream from the encoder on hardware
- [x] VEPU540C driver compiles: H.265, registers and parameter sets equal
      to MPP's
- [ ] An H.265 stream from the encoder on hardware
- [x] VEPU540C driver compiles: on-screen display, and the watermark in
      libkvm on top of it
- [ ] A watermark in a picture from the encoder on hardware
- [x] Decompression engine in U-Boot: built, with a boot entry that uses it
- [ ] A kernel unpacked by the decompression engine on hardware
- [x] VEPU540C driver compiles: regions of interest, mirroring, rotation
      and RGB input, registers equal to MPP's
- [ ] Any of those four on hardware
- [x] NPU: `rocket` driver compiles for the RV1106, binding and board
      file pass the schema
- [ ] The NPU answers on hardware (the driver prints its version when it
      loads), and a network runs on it
- [ ] HDMI audio over I2S (described and built, not heard)
- [ ] ST7789V panel and touch on the Lite
- [ ] Power and reset lines of the PicoKVM Ext board
- [ ] eMMC variants (PicoKVM and PicoKVM Base)

Known gaps in what is here:

- The Ethernet PHY has the ID of the RK630. No mainline driver takes it for
  this SoC, so the generic PHY driver runs it without Rockchip's calibration.
- The capture path uses four CSI-2 data lanes, which 1920×1080 at 60 Hz
  needs at the bridge's 594 Mbit/s a lane. Luckfox's tree gives the bridge
  four data lanes and the D-PHY two; the count has to be confirmed on the
  board.
- The TC358743's interrupt line is not described (Luckfox's tree calls its
  pull resistor wrong), so the driver polls the bridge.
- Luckfox's code also names the RK628 as a receiver. Only the TC358743 is
  described.
- Linux starts in the secure state, without PSCI or a trusted firmware.
- U-Boot has no Ethernet or USB driver for this SoC: it boots from the card
  only.
- The HDMI sound has not been heard: which of the SoC's I2S data pins the
  bridge is wired to is taken from Luckfox's device tree, and so are the
  32-bit slots.
- The thermal sensor, the OTP, the real time clock and the changes of the
  CPU's clock are written from Rockchip's sources and have not run on a
  board. Nothing reads the OTP's cells yet: the Ethernet address still
  comes from where it came before.
