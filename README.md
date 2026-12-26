<div align="center">

# 🖥️ NanoKVM OS

### Your tiny KVM. More possibilities.

**Browser KVM, Internet over USB, remote access and a full Alpine system on NanoKVM hardware.**

[![Latest NanoKVM OS](https://img.shields.io/github/v/release/dormancygrace/NanoKVM-OS?filter=v*&label=NanoKVM%20OS&color=blue)](https://github.com/dormancygrace/NanoKVM-OS/releases/latest)
[![NanoKVM Pro stable](https://img.shields.io/badge/NanoKVM%20Pro-Stable-green)](https://github.com/dormancygrace/NanoKVM-OS/releases/tag/v6.0.0)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-green)](LICENSE)
[![Sponsor](https://img.shields.io/badge/Sponsor-%E2%9D%A4-ea4aaa)](https://github.com/sponsors/dormancygrace)

[🚀 Install](#install) · [📖 Documentation](https://dormancygrace.github.io/NanoKVM-OS/docs/) · [📦 Releases](https://github.com/dormancygrace/NanoKVM-OS/releases) · [💬 Discussions](https://github.com/dormancygrace/NanoKVM-OS/discussions) · [Discord](https://discord.gg/xzNUTF53E) · [💚 Sponsor](#-community-funded-hardware)

### [🖥️ Try the new Live Demo](https://dormancygrace.github.io/NanoKVM-OS/docs/demo/)

Sign in with **username** `admin` and **password** `admin`.

Switch between four virtual computers and explore the settings right in your browser. No hardware needed. Reload to start over.

</div>

> [!IMPORTANT]
> ### 🚀 NanoKVM Pro is stable in 6.0.0
>
> [Migrate from the factory OS on eMMC](soc/ax630c/migration.md). The new [Pro SD image](soc/ax630c/sd-card.md) **has not been tested on physical hardware**.
>
> **Both standard migration packages erase all files in `/data`.** Back up your files first. On Lite, Cube and PCIe, the [SSH wizard](docs/STOCK-INSTALL.md#manual-migration) can keep an existing data partition.
>
> Special thanks to [@WiesiDeluxe](https://github.com/WiesiDeluxe), [@KWottrich](https://github.com/KWottrich) and [@vlw](https://github.com/vlw) for making this possible. 💚
>
> 🔎 [Pro hardware support](PRO_STATUS.md) · [Join the discussion](https://github.com/dormancygrace/NanoKVM-OS/discussions/1336) · [Support development](https://github.com/sponsors/dormancygrace)

## ✨ What is NanoKVM OS?

NanoKVM OS is independent community firmware for **NanoKVM Lite, Cube, PCIe and Pro**. Open a browser on your laptop or phone to enter the BIOS, boot an installer or recover a computer that has lost its network connection. Connect the computer to your NanoKVM over HDMI and USB.

[![Open the NanoKVM OS Live Demo — sign in, switch themes and explore virtual computers](docs/assets/nanokvm-tour.gif)](https://dormancygrace.github.io/NanoKVM-OS/docs/demo/)

<a id="features"></a>
<a id="comparison"></a>

## 🚀 Highlights

These features cover Lite, Cube and PCIe. See [Pro Desk support](PRO_STATUS.md) for hardware coverage.

| Feature | What you can do |
| --- | --- |
| 🎬&nbsp;[Video](https://dormancygrace.github.io/NanoKVM-OS/docs/VIDEO.html) | Stream H.264 or H.265 over Direct or WebRTC, use MJPEG or record a session. Compatible receivers support up to 4K, ultrawide and portrait modes. |
| 🖱️&nbsp;[Control](https://dormancygrace.github.io/NanoKVM-OS/docs/OVERVIEW.html) | Use the browser keyboard and mouse, touch controls, RustDesk or a [VNC viewer](docs/VNC.md). Switch between computers with a [KVM switch](docs/KVM-SWITCHES.md) and send keyboard and mouse input over UART with a [CH9329](docs/CH9329.md). |
| 🔌&nbsp;[USB](https://dormancygrace.github.io/NanoKVM-OS/docs/USB-COMPOSITION.html) | In **Gadget mode**, share [Internet access](https://dormancygrace.github.io/NanoKVM-OS/docs/USB-INTERNET-SHARING.html), play USB audio or open a [serial console](https://dormancygrace.github.io/NanoKVM-OS/docs/USB-SERIAL.html) over the same cable. Switch to **Host mode** to connect a USB camera or UPS. |
| 💿&nbsp;[Media](https://dormancygrace.github.io/NanoKVM-OS/docs/STORAGE-TRANSFER-SAFETY.html) | Mount an ISO from your computer, a URL or SMB. Download images via BitTorrent or [boot over the network](https://dormancygrace.github.io/NanoKVM-OS/docs/NETBOOT.html). |
| 🌐&nbsp;[VPN](https://dormancygrace.github.io/NanoKVM-OS/docs/VPN.html) | Connect through WireGuard, OpenVPN, Tailscale, NetBird or ZeroTier. |
| 🔐&nbsp;Access | Use [two-factor authentication](docs/TWO-FACTOR.md), sign in through [LDAP or OpenID Connect](docs/EXTERNAL-SIGN-IN.md), manage SSH keys and restrict IPv4 and IPv6 traffic with the [firewall](docs/FIREWALL.md). |
| 🖥️&nbsp;[BMC](https://dormancygrace.github.io/NanoKVM-OS/docs/BMC.html) | Control power and open the serial console via Redfish or IPMI, monitor temperatures and fan speeds with [Host Sensors](https://dormancygrace.github.io/NanoKVM-OS/docs/HOST-SENSORS.html) and set up [LLDP, SNMP or UPS monitoring](https://dormancygrace.github.io/NanoKVM-OS/docs/NETWORK-SERVICES.html). |
| 🧠&nbsp;[AI](https://dormancygrace.github.io/NanoKVM-OS/docs/ACCELERATORS.html) | Control the computer with the optional **ZeroClaw** assistant or connect your AI client to the full-featured [MCP server](https://dormancygrace.github.io/NanoKVM-OS/docs/MCP.html). The TPU handles text recognition and crash screen detection. |
| 🐧&nbsp;[Alpine](https://dormancygrace.github.io/NanoKVM-OS/docs/SOFTWARE-PACKAGE-UPDATES.html) | Install APK packages, run OpenRC services and update components on a writable F2FS system. Apply signed updates online or [upload an offline archive](docs/UPDATES.md). |

<details>
<summary>🎬 Supported resolutions and refresh rates</summary>

#### 🖥️ 16:9 — Classic widescreen

| Resolution | Maximum monitor refresh rate |
| --- | --- |
| **4K / UHD — 3840 × 2160** | **Up to 30 Hz** (H.265) |
| **QHD — 2560 × 1440** | **Up to 60 Hz** |
| **Full HD — 1920 × 1080** | **Up to 90 Hz** |
| **HD — 1280 × 720** | **Up to 120 Hz** |

#### 📐 16:10 — More vertical space

| Resolution | Maximum monitor refresh rate |
| --- | --- |
| **2560 × 1600** | **Up to 50 Hz** |
| **1920 × 1200** | **Up to 60 Hz** |

#### 🌄 21:9 — Ultrawide

| Resolution | Maximum monitor refresh rate |
| --- | --- |
| **3440 × 1440** | **Up to 40 Hz** (H.265) |
| **2560 × 1080** | **Up to 60 Hz** |

#### 🪟 8:9 — Half a QHD screen, or two of them stacked

| Resolution | Maximum monitor refresh rate |
| --- | --- |
| **2560 × 2880** | **30 Hz** (H.265) |
| **1280 × 1440** | **Up to 60 Hz** |

These are maximum monitor timings for LT6911UXC and LT6911D receivers. Stream FPS depends on the codec, browser and available resources. 4K requires H.265 decoding. See [video modes and LT6911C limits](https://dormancygrace.github.io/NanoKVM-OS/docs/VIDEO.html).

</details>

<details>
<summary>🔌 USB profiles and functions</summary>

Start with a KVM, network, serial console, headless server, RustDesk or keyboard and mouse preset. Choose **Disabled** to disconnect all functions.

- Combine a keyboard, relative mouse, absolute pointer, virtual disks, USB audio, NCM networking and a CDC ACM serial port within the controller’s endpoint budget.
- Mount up to four images independently or use a writable FAT32 drive for BIOS updates and logs.
- Customise USB identifiers and drive names in [USB settings](https://dormancygrace.github.io/NanoKVM-OS/docs/USB-COMPOSITION.html).

</details>

<a id="compatibility"></a>

## 🔌 Compatible devices

The stable SD image detects Cube, Lite and PCIe (SG2002) automatically. Pro Desk (AX630C) has its own eMMC installer and SD image.

| Device | HDMI receiver | ATX / Display | Notes |
| --- | --- | --- | --- |
| ✅ **NanoKVM Cube** | LT6911C, LT6911UXC or LT6911D | ATX and OLED | Alpha and serial-production board profiles. Thanks to [@gxcreator](https://github.com/dormancygrace/NanoKVM-OS/issues/2#issuecomment-5694454091) |
| ✅ **NanoKVM Lite** | LT6911C, LT6911UXC or LT6911D | No ATX. An added OLED is detected | Base profile. Thanks to [@Korenchkin](https://github.com/dormancygrace/NanoKVM-OS/issues/215) |
| ✅ **NanoKVM PCIe** | LT6911UXC or LT6911D. An LT6911C keeps its stock EDID | ATX and OLED | Board profile and receiver detection. Thanks to [@rockymtngeek](https://github.com/dormancygrace/NanoKVM-OS/issues/8#issuecomment-5825067894) |
| ✅ **NanoKVM Pro Desk** | LT6911UXC tested | ATX pending · LCD status screen | [Stable release](https://github.com/dormancygrace/NanoKVM-OS/releases/tag/v6.0.0) · [Hardware progress](PRO_STATUS.md) |

**Do not use the [SG2002 image](soc/sg2002/boards/README.md) on NanoKVM Pro or NanoKVM USB.**

<a id="install"></a>
<a id="updates"></a>

## 🚀 Get started

| Starting point | Next step |
| --- | --- |
| Pro on factory firmware | [Replace the factory system](soc/ax630c/migration.md). Full migration erases `/data`. |
| Pro on Beta 3 or earlier | [Return to slot A](soc/ax630c/slot-b.md#return-to-slot-a) before reinstalling. No in-place update from these betas. |
| Pro on a fresh SD card | [Pro SD image and instructions](soc/ax630c/sd-card.md). **Untested on hardware.** |
| Pro on 6.0.0 or later | [Update from Settings](soc/ax630c/update.md). |
| Cube, Lite or PCIe on stock firmware | Follow the [migration guide](https://dormancygrace.github.io/NanoKVM-OS/docs/STOCK-INSTALL.html) to install NanoKVM OS on the same card using the stock updater. ⚠️ **This erases all files in `/data`.** Copy them off first, or keep them with the [manual migration](https://dormancygrace.github.io/NanoKVM-OS/docs/STOCK-INSTALL.html#manual-migration) over SSH. |
| Fresh SD card for Cube, Lite or PCIe | [Download the latest SD image](https://dormancygrace.github.io/NanoKVM-OS/latest-image/), verify the checksum and [flash the card](https://dormancygrace.github.io/NanoKVM-OS/docs/INSTALL.html) (1 GB minimum). Flashing erases the card. |
| NanoKVM OS on Lite, Cube or PCIe | Open **Settings → System → Updates** and follow the [update guide](https://dormancygrace.github.io/NanoKVM-OS/docs/UPDATES.html). |

**Moving from 4.x to 5.x?** Update to **4.3.2** first, then switch from **Legacy** to **Stable**. Returning to 4.x requires reflashing the card.

## 💖 Support development

If NanoKVM OS makes your hardware more useful, consider [sponsoring Gleb Pesin on GitHub](https://github.com/sponsors/dormancygrace). Your support helps fund development time and hardware testing. One-time and monthly contributions of any amount are welcome.

### 💚 Community-funded hardware

Development is underway on a remote Pro Desk provided by [vlw](https://github.com/vlw). A dedicated unit on my workbench would let me test HDMI capture, experiment with bootloaders and practise recovery without putting someone else’s hardware at risk. Small contributions add up, so no one needs to fund a whole device.

**NanoKVM Pro Desk · Wi-Fi + PoE** — $105 of $200

![NanoKVM Pro Desk funding progress](.github/assets/pro-desk.svg)

[Make a one-time contribution](https://github.com/sponsors/dormancygrace?frequency=one-time) · [Share your Pro hardware details or volunteer to test](https://github.com/dormancygrace/NanoKVM-OS/discussions/1336)

The total counts one-time GitHub Sponsors contributions since this fundraiser opened on December 15, 2026. The goal includes shipping to Israel and possible import charges. There’s no release date yet.

### 💚 Thank you to our sponsors

- **[Pavel Borecki](https://github.com/p-bo)** funded a Sipeed NanoKVM Cube.
- **[johnwicked2023](https://github.com/johnwicked2023)** donated an XH-HK4401 and a CH9329.
- **[Lady Galadriel](https://github.com/Lady-Galadriel)** generously supported NanoKVM OS development.
- **[WiesiDeluxe](https://github.com/WiesiDeluxe)** generously contributed to the NanoKVM Pro Desk fundraiser, helping bring NanoKVM OS to new hardware.
- **[KWottrich](https://github.com/KWottrich)** generously supported NanoKVM OS development.

**[vlw](https://github.com/vlw) deserves a special thank you.** He took apart his own NanoKVM Pro Desk and worked out where he could solder the UART wires. Finding suitable points was hard enough. The pads were so tiny that soldering to them was a nightmare. He wired the console to a single-board computer and gave me VPN access to both devices, so I could watch the very first lines of boot output from miles away.

He even accepted that I might brick his Pro. Possibly more than once. 😄 His patience, skill and trust made our first successful kernel boot possible. Thank you, vlw. 💚

<a id="help-test"></a>

## 🤝 Join the community

![GitHub star goals for Homebrew and Community Scripts](.github/assets/stars.svg)

If NanoKVM OS helps you, consider giving it a star. We're working towards two submission milestones.

- **225 stars** for submitting the macOS agent to [Homebrew](https://docs.brew.sh/Package-Acceptance-Policy#notability) ourselves.
- **1,000 stars** for submitting our [Proxmox VE USB serial setup script](https://github.com/dormancygrace/NanoKVM-OS/discussions/994) to [Community Scripts via DevScripts](https://github.com/community-scripts/DevScripts/blob/main/.github/pull_request_template.md). They also require the project to be at least six months old.

**Other ways to help**

- **Test on real hardware.** [Report what works](https://github.com/dormancygrace/NanoKVM-OS/issues/new?template=hardware_compatibility.yml) on your Cube, Lite or PCIe, even if you tried just one feature. [Report bugs](https://github.com/dormancygrace/NanoKVM-OS/issues/new/choose) with steps to reproduce and remove private data from logs.
- **Share ideas and vote** in [Discussions](https://github.com/dormancygrace/NanoKVM-OS/discussions) or chat on [Discord](https://discord.gg/xzNUTF53E).
- **Contribute** [code](CONTRIBUTING.md), [documentation and screenshots](docs/README.md) via pull requests, or [translations on Weblate](https://hosted.weblate.org/engage/nanokvm-os/).

<a id="build"></a>

## 💻 Development and credits

<details>
<summary>Build from source and explore the repository</summary>

Follow the [build guide](https://dormancygrace.github.io/NanoKVM-OS/docs/BUILD.html) for prerequisites, local signing keys and image builds. To reproduce a release, check out its tag first.

The [platform build](platform/README.md) uses **Buildroot 2026.11**, **U-Boot 2026.10**, **Linux 7.4** and **OpenSSL 3.5.10 LTS**.

| Source directory | Contents |
| --- | --- |
| `server-cpp/`, `web/` | The C++ streaming and API server and the React/TypeScript interface |
| `addons/` | Packages released on their own (RustDesk, computer sensors, OCR and screen models), with their source and packaging |
| [`parts/`](parts/README.md) | What devices with different chips share: the Wi-Fi driver patches, the board service `kvm_system`, monitor profiles |
| `soc/sg2002/support/` | Native media integration and the EDID tool (MMF, `nanokvm_update_edid`) |
| `soc/sg2002/tpu/` | TPU runtime integration and the OCR and screen-crash programs |
| [`soc/ax630c/`](soc/ax630c/README.md) | NanoKVM Pro (ARM64) development builds, including U-Boot, Linux, Alpine and HDMI capture |
| `kvmapp/` | Init scripts and the AI agent's instructions |
| `firmware/` | Alpine recipes, OpenRC integration, retained SDK inputs and board support |
| `platform/`, `scripts/` | Pinned platform build, patches, packaging and image generation |
| `tests/` | Host-side tests |

</details>

<details>
<summary>🌍 Translators</summary>

Thank you to **[Pavel Borecki](https://github.com/p-bo)** for Czech, **[Alexander-Ger-Reich](https://github.com/Alexander-Ger-Reich)** for German and English UI maintenance, and **[polyzium](https://github.com/polyzium)** for Russian localization, **[Daniel Nylander](https://hosted.weblate.org/user/yeagersthlm2/)** for Swedish, and **[György Tamás Vizi](https://hosted.weblate.org/user/wise0tamas/)** for Hungarian. Thank you to everyone who translates, reviews, and improves the words on screen. See the [translation credits and contribution guide](TRANSLATING.md#translation-credits).

**[Hosted Weblate](https://hosted.weblate.org/engage/nanokvm-os/)** is our community translation platform. Thank you to the Weblate project for the tools and hosting that let people contribute directly from their browser. [Help translate NanoKVM OS](https://hosted.weblate.org/engage/nanokvm-os/).

</details>

<details>
<summary>❤️ Credits and acknowledgements</summary>

Built on the work of [Sipeed](https://github.com/sipeed/NanoKVM), [SOPHGO](https://github.com/sophgo), [Milk-V](https://github.com/milkv-duo), Alpine, Linux, Buildroot, [libwebsockets](https://github.com/warmcat/libwebsockets) and [libdatachannel](https://github.com/paullouisageneau/libdatachannel), with thanks to the contributors and hardware testers.

Special thanks to **[iPXE](https://github.com/ipxe/ipxe)** for the network bootloader and official boot images, including UEFI Secure Boot support, and to **[netboot.xyz](https://github.com/netbootxyz/netboot.xyz)** for the network boot menus, operating system installers and recovery tools that make our [Network boot feature](docs/NETBOOT.md) possible.

</details>

NanoKVM application changes retain the upstream [GPL-3.0 license](LICENSE). Other components retain their own licenses and notices. See [third-party notices](docs/THIRD-PARTY.md), [distribution status](docs/DISTRIBUTION.md) and the [corresponding-source build](platform/README.md#corresponding-source). Each release tag identifies the build recipes and pinned upstream sources. To request complete corresponding source, see the [written offer](platform/README.md#written-offer). RustDesk has its own source release.
