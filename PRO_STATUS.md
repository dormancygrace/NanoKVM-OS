# NanoKVM Pro — Development status

![Status: in development](https://img.shields.io/badge/status-in%20development-orange)
![Architecture: ARM64](https://img.shields.io/badge/architecture-ARM64-blue)
![SoC: AX630C](https://img.shields.io/badge/SoC-AX630C-blue)
![Linux 7.3.9](https://img.shields.io/badge/Linux-7.3.9-green)

> [!WARNING]
> The Pro port is experimental. There is no public installer for the Pro yet. Do not flash an SG2002 image on a Pro.

**The Pro Desk now captures HDMI and runs the NanoKVM OS server.** On one AX630C board, U-Boot 2026.10 starts Linux 7.3.9 and Alpine 3.25 from eMMC. The development image uses slot B and keeps the stock system in slot A.

The LT6911UXC capture path delivers **2560×1440 at 60 fps** to Linux. The CPU then scales and encodes frames for MJPEG. In [frame timing tests](https://github.com/dormancygrace/NanoKVM-OS/pull/1453), producing one JPEG took **76 ms at full resolution** and **30 ms at 1280×720**. Browser frame rates remain unverified.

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
- [x] Linux 7.3.9 kernel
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
- [ ] Bluetooth pairing
- [x] LT6911UXC input mode detection and [HDMI capture](https://github.com/dormancygrace/NanoKVM-OS/pull/1443)
- [x] [Software MJPEG and screenshots](https://github.com/dormancygrace/NanoKVM-OS/pull/1446) with [NEON scaling](https://github.com/dormancygrace/NanoKVM-OS/pull/1453)
- [ ] EDID profile switching
- [ ] Hardware JPEG encoding
- [ ] Hardware H.264 encoding
- [ ] Hardware H.265 encoding
- [ ] HDMI audio
- [ ] NPU acceleration
- [x] USB DWC3 device controller initialization
- [x] [Host detects the keyboard, mouse and absolute pointer](https://github.com/dormancygrace/NanoKVM-OS/pull/1441)
- [x] [USB networking with DHCP and HTTPS](https://github.com/dormancygrace/NanoKVM-OS/pull/1459)
- [x] [USB audio playback captured as Opus](https://github.com/dormancygrace/NanoKVM-OS/pull/1457)
- [x] Host detects the [printer and webcam](https://github.com/dormancygrace/NanoKVM-OS/pull/1460), [serial port and helper disk](https://github.com/dormancygrace/NanoKVM-OS/pull/1469)
- [ ] Remote keyboard and pointer input in a browser session
- [ ] Mount and boot an ISO on the connected computer
- [x] [Status screen framebuffer and backlight](https://github.com/dormancygrace/NanoKVM-OS/pull/1470)
- [x] [Display wakes on simulated knob turns and presses](https://github.com/dormancygrace/NanoKVM-OS/pull/1471)
- [ ] Visual check of the panel, touchscreen and physical controls
- [ ] ATX power management
- [ ] Thermal management and fan control

## 🖥️ NanoKVM OS integration

- [x] C++ server starts at boot and serves the web interface over HTTPS
- [ ] Browser sign-in and live MJPEG viewing
- [ ] Direct streaming
- [ ] WebRTC
- [ ] On-device AI
- [ ] Add-ons
- [ ] Signed OTA updates
- [ ] Offline updates
- [ ] Factory firmware migration
- [ ] Recovery and installation documentation

## 📦 Release readiness

- [ ] Internal integration testing
- [ ] Community testing
- [ ] Public beta
- [ ] First stable release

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
