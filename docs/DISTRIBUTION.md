# Source and redistribution status

NanoKVM OS retains component-specific upstream licenses. The root GPL-3.0 license covers the application derivative; it does not relicense vendor firmware or every library in the SD image.

## What this repository contains

- The application, web UI, board service, packaging, OpenRC services and build recipes.
- Patches to upstream components (`platform/kernel`, `soc/sg2002/kernel`, `soc/ax630c/kernel`, `soc/ax630c/openssl-*.patch`, `platform/musl`, `soc/sg2002/musl`, `soc/ax630c/musl`, `soc/sg2002/uboot`, `soc/sg2002/fsbl`, `soc/sg2002/modules`, `soc/sg2002/native`).
- Pins of every upstream input in `platform/sources.lock` and `soc/sg2002/sources.lock`, with their hashes.
- The public APK signing key of NanoKVM OS releases (`firmware/alpine/keys`).

Upstream sources are not copied into this repository. `platform/build.sh` downloads each one from its own publisher and checks it against its pin.

## Components without a license grant

These components are published by their authors in public repositories but carry no license file. They are fetched from those repositories at build time; this repository and the source archive do not redistribute them:

| Component | Publisher | Used for |
|---|---|---|
| `cvi_mpi` (its prebuilt ISP/3A and audio objects are not built or shipped) | [SOPHGO](https://github.com/sophgo/cvi_mpi) | the media libraries in `/kvmapp/server/dl_lib` |
| `SensorSupportList` | [SOPHGO](https://github.com/sophgo/SensorSupportList) | the LT6911 HDMI receiver driver in `libkvm_mmf` |
| `cviruntime`, `cvikernel` and the model schema `cvibuilder`, the TPU runtime | [SOPHGO](https://github.com/sophgo/cviruntime), as ported to dma-buf heaps in [duo-buildroot-sdk-v2](https://github.com/leafpmpmp/duo-buildroot-sdk-v2/tree/mainline-tpu) | `nanokvm-ocr` and `nanokvm-screen` in `nanokvm-tpu` (linked statically) |
| `coda980.bin`, `monet.bin` video codec firmware | [Sipeed LicheeRV-Nano-Build](https://github.com/sipeed/LicheeRV-Nano-Build) | `/usr/share/fw_vcodec` |

The SD image contains the binaries built from them, as the Sipeed images do. The AIC8800 Wi-Fi firmware comes from the [Radxa aic8800 package](https://github.com/radxa-pkg/aic8800), the same source as the driver; Radxa's `debian/copyright` declares its `src/` tree, which includes the firmware, GPL-2.0, and the image installs that file in `/usr/share/licenses/nanokvm-firmware`.

## Corresponding source

To obtain the source for a particular release, see the [written offer and request instructions](../platform/README.md#written-offer). Maintainers can run `platform/build.sh -o <boardbuild directory> source` at the matching tag, after `soc/sg2002/llvm/build`, to export the GPL-licensed upstream inputs the LLVM build uses (Linux, U-Boot, `osdrv`, AIC8800, the Sipeed SDK paths, BusyBox, f2fs-tools, exfatprogs, Buildroot's f2fs-tools patches), upstream OpenSBI and this repository at the release commit. musl and the LLVM runtimes are permissively licensed and not included. Alpine Linux publishes the source of its packages; the installed versions are listed in `/lib/apk/db/installed` of each image and in `release/installed-packages.txt` of the build, their declared licenses in `release/installed-licenses.txt`. The license texts of the initramfs userland are in `/usr/share/licenses/nanokvm-kernel/initramfs` and in the source archive.
