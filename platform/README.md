# Building NanoKVM OS

For the release and output comparison workflows see [the LLVM builder](llvm/README.md).
The Buildroot SDK remains available for local GCC comparisons.

## Local SDK build

`platform/build.sh` builds the complete NanoKVM OS SD card image from this repository with one command:
- the toolchain, the Linux kernel and all kernel modules, U-Boot, OpenSBI, `fip.bin`, the initramfs and the `boot.sd` images;
- the SOPHGO media libraries, the board service `kvm_system`, the server, the update helpers and the web UI;
- the board tools, the EDID profiles and the firmware files;
- the `nanokvm-*` APK packages, the Alpine 3.25 root file system and the SD card image.

Every upstream input is pinned in `sources.lock` and checked when it is downloaded. Two builds of the same tree give identical outputs, and CI lists the outputs that each change alters (see [Verification](#verification)). The full image and the `nanokvm-bootloader` package install the built `fip.bin` (see [opensbi/README.md](opensbi/README.md)).

| Output | Shipped in |
|---|---|
| `images/Image` (Linux `7.3.8-nanokvm-os-r10`) | every `boot.sd` |
| `images/lib/modules/7.3.8-nanokvm-os-r10/` (84 modules under `kernel/` and 21 under `extra/`, `modules.*`) | `nanokvm-kmod` |
| `images/boot/*.sd`, `*.sha256`, `kernel.release` (one per board, `NAME.dtb`, each with the 144 MiB CMA video region) | `nanokvm-kernel`, `/usr/lib/nanokvm/boot` |
| `images/dtb/*.dtb`, `images/initramfs.cpio.lz4` | inside the `boot.sd` images |
| `images/licenses/initramfs/` (Buildroot `legal-info`: `manifest.csv` and the license texts of the initramfs userland and C library) | `nanokvm-kernel`, `/usr/share/licenses/nanokvm-kernel/initramfs` |
| `images/u-boot.bin`, `images/fip.bin` | boot partition of the SD image |
| `images/opensbi/*`, `images/fip-manifest.json` | host build provenance and loader checks |
| `images/native/*.so` (2 HDMI-light libraries) | `nanokvm`, `/kvmapp/server/dl_lib` |
| `images/system/kvm_system` | `nanokvm`, `/kvmapp/kvm_system` |
| `images/server/NanoKVM-Server`, `nkos-update`, `nkos-apply-updates`, `nkos-usb-internet`, `nkos-standby` | `nanokvm`, `nanokvm-base` |
| `images/web/` | `nanokvm-web`, `/kvmapp/server/web` |
| `images/tools/` (devmem, `nanokvm_update_edid`, `nkos-board-probe`, `nkos-uvc`, `usb-audio-capture`, EDID profiles) | `nanokvm-base`, `nanokvm`, `nanokvm-firmware` |
| `images/tools/zlib-ng/` (zlib-ng as `libz.so.1`, used by NanoKVM-Server at runtime, and its license) | `nanokvm-zlib`, in place of Alpine's `zlib`; the license also in `nanokvm`, `/usr/share/licenses/nanokvm` |
| `images/tools/musl/` (musl as `ld-musl-riscv64.so.1`, with the C906 `mem*` functions, and its license) | `nanokvm-musl`, in place of Alpine's `musl` |
| `images/tools/exfatprogs/` (exfatprogs 1.4.5 and its license) | `nanokvm-exfatprogs1` |
| `fip.bin`, `fip-licenses/` | `nanokvm-bootloader`; its trigger puts `fip.bin` on the boot partition |
| `images/firmware/` (AIC8800 Wi-Fi, regulatory database, video codec) | `nanokvm-firmware` |
| `release/apk/` | the signed APK repository of the OS packages: `recipes/riscv64/` with the packages, `APKINDEX.tar.gz` and `Packages.adb`, and the public keys |
| `release/alpine-rootfs.tar.gz`, `release/installed-packages.txt`, `release/installed-licenses.txt` | the root file system, its package versions and their declared licenses |
| `release/image/SD-NanoKVM-OS-<version>.img.zip`, `SHA256SUMS` | the SD card image |
| `release/NanoKVM-OS-<tag>-offline.tar` | a signed Stable-channel offline delta with a signed minimum installed OS version |
| `release/stock-installer/nanokvm_X.Y.Z.tar.gz`, `SHA256SUMS` | stock Sipeed migration package (`stock-installer` step; included with SD image releases) |

## Release and installation versions

Use the Release workflow on `v4` for Go-based 4.x releases and on `main` for
5.x. Both branches support patch and minor releases. The first release on
the 5.x line is 5.0.0 (or 5.0.0-beta on the beta channel). For a tag build,
set the matching version in `firmware/alpine/release.env` and tag a commit on
the corresponding branch. Keep the release workflow and version selector in
sync when backporting release tooling to `v4`.

Stable and beta are shared across majors. Once stable offers 5.x, publishing
publish subsequent 4.x fixes as regular GitHub releases. A Pages-only update
below the public channel head is rejected before the build. Older maintenance
releases also keep the newer public stable OS release marked Latest on GitHub.

`firmware/alpine/release.env` supplies `NANOKVM_VERSION`, shared by the OS and
new SD images, and `NANOKVM_APK_VERSION`, its APK-comparable representation.
For example, a beta SD image is named `SD-NanoKVM-OS-v5.3.0-beta.2.img.zip`
with APK version `5.3.0_beta2`. The release workflow can select the next version
without editing this baseline. Publishing a package-only release does not
require an image or advance a separate image counter.

The builder checks `/kvmapp/version` against the requested OS release.
`/boot/image.json` and `build-manifest.json` retain the `image_version` and
`bundled_application_version` keys for compatibility; both now derive from
that release. The optional `-debug` image suffix identifies the kernel profile.
`/boot/image.json` is not owned by an APK and is not rewritten by component
updates. About shows the current OS and the original installation image;
the bundled version is shown separately only when it differs from the image.

Existing installations and published assets keep their historical identities,
including independent Image v1.x numbers and the `/boot/ver` fallback. No
reflash or metadata migration is needed. Publication recovery and Pages accept
both historical and current image filenames.

## Build

On a Linux x86-64 host (Ubuntu 26.04 in CI) with:
- the [Buildroot requirements](https://buildroot.org/downloads/manual/manual.html#requirement), plus `git` 2.27 or newer, `curl`, `openssl`, `libssl-dev`, `flex` and `bison`;
- `libatomic` for the official Node.js 26 binaries (on Ubuntu: `libatomic1`);
- OpenSSL 3.5 or newer on the host: the kernel configuration records whether the host OpenSSL supports ML-DSA (`CONFIG_OPENSSL_SUPPORTS_ML_DSA`), so an older one fails the `kernel` step's configuration check. The pins come from Ubuntu 26.04;
- for the packages, rootfs and image steps: Linux 6.7 or newer, `newuidmap` and `newgidmap` (package `uidmap`), subordinate IDs for the build user in `/etc/subuid` and `/etc/subgid` (Ubuntu adds them for every user), and a static `/usr/bin/qemu-riscv64` (package `qemu-user` on Ubuntu 26.04).

```sh
platform/build.sh -d
```

This creates a local test image signed with generated test keys. For official
release signing, supply the ECDSA key as described [below](#signing-key). The
Release workflow builds with `-u` instead: a throwaway key that the image does
not trust signs the packages and indexes, and `scripts/sign-release.sh` then
signs the repository with the release key, outside the build.

The build needs no root. The packages, rootfs and image steps run as root of a user namespace: it maps the subordinate IDs, so that the root file system gets its real owners, and starts riscv64 programs through qemu in the namespace's own `binfmt_misc`. Files in `OUTPUT/apk-builder` and `OUTPUT/rootfs` then belong to subordinate IDs; `build.sh clean` deletes them.

The first run downloads about 2 GB and needs about 25 GB of disk space. Building the toolchain takes most of the first run (20 minutes on 16 threads); the other steps take about 10 minutes. Later runs reuse the toolchain while its inputs are unchanged: the Buildroot pin, `firmware/buildroot` and the toolchain recipe in `build.sh`. If one of them changes, `build.sh` refuses the old toolchain and names the directories to delete. Steps can be run on their own, for example `platform/build.sh kernel modules hashes`. The step order is in `build.sh --help`. Use `-o DIR` for another output directory and `-j N` for the number of jobs.

npm packages and Alpine packages are downloaded during the build and checked against `web/pnpm-lock.yaml` and the signed Alpine indexes. Alpine updates its 3.25 packages with security fixes, so a later build installs their newer versions; `release/installed-packages.txt` lists the versions in the image.

The SDK treats target GCC warnings as errors, including for standalone
add-on builds. Component rebuilds require the SDK prepared from the
current toolchain inputs. The platform uses Kbuild's fatal
warning mode for Linux and its modules. The production web build also
fails on Vite warnings. Use `NANOKVM_WERROR=0` for a diagnostic build
that reports warnings. Buildroot SDK preparation and feature detection
retain their upstream warning policy. The server separately reports PGO
coverage so missing or stale sample counts remain visible.

### Debug kernel

Use a separate output directory for each kernel profile. The builder records
its profile in `OUTPUT/.kernel-profile` and rejects a different profile before
changing kernel or package artifacts, even when the environment variable was
omitted on a later invocation. Existing kernel/boot release metadata is checked
as well. Do not remove the stamp to reuse mixed artifacts.

```sh
NANOKVM_KERNEL_PROFILE=debug platform/build.sh -o /path/to/debug-output -d
```

The kernel build fills `CONFIG_CC_VERSION_TEXT` from the selected compiler before
`olddefconfig`. This descriptive banner follows Buildroot updates automatically;
the complete resulting configuration is still compared with the expected file.
Numeric compiler versions, capability probes and kernel options remain pinned.
A mismatch prints a unified diff and stops the build.

Release and debug kernels both use 16 KiB task and IRQ stacks. With
the stack tracer enabled in a debug build, tracefs `stack_max_size` and
`stack_trace` report the deepest observed task stack use. Linux 7.3.8
skips separate interrupt stacks in `kernel/trace/trace_stack.c`. Measure
IRQ stack use separately, including softirqs that run on it.

The debug kernel has a `-debug` release suffix and adds `kernel/config-debug.fragment`:
perf and the CPU counters, frame pointers, function, syscall and block I/O
tracing, kprobes, SysRq, stack usage tracking, thermal emulation,
hung-task and lockup detectors, dynamic debug,
`/proc/config.gz` and per-task accounting, every kernel export (the release
kernel exports only what its modules import), plus DWARF for `vmlinux` on the
build host (its installed modules are stripped). It costs time on every call
and interrupt, so it is not for measuring release behaviour.

Its packages and SD image need the test keys (`-d`): nothing built with the
debug kernel can reach a published repository. The image, named
`SD-NanoKVM-OS-VERSION-debug.img.zip`, adds the tools of `debug-packages` from
Alpine main and community. A kernel from the published repository replaces
the debug kernel on `apk upgrade`.

## Signing key

From v3.4.0, the packages and both indexes are signed only with ECDSA.
Release builds pass `-e path/to/nkos-release-ec-b8e89b66.key`, with the matching
`nkos-release-ec-b8e89b66.pub` next to it. The public key must already be in
`firmware/alpine/keys`. The build rejects RSA keys, encrypted keys and mismatched
pairs before building. `-k` is no longer accepted. Local builds use `-d` to
create/reuse `OUTPUT/keys/nanokvm-test-ec-*.key`; never publish these packages or
images. apk trusts each key in `/etc/apk/keys` for every repository it uses.

The v2 packages and `APKINDEX.tar.gz` use ECDSA/SHA-256 with apk-tools' historical
`RSA256` digest marker, while `Packages.adb` uses native v3 ECDSA signing. All
new core packages are checked with the EC key alone; historical RSA public keys
remain installed for old package verification and rollback. See the
[signing policy and migration](../firmware/alpine/README.md#ecdsa-only-signing-from-v340).

The package `nanokvm-keys` installs the public keys of `firmware/alpine/keys` (with `-d`, also the test keys) in `/etc/apk/keys` and owns them, so a later release can add or remove a key; on an older device it also moves the NanoKVM repository line to the v3 index. The rootfs step copies the keys into the root before it installs `nanokvm-release`, and apk takes over the identical files; the step fails if a key in `/etc/apk/keys` has no owner. Publishing a release, moving to the ECDSA key and replacing a key are described in [firmware/alpine/README.md](../firmware/alpine/README.md#signing-keys).

The root file system uses official Alpine packages (`BUILD_PROFILE="stock"`), with NanoKVM-built zlib-ng and OpenSSL runtimes. `nanokvm-openssl3` supplies OpenSSL 3.5.10 LTS with the C906 `-O3` profile and ABI3 libraries. Releases up to v2.0-b7 used a broader `c906-scalar` overlay; that overlay is not built here.

## What is here

| Path | Contents |
|---|---|
| `opensbi/` | upstream generic SG2002 configuration, M-mode DT, FDT handoff and C906 draft VS compatibility patches |
| `sources.lock` | Every upstream input: archives by SHA-256, Git trees by commit and tree id |
| `build.sh` | All build steps |
| `packages.list` | The core package payloads: each file, its mode and where it comes from |
| `kernel/` | `config` and patches for kernel.org Linux 7.3.8 |
| `modules/<name>/` | Patches for the SOPHGO media drivers (`osdrv`), AIC8800 and RTL8733BS Wi-Fi; `hwcrypto/` is the CryptoDMA driver source |
| `uboot/` | `defconfig` and patches for U-Boot 2026.10 |
| `lolcat/` | Byte I/O and terminal-output fixes for lolcat 1.5, the rainbow SSH shell's filter (original 1.4 optimization: 15 times faster on the C906) |
| `zlib-ng/` | zlib-ng for the C906: the hash table slides four entries at a time (deflate level 1 about 13 % faster), CRC-32 uses slicing-by-8 below 176 bytes and the small Chorba variant with a slicing-by-8 tail from 176 bytes on. Calls of 8 to 128 bytes are about 1.5 to 1.7 times as fast, and calls of 32 KiB and longer are about twice as fast. Output is unchanged |
| `fsbl/` | Patches for the Sipeed SDK's FSBL (BL2) and its board memory map; see [fsbl/README.md](fsbl/README.md) |
| `boot/` | FIT template, initramfs file list and `init`; `stock-init` is the stock Sipeed initramfs init, and `stock-init.diff` turns it into `init` |
| `native/cvi_mpi/` | Patches for the SOPHGO media libraries (`cvi_mpi`) |

The build also uses these parts of the repository:
- `firmware/buildroot/`: platform-only source patches and `configs/nanokvm_platform_defconfig` for the toolchain, host tools and initramfs userland;
- `firmware/boards/`: the board device trees and the board probe;
- `firmware/sensor/patches/`: NanoKVM I2C/MIPI wiring and LT6911UXC/LT6911D identification; applied before compiling MMF;
- `firmware/mpi/`: the MMF capture-size helper and compatibility headers;
- `firmware/alpine/`: the APK recipes, OpenRC services and compatibility scripts, `release.env` with the version;
- `server-cpp/`, `web/`, `support/` (including `nanokvm_update_edid/`), `kvmapp/`: the application;
- `scripts/`: the component builders that `build.sh` calls.

## U-Boot console and uEnv.txt

U-Boot boots at once; `uEnv.txt` on the boot partition can reopen the serial
console window and add kernel options. See [docs/BOOT.md](../docs/BOOT.md).

## Changing a component

Each component is an upstream tree from `sources.lock` with the patches of its directory applied in name order. To change one:

1. Run its step once, for example `build.sh kernel`.
2. Edit the prepared tree, for example `build/platform/kernel/src`. The build records the unchanged tree in `build/platform/kernel/src.git`.
3. Save the change as the next numbered patch in the component directory and run the step again:

   ```sh
   export GIT_DIR=build/platform/kernel/src.git GIT_WORK_TREE=build/platform/kernel/src
   git add -A && git diff --cached > platform/kernel/0002-my-change.patch
   unset GIT_DIR GIT_WORK_TREE
   ```
4. Keep a copy of `build/platform/images/SHA256SUMS` from before the change, run `build.sh hashes` after it, and compare: `scripts/compare-outputs.py OLD-SHA256SUMS build/platform/images/SHA256SUMS` names every output that changed. Only the outputs you meant to change should be listed; say which in the commit. The pull request gets the same comparison against main from CI.

A changed kernel also needs a new release name: update `CONFIG_LOCALVERSION` in `kernel/config` and `release` in `build.sh`. `build.sh` sets the fixed build user, host and timestamps, so that two builds of the same tree are identical.

## Verification

`build.sh hashes` writes `images/SHA256SUMS`, the hash of every output. Two builds of the same tree give the same hashes.

The Release build workflow compares component input fingerprints before restoring a cache. Pull requests build the affected components and any missing prerequisites. Their `outputs-sha256` artifact and comparison with main cover the affected components. Main follows the same selection and saves reusable components. When every component is verified, it publishes a complete reference manifest. A cold or stale cache can instead yield an `affected-outputs-sha256` manifest for that push. Add-on-only changes skip the firmware build on both paths. Manual runs and changes to the build workflow itself check the full set. An output that changes although none of its inputs did means the build is not reproducible: treat it as a bug. `opensbi/build-manifest.json` records the hash of `build.sh`, so it changes with every edit of `build.sh`.

To check that a local build reproduces a full main build, download that run's hashes and compare:

```sh
gh run download RUN-ID -n outputs-sha256 -D ci
scripts/compare-outputs.py --check ci/SHA256SUMS build/platform/images/SHA256SUMS
```

The local SDK uses GCC 16.2 / Binutils 2.47 and the component profiles in `cpu-profile.json`: kernel and modules use `-O3` without LTO and with `-mno-strict-align` (the C906 handles misaligned scalar accesses to normal RAM in hardware), OpenSSL and the TPU runtime use `-O3`, and scalar `-O2` is the userspace default. The server uses `-O2` with LTO and its recorded execution profile. The initramfs BusyBox selects `-Oz`.

On the SG2002, `riscv_hwprobe` reports fast misaligned scalar access and unsupported misaligned vector access. XTheadVector loads and stores require natural alignment for each element. Use byte elements for arbitrary packet or image addresses. The T-Head extension remains available through the vendor extension key.

The kernel uses the ISA extension list supplied by all five board DTBs.
Mount FAT volumes as `vfat` and use inotify for file notifications. The
release omits the legacy `msdos` mount type, dnotify, UTS and IPC
namespaces, `memfd_secret` and `process_vm_readv/writev`. System V IPC
remains available. The release printk buffer holds 64 KiB of text and
up to 1024 records. The debug profile doubles both limits.

Kernel, device trees and modules change with the reviewed C906 vector-context, video-clock and memory-profile updates. The AIC8800 driver includes the cfg80211 compatibility patch. U-Boot, the initramfs, FIT images, native media libraries, system service and native tools are built from the pinned inputs. The closed SOPHGO ISP/3A objects are not used: the HDMI receiver's YUV bypasses the ISP's image processing. Go uses its own compiler; the profile applies to its C/C++ interoperability code.

Audit the effective compiler commands as well as the supplied flags:

```sh
python3 scripts/audit-kbuild-profile.py build/platform/kernel/build
python3 scripts/audit-kbuild-profile.py build/platform/modules
python3 scripts/audit-kbuild-profile.py build/platform/uboot/build --kind bootloader
```

The audit checks the last effective optimization, ISA and ABI options. Kernel vDSO objects retain Kbuild's explicit portable/CFI ISA choices and are reported separately; they retain the kernel optimization level and C906 tuning. Kernel and bootloader builds do not enable floating-point or automatic vector code generation.

APK signatures depend on the signing key; the root filesystem also depends on the current official Alpine 3.25 package versions. They are listed in `release/installed-packages.txt`. Existing installations with the optional C906 overlay require the documented stock-package migration; installing a NanoKVM application update alone does not replace every Alpine package.

Identical hashes show that a build reproduces, not that it works on hardware. Boot-test new U-Boot/FIT images, media capture and encoding, and Wi-Fi on a device before publishing. A passing build does not establish compatibility with hardware variants that were not available for testing.

## Corresponding source

The image contains GPL-licensed code:
- Linux and its modules, U-Boot, the FSBL (BL2);
- BusyBox and f2fs-tools in the initramfs, and the BusyBox `devmem` applet;
- the NanoKVM application (GPL-3.0);
- Alpine packages.

`platform/build.sh source` writes `build/platform/NanoKVM-OS-<version>-source.tar.xz` after a build. Run it on a clean checkout. The archive contains:
- the GPL-licensed inputs from `sources.lock`: Buildroot, Linux, U-Boot, `osdrv`, the AIC8800 package, the Sipeed SDK paths and BusyBox, plus the BSD-licensed upstream OpenSBI source;
- the Buildroot downloads of the initramfs packages;
- this repository at the release commit, the source commit and `SHA256SUMS`.

The other inputs of `sources.lock` are not redistributed; see [docs/DISTRIBUTION.md](../docs/DISTRIBUTION.md). The release workflow does not run this optional source export. The v2.0-b7 archive (`NanoKVM-OS-v2.0-b7-platform-source.tar.xz`) covers the kernel, modules and boot images only; it also contains util-linux 2.41.5 and `B7-INITRAMFS.txt`, because that initramfs was assembled before this build existed.

`images/fip.bin` is built from source: BL2 from `fsbl/` of the Sipeed SDK at the `sipeed-sdk` commit in `sources.lock` plus `fsbl/*.patch`, with that tree's chip configuration and DDR parameter block, pinned upstream OpenSBI 1.9 as MONITOR and U-Boot as LOADER_2ND (`scripts/nanokvm-fip.py`). The FSBL's upstream, [sophgo/fsbl](https://github.com/sophgo/fsbl), is licensed under GPL-2.0; the Sipeed SDK paths in the source archive contain its source. OpenSBI source is separately pinned and included by the source step. See [the OpenSBI port and recovery procedure](opensbi/README.md).

Alpine publishes the build recipes ([aports](https://gitlab.alpinelinux.org/alpine/aports)) and source archives of its packages. The installed versions are listed in `/lib/apk/db/installed` of each image and in `release/installed-packages.txt`.

### Written offer

For each NanoKVM OS release, anyone may request a complete machine-readable copy of the corresponding source for the GPL-licensed components distributed in its image or OS packages, including the matching patches and build scripts. This offer remains valid for at least three years after the last distribution of that version. Open a [source request](https://github.com/dormancygrace/NanoKVM-OS/issues/new) and identify the release tag or package version. Electronic delivery is free. For physical delivery, the charge is limited to the cost of providing the copy.

## Compiler cache

Buildroot and the external platform steps use Buildroot's ccache-enabled SDK
wrapper. This covers C/C++ compilation for the kernel, modules, U-Boot,
OpenSBI, native code and the server. Rust compilation, linking and image packaging
are not cached by ccache. The existing complete-toolchain and download caches
remain in use.

The compiler cache defaults to `OUTPUT/ccache` with a **5 GB** size limit and
least-recently-used cleanup. It survives removal of component build trees.
For local builds, use a shared directory outside disposable task outputs:

```sh
build_root="$HOME/build/nanokvm-os"
export NANOKVM_CCACHE_DIR="$build_root/cache/ccache"
export NANOKVM_CCACHE_MAXSIZE=5G
platform/build.sh -o "$build_root/current" kernel modules
platform/build.sh -o "$build_root/current" cache-stats
```

`NANOKVM_CCACHE=0` bypasses both Buildroot and SDK compiler caching for a
comparison build. Enabling support changes the toolchain fingerprint, so the
first build needs a new toolchain; do not relabel an older toolchain cache.
No relaxed timestamp/header checks or path rewriting are enabled. Different
build paths may therefore miss the cache, retaining original debug paths.

CI restores compiler entries separately from the toolchain archive. Snapshot
keys include the runner image, toolchain identity and run. A toolchain change
starts a new cache family; local shared caches likewise use a namespace for
each toolchain fingerprint. ccache also checks source, headers and flags.
Only jobs on `main` save shared snapshots; PRs consume them. The signing job
never restores or uses a compiler cache. Each build reports cache size, hits,
misses and cleanup statistics in its job summary. The 5 GB limit applies to
each compiler cache; retained GitHub snapshots also consume repository cache
storage and are subject to GitHub's cache eviction policy.


## Buildroot scope

The platform profile builds no installed OS rootfs and includes no private addon
manager. Alpine owns system packages and optional software. BusyBox has a broad
conditional dependency list: selecting unrelated packages here can rebuild them
even when only the `busybox` target is requested. Keep this profile limited to
the actual platform dependency graph.

Recipe cleanup changes the toolchain input fingerprint. Existing output must not
be reused under a new fingerprint; the next full platform build must still
reproduce every output the change does not touch. A dependency/configuration check alone does
not test newly built boot images.

## Component optimization profiles

In the local SDK, kernel and modules use GCC `-O3` without LTO; OpenSSL and the TPU runtime use
`-O3`, the server `-O2` with its execution profile. The userspace default is scalar `-O2`. The initramfs BusyBox selects `-Oz`.
USB audio uses the small core for float Opus encoding with the
`smallcore` profile; tinyalsa and the capture helper use the `audio` profile. Handwritten vendor RVV/assembly remains available.
See [component profiles](../docs/COMPONENT-BUILD-PROFILES.md) for the profile
of each component, the reasons for it and the RustDesk build.

## HDMI-light media runtime

The standard build and `nanokvm` ship the two-library HDMI-light bundle. Open MPI components are linked into `libkvm_mmf.so`; the HDMI receiver's YUV bypasses the ISP's image processing, so no ISP/3A algorithm library is linked or shipped. `platform/build.sh native` always selects this bundle.

APK owns the old MPI library paths and removes files no longer shipped when upgrading `nanokvm`; the existing transaction hook restarts the application after the update. Do not overlay individual libraries in a running process or retain old MPI DSOs alongside the new set. Native license notices are included in the application package.


### Application package split

[The APK builder](../scripts/build-alpine-packages.sh) lists the core packages in build order. Optional add-ons are built separately. `nanokvm` owns the server, board service,
native libraries and application scripts; `nanokvm-web` owns
`/kvmapp/server/web`. The separate `nanokvm-app` compatibility APK is no longer
built. `nanokvm-release` provides its old name at the release's APK version
and depends on both runtime and web packages. This keeps older world selections
valid while APK removes the old monolith or metapackage. The split packages declare
`replaces=nanokvm-app` so APK can transfer ownership during the upgrade.
The OpenRC service is still named `nanokvm-app`.

Before 3.7.0 the kernel, modules, board firmware and bootloader packages had
a `-sg2002` suffix. All four packages now provide their old names
directly, so existing APK world entries still resolve.

An existing 4.x installation can upgrade to 5.x. Returning to 4.x requires
writing a 4.x image to the SD card. Switching from beta to stable within 5.x
continues to use the package updater.

### Tools in place of Alpine community packages

`nanokvm-exfatprogs1` supplies `mkfs.exfat` for formatting `/data` on first
boot and `fsck.exfat` for checking it. The `tools` step builds exfatprogs
from its pinned upstream release against the device's `libblkid`.
The OS installs Alpine's `i2c-tools` package for HDMI receiver detection
(`i2cdetect`). When installing from the local `release/apk/` repository,
enable Alpine v3.25 community alongside main to resolve this dependency.
The published OS index also serves the identical Alpine-signed APK, so devices
can update with only Alpine main enabled. To update the mirrored APK, change
its filename and SHA-256 together in `scripts/index-apk-repo.py`.
A compatibility package preserves the old name for explicit installs and older
rollback clients.

The browser package requires `nanokvm-web-api=4`, provided by the server
(4: independent image drives and their capability/availability metadata).
Passwords continue to be sent as typed, marked `passwordEncoding: "plain"`,
as introduced by contract version 2; CryptoJS ciphertext is not accepted.
Increment this contract version when the browser/server API becomes incompatible,
and update both recipes together. Compatible fixes may increment either package's
`pkgrel` independently. Do not pin their revisions to each other.
The backend requires `nanokvm-base>=3.0_alpha1-r1`, which contains the updated
transaction helper: web-only updates require a browser reload, not a service
restart. Backend and native-library updates still restart a running server.
The initial migration can restart it because the previous hook captures the old
combined runtime tree before the transaction.

`/kvmapp/build-manifest.json` covers only backend files;
`/kvmapp/web-build-manifest.json` covers only browser files. They list file
hashes only. The release version (`/kvmapp/version`, `VERSION` in
`/etc/nanokvm-release`) and the source commit (`SOURCE_COMMIT`) belong to
`nanokvm-release`, so `nanokvm` and `nanokvm-web` change only when their files
do. Package revisions are visible through Software, diagnostic reports,
or `apk info -v nanokvm nanokvm-web nanokvm-release`.

### Independent add-on updates

APK add-ons have their own releases and a common signed Pages repository,
separate from both stable and beta OS repositories. The APK repository workflow
discovers stable releases of the add-ons in `ADDONS` of `scripts/addon_packages.py`
(RustDesk, computer sensors and the TPU models), tagged NAME-VERSION-rN by the add-on workflows. It verifies
published checksums and package metadata, then signs the add-on v3 index in the
protected `release` environment. It retains six releases per add-on.

OS builds neither build nor pin add-ons, and add-on publication does not change
`packages.json`, the OS version or the latest SD-image link. `nanokvm-release`
depends on RustDesk, the computer sensors and the screen model by name: the
`rootfs` step installs them from the signed add-on repository, whatever their
newest published versions are, and the OS v3 indexes offer the newest of each
too. Add-ons declare capability dependencies; a version requiring a newer runtime cannot be
installed on an incompatible OS. acme.sh continues to use its
existing upstream and Alpine update mechanisms.

## Local GCC component cache

The optional SDK component builder keeps a snapshot of completed
components. Each component is reused only when its source files, upstream pins,
CPU/toolchain configuration, dependencies and recorded output hashes still
match. A web edit rebuilds the web component; a server edit rebuilds the server.
Kernel changes also invalidate the modules, native libraries and other consumers
of kernel headers. Shared build-script changes invalidate all components. Package,
root filesystem and image recipes live in `package-steps.sh`; changing them
preserves compiled components.

The first build without a snapshot compiles everything. Subsequent builds restore
finished outputs and small immutable kernel ABI exports. Pinned kernel sources
and working headers are recreated only when a consumer must be rebuilt; Linux
is not recompiled for that preparation. Only
main writes shared snapshots; pull requests can read them. Keys, signed assets,
root file systems and the Node SDK are outside this cache. The compiler cache
continues to speed components that do require rebuilding.

Packages, their release metadata and signatures, and the
root-file-system/image installation checks still run for every release.
The ordinary platform/build.sh step commands remain available for a full build.
Before cache lookup, input coverage is checked against Bash-parsed step/helper
bodies and their upstream references. Undeclared repository paths or pins fail
the build. Every rebuilt component and preparation step also runs under
`strace` (required on local build hosts, installed by CI): actual repository
reads by child scripts and compilers must be covered before a cache stamp is
accepted. Python bytecode reads are checked against their source files.
Compiler flags and the normalized kernel/patch options participate in the
fingerprint; cache settings and release metadata do not.
Unknown restored image files are pruned and newly undeclared outputs are rejected.

Component logs list BUILD and REUSE decisions; --verify checks that every
selected component can be reused without compiling it.
On a partial snapshot hit, `--plan` checks the input and output hashes and
lists components that may need rebuilding. When only the web UI needs work,
the output-hash job fetches the pinned Node and pnpm tools with `fetch-web`.
It restores the pnpm store separately, keyed by both tool pins and
`web/pnpm-lock.yaml`. A successful main build with a rebuilt web UI can save
the populated store for subsequent builds.
