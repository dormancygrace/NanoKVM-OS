# AX630C (NanoKVM Pro)

[Install on eMMC](migration.md) · [Boot from microSD](sd-card.md) · [Update NanoKVM OS](update.md)

The eMMC installer was tested on a Pro Desk with LT6911UXC. Back up `/data` before migration and keep a recovery image available. The SD image has not yet been tested on hardware.
If you still run a 5.4 beta, [return to factory slot A](slot-b.md#return-to-slot-a) before installing the stable release.

The Sipeed NanoKVM Pro is built on the Axera AX630C (two Cortex-A53 cores,
1 GiB DDR, 32 GB eMMC). This directory holds the mainline kernel for it, a
mainline U-Boot that replaces the stock one, and the tools to boot both from
the stock loader chain. It supports HDMI capture and hardware JPEG, H.264 and H.265 encoding. The kernel
starts with a bring-up initramfs, which can switch to an Alpine root file system
image kept on the stock root partition. The boot chain below U-Boot builds
from Sipeed's SDK, and a full eMMC image replaces the stock system.

| Path | Contents |
|---|---|
| `kernel/` | Patches for the [pinned Linux kernel](../../platform/sources.lock) (applied after `platform/kernel/`) and the kernel `config` |
| `bringup/` | The bring-up `/init`, its DHCP script, `nkos-migrate`, which finishes a [migration from stock](migration.md), and `initramfs.sh`, which stages the initramfs |
| `rootfs/` | The services and settings of the package `nanokvm-base`, `nkos-boot-ok.c`, and `nkos-slots`, which installs a new kernel |
| `packages/`, `packages.list` | The recipes of the APK packages that differ from the shared ones, and the files in the packages |
| `uboot/` | Patches for U-Boot v2026.10, the board's defconfig among them |
| `boot/` | Patches for the boot stages (TF-A) |
| `components.toml` | The [components](../../platform/README.md#components) of the firmware: what each is made of, and so what a change rebuilds |
| `musl/` | The string functions of the C library, from Arm's Optimized Routines |
| `sources.lock` | The Arm GNU toolchain and the pinned paths of Sipeed's AX620E SDK |
| `tools/axpack.py` | Packs a file into a GZIPD payload, signs it into an Axera boot image, and signs the first-stage loader and the download agents |
| `tools/axp.py` | Packs and checks the AXDL bundle (`.axp`) |
| `build-kernel.sh`, `kernel-make.sh` | Builds the kernel, its modules and the dtb |
| `build-modules.sh` | Builds the Wi-Fi driver and adds its firmware |
| `build-fit.sh`, `boot.its` | Packs the kernel with the initramfs, and the dtb, into the images of their partitions |
| `build-uboot.sh` | Builds U-Boot and its `uboot` partition image |
| `build-packages.sh` | Builds the APK packages, which also [update](update.md) an installed system |
| `build-rootfs.sh` | Builds the root file system image from them |
| `build.conf` | The settings of the shared build scripts ([`platform/chip`](../../platform/chip)) for these cores |
| `build-musl.sh`, `build-npu.sh`, `build-display.sh`, `models/build.sh` | Build the components of the packages that only the Pro has |
| `build-boot.sh` | Builds the first-stage loader, its DDR-init partition and TF-A |
| `build-fdl.sh` | Builds the two download agents of the boot ROM's USB download mode |
| `build-image.sh` | Assembles the full eMMC image and, with the agents, the AXDL bundle, or the image of an [SD card](sd-card.md) |
| `build-release.sh` | Builds the boot chain, kernel, server, packages, root filesystem, stock migration package and SD card image for the [Release workflow](../../docs/RELEASE-NAMING.md) |
| `build-slot-b.sh` | Builds an intermediate archive for stock migration |
| `build-migration.sh` | Builds the [package that replaces the factory system](migration.md) |

## Kernel

The SoC drivers come from [open-nanokvm-pro](https://github.com/GoogleBot42/open-nanokvm-pro),
which brought mainline Linux up on the Pro: the clock and reset controller,
pin controller, GPIO, watchdog, Ethernet (stmmac) and USB (DWC3) glue, the
eMMC controller integration, PWM, I2S, the panel and the HDMI receiver's
management driver, the device tree and the bring-up `/init`. They are
GPL-2.0. Patches 0001-0013 and 0015 are their files unchanged and keep their
author. The `/init` in `bringup/` is theirs with four changes: it sets the
stock root partition read-only (`BLKROSET`) before mounting it, it takes
root's `authorized_keys` from it for the SSH login, it boots the root
file system image when one boot of it is armed (see Root file system), and
it finishes a [migration from the stock system](migration.md).

On top of them:

- `0014` adds the Axera platform to `arch/arm64/Kconfig.platforms`.
- `0016`-`0017` are the Cadence SD4HC command queue (CQE) support posted to
  linux-mmc (v4), and `0018` fixes its review findings.
- `0019` adds `ax630c-nanokvm-pro-stock.dts` for the stock loader chain:
  U-Boot replaces its bootargs from the environment, the HDMI capture path
  stays off, and the eMMC runs HS400 with enhanced strobe at 200 MHz.
- `0020` makes the CQE work on this controller (see Command queuing), and
  `0021` gives the AX630C eMMC node its `cqhci` register range, so the Pro
  runs the eMMC with command queuing.
- `0022` keeps the boot watchdog's clocks running (`CLK_IS_CRITICAL`), so a
  failed watchdog probe cannot stop the counter that resets a hung board.
- `0023` makes the VC8000E encoder probe fail cleanly (error codes, IRQs
  freed). The encoder is a module and not in the images yet.
- `0024`-`0027` add the public EIP-130 engine: its clocks, a binding, a
  driver and the node. The boot chain leaves the engine's bus clock on the
  24 MHz crystal; the node sets 312 MHz, as the vendor kernel does. The
  driver registers AES ECB/CBC/CTR at priority 100, below any CPU
  implementation, so nothing uses them unless it asks for `axera-eip130-*`
  by name, and the engine's TRNG as the hwrng. An empty request takes the
  engine 5 us (60 us at 24 MHz), AES-128-CTR of 4 KiB 30 us, without the
  driver. It runs firmware the boot chain loads.
- `0063` gives programs the engine as `/dev/nanokvm-hwcrypto`, the device and
  interface of the SG2002 (`platform/hwcrypto.h`). After a request without an
  answer in 200 ms the driver fails it, resets the engine and loads the
  firmware again, from `/lib/firmware/axera/ax630c-eip130.bin`
  (`build-packages.sh` puts it there from the SDK); in the meantime programs
  use the CPU.
- `0028` programs the watchdog hardware for the 10 s heartbeat instead of
  the whole timeout. The watchdog core pings it until the timeout runs out,
  so the board resets at the timeout, not one more timeout later.
- `0029` turns the HDMI capture path on in the stock-chain board file: the
  LT6911UXC's I2C bus, the CSI-2 receiver, VIN and the VC8000E.
- `0030` introduces cached, read-only capture mappings. Patch `0054`
  moves the cache maintenance to videobuf2.
- `0031` describes the two cores' private 32 KiB instruction and data
  caches and their shared 256 KiB L2.
- `0032` ports [Hantro encoder support](https://github.com/cocoa-xu/linux-ax620e/tree/1bb2b6533480bc2e86201e014f05864a7a7db3b5/drivers/media/platform/verisilicon).
  The driver builds register values for each picture and writes them directly.
- `0033` replaces the VCMD nodes with JENC and VENC. VENC, JENC, the
  VPP, the TDP, the GDC and the IVE run at 533 MHz, the rate the vendor's
  modules set; reset and the boot chain leave them lower.
- `0034` pads VIN buffers to a whole number of macroblock rows so the
  encoder can import a 1080-line frame with room for 1088 lines.
- `0035` connects the AX620E NPU driver to CMA.
- `0036` adds a DMA-BUF interface to the AX630C VPP scaler.
- `0037` lets JENC consume NV12 from VPP.
- `0038` connects the H.264 decoder to the Hantro G1 driver.
- `0039` exposes the IVE histogram and threshold operations and shares
  DMA-BUF attachment and range checks with VPP.
- `0040` splits wide VPP inputs into two jobs and adds the TDP and GDC
  drivers.
- `0041` gives the two A53 cores a shared clock policy. The driver switches
  the CPU mux between fixed sources and leaves the PLL and voltage alone.
- `0042` adds a read-only, root-only `/dev/ax-viewer`. Each open file
  requests the maximum CPU frequency through Linux frequency QoS. Closing
  the last reference drops that request, including on process exit.
- `0043` connects the die temperature sensor to the shared CPU cooling
  device. I adapted the [AX620E thermal driver](https://github.com/cocoa-xu/linux-ax620e/blob/1bb2b6533480bc2e86201e014f05864a7a7db3b5/drivers/thermal/ax620e_thermal.c)
  and the [clock and reset definitions](https://github.com/cocoa-xu/linux-ax620e/blob/1bb2b6533480bc2e86201e014f05864a7a7db3b5/drivers/clk/axera/clk-ax620e-glb.c)
  from Cocoa's Linux tree.
- `0044` describes the Cortex-A53 PMUv3. Overflow on CPU0 drives SPI 1
  (GIC INTID 33) and on CPU1 drives SPI 2 (INTID 34). I verified the
  mapping with per-CPU instruction sampling. The release config leaves
  `CONFIG_PERF_EVENTS` off. Enable it in a diagnostic kernel to use the
  cycle counter and six programmable event counters.
- `0045` groups the two cores in one cluster, uses the Armv8 timer and
  describes SDIO card interrupts, the thermal interrupt and the eMMC
  reset on GPIO2_A23. I verified the SDIO card interrupt in the SDHCI
  handler and the 24 MHz timer on both CPUs. The eMMC card already accepts hardware reset.
  I expose the 24 bytes of factory data at IRAM offset `0x780` through
  read-only, root-only NVMEM cells. These contain the board ID, chip
  type, chip ID and two temperature calibration fields. The provider
  checks the exact range and has no OTP access.
- `0046` releases the I2C0 mux before claiming GPIO0_A24 and GPIO0_A25
  for open-drain bus recovery. The controller owns both pads during
  normal operation. The recovery path releases the GPIOs and restores
  the mux before restarting the controller.
- `0047` models GPIO0_A5 and GPIO0_A6 as the enable lines of the
  LT6911UXC bridge and LT86102UXE splitter supplies. I leave the voltages
  unspecified. The driver keeps the existing power controls and accepts
  the GPIO properties from older DTBs. Install the new DTB with its
  matching kernel and modules.
- `0048` describes I2C1–7, UART2–5, PWM1 and PWM2 channel zero,
  WDT2, the peripheral DMA controller and the RTC. The SoC description leaves
  these nodes disabled. Patch 0056 enables I2C7 for Desk touch input.
  The UART DMA requests belong to the peripheral controller.
- `0049` schedules LT6911 detection on `system_percpu_wq`. This keeps
  the per-CPU scheduling policy of the deprecated `system_wq`.
- `0050` adds ten disabled blocks. The two I2C target ports need a
  board-specific client with its own address. The I2S master and both
  TDM ports share a crossbar with the active HDMI input. I kept that
  input as the only writer and used the external-codec clock route
  from the vendor board tree. The four-channel peripheral timer stays
  separate from the Arm system timer. The bus monitor, firewall,
  mailbox and hardware spinlock have no active Linux consumers.
- `0051` gives the DesignWare PIO component a separate debugfs
  directory, `pio:6051000.i2s`. The I2S controller keeps `6051000.i2s`.
- `0052` removes the architected timer frequency override. Firmware
  sets `CNTFRQ_EL0` to 24 MHz on both cores.
- `0053` uses the monitor's rising and falling threshold interrupts
  on SPI 61 (GIC INTID 93). Both thermal polling delays are zero.
- `0054` replaces the private media regions and separate NPU and DMA
  heap pools with one reusable 256 MiB CMA area. VIN uses
  `vb2-dma-contig`. The client requests cached capture buffers with
  `V4L2_MEMORY_FLAG_NON_COHERENT` and exports them to the codecs.
- `0058` enables the AX620E peripheral DMA controller. The Pro routes I2S
  receive request 17 and SPI2 receive/transmit requests 13 and 12 to
  three channels. UART stays on interrupts. The LCD uses a 110080-byte
  RGB565 buffer so the driver sends a complete frame in one DMA transfer.
  Short command transfers still use the SPI FIFO. Five full refreshes
  completed with five DMA interrupts and no SPI errors or timeouts.
  At 48 kHz, six separate stereo captures of 80 periods (1024 frames
  per period) produced 480 DMA interrupts. The 750 Hz left and 1125 Hz
  right test signals stayed on their respective channels.
  As in the vendor driver, descriptors are aligned to 64 bytes and
  descriptor prefetch is off. The controller sometimes loads the next
  descriptor too early. A list therefore ends in a descriptor that
  points to itself, and audio takes its position from the controller.
  A transfer that still hangs logs the registers and its descriptor.
- `0059` keeps SPI2 at 52 MHz. The JD9853 driver keeps a
  110080-byte copy of the last RGB565 frame and sends the smallest
  rectangle enclosing all changes. Unchanged frames need no SPI traffic.
  The framebuffer stays 172 × 320. Call `fsync` on its file descriptor
  after drawing through `mmap` to flush pending work immediately.
  On a failed transfer the driver queues one full repaint. A second
  failure leaves the cache invalid until the next client update.
- `0061` assigns the three 8250 ports in board order. UART0
  (`/dev/ttyS0`, 115200 8N1) is the boot and login console. UART1 and
  UART2 (`/dev/ttyS1` and `/dev/ttyS2`) are the
  [Desk serial ports](https://wiki.sipeed.com/hardware/en/kvm/NanoKVM_Pro/extended.html).
  Connect 3.3 V TTL TX to RX, RX to TX and ground to ground. Use a level
  converter for RS-232. The ATX version has internal pads only.
  Both ports use interrupts and dedicated TX/RX pins. Hardware flow
  control would claim pads used by eMMC or the HDMI receiver's I2C bus.
- `0062` keeps the label in the LT6911UXC flash that tells a Desk from an
  ATX board. The label shares an erase sector with the EDID. The driver
  takes it only when two reads agree, does not start an EDID write without
  it and compares it afterwards. The touch driver binds only where the
  controller answers. The server names the model by the label, and without
  one by the touch controller.
- `0066` adds the RTC. Its registers read as zero until a password is
  written, so the counter seems to stand still. The driver selects the RTC's
  internal clock when the time is first set: the board seems to have no
  32 kHz crystal, and with that input the counter runs 2.6 times too fast. On
  a Desk-B the internal clock was within 3 ppm, and the time survived a
  restart and a watchdog reset. A power cut is not tested. The kernel sets
  the clock from the RTC at boot and writes it back every 11 minutes while
  the clock is synchronised, `nanokvm-clock` at shutdown.

I could read the root CoreSight ROM table. Reading the child component
ID was followed by a board reset. I have no verified trace source,
route or sink, so the tree has no CoreSight nodes. Use the PMU for
profiling with a diagnostic kernel.

The config starts from arm64 `allnoconfig` with the SoC-independent options
of the SG2002 kernel, the AX630C drivers and ext4. Everything the bring-up
uses is built in: clocks, pins, GPIO, the watchdog, eMMC, Ethernet, the USB
device controller and gadget, ext4. The rest is set as modules for the
root file system (the HDMI receiver's management driver
`CONFIG_LT6911_MANAGE`, video capture and encoder, the panel, the Wi-Fi and
Bluetooth stacks, netfilter, WireGuard and others). `build-kernel.sh` builds
them, `build-modules.sh` adds the Wi-Fi driver and makes the ID of the set (see [update.md](update.md)), and `build-packages.sh` includes them in the kernel package.

The kernel targets the Cortex-A53 r0p4. With 4 KiB pages, 39-bit virtual
addresses use three page-table levels. The kernel retains the workaround for
erratum 843419. It uses Clang ThinLTO and FORTIFY_SOURCE.

I use `cpufreq-dt` with `schedutil` and four rates, 208, 500, 800 and
1200 MHz. The 24 MHz reference is outside the policy. Check both cores
under `/sys/devices/system/cpu/cpufreq/policy0` with `affected_cpus`,
`cpuinfo_cur_freq` and `stats/time_in_state`. A single read can wake a
core and change the rate. Compare two samples of the residency counters
over several seconds instead. The idle loop uses WFI and tickless idle.
The current TF-A port has no PSCI CPU_SUSPEND implementation.

The server holds one descriptor from the first HDMI viewer to the last
disconnect across MJPEG, WebRTC, Direct and RTSP. The request leaves
the governor and upper frequency limit unchanged. Screenshots, background
reads and encoding by themselves do not request a higher minimum. During
a session, `scaling_min_freq` should read 1200000 kHz with the default
limits. After the last viewer leaves, it should return to 208000 kHz
even if the capture remains open.

The CPU setting limits the maximum frequency. The governor can still
lower the clock at idle and thermal cooling can reduce the maximum further.

The `soc-thermal` zone and its hwmon mirror report the same die sensor
in millidegrees Celsius. The dashboard reads the thermal zone. I read
the factory reference trim from the SPL copy in IRAM and average the
measured reference to reduce noise. With no valid trim I use the ADC
control field, then the default if both are unavailable. The monitor keeps the
ADC channels enabled. The driver sets all three hardware alarm thresholds
to the code for 120 °C before starting the monitor.

Once the zone registers, the driver programs the LOW and MEDIAN
comparators for falling and rising crossings. HIGH remains the 120 °C
hardware reset. The interrupt thread acknowledges only the temperature
window bits and asks the thermal core to update the zone.

At 80 °C the step-wise governor starts limiting both cores through
their shared frequency policy. During throttling, the driver also
requests an interrupt after a change of three ADC counts (about 2 °C)
so the governor can adjust the cap again. The trip clears below 75 °C.
The thermal maximum takes precedence over a viewer's minimum frequency
request.

#### Core voltage

One regulator feeds both CPUs, the NPU, the video blocks and the logic
around them (VDDCORE). PWM11 on the pad THM_AIN1 steers it. The first-stage
loader sets 0.80 V in `set_pwm_volt()`, or 828 or 860 mV for faster memory
and the AX631. The kernel does not touch it: the cpufreq table has no voltages.

The `nkos-vddcore` service is enabled by default. It lowers the nominal
voltage to 0.70 V at all four CPU rates. On existing installations, the
first `nanokvm-base` upgrade with this default enables the service for the
next boot. Later package upgrades keep your choice. Installing a new
image restores the default.

One board ran 2 °C cooler under full load with no observed errors. The
voltage margin is unknown. Another board may need more voltage, and too
little can cause incorrect results without a hang.

To return to 0.80 V now and keep it on subsequent boots, run

```sh
rc-service nkos-vddcore stop
rc-update del nkos-vddcore default
```

To enable the lower voltage again, run

```sh
rc-update add nkos-vddcore default
rc-service nkos-vddcore start
```

- The loader and U-Boot always work at their own voltage. The program acts
  only on an AX630C that the loader left at 0.80 V, and any reset returns the
  PWM to the loader's setting.
- It starts after `nanokvm-watchdog` and only in a boot that is confirmed. A
  boot that tries an update stays at 0.80 V.
- `nkos-vddcore` without an argument prints the nominal voltage, computed from
  the PWM. The board has no sensor for it.
- After a crash or a watchdog reset at the lower voltage the board stays at
  0.80 V until its power is cut (`nkos-vddcore.c`), and the service shows as
  stopped.

Transparent huge pages default to `never` for anonymous memory, shmem
and tmpfs. I leave the 4 KiB base page size unchanged. An application can
still explicitly request a 2 MiB PMD mapping with `MADV_COLLAPSE`. The
shared CMA area appears in both `MemTotal` and `CmaTotal`. Linux can
use idle pages for movable data. VIN, the codecs, the NPU and the
default DMA heap compete for the same space. None has a fixed quota.

The slot loader still supplies the vendor `mem=824M` argument. The Pro
kernel ignores that exact limit only when the board DT declares the
reusable default `media-cma` pool. Keep the kernel and DT together when
updating a slot. The old memory layout and other limits retain their
original behavior.

I also build receive packet steering for the two cores. The queue
masks stay at zero unless configured through `rx-*/rps_cpus`.

The board's SDIO Wi-Fi is an AIC8801 or an AIC8800D80, as on the SG2002
boards.
`build-modules.sh` builds the SG2002 system's driver for it: the pinned
radxa-pkg/aic8800 source with `parts/aic8800/*.patch`, the same
options, against this kernel. It adds the firmware of the AIC8800 chips from
the same source (in `aic8800_sdio`; the driver looks for that of the AIC8801
and the D80 in `aic8800_and_aic8800D80`) and the signed `regulatory.db` to
`OUT/modules/lib/firmware`.
It fetches and checks both sources with `platform/build.sh`'s functions.

The Wi-Fi host (`mmc2`, `104d0000.mmc`) declares `cap-sd-highspeed`
and a 50 MHz limit. The card reports CCCR revision 1.10, so Linux skips
the speed register during discovery. Keep the shared driver's SDIO High
Speed patch. Both AIC modules read back `0x03` from CCCR register `0x13`
during a diagnostic boot (High Speed supported and enabled). Check
`/sys/kernel/debug/mmc2/ios` for `sd high-speed`, four bits and 50 MHz.

With `CONFIG_TRIM_UNUSED_KSYMS`, the kernel cannot infer imports from
external modules. `kernel/ksyms-keep.txt` lists the exports needed by the
AIC8801 modules. When changing the driver or kernel configuration, build
once with trimming disabled, collect the undefined symbols with `llvm-nm -u`
from all three AIC modules, intersect them with column two of the kernel's
`Module.symvers`, and sort the unique names with `LC_ALL=C`. Rebuild with
trimming enabled to check the result.

The watchdog core feeds the boot watchdog for at most 3900 s after it probes
(`CONFIG_WATCHDOG_OPEN_TIMEOUT`) unless user space opens it: longer than the
bring-up's longest dwell (3600 s) plus its start-up, so a board that hangs
anywhere is reset at the latest about a minute after that.

## Boot chain

The stock chain is SPL, TF-A and U-Boot 2020.04 on two slots (A and B). For
each slot U-Boot reads the kernel and the dtb raw from their partitions
(`kernel`/`kernel_b`, `dtb`/`dtb_b`), decompresses them with the GZIPD
hardware block and boots the Image. Our U-Boot and kernel partition differ in one
point: the partition holds a FIT with the Image and the initramfs (`boot.its`), as
on the SG2002, so a change of the initramfs needs no new kernel. The dtb keeps its
partition. The stock U-Boot does not start such a kernel, and our U-Boot starts no
other. A partition holds an image in Axera's format:

- a 1 KiB header: a word sum over words 2..253 at offset 0, the magic
  0x55543322, the capability word 0x54FAFE, the payload size, a word sum of
  the payload, the RSA public key and a PKCS#1 v1.5 SHA-256 signature of the
  payload. The signature is only checked when secure boot is fused, which it
  is not on the Pro; `axpack.py sign` uses the SDK's `imgsign/private.pem`,
  the key of the stock images.
- the GZIPD payload: a 16-byte header (`"20"`, block count, output size,
  input size, CRC-32/MPEG-2 of the rest), then blocks.

A GZIPD block is a 16-byte header (data length, CRC of the data, output end
in 8-byte units, CRC of all output from the start through that end), 719 bytes of Huffman tables, their
CRC-8 (polynomial 0x07, initial 0; the device does not check it) and the bit
stream. The format is close to DEFLATE with fixed-layout canonical
tables: 512 literal/length symbols (256 literals, match lengths 3-258), code
lengths up to 21, DEFLATE distance codes up to 14 bits, codes read MSB first.
`axpack.py` writes tables that give every symbol a code, so no escape codes
are needed. The hardware adds three rules, found on a Pro:

- a 20-bit table field counts the block's 4096-token groups minus one; the
  block decodes that many whole groups, so a block that is not the last must
  hold an exact multiple of 4096 tokens;
- the token (length 3, distance 4096) ends the stream: the last block must
  end with it, or the block decodes correctly but sets an error bit (0x10)
  in its status register; so the window for matches is 4095 bytes;
- history carries across blocks.

`axpack.py` therefore packs the whole kernel into one block (7.4 MB for a
13.7 MiB Image) and ends it with the end-of-stream token. The stock U-Boot
ignores the GZIPD status and boots whatever comes out; the SPL checks it when
it loads TF-A, U-Boot and OP-TEE and treats an error
as a failed slot. Check
a new payload on the device first: decompress it with the GZIPD block and
compare the output and the status (see U-Boot below).

## Booting slot B

The stock system arms slot B for one boot; its SPL clears the request, so
the boot after it is slot A again. This makes slot B a safe test slot:

1. Save `kernel_b`, `dtb_b` and `uboot_b` (partitions 15, 13 and 6; check the names in
   `/sys/block/mmcblk0/mmcblk0p*/uevent`).
2. Write `kernel.img` to `kernel_b`, `dtb.img` to `dtb_b` and `uboot.img` to
   `uboot_b`, which starts this kernel, then read them back and compare.
3. `devmem 0x0239002C 32 0x1FFF000` (clear the bring-up milestone bits),
   `/etc/init.d/S99checkboot systemB`, check that `devmem 0x02390024`
   reads 0x38, then `reboot` in the foreground.
4. The kernel boots with the bring-up `/init`. It mounts the stock root
   file system read-write, which replays its journal, and boots the root
   file system image if one boot of it is armed (see Root file system).
   Otherwise it mounts it again read-only to take the MAC address, root's
   password hash and `authorized_keys`, brings up eth0 with DHCP and starts dropbear. It
   stays up for 300 s (an hour after `touch /run/keepalive`), then reboots
   into slot A. If it hangs, the watchdog resets it into slot A.
5. Back on the stock system, `devmem 0x02390024` shows the milestone bits
   12-24, and the kernel log is in the ramoops console zone at 0x480d8000
   and in the `/init` log copy at 0x480e8000.
6. Write the saved partitions back.

## Root file system

`build-rootfs.sh` builds `rootfs.img`, a 1.5 GiB F2FS image of Alpine 3.25
for aarch64 (the minirootfs pinned in `platform/sources.lock`, with OpenRC,
chrony, OpenSSH, iproute2 and ethtool, and NanoKVM-Server with the libraries
it links against), and its gzip copy. It runs as
root of a user namespace with the subordinate IDs and its own `binfmt_misc`
for `qemu-aarch64`, so it needs no host root. The image lives on the stock
root partition as `/nkos/rootfs.img`; the partition table is unchanged.

```
soc/ax630c/build-rootfs.sh -o OUT -p PACKAGES
```

PACKAGES is the output directory of `build-packages.sh`.
`build-release.sh` runs both steps after building the components.

The root is F2FS because an [update on trial](update.md#undo-an-update) needs
it. Images up to 5.4 are ext4. `/init` mounts both.

The empty file `/nkos/boot-once` on the stock root partition arms one boot
of the image. The bring-up `/init` then:

1. mounts the stock root partition read-write and deletes the file;
2. mounts the image through a loop device, replaces root's line in its
   `/etc/shadow` by the stock one. Until persistent SSH state exists, it seeds
   the image's `/root/.ssh/authorized_keys` from stock;
3. gives eth0 the stock MAC address, so DHCP returns the usual address;
4. moves the stock root partition to `/media/stock`, and `/dev` and `/proc`,
   into the image;
5. sets the watchdog to 60 s and closes it without the magic character, so
   the board resets 60 s later unless the image takes the watchdog over;
6. runs `switch_root` to the image's OpenRC.

OpenRC seeds the persistent `/root/.ssh` directory from the image's
stock key copy on the first boot. From then on, NanoKVM OS uses
`/nkos/state/root-ssh` on the stock partition for its SSH keys. Keys
added or removed in NanoKVM OS survive reboots and a new image. The
SSH authentication mode is restored before the listener starts.

Without the file `/init` goes on with the bring-up. If any of steps 2-4
fails, it unmounts both file systems and does the same, so the board ends in
slot A with the file gone; if it cannot unmount them, it resets. After the SSH policy succeeds, `nkos-boot-ok` creates
`/media/stock/nkos/boot-once` again and sets the booted slot's BOOTABLE bit
in `TOP_CHIPMODE_GLB_BACKUP0` (`nkos-boot-ok.c`). Only then `nanokvm-watchdog`
takes the watchdog over with busybox `watchdog` at a 60 s timeout; stopping
it disarms the watchdog. The next reset, a `reboot` or a watchdog reset after
a hang, boots the image again. When SSH is enabled and its daemon does not start, the
boot is confirmed once the web server answers. If that does not happen within 180 seconds,
the board restarts into slot A. An installation on the whole eMMC (`/nkos/carrier`) has no
other system to return to and is confirmed at once.
An explicit SSH disable also survives a reboot and counts as a successful
policy decision. A boot that does not reach `nkos-boot-ok` ends in a watchdog reset to A after
60 seconds. Confirmation does not require a DHCP lease. The kernel starts the clock at the time of the RTC.
After a power loss `nanokvm-clock` starts it at the last shutdown with a synchronised clock, and
not before the installed release, until chrony sets it.

To install it from the stock system, after writing slot B as above:

```
mkdir -p /nkos
gunzip < rootfs.img.gz > /nkos/rootfs.img.new && sync && mv /nkos/rootfs.img.new /nkos/rootfs.img
: > /nkos/boot-once
```

then arm slot B (step 3 above). From the running image, write the new image
into `/media/stock/nkos` the same way and reboot; the running system keeps
the old file open until then.

To return to the stock system, delete `/media/stock/nkos/boot-once` and
reboot: the next boot runs the bring-up, which reboots into slot A after its
dwell.

At shutdown the loop device still holds the backing file open for
writing. I leave /media/stock mounted through OpenRC shutdown. After
OpenRC remounts the loop root read-only, BusyBox init runs
`nkos-shutdown` to sync and freeze the backing ext4 filesystem. On an
ordinary restart I saw no journal recovery. After replacing the active
image, ext4 can reclaim the unlinked old image on the following boot.

## Server

```
python3 scripts/components.py soc/ax630c/components.toml build --for image OUT
```

builds every [component](../../platform/README.md#components) of the firmware. `OUT/server/server-out` has
NanoKVM-Server and its helpers and `OUT/server/images/web` the web UI, from the sources the SG2002 build pins
(`platform/build.sh` fetches and checks them). I use the Alpine 3.25 aarch64 packages
for libcurl and libc++. `apk.static` installs them in `OUT/server/sysroot`.
The file `OUT/server/sysroot-packages.txt` lists the versions. The C++ runtime is linked in, as on the SG2002. The capture library
uses `rootfs/kvm_pro.c` for VIN, `rootfs/transform.c` for DMA buffers
and image operations, and `rootfs/hantro.c` for the encoders.

I use `-mcpu=ax630c` for the AArch64 programs and libraries I compile,
including the initramfs and boot helper. It is the
[nanokvm-llvm](https://github.com/dormancygrace/nanokvm-llvm) profile of
the Pro and selects both the instruction set, with NEON and CRC32, and the
scheduling model. Plain `cortex-a53` also enables AES, PMULL and SHA
instructions that the Pro lacks. The kernel, its
modules and the boot stages set their own instruction set and take the
schedule with `-mtune=ax630c`. Alpine packages keep their distribution flags.

I build the pinned OpenSSL with `-O3` and the Pro CPU profile. The
[Alpine build](https://github.com/alpinelinux/aports/blob/3.25-stable/main/openssl/APKBUILD)
supplies the feature selection. I use `getauxval` on musl for AArch64
feature detection. The build compares versioned symbols in libcrypto
and libssl with the Alpine libraries. I keep Alpine's TLS configuration
and install the shared libraries, engines and legacy provider in the
`nanokvm-openssl3` package. The separate FIPS package is absent.

Assembly for these cores replaces C in three places:

- The cores have no PMULL, and OpenSSL has a NEON version of GHASH, the
  authentication of AES-GCM, only for 32-bit Arm. `openssl-ghash-neon.patch`
  adds BoringSSL's for AArch64. Its time does not depend on the data, as that
  of the C table does.
- `openssl-x25519-neon.patch` takes X25519 of
  [s2n-bignum](https://github.com/awslabs/s2n-bignum), which is formally
  verified and takes the same time for every key.
- `openssl-ml-kem-neon.patch` calls the ML-KEM arithmetic of
  [mlkem-native](https://github.com/pq-code-package/mlkem-native), for the
  other half of the key exchange X25519MLKEM768 of TLS 1.3. The key handling,
  the checks and SHA-3 stay OpenSSL's.

`openssl speed` on the Pro, one core at 1.2 GHz, before and after:

| Operation | C | Assembly |
|---|---|---|
| AES-128-GCM, 1216 / 16384 bytes | 31.0 / 34.2 MB/s | 38.0 / 42.0 MB/s |
| X25519 shared secret | 443 us | 136 us |
| ML-KEM-768 key / encapsulation / decapsulation | 204 / 141 / 196 us | 149 / 59 / 81 us |

`test-openssl.c` checks the built library against published vectors under
QEMU, AES-GCM with the C, NEON and PMULL implementations.

I build the pinned zlib-ng in compatibility mode for the server and the
IPP helpers. Both cores support the NEON and CRC32 paths. The build omits
DotProd and PMULL/EOR3 and checks the exported functions against Alpine
zlib. The package `nanokvm-zlib` has the same shared library with its
license. The compressed size can differ
from Alpine zlib at the same compression level.

The C library of the image is `nanokvm-musl`: the musl release of Alpine with
its patches, and the string functions of Arm's Optimized Routines
([musl/](musl/README.md)). The programs are linked with Alpine's `musl-dev`;
the build checks that the library exports the same symbols.

The software JPEG decoder requires libjpeg-turbo's NEON routines on
AArch64. This setting does not affect the JENC hardware encoder.

- It follows the source's mode in `/proc/lt6911_info` (read only), sets
  the capture's video node to it, and publishes it in
  `/run/nanokvm/width`, `height` and `input_fps`, where the server reads it.
- Without a signal it tells the server whether a cable is in the HDMI input,
  from the connector's presence pin (`hdmi_rx_status`), so a switched-off
  source is told apart from an empty input.
- VIN supplies YUYV 4:2:2. At native size with aligned buffers and no
  watermark the library passes a DMA-BUF directly to the V4L2 encoder.
  For downscaling, `/dev/ax-vpp` reads the VIN DMA-BUF and writes NV12
  into a second DMA-BUF that the encoder imports. The application owns
  both buffers exclusively until the synchronous job completes. The driver
  computes the sampling steps and eight phases of bilinear filter weights.
- VPP accepts input up to 4096 pixels on either side, at most the area of
  4096×2304, and output from 96×32 with at most
  20:1 reduction on each axis. Both heights must be even. Widths must
  be multiples of 16, or 32 when the input is wider than 2560. In that
  case I split the image vertically down the middle to fit the line
  buffer. Both jobs use the original row pitch and write into the same
  destination. On synthetic 3840×2160 and 4096×2160 inputs, VPP took
  18–20 ms to produce 1920×1080. These timings exclude HDMI capture
  and encoding.
- For watermarks up to a 2560×1440 output, the CPU prepares a single
  straight-alpha BGRA layer when the layout or image changes. TDP
  blends it on each frame, reading either YUYV from VIN or scaled NV12
  from VPP. A failed overlay job withholds the frame. Sizes outside
  the hardware paths use the CPU renderer.
- JENC encodes MJPEG, screenshots and full-frame tile reads as JPEG 4:2:0.
  The server ignores old 4:2:2 preferences and rejects new requests for it.
  An encode error drops the frame and resets the session.
  The receiver sends limited-range BT.709 (black 16, white 235), so the CPU
  converts each picture to the full-range BT.601 of JPEG first
  (`rootfs/colour.h`).
  When a stream's reader comes straight back for the next picture, that
  picture is converted while JENC encodes the current one.
  The server does so when a read outlasts its frame and no H.264 or H.265
  stream runs (`mjpeg_catch_up`).
  MJPEG and a video stream share each captured frame, and JENC works while
  VENC encodes.
- VENC encodes H.264 and H.265 through the V4L2 Request API and signals
  limited-range BT.709 in both. H.264 uses driver rate control. H.265 adjusts the quantizer from frame sizes, so
  the requested bit rate is approximate.
- Pro uses the measured HDMI rate and viewer limits instead of the SG2002
  encoder tiers and shared camera budget. AVC Level 5.1 still limits the
  output to 983040 macroblocks/s. The LT6911UXC and LT6911D offer the same
  refresh rates, including 1080p120.
- The table shows native capture and encode throughput on a Pro Desk with
  LT6911UXC. Each run encoded 100 frames of a static text chart with no
  scaling or network transport. The HDMI source set each timing directly.
  HDMI refresh and delivered frame rate can differ. The runs in this table
  and in the two notes below it predate the 533 MHz clocks of `0033`.

  | HDMI input | MJPEG fps | H.264 fps | H.265 fps |
  | --- | ---: | ---: | ---: |
  | 1920×1080 at 120 Hz | 74.0 | 109.0 | 110.1 |
  | 2560×1440 at 60 Hz | 45.5 | 60.5 | 60.6 |
  | 3840×2160 at 30 Hz | 19.6 | 29.9 | 29.5 |

  The JPEG figures here and in the two notes below also predate the colour
  conversion. With it, viewers on the device itself got from the server:

  | HDMI input | MJPEG alone, fps | H.264 and MJPEG together, fps |
  | --- | ---: | ---: |
  | 1920×1080 at 60 Hz | 59.8 | 60.0 and 30.0 |
  | 2560×1440 at 60 Hz | 58.0 | 60.0 and 29.8 |
  | 3840×2160 at 30 Hz | 29.3 | 29.9 and 13.4 |

  Beside a video stream the server asks for MJPEG at up to 30 fps.

- The encoders alone, at 312 MHz and at 533 MHz: 300 pictures from memory,
  noise with moving windows, a fixed quantizer, one picture at a time. The
  streams are equal byte for byte at both clocks.

  | Picture | Codec | ms at 312 MHz | ms at 533 MHz | fps at 533 MHz |
  | --- | --- | ---: | ---: | ---: |
  | 2560×1440 | MJPEG | 18.6 | 11.0 | 91 |
  | 2560×1440 | H.264 | 14.7 | 8.7 | 107 |
  | 2560×1440 | H.265 | 14.3 | 9.5 | 108 |
  | 3840×2160 | MJPEG | 41.1 | 24.5 | 41 |
  | 3840×2160 | H.264 | 32.2 | 24.4 | 44 |
  | 3840×2160 | H.265 | 31.1 | 20.7 | 51 |

  With H.265 at full speed and the VPP, TDP, GDC and IVE working beside it,
  the chip reached 72 °C after three minutes and was still warming slowly;
  the kernel slows the CPU down at 80 °C.
- With a 2560×1440 input at 60 Hz, short runs at 1920×1080 reached
  54 fps for JPEG and 60 fps for H.264 and H.265 with VPP. Scaling
  on the CPU gave 23–25 fps. All three reached 60 fps at 1280×720.
- With a watermark, the same 1080p test reached 42 fps for JPEG
  and 48 fps for H.264 and H.265.
- For the vision APIs, TDP converts to packed BGR with a full-range
  BT.601 matrix. NEON turns that into the true full-range RGB and separates
  the channels into the caller's three planes. Values TDP had to clip stay
  up to 25 levels off, in saturated colours only. I checked the 4K path with synthetic colour quadrants at
  224×224, 320×180, 640×360 and 1280×720. The CPU path still handles
  requests outside the alignment or reduction limits.
- A source mode change, a lost signal or a capture queue that stops
  delivering frames for a second starts the capture again.

The capture path is 8-bit. The [AX630C specification](https://www.axera-tech.com/en/product/2931.html)
lists two-frame HDR under the camera ISP. The LT6911UXC sends 8-bit
YUV422 over CSI-2 in this configuration. The VENC capability register
reports HEVC with Main 10 disabled. I have not enabled HDMI HDR signalling.

The TDP and GDC ioctls share `rootfs/ax630c-transform.h`. Both devices
are root-only and synchronous. Pass distinct contiguous DMA-BUFs and
retain exclusive access until the ioctl returns. Use DMA-BUF sync
around CPU access to the buffers.

- `/dev/ax-tdp` takes `AX_TDP_RUN` for 64×32 through 2560×1440, width a
  multiple of 16 and height even. Set `overlay` to -1 for no layer.
  Otherwise supply an even rectangle and BGRA rows padded to a multiple
  of 16 bytes. NV12 chroma follows luma padded to 16 rows. BGR output
  is tightly packed.
- `/dev/ax-gdc` takes `AX_GDC_WARP` for tightly packed NV12, 64×32
  through 1920×1080, width a multiple of 16 and height a multiple of
  eight. Supply 33×33 pairs of signed Q10 pixel offsets in row order,
  each component within ±256 pixels. A zero grid preserves the frame.
  Setting all horizontal offsets to 8192 shifts the image eight pixels
  to the left. The block fills the uncovered edge with black.
  The live HDMI stream does not need a geometric correction, so only
  explicit requests use this block.

The IVE driver exposes two synchronous ioctls on `/dev/ax-ive`. The
`ive_job` structure in `ax630c-ive.c` takes two distinct DMA-BUF file
descriptors, width, height, a threshold byte and three zero bytes.
The source is a tightly packed 8-bit luma plane, 64 to 1920 pixels wide
in steps of 16 and 16 to 1080 rows high. The caller owns the buffers
exclusively during the call. `IVE_THRESHOLD` writes 255 for values above
the threshold and zero elsewhere. `IVE_HISTOGRAM` requires a zero
threshold and writes 256 little-endian 32-bit counts. Both operations
took about 6.1 ms at 1920×1080. The server leaves IVE idle until needed.

The separate VDEC device accepts H.264 slices and frame controls through
the V4L2 Request API and produces NV12. I checked an IDR and eleven
P pictures at 320×240 and 1920×1088 against FFmpeg. This device is
independent of the live HDMI capture path.

`nkos-npu` loads `ax620e-npu`. I build the driver and `libaxnpu.so` from
the same [axera_npu release](https://github.com/cocoa-xu/axera_npu/tree/v0.2.0)
pinned in `sources.lock`. The C library submits work directly to
`/dev/npu`. The server build leaves the header in `npu/c_src/axnpu.h`.
The device is root-only. Use trusted models only because there is no
IOMMU isolating NPU DMA.

For a single-input model, run `AXRUN_LOOPS=100 axrun model.axmodel input.bin`
in a writable directory with the input in the model's native tensor layout.
Each output goes to `axout-<index>.bin`. I measured 1.44 ms per inference
with MobileNetV2 (224×224 RGB) and 1.48 ms during 1080p HEVC encoding.
The runtime requires a Pulsar2 graph compiled into a single NPU program.

### Screen text

Enable **Settings → AI → Text recognition** and choose the script in
the desktop toolbar. Select a region or read the whole screen. The same
service handles MCP and agent requests. The Pro image carries the models
locally. Both OCR passes and classification run on the device.

The [PP-OCRv6 small detector](https://huggingface.co/AXERA-TECH/PPOCR_v6/tree/932f227f22b4f838d2cff2b54161aafe30d77a80)
scans planar BGR images up to 4096×2160 or 2160×4096 in overlapping tiles with a
512-pixel stride. The helper skips uniform tiles, merges overlapping boxes
and estimates the slope of long lines. It straightens angled crops and
separates adjacent horizontal rows at blank scanlines.

- Latin uses the SG2002 alphabet. Short and long lines can use dedicated
  160- and 640-pixel PP-OCRv6 small models. For the 320-pixel model the
  decoder searches only the matching Latin columns. Tiny glyphs get
  extra horizontal samples or a contrast boost before recognition.
- Chinese uses the full 320-pixel PP-OCRv6 small recognizer. For both
  Latin and Chinese, the helper loads PP-OCRv6 medium on demand for
  empty results or lines with a character below 0.6 confidence.
- Cyrillic uses PP-OCRv5 mobile with the SG2002 dictionary at three
  widths. For uncertain lines up to 16 pixels high it can retry once
  with more context or sharper edges.

Both platforms use the surrounding letters to resolve look-alikes such
as Latin B and Cyrillic В. The helper drops lines below 0.5 confidence.
Closely spaced text at 6–7 pixels still produces frequent errors.
Select a region to reduce processing time.

### Screen Watch

The server uses the same [screen classifier](../../parts/models/screen)
as the SG2002. A 224×128 planar BGR thumbnail goes to the NPU. The
classifier distinguishes a normal desktop, Windows stop screen, console,
blank screen and firmware or installer. Screen Watch shares the inference
lock with interactive OCR. The existing notification rules decide when
to read text and report a crash.

On a Pro Desk I tested 20 synthetic screens separate from calibration.
All 20 classifications matched both the labels and the ONNX reference.
The helper took 4–7 ms including model loading. I did not test delivery
of a notification from a live HDMI source.

### Building the NPU models

The server build needs Python 3 with PyYAML, jq and bubblewrap with
unprivileged user namespaces. `models/build.sh` checks the compiler and
model downloads against `sources.lock`, unpacks the pinned Pulsar2 Lite
container and compiles offline for AX620E in NPU2 mode. It uses synthetic
calibration data and the SG2002 screen generator. The runtime uses
`libaxnpu` directly.

Each recognizer takes a fixed width and a height of 48 pixels. The
converter expands the first
normalization parameters to preserve broadcasting across a transpose.
It adjusts near-zero convolution kernels to keep quantized biases in
range. Before quantization it checks the winning character at every step
against the original ONNX models on 64 calibration images. Pulsar2 also
simulates the generated programs. Test recognition on hardware when
changing the compiler or the models.

### USB audio

The USB audio helper (`/kvmapp/system/bin/usb-audio-capture`, the
computer's speaker and microphone through the gadget's UAC1 function) is the
SG2002's. The SG2002 encodes Opus on its small core; here the helper is built
with `NANOKVM_OPUS_CPU` against the pinned libopus and its NEON code, with the
same settings (192 kbit/s, complexity 3, constrained VBR): it takes about 4 %
of one core. Kernel patch 0116 (shared with the SG2002) makes the UAC1
function name and terminal names writable with the gadget script's `printf`.

The C906 string functions of the server (`server-cpp/src/common/string_c906.S`)
are built for riscv64 only; on the Pro the server uses musl's.

The image carries the server in `/kvmapp/server`, where the SG2002 system has
it, with `libkvm.so` in `dl_lib` and the web UI in `web`. Three services
start after `nanokvm-watchdog`. They do not delay boot confirmation or trigger
a rollback on failure. The server can run without the USB gadget.

- `nanokvm-usb` runs the USB gadget script of the SG2002 system
  (`kvmapp/system/init.d/usb-gadget`, also `/usr/libexec/nanokvm/usb-gadget`, where the
  server runs it when the USB settings change; the settings live in
  `/etc/nkos/usb`, which the image marks for the server with
  `/usr/share/nanokvm/usb-flags-layout` and `/etc/nkos/usb/.layout-v1`). The default composition is keyboard, mouse and touch
  panel, on the DWC3 controller in device mode.

  **Settings → USB** selects the role of the HID port. The kernel starts
  in device mode and the service applies the saved selection. Host unbinds
  the gadget and starts xHCI at USB 2.0 High Speed or below. Returning to
  device mode restores the saved composition. Off leaves the gadget
  unbound. Use Ethernet or Wi-Fi for this change because USB networking
  disconnects with the gadget.

  The UDC reports 7 IN and 7 OUT endpoints excluding EP0. I checked
  all three HID functions together with NCM and ACM at high speed.
  The host kernel includes HID, SCSI disks, USB mass storage, UAS and CDC ACM.
  Switching to Host also loads the webcam and USB audio modules.

  Power the Pro separately and disconnect the computer from HID before
  selecting Host. The board's ability to supply 5 V on HID is unconfirmed.
  Patch 0057 changes the AX630C VBUSVALID input with the role. It leaves
  the external power and overcurrent pins untouched. The role follows the
  setting, without automatic switching from the ID pin.
- `nkos-video` loads the HDMI capture drivers: `lt6911-manage` powers the
  LT6911UXC or LT6911D and reports the source's mode in `/proc/lt6911_info` (`width`,
  `height`, `fps`, `hdmi_rx_status`), and `open_vin_csi2` with
  `open_vin_capture` give the CSI-2 stream as a V4L2 device (YUYV 4:2:2;
  2560x1440 runs at 60 frames per second). Its number is not fixed: the USB
  webcam can register first when it is on at boot. The library finds the node
  by its device, `2400000.video-capture`. Boot preserves the installed EDID.
  Patch `0055` selects the receiver by silicon ID. Both variants use
  `/proc/lt6911_info/edid`. On the D the driver preserves and verifies the
  32-byte version page in the EDID erase sector and rejects separate writes
  to `version`. Hardware validation so far covers the UXC on Pro Desk.
  The D reports the raw audio rate register through `asr`. On UXC this
  field reports integer kHz, so 44.1 kHz appears as 44.
  Select a monitor profile in Video settings to change it. The server pauses
  capture and runs `nanokvm_update_edid`, which skips identical profiles and
  checks the result via `edid_snapshot`. A failed readback or reconnect
  leaves the snapshot empty. Reapplying the profile reads flash and
  reconnects HDMI before deciding whether another write is necessary.
  A passive dump never resets the link. The source may need an explicit
  mode change after reconnecting.
  The 2160p profile advertised 3840×2160 at 29.98 Hz on Pro Desk.
  The Pro build adds the factory stereo LPCM and speaker blocks to the
  selectable profiles. Video timings and the SG2002 files stay unchanged.
  On Desk-B with LT6911UXC, a 48 kHz stereo HDMI test delivered a 750 Hz
  left tone and a 1125 Hz right tone through I²S to the Lt6911UXC ALSA card.
  The capture follows the source's clock. The server starts the helper
  with the rate from `asr` (`usb-audio-capture --hdmi CARD RATE`) and
  restarts it when the rate changes. The helper resamples 32 and 44.1 kHz
  to the 48 kHz of Opus by linear interpolation. While the source sends no
  audio the receiver gives no clock: the server starts no helper and the
  audio menu says that the computer is not sending sound over HDMI.
  Each new helper has a new Opus encoder while the listener's decoder stays,
  so its first packet is silent; otherwise a loud sound after another came
  out at full scale for some 15 ms in Chromium. A source that stops is followed by
  a packet of silence, or Chromium draws the last sound out.
  The audio menu offers HDMI independently of the USB gadget.
  **Settings → Computer → Sound → HDMI audio** turns it off
  (`/etc/nkos/hdmi_audio_disable`). HDMI uses a separate WebRTC connection
  and shares its capture process across listeners.
  In Chrome on Pro Desk with LT6911UXC, the two tones from a 48, 44.1 and
  32 kHz source arrived at 750 and 1125 Hz with 50 packets per second and
  no loss. The source stopped its audio between rates, and the sound
  returned on the same connection after two to four seconds. At 44.1 kHz
  the interpolation leaves images 26 to 35 dB below a 5 to 8 kHz tone.
  The LT6911D audio path needs a hardware test.
  It loads `hantro-vpu` after VIN to register JENC and VENC.
- The receiver is the largest source of heat at idle, so the server cuts its
  power (`/proc/lt6911_info/power`) while nobody needs the picture: at once
  when capture is turned off, and after five minutes without viewers.
  **Settings → Video** changes the time (`/etc/nkos/hdmi_idle_timeout`,
  minutes; 0 keeps the receiver on). The screen watch, the recorder, a
  listener to HDMI audio and a notification channel that takes HDMI signal
  events keep it on. The next viewer waits about three seconds for the
  picture. The LT86102 splitter stays on: the computer keeps the monitor and
  the HDMI output keeps working, as long as the computer sends a picture.
  About 4 s after the picture ends (a restart, a sleeping screen) the
  computer loses the monitor, and only a powered receiver gives it back. So
  the receiver keeps its power while there is no picture. The server watches
  `hdmi_rx_status` while the receiver is off, switches it on when the monitor
  is lost, and off again when a picture has been there for a minute. Do not cycle `hdmi_power` while the receiver
  is off: the splitter then shows the computer no monitor. An EDID change
  powers the receiver for ten seconds, in which the computer reads it.
  A stopping server switches it on: an older one started next cannot.
- The splitter joins the EDID of a display on HDMI OUT with the receiver's.
  **Settings → Video → HDMI output** switches the output
  (`/proc/lt6911_info/loopout_power`), then cycles `hdmi_power` with the
  receiver on, so that the computer reads the EDID again. The driver turns
  the output on at boot, so the server switches it off at its start when
  `/etc/nkos/hdmi_output_disable` exists. A stopping server leaves the output
  as it is, so after a return to a version without the switch it stays off
  until the board restarts. The display can still get a signal with the
  output off.
- `nanokvm-app` is the service of the SG2002: its supervisor restarts the
  server, keeps the last exits for the video recovery page, and the first
  start writes the same default video settings. Direct and WebRTC are
  available when VENC registers. The server serves the web UI on ports 80 (a redirect)
  and 443.

Ethernet is the SG2002 system's too: its `nanokvm-network` service (the
`net` the other services need) runs
`kvmapp/system/init.d/ethernet` in the background, also
`/usr/libexec/nanokvm/ethernet`, where the server runs it when the network settings
change. It takes DHCP while eth0 has a link, or the fixed address, VLAN and
link mode of the `/boot/eth.*` files the server writes; `/boot` is a
directory of the root file system here. The server installs its udhcpc
hooks in `/etc/udhcpc`, which Alpine's udhcpc script runs.

The bring-up `/init` gives eth0 its factory MAC address and leaves it down:
`nanokvm-network` starts in the default runlevel, after `sysctl` in the boot
runlevel, so eth0 gets the default qdisc (fq_codel) of the system settings.

The USB network is the SG2002 system's too: while NCM or RNDIS is on,
`nanokvm-usb` runs `firmware/alpine/compat/usb-network` after the gadget script,
which gives usb0 its address and serves DHCP and DNS to the computer
through `nkos-usb-internet` and dnsmasq; the `nanokvm-usb-internet` service
watches it and shares the uplink when the USB settings ask for it. The
address prefix comes from a hash of eth0's MAC address where the SG2002
hashes the chip UID. The image also carries `nkos-torrent`, the server's
BitTorrent helper for disk images.

The image has the packages of the SG2002: `build-rootfs.sh` installs
`nanokvm-release`, which brings the other `nanokvm-*` packages, and the
network services beside it. OpenSSL with its command, zlib-ng and musl are
built here for these cores. `platform/chip/build-rustdesk.sh` builds RustDesk from
`addons/rustdesk`. The agents for the managed computer come from the SG2002's
published package. LLDP, SNMP, UPS, OpenVPN and RustDesk stay off until you
turn them on. ZeroTier and ZeroClaw are installed from Settings, as on the
SG2002: their add-on workflows build them for these cores with
`addon_tools.py` and `rust-flags` and publish them in `addons/ax630c`.

The device's settings outlive an image install: `nkos-state`, first in the
boot runlevel, keeps them in `/media/stock/nkos/state` (mode 0700) on the
stock system's partition. The settings directory `/etc/nkos`, `/boot`,
`/var/lib/nanokvm` and the SSH logins in `/root/.ssh` are bound from there,
after the files the image has and the state does not are copied in. A device
without settings starts as every other one, with SSH and mDNS off, the first USB
composition (`firmware/alpine/first-settings`) and the name `kvm-` with four
digits; where there are settings, the image does not add these files, so SSH
stays as it is. Before
`/etc/nkos` is bound, `nkos-update settings-boot` applies a queued restore or
reset and writes the settings that other programs read elsewhere (host name,
time zone, SSH host keys, Tailscale, ZeroTier, NetBird, RustDesk) to their
places in the image; at shutdown `nkos-update settings-sync` collects them
([SETTINGS-RECOVERY.md](../../docs/SETTINGS-RECOVERY.md)). As the SG2002's
`board-config` does, the device also imports `/boot/sshd_config` and the
manual DNS servers in `/boot/resolv.conf` into `/etc`. The root password stays
the stock system's (`/init` installs it), and root's authorized keys start as
its. When the state directory cannot be used the device starts with the
image's settings; removing `/nkos/state/etc/nkos` on the stock system resets
the settings.

Packages added with `apk` live in the image: a [package update](update.md)
keeps them, a new image does not have them.

IPv6 follows the network settings as on the SG2002: `ethernet` and `wifi`
run `ipv6` for the interface they bring up, which turns IPv6 on or off
and starts the DHCPv6 client (`dhcpv6`) where the setting asks for it. The
image runs no udev, so the SG2002's rule for interfaces added later is not
installed; `wifi` applies the setting to `wlan0` itself.

Scheduled tasks run as on the SG2002: `/etc/crontabs` links to
`/etc/nkos/cron/crontabs` (kept with the settings), `nanokvm-policy` runs
`persistent-cron` for the spool link, and `crond` runs the tasks through
`run-task`. The image also carries `nkos-totp-reset`, the UPS selector check
in `/etc/conf.d/nut-upsd`, the AI agent's instructions and the video state
links in `/kvmapp/kvm`.

The mini-display belongs to the board service `kvm_system`
(`parts/kvm_system`), built with `NKOS_PANEL_FB`. In place of the 128x64 one-bit pages
it shows colour pictures of the panel's 320x172 face (`/dev/fb0` is 172x320
portrait, mounted turned: face pixel (x, y) is framebuffer row 319 - x,
column y), and writes the framebuffer only where a picture changed: the
changed rows in one `pwrite`, then `fsync`, which returns when the driver has
sent them. So that a picture does not tear, the service starts it clear of
the panel's own pass over its memory. The panel's tearing-effect line (pad
CDTX_L1P, line 13 of `6000000.gpio`, claimed by no driver) is high between
two passes and falls as one begins; on a Desk it rises every 16.56 ms and
stays high 1.01 ms. The service takes the falling edges from the GPIO
character device and holds a picture back until its first row reaches the
panel after the pass has gone far enough ahead not to be caught up, and its
last before the next pass comes round, for a bus between 52 and 80 MHz (a
whole picture was measured at 12 to 15 ms). While something moves, each
picture is meant for one pass, the one after the last picture's: the service
starts to draw as late as that pass allows, while a thread of its own still
sends the last picture, and draws what moves where it will be when the pass
shows it. A whole picture keeps up with every pass at 78 MHz
but not at 52. Without the line, or when it goes
quiet, pictures go out at once. Display
off and on switch the backlight. The Pro build has none of the board
service's I2C, factory reset or Wi-Fi setup code. After boot confirmation,
`nkos-display` takes over the panel and runs the service.

The U-Boot logo stays on the LCD until the first frame.

`display/` holds the screens: `panel_gfx.cpp` draws anti-aliased text, icons
and rounded shapes, `panel_ui.cpp` is the status and the menu, and
`panel_main.cpp` joins them to the board service. `panel_assets.cpp` is
written by `panel-assets.py` (Inter glyphs and Lucide icons as four-bit
coverage masks; it needs Pillow, `rsvg-convert` and Inter 4.0) and is
committed, as the boot logo is.

The status shows the device's name, the time, its address, the HDMI mode (or
that the capture is paused) and, as icons that light up, what is connected:
the HDMI input, USB, ATX and Wi-Fi. The time follows a zone set in the web
interface at once: musl reads `/etc/localtime` once per process, so
`panel_main.cpp` makes it read a changed file again. The knob drives a menu: a turn selects a line or changes a value,
a press opens or applies, a hold of the button goes back, and an action that
cannot be taken back asks for a hold of two seconds on a screen of its own.
After 30 seconds without the knob the status returns. What is drawn follows
what is selected in a short motion (the sections and the highlight of a list
glide, a screen slides over the one it leaves), so frames follow one another
closely only while something moves.

A finger does the same: a tap opens what it
lands on, and a drag moves the sections, a long list or a digit of the code.
The screens themselves go with the finger. The status and the menu lie one
above the other: a finger that moves down or up takes one away and brings the
other, and so does a press of the knob, the menu coming down from above. On
every screen past the sections a finger that moves to the right takes the
screen back to the one it came from, which shows underneath; a tap on the
title does the same. Let go early, the screen returns. The brightness bar
moves with a finger that lands on it and ends 40 pixels short of the panel's
ends, because the controller reported fingers only from 17 to 292 of the 320
along. A line that acts on the computer or the device takes one tap to point
at it and one to press it, and an action that asks for a hold is confirmed
with the knob alone. The sections:

- **Power**: the connected computer's power button, a forced power-off and
  reset. A code of four digits opens it, entered with the knob; it is set
  under **Settings → Device** and stays closed while none is set. Three wrong
  codes lock it for a minute.
- **KVM channel**: the channels of an XH-HK4401 switch, when one is set up.
- **Network**: the addresses, the name, the MAC address and the web
  interface's address as a QR code.
- **Display**: brightness (`/etc/nkos/lcd_brightness`), the screensaver and
  the time until sleep (`/etc/nkos/oled_sleep`, the web interface's setting).
- **System**: version, temperature, uptime, the menu's language (English or
  Russian, `/etc/nkos/lcd_language`) and a restart of the NanoKVM.

The screensaver is off by default. Without the knob or a finger for the time
set, from 30 seconds to an hour, the status only gets darker, or one of the
pictures takes its place: a clock, a clock in front of stars, the project's
mark or a flight through stars. Each picture keeps settings of its own:
whether the backlight goes down and to which brightness (never above the usual
one), what the clock shows with the time (date, address, viewers, and icons
for the HDMI input, a monitor on the HDMI output, USB, the keyboard and the
mouse the computer has from the NanoKVM, ATX, an SD card, Ethernet, Wi-Fi,
Bluetooth and the internet), whether it moves by a pixel now and then (off by
default), how many stars there are, their speed and colour, and the mark's.
The web interface has all of them, the display's menu the picture, the time
until it starts and the picture's brightness.

The internet's icon is lit while an address answers a ping: 1.1.1.1 until
another one is set in the web interface. It is asked only while the
screensaver shows that icon, every 30 seconds, or 10 after no answer.

The turn, press or touch that ends the screensaver does nothing else, and the
menu, with an open power section, is closed when it starts. The time until
sleep counts from the same moment, so a display that sleeps sooner never shows
it; the menu and the web interface say so. The settings are in
`/etc/nkos/lcd_saver`, one a line: `picture clock`, `delay 300`, `ping 1.1.1.1` and, for each
picture, `clock.brightness 30`. What is missing or invalid has its default.
[lcd_saver.hpp](../../parts/panel/lcd_saver.hpp), which
the board service and the server share, lists the names and the values.

The menu itself changes only the display's own settings. For the computer's
buttons and the KVM switch it asks the server over
`/run/nanokvm/panel.sock`, a socket of the root user
([panel.hpp](../../server-cpp/src/system/panel.hpp) lists the requests). The
server checks the code (`/etc/nkos/lcd_code` holds its Argon2id hash) with
every press and records the press in the journal.

Under **Settings → Device**, the Pro shows LCD power, sleep time, the
code for the power buttons and two switches. The screensavers have a page of
their own, **System → Screensaver**, with a gallery that draws each one as it
is set. The layout editor is hidden on Pro.
The rotary knob is on by default: it wakes the LCD and drives the menu, and
the turn or press that wakes the LCD does nothing else. The touchscreen is on
by default too: a touch wakes the display, and a touch that lands on a lit
display drives the menu. Each is switched off by a file,
`/etc/nkos/lcd_knob_disabled` and `/etc/nkos/lcd_touch_disabled`. Neither
input sends anything to the attached computer or overrides an explicitly
switched-off display.

The board service reads the knob as `REL_X` and `KEY_ENTER`. It times a
press, and a touch, by the input device's own timestamps, set to
`CLOCK_MONOTONIC`, and not by when it reads them. The knob, its button and
the touchscreen are three devices: what is read from them is put in the
order it happened before the menu gets it, a round at a time, so a press
never overtakes the turn before it. A hold counts only while the device
reports the button down and nothing of it is unread or waiting, so a release
that arrives late cannot complete a hold. An event that is lost, or whose
time cannot be told, lets go of what is held and nothing read with it
counts. For the
Desk Hynitron CST8xxT at I²C7 address 0x15, the driver uses GPIO 79 for
interrupts and GPIO 78 for reset. Opening the input device activates
the interrupt and closing it holds the controller in reset. The driver
reports the first contact; the board service reads it (`BTN_TOUCH`,
`ABS_X`, `ABS_Y`) and takes the controller's coordinates for the
framebuffer's. There is no controller firmware update.

The developer archive (`dev-archive`) and the headless-Linux console helper
(its script and the read-only disk `usb-gadget` attaches with USB serial and
the virtual drive) are the SG2002 system's too; `platform/chip/stage-packages.sh` builds the
helper disk with `scripts/build-serial-console-disk.py`.

The USB printer, the webcam and the computer agent's interface are the SG2002
system's: `platform/chip/build-server.sh` builds the IPP helpers (`nkos-ipp`,
`nkos-ipp-engine`) with `server-cpp/build-ipp.sh`, `platform/chip/build-native.sh` builds
`nkos-uvc` and `nkos-agent`, and `usb-gadget` runs `usb-ipp`, `usb-uvc` and `usb-agent` for
them when the USB settings turn them on.

The system settings are the SG2002 system's: the `sysctl.d` files of
`firmware/alpine/etc/sysctl.d` (queueing, TCP, panic after an oops,
Ethernet and Wi-Fi on one subnet, hardening) and the sshd limits of
`firmware/alpine/etc/ssh/sshd_config.d`. `nanokvm-policy` runs two scripts of
that system at boot, before the server: `mss-clamp`, the TCP MSS clamp
(an nftables table), and `memory`, the zram and file swap of
`/etc/nkos/memory.conf`, which the server changes through
`/usr/libexec/nanokvm/memory`. zram is off by default, as on the SG2002 without
2160p capture; the file swap is `/swapfile` in the root file system image.

Wi-Fi is the SG2002 system's as well: `nanokvm-network` runs
`kvmapp/system/init.d/wifi`, which loads the driver through
`parts/aic8800/wifi-driver` while Wi-Fi is on (udev
does not load it, `modprobe.d/nanokvm-wifi.conf`), joins the networks the
server saves, or runs the access point. Both scripts are also in
`/etc/init.d`, where the server runs them. The image adds wpa_supplicant,
hostapd, iw and nftables for them. The access point's address comes from a
hash of the chip UID on the SG2002; on the Pro, wifi hashes eth0's MAC
address, as usb-gadget does.

`nanokvm-mdns`, the SG2002 system's service, starts avahi-daemon (which
starts D-Bus) unless the server's mDNS setting is off
(`/etc/nkos/mdns_disabled`); the server publishes its web UI there.

`nkos-data` mounts `/data`, where the server keeps disk images, the user disk
and files, with `nosuid`, `nodev` and `noexec`. Beside a stock system it is the
stock `/data` directory (on its root partition), so both systems see the same
images. Without one (the full image or a migration) it has a partition:

| Partition | 16 GB eMMC | 32 GB and larger |
| --- | --- | --- |
| 1 to 16: boot images, both slots | 278 MiB | 278 MiB |
| 17, ext4: the system and its settings | 2 GiB | 4 GiB |
| 18, exFAT as on the SG2002: `/data` | the rest | the rest |

The command line of the kernel keeps the stock table, where partition 17 runs
to the end. `nkos-data` splits it in the running kernel on every boot, so one
image fits every eMMC. The first boot also formats partition 18 and grows the
file system of partition 17. The root file system in it has 1.5 GiB on every
eMMC, because F2FS cannot grow while it is mounted. An ext4 root of a version
up to 5.4 has the size of partition 17 less 512 MiB. The image of an [SD card](sd-card.md)
fits one of 1 GB: partition 17 has 574 MiB there, as `/nkos/system-mib` says,
and the root 480 MiB, on a larger card too.

`/nkos/data-state` on partition 17 decides about the format. A new image says
`new` there: the first boot formats partition 18, unless it has an exFAT volume
of an earlier installation, which stays. After that it says `ready`. Without
this file, for example with a restored partition 17, nothing is formatted, and
neither with `keep`, which an installation from a card writes when it leaves
the files on the eMMC. A
partition that does not mount leaves `/data` empty and read-only. To format it
after all, and lose its files, run
`echo formatting > /media/stock/nkos/data-state` and restart.

The Pro has no chip UID the system can read. Its factory record is eth0's
MAC address, in the stock `/etc/network/interfaces`, which the boot assigns
(step 3 above); the USB network function takes its two addresses from a hash
of it, where the SG2002 hashes the chip UID.

## U-Boot

`build-uboot.sh` builds U-Boot v2026.10 (pinned in `platform/sources.lock`,
which the SG2002 build shares) with the patches in `uboot/` and
packs it for the `uboot`/`uboot_b` partitions. It replaces the stock
U-Boot 2020.04 and boots the stock layout: the kernel and the dtb of the
slot the SPL chose, the stock 4.19 kernel as well as the mainline one.

- `0001`-`0022` are the U-Boot port of open-nanokvm-pro (commit
  6de5a562c048), GPL-2.0, unchanged except for context, with their author: the SoC and board, the device tree,
  the `blkdevparts` partition driver, the eMMC (HS400 enhanced strobe at
  200 MHz) and the boot watchdog, armed before relocation (150 s per stage).
  Three of their patches are left out: the auto-CMD23 change (U-Boot 2026.10
  has its own), and the boot counter and chainload slot, which the boot flow
  below does not use.
- `0023` aligns the shared relocation and BSS address to a cache line
  and keeps `.bss` inside the image range when ld.lld links it.
- `0024` adds the `axgzip` command, the Axera header and payload word sum
  checks, and a software decoder. The software decoder checks the full
  payload CRC-32 and each block's input and output CRCs.
- `0025` adds the TRNG of the EIP-130 engine as a U-Boot RNG device: U-Boot
  passes a `kaslr-seed` and a 32-byte `rng-seed` to Linux, which starts with
  KASLR and a seeded CRNG when the engine runs firmware; the driver only
  uses mailbox 2 and unlinks it before Linux starts. In the stock chain a
  stage after the first-stage loader loads that firmware (the boot ROM and
  the loader do not: with the stock loader and BL31 without OP-TEE the
  engine has none). Without accepted firmware the device fails to probe,
  and U-Boot boots without the seeds.
- `0026` is the boot flow. `board_late_init()` reads the slot from
  TOP_CHIPMODE_GLB_BACKUP0 (bit 3 set: B) into `bootsystem`, and the reset
  reason from COMM_ABORT_STATUS into `boot_reason`, clearing it and enabling
  the WDT0, WDT2 and thermal resets as the stock U-Boot does. `bootstock`
  reads the slot's dtb and kernel (the 1 KiB header gives the payload size,
  bounded by the partition), decodes them with `axgzip`, adds 4 KiB to the
  dtb and boots the kernel with the stock command line. The environment is
  built in and never read from or written to the eMMC. Autoboot waits 1 s
  for the string `stop` on the console; `reset` follows a failed boot.
- `0027` enables hardware decoding for the Pro. Decoding the 13.8 MiB kernel
  takes 20 ms including cache maintenance, down from about 950 ms. GZIPD
  checks each block's input and output CRCs. The hardware path skips the
  whole-payload CRC field and fails on any status error or a timeout.
  The software decoder is left out of this build.
- `0028` frees OP-TEE's memory when no trusted OS runs. The kernel's device
  tree reserves 32 MiB at 0x44200000 for OP-TEE, which the stock chain runs.
  U-Boot asks BL31 for the trusted OS UID; a BL31 without a secure payload
  dispatcher answers `SMC_UNK`, and U-Boot then removes the reservation from
  the device tree it passes to Linux. Any other answer keeps it.
- `0029` targets only the Desk with the JD9853 panel. It drives the
  Desk SPI, GPIO and PWM pins without detecting the panel. Do not use
  this bootloader on a different board wiring.
  It initializes the JD9853 once, sends `display/boot-logo.rgb565` and
  enables PWM0 in U-Boot. The single pass retains 400 ms of settling
  delays. The 112-pixel-wide mark and the wordmark share a 320 × 172
  canvas. The file contains big-endian RGB565 pixels
  in panel order, 172 pixels per row and 320 rows. The first pixel is
  the top right of the landscape image. The packaged bootloader includes
  the image and leaves the eMMC logo partitions untouched.
  After the SPI transfer completes, U-Boot adds `nanokvm,boot-logo`
  to the panel node. Kernel patch `0060` skips reset and the first
  blank frame in that case. Without the marker the Linux driver runs
  the full initialization sequence. Set `options fb_jd9853 force_init=1`
  in `/etc/modprobe.d/panel.conf` before boot to force that sequence
  even when the marker is present.
  To reproduce the artwork, install librsvg (`rsvg-convert`), DejaVu
  Sans Bold and Pillow, then run `python3 display/boot-logo.py > logo.rgb565`
  from this directory and compare with `cmp logo.rgb565 display/boot-logo.rgb565`.

- `0030` takes the kernel and the initramfs from the FIT in the kernel
  partition. It decodes the partition to 0x4a000000 and starts it with
  `bootm` and the dtb of the slot. GZIPD has checked the data, so the FIT
  has no hashes. The patch also accepts a bare initramfs address, which
  `tools/uart-rescue.py` uses.
- `0032` starts the kernel of an SD card when Linux asks for it with bit 28
  of BACKUP0 (`nkos-boot-from card`). It clears the bit first, so a card that
  fails ends in the eMMC. The property `nanokvm,start-from-card` in `/chosen`
  tells Linux that this U-Boot can do it ([sd-card.md](sd-card.md)).

Repack older development images that lack the end token before switching
to this U-Boot. GZIPD reports a size error for them even when the decoded
bytes look correct. Use `axpack.py check` on newly packed images. Stock
images can use escape codes and padding outside that tool's format.

The SPL decides the slot: with slot X selected and X's bootable bit set it
boots X again and clears the bit; without the bit it switches to the other
slot. A failed TF-A, U-Boot or OP-TEE load makes it reset into the other slot
as well. The running system confirms its slot by setting the bit
(`devmem 0x02390028 32 0x10` for A, `0x20` for B: what the stock
`S99checkboot` does from `bootsystem` in the stock environment); a system
that does not confirm boots once, then the other slot comes back. The stock
system reads `bootsystem` from the environment the stock U-Boot saves, which
this U-Boot never writes, so put this U-Boot in `uboot_b` with the stock
system in slot A.

To install it in `uboot_b` (partition 6, check the name in
`/sys/block/mmcblk0/mmcblk0p6/uevent`): save the partition, write
`uboot.img` to it and read it back. Before that, check the payload on the
GZIPD block from the prompt of this U-Boot (running from `uboot_b` or
loaded to RAM): load `uboot.gz` into RAM and run
`axgzip <address> <size> <output address>`. Use separate input and output
ranges with both addresses aligned to 8 bytes. Pass the compressed size
in hex. After a successful decode, compare `crc32 <output address> ${filesize}`
with the CRC-32 of `u-boot.bin` padded with zeros to a multiple of 8 bytes.

Do not drive the block by hand with `mw`: the output region must hold no CPU
cache lines while the block writes it. Stale lines overwrite parts of a
correct output, mostly at its start; `axgzip` cleans and invalidates the
range by address, and without that the output CRC is wrong.

## Intermediate slot B archive

The migration build uses `OUT/bundle/nanokvm-pro-slot-b.tar` locally.
Only the 5.4 betas offered this as a separate download. See the
[migration guide](migration.md) for the current installer.

To reuse existing builds, run
`soc/ax630c/build-slot-b.sh OUT BOOT UBOOT FIT ROOTFS` with the
same signed build directories as the full image. See the [installation
guide](slot-b.md) for requirements and rollback. The package keeps the
factory SPL and DDR initialization. It carries a BL32 template with
the EIP-130 firmware removed. The stock system reads that member from
its own SPL, repacks BL32 and checks the exact signed build digest
before writing anything to B.

## Full eMMC image

`build-image.sh` writes the whole eMMC in the stock layout: the stages
below U-Boot from `build-boot.sh`, this U-Boot, the kernel and the dtb, the
same images in both slots, and a root partition that carries the root file
system image. The `env`, `logo` and `boot` partitions stay empty: nothing in
this chain reads them. It is meant for the methods that write the whole
eMMC. In Sipeed's USB disk mode (hold the User button while powering on) the
stock U-Boot shows the eMMC to the computer as a disk, and Etcher, Rufus or
`dd` writes `nanokvm-pro-emmc.img.xz` to it. That mode belongs to the stock
U-Boot, so it is gone once the image is written. The way back is the boot
ROM's download mode with an AXDL bundle (below): Sipeed's `.axp` returns the
stock system, and `nanokvm-pro.axp` writes this one again. The
[migration package](migration.md) writes the same system, except the two
first stages, from a running stock system.

I build the early stages with nanokvm-llvm and `-mtune=ax630c` too.

- The ROM loads the Sipeed AX620E SPL with DDR initialization. The SPL
  loads TF-A, OP-TEE and U-Boot from the selected slot. The DDR-init
  partition contains an empty signed header. The SPL image retains the
  stock EIP-130 firmware member in each copy. The SDK stack section needs
  writable allocation flags for LLD. I check the linked entry point, BSS
  and 4 KiB stack before signing.
- TF-A BL31 runs the AX630C port in `boot/tf-a` with the OP-TEE dispatcher.
  BL31 takes both entry points from the SPL, initializes the GIC and power
  controller, programs the DDR firewalls and enters BL32 before U-Boot.
  The second A53 uses the mailbox for PSCI `CPU_ON` and `CPU_OFF`.
- OP-TEE OS starts at 0x44200000 with 30 MiB of private DDR and 2 MiB of
  shared memory. The AX630C port in `boot/optee` starts the public EIP-130
  through mailbox 1 and checks acceptance before mailbox 2 is used by
  U-Boot and Linux. The firmware comes from the pinned SDK at build time.
  On some warm boots the engine reports `0x80000400` as its initial
  CRC check finishes, before OP-TEE writes the firmware header. For that
  exact initial status OP-TEE pulses the five public engine reset lines
  once and waits for the CRC check again. Firmware validation still runs
  as usual. A failed second check or a rejected image ends initialization.
  This payload has no user TA loader or REE file storage. Linux uses the
  engine directly and does not need CONFIG_TEE for this boot path.

I tested BL31 and OP-TEE in slot B under the stock SPL with U-Boot
2026.10 and Linux 7.3.9. Two boots enabled Linux KASLR and initialized
the CRNG at kernel entry. I read 4096 bytes from `/dev/hwrng` with
`axera-eip130` selected on each boot and after taking CPU1 offline and
online. In a separate series of 12 warm boots with the reset fix, I saw
the initial CRC error four times. All four recovered within the same boot.
All 12 boots enabled KASLR and returned 4096 bytes from the EIP-130 hwrng.
These checks cover BL31 and BL32 with the existing system.
The full image and the SPL built here still need a hardware boot test.

I check the SDK version against `build/version.mak`. The daily upstream
watch compares that version, stable TF-A and OP-TEE tags and the LLVM
SDK release used by nanokvm-llvm. Sipeed can change the SPL without
changing the SDK version. The build still checks each pinned Git object.

TF-A, OP-TEE and U-Boot are GZIPD payloads in Axera images. The SDK's
development key signs every image; the boot ROM checks no key on the Pro.

The root partition is a carrier: an ext4 file system with
`/nkos/rootfs.img`, the empty `/nkos/carrier` and `/nkos/boot-once`, and
`/nkos/data-state`.
With `/nkos/carrier` the bring-up `/init` boots the image on every
boot, armed or not, because there is no stock system to return to. It also
keeps the image's own login. The initial root password is `root`.
`nkos-state` persists `/etc/shadow` and `nkos-ssh-state` binds the persistent
SSH directory over `/root/.ssh`. eth0 gets a locally administered address derived from the
chip UID, which the first-stage loader leaves in on-chip RAM. The factory
address lives on the stock root partition, which the image replaces, so the
DHCP lease is not the stock system's. On the first boot `nkos-data` grows
the file systems and makes the partition for `/data`.

### AXDL bundle

The boot ROM has a USB download mode (hold User for about 10 s while
powering on; the Pro then enumerates as 32c9:1000). It needs nothing on the
eMMC, so it works on a board that no longer boots. A host tool, Sipeed's
AXDL or the open [axdl-rs](https://github.com/ciniml/axdl-rs), reads an
`.axp` bundle and sends two download agents:

- FDL1 runs from on-chip memory. It is the first-stage loader's tree with the
  download protocol in place of the boot code: it trains DDR and receives
  FDL2.
- FDL2 is the SDK's U-Boot 2020.04. It takes the partition table, stores it
  as `bootargs` in its own environment on the `env` partition, and writes
  each file to its partition. It adds the DDR training results of FDL1 to
  the header written to `ddrinit` and puts the first stage where the boot
  strap reads it.

`build-fdl.sh` builds both from the pinned SDK, and `build-image.sh -f FDL`
writes `nanokvm-pro.axp` from the partitions of the full image. An `.axp` is
a flat ZIP with one XML manifest and the files it names. `tools/axp.py`
writes the manifest the way the SDK does for this board: the handshake, the
security engine firmware, FDL1 at 0x3000000, FDL2 at 0x5C000000, an
unselected erase of `env`, then every partition with a file, the first
stage last. The table lists all 17 partitions in KiB, the root partition as
the rest. `env`, `logo`, `logo_b` and `boot` have no file and keep what they
hold. This U-Boot does not read the environment FDL2 leaves in `env`. Both
slots name one copy of each file. The root partition is the carrier image,
not sparse; FDL2 writes it as it arrives. `axp.py check` reads a bundle back:
member CRCs, the manifest, the order, the sizes against the table, and the
header and sums of both agents. `pack` runs it on its own output.

FDL1 uses the changes `build-boot.sh` makes for LLD and Clang. Its SPI
slave driver gets an initial register read where Clang reports an unset
variable; the USB download does not use that channel. The build directory
is mapped away, because the linker script takes the debug strings of
`start.o` into `.text`. I check its entry point, BSS and stack as for the
first stage.
FDL2 compiles with Clang and links with GNU ld. The SDK's script merges the
project's settings into the defconfig. Secure boot, the security engine
driver and the EFI loader are off: the Pro has no fused key, so FDL2 would
skip the signature check anyway. I check that it links at 0x5C000400 with
relative relocations only and that its environment is the `env` partition.
Its build date is the SDK's version stamp, so the same inputs give the same
file. `axpack.py fdl1` and `fdl2`
write the headers of the SDK's `fdl_AX620E_sign.py` and
`sec_boot_AX620E_sign.py`; for the same input the files are identical,
with FDL2 padded to a multiple of four bytes first.

Neither agent nor the bundle has run on a Pro yet. Until one has, keep
Sipeed's `.axp` at hand: their agents are known to work, and a failed
download leaves the ROM's download mode available.

## Build

`platform/llvm/fetch WORK` builds nanokvm-llvm, the compiler of both
platforms, and fetches the LLVM SDK it is based on. nanokvm-llvm comes first
on PATH; the SDK supplies the tools it does not rebuild.

```
source platform/llvm/release
export C906_ROOT="$WORK/c906/tool"
export LLVM_ROOT="$WORK/compiler/LLVM-$LLVM_VERSION-Linux-X64"
export PATH="$C906_ROOT/bin:$LLVM_ROOT/bin:$PATH"
soc/ax630c/build-boot.sh -o BOOT
soc/ax630c/build-kernel.sh -o OUT/kernel
soc/ax630c/build-uboot.sh -o OUT/uboot -k BOOT/sdk/tools/imgsign/private.pem
soc/ax630c/bringup/initramfs.sh SYSROOT OUT/initramfs
soc/ax630c/build-modules.sh OUT
soc/ax630c/build-fit.sh OUT BOOT/sdk/tools/imgsign/private.pem
soc/ax630c/build-fdl.sh -o FDL
soc/ax630c/build-image.sh -o IMAGE -b BOOT -u OUT/uboot -k OUT/fit -r ROOTFS -f FDL
soc/ax630c/build-image.sh -o CARD -b BOOT -u OUT/uboot -k OUT/fit -r ROOTFS -c
```

`build-boot.sh` fetches its inputs into `BOOT/downloads` and checks each
path of the SDK by its Git object id; the SDK's key is then at
`BOOT/sdk/tools/imgsign/private.pem`. `build-image.sh` takes the outputs of
the other scripts and
writes `nanokvm-pro-emmc.img.xz`. `build-fdl.sh` and `-f FDL` are optional:
with them it also writes `nanokvm-pro.axp`. `-c` writes `nanokvm-pro-sd.img.xz` instead and needs `dosfstools`,
`f2fs-tools` and `mtools`. `build-fdl.sh` fetches the SDK's
U-Boot tree (about 150 MB) and needs `bison` and `flex` besides
`binutils-aarch64-linux-gnu`.

`build-uboot.sh` takes its own OUT under the same rules as the kernel's and
writes `u-boot.bin`, `uboot.gz` and, with the key, `uboot.img`.
Install `binutils-aarch64-linux-gnu` on Debian or Ubuntu. U-Boot uses
the external AArch64 assembler even when compiled with Clang.

nanokvm-llvm and dtc come from PATH. OUT must be new, empty or an earlier output
of the script: it deletes and rebuilds the kernel tree and the build below OUT,
and refuses an OUT that overlaps the repository. `OUT/SHA256SUMS` lists the files of this run. The key must be
RSA-2048 with exponent 65537, as the image header describes it. The dtb is
written 8-byte aligned (`dtc -a 8`), so the GZIPD output of `dtb.gz` is
byte-identical to it and `sha256sum` compares them directly;
`axpack.py check IMG --expect FILE` does the same for either image after
validating its header, sums, CRCs and block structure.

SYSROOT is an Alpine 3.25 aarch64 root for the initramfs, for example:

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
| eMMC | HS400 enhanced strobe, 200 MHz, 1.8 V, 8-bit, with command queuing: 218 MB/s sequential direct read, 191 MB/s buffered write; numbers with and without CQE below. The 50 MHz HS200 node of the board file reads at 42.6 MB/s. |
| Ethernet | RTL8211F, 1 Gbit/s full duplex, DHCP; TCP 113 MB/s in, 118 MB/s out |
| USB | The host enumerated the keyboard, mouse, absolute pointer, serial port, helper disk, printer and webcam. NCM provided DHCP and HTTPS access. A test tone passed through UAC1 and Opus. |
| Video | LT6911UXC capture at 2560×1440 and 60 fps. See [Server](#server) for the separate MJPEG encoding timings. |
| Wi-Fi | The AIC8801 scanned both bands. Association and access point operation remain unverified. |
| Watchdog | WDT0 adopted from U-Boot and fed by the kernel, for at most 3900 s without user space |
| SSH | dropbear from the initramfs, key login; OpenSSH in the root file system image, key login |
| Root file system | Alpine 3.25 image: SSH 23 s after `reboot`; a killed watchdog daemon resets the board at the timeout and it boots the image again; a boot in which neither `sshd` nor the web server starts returns to slot A |

### Command queuing

The controller has a CQE (CQHCI 5.10). While it runs, the controller sets
Command Complete and Transfer Complete in the normal interrupt status enable
register by itself and latches them for the commands the CQE issues. The
generic SDHCI CQE interrupt path treats them as unexpected and clears them;
the CQE then leaves a task pending on the device, the request times out and
the recovery cannot halt the engine. Writing the enable register back stalls
the queue the same way. `0020` leaves the two bits to the controller while
the CQE is on and clears them when it is turned off.

Checks with the CQE on:

- 30 rounds of parallel direct and buffered reads plus ext4 writes on the
  root partition, with full reads of `boot0` and `boot1` in parallel, so the
  CQE turns off and on at every partition switch. Written files are read
  back from the media after dropping the page cache, and the kernel
  partition is hashed under load: no mismatch and no MMC error. A 50-round
  run of the same load, checked through the page cache, passed as well.
- Data errors injected on live CQE interrupts: the CQE recovery runs, the
  data read across it is intact and the queue goes on. A round with an
  injected error takes 10-24 s instead of about 3 s; I have not found where
  the recovery spends that time yet.

The same kernel and device tree, with and without the `cqhci` range:

| | without CQE | with CQE |
|---|---|---|
| Sequential read, 1 MiB direct | 238 MB/s | 218 MB/s |
| Sequential read, buffered, read-ahead 128 KiB (default) | 256 MB/s | 234 MB/s |
| Sequential read, buffered, read-ahead 2 MiB | 221 MB/s | 271 MB/s |
| One direct read at a time, 4 / 32 / 128 / 512 KiB | 81 / 210 / 547 / 1953 µs | 84 / 244 / 801 / 2188 µs |
| 4 KiB direct reads, 8 parallel streams | 17,200/s | 25,300/s |
| 4 KiB direct writes to ext4 files, 8 parallel streams | 12,700/s | 23,100/s |
| Buffered write of 512 MiB and sync | 177 MB/s | 191 MB/s |

The CQE costs a single read of 32 KiB or more up to about 0.25 ms, and gains
50-80 % on parallel 4 KiB I/O. The register settings of the CQE do not
change the single-read cost. With the CQE on, the root filesystem should use
a 2 MiB read-ahead on `mmcblk0`; buffered sequential reads are then faster
than without the CQE.

Unbinding and binding the eMMC driver again fails after a few rounds with
and without the CQE: the switch to HS400 enhanced strobe times out and the
card is lost until a reboot. Boot is not affected.

## Continuous integration

The **Installer and image contents** job builds slot B on changes
to Pro or its shared inputs. It uses the same nanokvm-llvm build as the SG2002 and
runs independently of the SG2002 kernel and its execution profile. It
verifies the installer checksum and compares the server, web entry point,
capture and audio components, NPU runtime, helpers, models and dictionaries
with the files that go into the image. The job summary lists the installed APK versions
from that image. The job neither publishes an installer nor deploys it.

The daily upstream check follows the versions in [sources.lock](sources.lock)
and the AArch64 Alpine branch in the shared source lock. The boot environment,
server build and image use [the same package lists](alpine.sh) as the check.
The upstream report shows available versions in main and community. The
image inventory records the actual OpenSSL, zlib-ng and musl packages built locally.

## Video and inference

[Local encoder measurements](https://github.com/dormancygrace/NanoKVM-OS/pull/1531) on a Pro Desk with LT6911UXC, using a static HDMI test chart. These figures measure encoded frames per second before network transport and browser playback.

| HDMI input | MJPEG | H.264 | H.265 |
| --- | ---: | ---: | ---: |
| 1920 × 1080 at 120 Hz | 74.0 | 109.0 | 110.1 |
| 2560 × 1440 at 60 Hz | 45.5 | 60.5 | 60.6 |
| 3840 × 2160 at 30 Hz | 19.6 | 29.9 | 29.5 |

Video and the NPU share a 256 MiB CMA pool. In a concurrent test, MobileNetV2 averaged 1.842 ms per inference over 1,500 runs while the video path scaled to 1080p and encoded H.265 at 46.7 fps.

## 📊 Early performance measurements

These results come from a single Pro Desk running the experimental kernel and minimal initramfs in [#1412](https://github.com/dormancygrace/NanoKVM-OS/pull/1412).

| Component | Result |
|---|---:|
| Ethernet link | 1 Gbit/s |
| TCP receive | 113 MB/s |
| TCP transmit | 118 MB/s |
| eMMC sequential read, buffered | 234 MB/s (271 MB/s with a 2 MiB read-ahead) |
| eMMC sequential write, buffered | 191 MB/s |
| eMMC random 4 KiB read, QD1 | ~11,800 IOPS |
| eMMC 4 KiB reads, 8 parallel streams | ~25,300 IOPS |
| eMMC 4 KiB writes, 8 parallel streams | ~23,100 IOPS |
