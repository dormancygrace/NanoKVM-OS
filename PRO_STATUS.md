# NanoKVM Pro — Development status

![Status: stable](https://img.shields.io/badge/status-Stable-green)
![Architecture: ARM64](https://img.shields.io/badge/architecture-ARM64-blue)
![SoC: AX630C](https://img.shields.io/badge/SoC-AX630C-blue)
![Linux 7.4](https://img.shields.io/badge/Linux-7.4-green)

> [!WARNING]
> NanoKVM Pro is stable as of 6.0.0. The [SD image](soc/ax630c/sd-card.md) has not been tested on hardware. I tested the installer on one **Pro Desk with AX630C and LT6911UXC**. Use a device with physical access and a recovery image. Never flash an SG2002 image on a Pro.

## Trying NanoKVM OS from the factory system

1. Download **`NanoKVM-Pro-v6.0.0-slot-B.tar`** and **`SHA256SUMS.v6.0.0`** from [v6.0.0](https://github.com/dormancygrace/NanoKVM-OS/releases/tag/v6.0.0). It cannot update an earlier beta in place.
2. Connect wired Ethernet and sign in to the factory system as root over SSH. Follow the [checksum, preflight and installation steps](soc/ax630c/slot-b.md#before-installation). This is a first install. It requires the factory partition layout, no existing `/nkos` and at least 1.25 GiB free after extraction.
3. The installer replaces five boot components in **slot B** and writes `/nkos/rootfs.img` on the factory filesystem. It adds a startup service to the factory filesystem and preserves the boot partitions of **slot A**, the SPL and the partition layout. Reboot only after the installer confirms success.
4. Look up the Pro in your router's DHCP leases and open its address over HTTPS. The wired MAC address and root login carry over. The SSH host key changes. The web interface starts with fresh settings and its own login (`admin` / `admin`). Change the password on first sign-in.

I verified SSH, the HTTPS response, [return to A and a second boot of B](soc/ax630c/slot-b.md#return-to-slot-a). Returning to A includes a five-minute diagnostic wait and leaves B installed. After power loss, the factory SPL starts A. An [early service on the factory filesystem](soc/ax630c/slot-b.md#after-a-power-cut) requests B once per confirmed boot. I tested the slot selection with a software reset. A physical power cycle and a complete browser session remain unverified.

To replace the factory system instead, see the [migration package](soc/ax630c/migration.md). It reformats the eMMC and keeps the main settings. It has run on one Pro Desk.

## Video and inference

[Local encoder measurements](https://github.com/dormancygrace/NanoKVM-OS/pull/1531) on a Pro Desk with LT6911UXC, using a static HDMI test chart. These figures measure encoded frames per second before network transport and browser playback.

| HDMI input | MJPEG | H.264 | H.265 |
| --- | ---: | ---: | ---: |
| 1920 × 1080 at 120 Hz | 74.0 | 109.0 | 110.1 |
| 2560 × 1440 at 60 Hz | 45.5 | 60.5 | 60.6 |
| 3840 × 2160 at 30 Hz | 19.6 | 29.9 | 29.5 |

Video and the NPU share a 256 MiB CMA pool. In a concurrent test, MobileNetV2 averaged 1.842 ms per inference over 1,500 runs while the video path scaled to 1080p and encoded H.265 at 46.7 fps.

The checklist tracks individual milestones on this Pro Desk. A check covers only the step described.

## 🛠️ Development environment

- [x] Access to a real NanoKVM Pro Desk
- [x] Remote UART console
- [x] Remote development environment
- [x] ARM64 kernel build toolchain
- [x] Multi-architecture repository layout
- [ ] Dedicated local development hardware
- [ ] Verified full hardware recovery procedure

## 🐧 Boot and operating system

- [x] Stock bootloader compatibility
- [x] Axera GZIPD image packing
- [x] Axera image signing
- [x] Linux 7.4 kernel
- [x] AX630C device tree
- [x] Minimal initramfs
- [x] First successful kernel boot
- [x] Temporary boot from slot B
- [x] Automatic return to stock slot A
- [x] SSH access with public key authentication
- [x] Alpine Linux root filesystem
- [x] Reuse the stock `/data` directory and [keep settings across image installs](https://github.com/dormancygrace/NanoKVM-OS/pull/1463)
- [x] [Watchdog fallback to slot A](https://github.com/dormancygrace/NanoKVM-OS/pull/1430) if SSH fails to start
- [ ] Independent partition layout
- [ ] Standalone NanoKVM OS boot
- [x] [Cold boot with U-Boot 2026.10 in slot B](https://github.com/dormancygrace/NanoKVM-OS/pull/1426)

## ⚙️ Hardware support

- [x] Hardware watchdog
- [x] Gigabit Ethernet
- [x] DHCP
- [x] eMMC HS400 Enhanced Strobe
- [x] eMMC write validation
- [x] eMMC Command Queue Engine
- [x] [AIC8801 Wi-Fi scans on 2.4 and 5 GHz](https://github.com/dormancygrace/NanoKVM-OS/pull/1450)
- [ ] Wi-Fi client and access point validation
- [x] Bluetooth kernel configuration (Classic and LE)
- [x] AIC8800 SDIO Bluetooth controller registration (hci0)
- [ ] Bluetooth pairing
- [x] LT6911UXC input mode detection and [HDMI capture](https://github.com/dormancygrace/NanoKVM-OS/pull/1443)
- [x] [Software MJPEG and screenshots](https://github.com/dormancygrace/NanoKVM-OS/pull/1446) with [NEON scaling](https://github.com/dormancygrace/NanoKVM-OS/pull/1453)
- [x] [EDID profile switching](https://github.com/dormancygrace/NanoKVM-OS/pull/1518) on Pro Desk with LT6911UXC
- [ ] Validate LT6911D detection and EDID switching on hardware
- [x] Hardware JPEG encoding
- [x] Hardware H.264 encoding
- [x] Hardware H.265 encoding
- [x] [HDMI audio capture through I²S and Opus encoding](https://github.com/dormancygrace/NanoKVM-OS/pull/1518) on Pro Desk-B with LT6911UXC
- [x] HDMI audio source selection in the web UI
- [x] [HDMI audio playback in Chrome](https://github.com/dormancygrace/NanoKVM-OS/pull/1547) from 48, 44.1 and 32 kHz sources
- [x] NPU acceleration
- [x] USB DWC3 device controller initialization
- [x] Three HID functions, NCM and ACM together (7 IN and 3 OUT)
- [x] [USB 2.0 host and device role switching](https://github.com/dormancygrace/NanoKVM-OS/pull/1526) in simulation
- [ ] Physical USB host peripherals and VBUS
- [x] [Host detects the keyboard, mouse and absolute pointer](https://github.com/dormancygrace/NanoKVM-OS/pull/1441)
- [x] [USB networking with DHCP and HTTPS](https://github.com/dormancygrace/NanoKVM-OS/pull/1459)
- [x] [USB audio playback captured as Opus](https://github.com/dormancygrace/NanoKVM-OS/pull/1457)
- [x] Host detects the [printer and webcam](https://github.com/dormancygrace/NanoKVM-OS/pull/1460), [serial port and helper disk](https://github.com/dormancygrace/NanoKVM-OS/pull/1469)
- [ ] Remote keyboard and pointer input in a browser session
- [ ] Mount and boot an ISO on the connected computer
- [x] [Status screen framebuffer and backlight](https://github.com/dormancygrace/NanoKVM-OS/pull/1470)
- [x] [Display wakes on simulated knob turns and presses](https://github.com/dormancygrace/NanoKVM-OS/pull/1471)
- [x] Separate LCD wake settings for touch and the rotary knob
- [x] [UART1 and UART2 internal loopback](https://github.com/dormancygrace/NanoKVM-OS/pull/1544) at 9600, 115200 and 921600 baud
- [ ] Electrical tests at the external UART connectors
- [ ] Visual check of the panel, touchscreen and physical controls
- [x] ATX line discovery by Device Tree name
- [ ] Power, reset and LED checks on a connected ATX header
- [x] Interrupt-driven temperature monitoring
- [x] CPU frequency ceilings with schedutil (208, 500, 800 and 1200 MHz)
- [ ] Fan control

## 🖥️ NanoKVM OS integration

- [x] C++ server starts at boot and serves the web interface over HTTPS
- [ ] Browser sign-in and live MJPEG viewing
- [ ] Direct streaming
- [ ] WebRTC
- [x] [On-device OCR](soc/ax630c/README.md#screen-text) on synthetic Latin and Chinese screens and HDMI test tables at 1440p and 4K
- [ ] Browser selection and copying of text from live HDMI
- [x] Cyrillic OCR on the NPU with PP-OCRv5 mobile on Russian text and captured HDMI test tables
- [x] [Screen Watch classification](soc/ax630c/README.md#screen-watch) on 20 synthetic screens
- [ ] Screen Watch notifications from a live HDMI source
- [ ] Add-ons
- [x] RAM standby storage release on the loop-backed Pro root
- [x] [Package updates](soc/ax630c/update.md) with the return to the previous kernel, on hardware from a local repository
- [ ] Package updates from the published repository and from a file
- [x] Separate exFAT partition for `/data`, on a Pro Desk with 32 GB (16 and 64 GB only in an emulator)
- [x] Factory firmware migration
- [x] [Slot B installation and return to stock](soc/ax630c/slot-b.md)
- [x] [Full migration from stock](soc/ax630c/migration.md) on hardware
- [ ] [Start from an SD card](soc/ax630c/sd-card.md): the image is built and checked, not yet started on hardware

## 📦 Release readiness

- [ ] Internal integration testing
- [ ] Community testing
- [x] [Public beta](https://github.com/dormancygrace/NanoKVM-OS/releases/tag/v5.4.0)
- [x] [First stable release](https://github.com/dormancygrace/NanoKVM-OS/releases/tag/v6.0.0)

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

## 💚 Acknowledgements

- **[@vlw](https://github.com/vlw)** found and soldered the tiny UART connections on his own Pro Desk, built a remote lab around it and trusted me with both devices.
- **[@WiesiDeluxe](https://github.com/WiesiDeluxe)** contributed towards dedicated development hardware.
- **[GoogleBot42/open-nanokvm-pro](https://github.com/GoogleBot42/open-nanokvm-pro)** provided foundational AX630C Linux platform work.

[Technical implementation](soc/ax630c/README.md) · [Community discussion](https://github.com/dormancygrace/NanoKVM-OS/discussions/1336) · [Support development](https://github.com/sponsors/dormancygrace)
