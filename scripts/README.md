# NanoKVM OS build scripts

The complete SD card image is built by [the LLVM builder](../soc/sg2002/llvm/README.md)
and [platform/build.sh](../platform/README.md). They call these component builders:

| Script | Builds |
|---|---|
| build-busybox-devmem.sh | `devmem` |
| build-alpine-packages.sh | the OS packages, inside the Alpine builder tree |

The scripts only the SG2002 build uses (the SOPHGO media libraries,
`libkvm_mmf.so` and `libkvm.so`, `kvm_system`, the small core's program, the
EDID profiles, the FIP and the OpenSBI manifest, the SD card image, the
recovery FIT, the OLED images and the stock migration package) are in
[soc/sg2002/scripts](../soc/sg2002/scripts).

Run them through the build: it prepares their pinned sources and compiler.
The update format is described in [docs/UPDATES.md](../docs/UPDATES.md).
Releases use signed Alpine APKs.

## Alpine port tooling

The Alpine port keeps normal APK installation in the system root and packages
the board-specific kernel, modules, firmware, OpenRC integration and application
separately. The main entry points are:

| Script | Purpose |
|---|---|
| build-alpine-packages.sh | Build the signed NanoKVM APK repository from exported payloads. |
| build-alpine-update-bundle.sh | Package a root and normal FIT into the tested recovery bundle. |

See firmware/alpine/README.md for architecture and the physical recovery path.

## Make targets

The root Makefile delegates to the same pinned platform builder:

```sh
make platform PLATFORM_ARGS=-d       # complete image with local test keys
make release-build                  # build components and write their hashes
make package PLATFORM_ARGS='-e path/to/key.key'
```

`OUT` and `JOBS` select the output directory and build parallelism. Component
aliases (`app`, `support`, `vision`) use the prepared platform toolchain and
sources. `make web` builds `web/dist` for frontend development. Release versions
come from `firmware/alpine/release.env`, not a separate Makefile variable.

## Stock migration

`install-stock.py` downloads and verifies the stock migration package from a
GitHub release; its default is a compatibility check and `--yes` starts a
detached installation. `soc/sg2002/scripts/build-stock-installer.py` assembles the matching Sipeed
offline package from completed platform outputs. See
[stock installation](../docs/STOCK-INSTALL.md) for requirements, state
transitions, recovery and the build.
