# NanoKVM Pro — Development status

![Status: in development](https://img.shields.io/badge/status-in%20development-orange)
![Architecture: ARM64](https://img.shields.io/badge/architecture-ARM64-blue)
![SoC: AX630C](https://img.shields.io/badge/SoC-AX630C-blue)
![Linux 7.3.9](https://img.shields.io/badge/Linux-7.3.9-green)

> [!WARNING]
> The Pro port is experimental. There is no installation image for the Pro yet. Do not flash an SG2002 image on a Pro.

**First boot achieved.** Linux 7.3.9 booted on a NanoKVM Pro Desk using the stock bootloader and a minimal initramfs. The test system accepted SSH connections over Gigabit Ethernet and returned to the stock system on the next boot.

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
- [ ] Persistent storage and partition layout
- [ ] Standalone NanoKVM OS boot
- [ ] Custom bootloader

## ⚙️ Hardware support

- [x] Hardware watchdog
- [x] Gigabit Ethernet
- [x] DHCP
- [x] eMMC HS400 Enhanced Strobe
- [x] eMMC write validation
- [x] eMMC Command Queue Engine
- [x] Wi-Fi kernel configuration (WLAN and cfg80211)
- [x] Bluetooth kernel configuration (Classic and LE)
- [ ] HDMI receiver and EDID
- [ ] HDMI capture
- [ ] Hardware JPEG encoding
- [ ] Hardware H.264 encoding
- [ ] Hardware H.265 encoding
- [ ] HDMI audio
- [ ] NPU acceleration
- [x] USB DWC3 device controller initialization
- [x] USB HID keyboard gadget binding
- [ ] USB HID host-side validation
- [ ] USB Gadget and virtual media
- [ ] LCD and touchscreen
- [ ] Rotary encoder and physical buttons
- [ ] ATX power management
- [ ] Thermal management and fan control

## 🖥️ NanoKVM OS integration

- [ ] C++ server
- [ ] Web interface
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
