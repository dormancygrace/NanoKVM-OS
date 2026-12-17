# SG2002

Everything here is built only for the SG2002 (one T-Head C906 core with
XTheadVector). The shared build driver and inputs are in
[platform/](../../platform/README.md) (`build.sh`, `sources.lock`,
the shared `packages.list`, the generic kernel and musl patches); `platform/build.sh`
reads this directory.

| Path | Contents |
|---|---|
| [boards/](boards/README.md) | SG2002 device trees for alpha, beta and PCIe, and the first-boot board detection |
| `build-steps.sh` | The build steps only this SoC has, sourced by `platform/build.sh`: the out-of-tree modules, U-Boot, OpenSBI, the FIP, the initramfs, the boot images, the media libraries, the TPU, the board service and the board firmware |
| `boot/` | FIT template, initramfs file list and `init`; `stock-init` is the stock Sipeed initramfs init, and `stock-init.diff` turns it into `init` |
| [buildroot/](buildroot/README.md) | Buildroot external tree: cross toolchain, host tools and initramfs utilities only |
| `cpu-profile.json` | The CPU flags and optimization levels of every component |
| `cpu/` | Generators of the C906 crypto assembly in the kernel patches, OpenSSL and the RustDesk add-on |
| `crypto/` | OpenSSL patches for the C906 and the SG2002 crypto engine, with their generators and tests |
| `debug-packages` | Extra Alpine packages of debug images |
| `fsbl/` | Patches for the Sipeed SDK's FSBL (BL2) and its board memory map; see [fsbl/README.md](fsbl/README.md) |
| `kernel/` | The kernel `config`, `config-debug.fragment`, the SoC and C906 patches (applied after `platform/kernel/`), the hot-text order `hot-text.lds` and the module exports `ksyms-keep.txt` |
| `llvm/` | The LLVM release builder: cross-compiles the platform with the C906 compiler and audits the payloads; see [llvm/README.md](llvm/README.md) |
| `modules/<name>/` | Patches for the SOPHGO media drivers (`osdrv`), AIC8800 Wi-Fi; `hwcrypto/` is the CryptoDMA driver source |
| `musl/` | The C906 `mem*` routines for musl (applied after `platform/musl/`) and its execution profile |
| `mpi/` | Media library compatibility code and the vendor ISP object list |
| `native/cvi_mpi/` | Patches for the SOPHGO media libraries (`cvi_mpi`) |
| `opensbi/` | upstream generic SG2002 configuration, M-mode DT, FDT handoff and C906 draft VS compatibility patches |
| `packages.list` | The SG2002 part of the core package payloads: the files from this directory and the outputs of the SG2002 build steps. `platform/build.sh` reads it after `platform/packages.list` |
| `rootfs/` | Root filesystem files only the SG2002 boards use, laid out as in `firmware/alpine/` and `kvmapp/` (`packages.list` installs them): board selection and the HDMI receiver probe (`compat/nkos-board-select`, `compat/S15kvmhwd`), boot payload activation and the SD card layout (`compat/nanokvm-activate-kernel`, `compat/nanokvm-firstboot-storage`, `compat/nanokvm-stage-update`, `recovery/init`), the AIC8800 Wi-Fi tools and loader (`compat/nanokvm-wifi-tx-*`, `kvmapp/system/init.d/S25wifimod`), the media modules (`openrc/nanokvm-modules`, `modprobe.d/`) and the CryptoDMA loader (`kvmapp/system/init.d/S94hwcrypto`) |
| `scripts/` | Build scripts only the SG2002 build uses: the SOPHGO media libraries (`build-mpi.sh`, `build-isp.py`, `build-mpi-bin.py`), `libkvm_mmf.so` and `libkvm.so` (`build-mmf.py`, `build-capture.py`, `build-hdmi-light.py`), `kvm_system` (`build-system.py`), the small core's program (`build-c906l-firmware.py`), the EDID profiles of the HDMI receiver, the FIP and the OpenSBI manifest, the SD card image and the recovery FIT, the OLED boot and stock images (and the web copy of the OLED font), and the Sipeed stock migration |
| `sensor/` | LT6911 HDMI receiver driver patches |
| `sources/` | BusyBox 1.36.1 source, kept for the GPL while v2.0-b4 is supported |
| `sources.lock` | The upstream inputs only the SG2002 build uses (U-Boot, OpenSBI, the Sophgo drivers, media libraries, sensors and TPU runtime, the Sipeed SDK paths), in the format of `platform/sources.lock` |
| `stock-install/` | The stock Sipeed migration package; see [docs/STOCK-INSTALL.md](../../docs/STOCK-INSTALL.md) |
| `support/` | The native capture, media and board-service code (`kvm`, `kvm_mmf`, `kvm_system`), `nanokvm_update_edid` and USB audio capture |
| [toolchain/](toolchain/thead/README.md) | C906 compiler and instruction notes |
| `tpu/` | The TPU runtime patches, the programs that run models on it and the model tools; see [tpu/README.md](tpu/README.md) |
| `uboot/` | `defconfig` and patches for U-Boot 2026.10 |
| `zlib-ng/` | zlib-ng for the C906: the hash table slides four entries at a time (deflate level 1 about 13 % faster), CRC-32 uses slicing-by-8 below 176 bytes and the small Chorba variant with a slicing-by-8 tail from 176 bytes on. Calls of 8 to 128 bytes are about 1.5 to 1.7 times as fast, and calls of 32 KiB and longer are about twice as fast. Output is unchanged |
