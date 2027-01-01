# Building NanoKVM OS

The firmware is built with LLVM by [the LLVM builder](../soc/sg2002/llvm/README.md). `platform/build.sh`
fetches the pinned sources and, in the builder's `boardbuild` output, makes the APKs, the root file system, the SD
image and the stock installer.

## What the build makes

`soc/sg2002/llvm/build` builds the complete NanoKVM OS SD card image from this repository with one command:
- the C library and compiler runtimes, the Linux kernel and all kernel modules, U-Boot, OpenSBI, `fip.bin`, the initramfs and the `boot.sd` images;
- the SOPHGO media libraries, the board service `kvm_system`, the server, the update helpers and the web UI;
- the board tools, the EDID profiles and the firmware files;
- the `nanokvm-*` APK packages, the Alpine 3.25 root file system and the SD card image.

The platform archives in `sources.lock` are checked when downloaded. The LLVM bootstrap verifies its own pins. CI lists the outputs that each change alters (see [Verification](#verification)). The full image and the `nanokvm-bootloader` package install the built `fip.bin` (see [opensbi/README.md](../soc/sg2002/opensbi/README.md)).

| Output | Shipped in |
|---|---|
| `images/Image` (Linux `7.4.0-nanokvm-os-r3`) | every `boot.sd` |
| `images/lib/modules/7.4.0-nanokvm-os-r3/` (84 modules under `kernel/` and 20 under `extra/`, `modules.*`) | `nanokvm-kmod` |
| `images/boot/*.sd`, `*.sha256`, `kernel.release` (one per board, `NAME.dtb`, each with the 144 MiB CMA video region) | `nanokvm-kernel`, `/usr/lib/nanokvm/boot` |
| `images/dtb/*.dtb`, `images/initramfs.cpio.lz4` | inside the `boot.sd` images |
| `images/u-boot.bin`, `images/fip.bin` | boot partition of the SD image |
| `images/opensbi/*`, `images/fip-manifest.json` | host build provenance and loader checks |
| `images/native/*.so` (2 HDMI-light libraries) | `nanokvm`, `/kvmapp/server/dl_lib` |
| `images/system/kvm_system` | `nanokvm`, `/kvmapp/kvm_system` |
| `images/server/NanoKVM-Server`, `nkos-update`, `nkos-apply-updates`, `nkos-usb-internet`, `nkos-standby` | `nanokvm`, `nanokvm-base` |
| `images/web/` | `nanokvm-web`, `/kvmapp/server/web` |
| `images/tools/` (devmem, `nanokvm_update_edid`, `nkos-board-probe`, `nkos-uvc`, `nkos-agent`, `usb-audio-capture`, EDID profiles) | `nanokvm-base`, `nanokvm`, `nanokvm-firmware` |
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
every later major. Both branches support patch and minor releases, which follow
the newest release of the branch. The `major` kind, only on `main`, starts the
next X.0.0 (or X.0.0-beta on the beta channel). A major can also be skipped with
a tag. For a tag build,
set the matching version in `firmware/alpine/release.env` and tag a commit on
the corresponding branch. Keep the release workflow and version selector in
sync when backporting release tooling to `v4`.

Stable and beta are shared across majors. Once stable offers a new major,
publish subsequent fixes of the earlier one as regular GitHub releases. A Pages-only update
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
- the prerequisites of [the LLVM builder](../soc/sg2002/llvm/README.md#inputs-and-manual-bootstrap), plus `git` 2.27 or newer, `curl`, `openssl`, `libssl-dev`, `flex` and `bison`;
- `libatomic` for the official Node.js 26 binaries (on Ubuntu: `libatomic1`);
- OpenSSL 3.5 or newer on the host: the kernel configuration records whether the host OpenSSL supports ML-DSA (`CONFIG_OPENSSL_SUPPORTS_ML_DSA`), so an older one fails the `kernel` step's configuration check. The pins come from Ubuntu 26.04;
- for the packages, rootfs and image steps: Linux 6.7 or newer, `newuidmap` and `newgidmap` (package `uidmap`), subordinate IDs for the build user in `/etc/subuid` and `/etc/subgid` (Ubuntu adds them for every user), and a static `/usr/bin/qemu-riscv64` (package `qemu-user` on Ubuntu 26.04).

```sh
make fetch      # once: the compilers and the C906 compiler, under WORK (build/work)
make platform   # every component, the APKs and the SD image, in a new NK_OUT (build/work/os)
```

This creates a local test image signed with generated test keys (`platform/build.sh -d`).
The Release workflow uses `-u` to sign the packages and indexes with a throwaway key
that the image does not trust. A separate job signs the repository with the
[release key](#signing-key).

The build needs no root. The packages, rootfs and image steps run as root of a user namespace: it maps the subordinate IDs, so that the root file system gets its real owners, and starts riscv64 programs through qemu in the namespace's own `binfmt_misc`. Files in `OUTPUT/apk-builder` and `OUTPUT/rootfs` then belong to subordinate IDs; `build.sh clean` deletes them.

`make fetch` builds the C906 compiler once. A first build then takes about 14 minutes on 16 threads. After `make clean`, the next one builds only the [components](#components) whose inputs changed and takes the others from `WORK/components`.

npm packages and Alpine packages are downloaded during the build and checked against `web/pnpm-lock.yaml` and the signed Alpine indexes. Alpine updates its 3.25 packages with security fixes, so a later build installs their newer versions; `release/installed-packages.txt` lists the versions in the image.

Any compiler or linker warning fails the build (`soc/sg2002/llvm/check-warnings.py`), and the
production web build fails on Vite warnings. The server reports how well its execution profile fits
(`profile-fit.json`) instead of warning.

### Components

`scripts/components.py` builds a firmware from components: the kernel, the modules, the server, the web UI and so on. Each is built only if its own inputs changed; otherwise its results come from a cache, in CI (`.github/actions/components`, one Actions cache entry per component) and locally (`COMPONENT_CACHE`, which the Makefile sets). The tables are [`soc/sg2002/components.toml`](../soc/sg2002/components.toml), [`soc/ax630c/components.toml`](../soc/ax630c/components.toml) and, for what both share, [`components.toml`](components.toml).

The key of a component is a hash of what its table entry declares, and the build shows it nothing else. The repository it sees holds only the declared files, pins and shared functions, and the output directory only the results of the components it needs. A step that reads anything else fails with a missing file, so an undeclared input cannot leave an old result in the cache. A new source file, script or pin of a component goes into its entry.

| Field | Meaning |
|---|---|
| `run` or `steps` | The command (`{out}` is the output directory), or the scripts of the SoC's step directory |
| `needs` | The components whose results it uses. A change of one rebuilds this one too |
| `files` | Git path patterns of its inputs. Markdown files never count |
| `where` | Files of a pattern that count only if a line of them matches the expression: the devices of one chip |
| `lines` | Files of which only the lines matching an expression count, and are visible |
| `pins` | Entries of the `sources.lock` files it downloads and uses |
| `locked` | Entries it only reads, for example for a version |
| `env` | Environment variables that change the result |
| `env_files` | Environment variables that name a file: its content counts, and whether it is there |
| `version` | A command whose output is part of the key, for inputs no file pins, such as the current Alpine packages |
| `keep`, `drop` | Patterns of the results. `drop` leaves out some of what `keep` names; without `keep`, everything stays |
| `for` | The uses that need the results: `payloads`, `packaging`, `sdk` or `image` |
| `checked` | Fail on warnings in its log. Steps are always checked. The checks are part of the key |
| `portable` | The results do not depend on the directory of the build |
| `external` | Made outside the build: the compiler |

The functions of `build.sh` and `soc/sg2002/build-steps.sh` that a component calls are found by name and are part of its key one by one, so a change of one function rebuilds only its users. The Ubuntu release and, except for `portable` components, the paths of the checkout, the output and the compilers are part of every key.

```sh
python3 scripts/components.py soc/sg2002/components.toml keys    # with NK_OUT, LLVM_ROOT and C906_ROOT set
python3 scripts/components.py soc/sg2002/components.toml plan    # what a build would make and take from the cache
```

### Kernel configuration and the debug kernel

`soc/sg2002/kernel/config` is the configuration Clang resolves: `soc/sg2002/llvm/linux` runs `olddefconfig`
and fails on any difference, compiler banner included. A compiler update therefore updates the file.

Set `NANOKVM_KERNEL_PROFILE=debug` for every step of `soc/sg2002/llvm/build` (a new output directory) to build the debug kernel profile below.
`soc/sg2002/llvm/linux` then resolves `config` plus the fragment, checks that each fragment line survives `olddefconfig`
and saves the result as `kernel/config-debug.expected`. The debug kernel is built without the kernel PGO profile.

Release and debug kernels both use 16 KiB task and IRQ stacks. With
the stack tracer enabled in a debug build, tracefs `stack_max_size` and
`stack_trace` report the deepest observed task stack use. Linux 7.4
skips separate interrupt stacks in `kernel/trace/trace_stack.c`. Measure
IRQ stack use separately, including softirqs that run on it.

The debug kernel has a `-debug` release suffix and adds `soc/sg2002/kernel/config-debug.fragment`:
perf and the CPU counters, frame pointers, function, syscall and block I/O
tracing, kprobes, SysRq, stack usage tracking, thermal emulation,
the `tbf` and `netem` queue disciplines for emulating a narrow or lossy link with `tc`,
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
After the `-u` build, the signing job runs
`scripts/sign-release.sh -o OUTPUT -e path/to/nkos-release-ec-b8e89b66.key` with the matching
`nkos-release-ec-b8e89b66.pub` next to it. The public key must already be in
`firmware/alpine/keys`. The signer rejects RSA keys, encrypted keys and mismatched
pairs before signing. `-k` is no longer accepted. Local builds use `-d` to
create/reuse `OUTPUT/keys/nanokvm-test-ec-*.key`; never publish these packages or
images. apk trusts each key in `/etc/apk/keys` for every repository it uses.

The v2 packages and `APKINDEX.tar.gz` use ECDSA/SHA-256 with apk-tools' historical
`RSA256` digest marker, while `Packages.adb` uses native v3 ECDSA signing. All
new core packages are checked with the EC key alone; historical RSA public keys
remain installed for old package verification and rollback. See the
[signing policy and migration](../firmware/alpine/README.md#ecdsa-only-signing-from-v340).

The package `nanokvm-keys` installs the public keys of `firmware/alpine/keys` (with `-d`, also the test keys) in `/etc/apk/keys` and owns them, so a later release can add or remove a key; on an older device it also moves the NanoKVM repository line to the v3 index. The rootfs step copies the keys into the root before it installs `nanokvm-release`, and apk takes over the identical files; the step fails if a key in `/etc/apk/keys` has no owner. Publishing a release, moving to the ECDSA key and replacing a key are described in [firmware/alpine/README.md](../firmware/alpine/README.md#signing-keys).

The root file system uses official Alpine packages (`BUILD_PROFILE="stock"`), with NanoKVM-built zlib-ng and OpenSSL runtimes. `nanokvm-openssl3` supplies OpenSSL 3.5.10 LTS for the C906 (`-Os`) and ABI3 libraries. Releases up to v2.0-b7 used a broader `c906-scalar` overlay; that overlay is not built here.

## What is here

| Path | Contents |
|---|---|
| `sources.lock` | The upstream inputs every platform shares: archives by SHA-256, Git trees by commit and tree id. Those only the SG2002 uses are in [`soc/sg2002/sources.lock`](../soc/sg2002/sources.lock), in the same format |
| `components.toml`, `component.sh` | The [components](#components) every SoC shares: the web UI |
| `build.sh` | The source fetch and the image steps (`packages`, `rootfs`, `image`, `stock-installer`, `hashes`) in the LLVM builder's `boardbuild` output, and the shared step functions; the SG2002 component steps (modules, boot chain, media libraries, TPU, board service, board firmware) are in [`soc/sg2002/build-steps.sh`](../soc/sg2002/build-steps.sh), which `soc/sg2002/llvm/base` runs |
| `chip/` | The scripts that build the components of every chip but the SG2002, whose LLVM builder has them: Alpine's packages to build against, OpenSSL, zlib-ng, the server, the USB helpers, the capture library, RustDesk. Each takes the chip and reads its settings in `soc/<chip>/build.conf`. `stage-packages.sh` puts the results where the packages take them |
| `boot/` | The boot image: one template, a device tree for each board, and `compose-fit`, which puts them together on the device |
| `uboot/` | Patches for the pinned U-Boot that every chip takes |
| `build-sd-image.py` | The card image, for the chips that start from a card; `soc/<chip>/image.sh` has its arguments |
| `packages.list` | The core package payloads: each file, its mode and where it comes from. The files of one chip are in its `soc/<chip>/packages.list`; `build.sh` reads the shared one and that of the chip and refuses a payload path listed twice |
| `kernel/` | Patches for kernel.org Linux 7.4 that every platform can take: generic code, each applying to upstream Linux on its own. The build applies them first, then the SoC's patches and `config` from its own directory, such as [`soc/sg2002/kernel/`](../soc/sg2002/kernel). `required.config` has the options the shared system needs of every chip's kernel (`scripts/check-kernel-configs.py`) |
| `musl/` | Alpine's runtime patches for musl 1.2.6 and two fixes of our own; the C906 memory routines and the execution profile are in [`soc/sg2002/musl/`](../soc/sg2002/musl) |
| `lolcat/` | Byte I/O and terminal-output fixes for lolcat 1.5, the rainbow SSH shell's filter (original 1.4 optimization: 15 times faster on the C906) |

The build also uses these parts of the repository:
- `firmware/alpine/compat/nanokvm-alpine-setup`: how every device uses Alpine's own services (the system log and `/tmp` in RAM, the boot order, what stops at shutdown); the `post-install` and `post-upgrade` of each chip's `nanokvm-base` run it;
- `soc/sg2002/`: the SG2002 boot chain, out-of-tree modules, media libraries and the other SoC-only parts ([soc/sg2002/README.md](../soc/sg2002/README.md));
- `soc/sg2002/llvm/`: the LLVM builder: its steps, the compiler checks and the audit;
- `platform/llvm/`: the compilers every chip is built with: `fetch` downloads and builds them, `release` pins the LLVM release;
- `soc/sg2002/boards/`: the board device trees and the board probe;
- `soc/sg2002/sensor/patches/`: NanoKVM I2C/MIPI wiring and LT6911UXC/LT6911D identification; applied before compiling MMF;
- `soc/sg2002/mpi/`: the MMF capture-size helper and compatibility headers;
- `firmware/alpine/`: the APK recipes, OpenRC services and compatibility scripts, `release.env` with the version;
- `server-cpp/`, `web/`, `parts/`, `soc/sg2002/support/` (including `nanokvm_update_edid/`), `kvmapp/`: the application;
- `scripts/`: the component builders the build calls.

## U-Boot console and uEnv.txt

U-Boot boots at once; `uEnv.txt` on the boot partition can reopen the serial
console window and add kernel options. See [docs/BOOT.md](../docs/BOOT.md).

## Changing a component

Each component is an upstream tree from `sources.lock` with the patches of its directory applied in name order; the kernel and musl take `platform/` first, then `soc/sg2002/`. To change one:

1. Build once with the component's sources and build tree kept, in a new `NK_OUT` (the environment is in the [LLVM builder's README](../soc/sg2002/llvm/README.md)): `python3 scripts/components.py soc/sg2002/components.toml build --whole linux "$NK_OUT"`.
2. Edit the prepared tree, for example `$NK_OUT/boardbuild/kernel/src`. The build records the unchanged tree in `$NK_OUT/boardbuild/kernel/src.git`.
3. Save the change as the next numbered patch in the component directory and build again. Kernel and musl patch numbers run across both directories. A patch goes to `platform/` only if it is generic code that applies to the upstream tree on its own; otherwise it goes to `soc/sg2002/`:

   ```sh
   export GIT_DIR=$NK_OUT/boardbuild/kernel/src.git GIT_WORK_TREE=$NK_OUT/boardbuild/kernel/src
   git add -A && git diff --cached > soc/sg2002/kernel/0115-my-change.patch
   unset GIT_DIR GIT_WORK_TREE
   ```
4. Keep a copy of `$NK_OUT/boardbuild/images/SHA256SUMS` from before the change, build again in a new output after it, and compare: `scripts/compare-outputs.py OLD-SHA256SUMS NEW/boardbuild/images/SHA256SUMS` names every output that changed. Only the outputs you meant to change should be listed; say which in the commit. The pull request gets the same comparison against main from CI.

A changed kernel also needs a new release name: update `CONFIG_LOCALVERSION` in `soc/sg2002/kernel/config` and `release` in `build.sh`. `build.sh` sets the fixed build user, host and timestamps, so that two builds of the same tree are identical.

## Verification

The build writes `boardbuild/images/SHA256SUMS`, the hash of every output (`platform/build.sh hashes`).

The Release build workflow builds the components a change affects, takes the others from the cache and uploads
`outputs-sha256` for comparison with the latest successful main build in
the base branch history. Use the same source, compiler and absolute build
paths for comparisons. For example, libc++ diagnostic strings can include
the build directory. A compiler change also changes the reference hashes.
The OpenSBI manifest includes the hash of `soc/sg2002/build-steps.sh`, which builds it.

The build scripts and the workflows search with the functions of `scripts/check.sh` where a match decides whether the
build goes on. Each check says what is wrong, and a search that itself fails stops the build. A plain `grep` in a
condition takes such a failure for "not found".

To check that a local build reproduces a full main build, download that run's hashes and compare:

```sh
gh run download RUN-ID -n outputs-sha256 -D ci
scripts/compare-outputs.py --check ci/SHA256SUMS "$NK_OUT/boardbuild/images/SHA256SUMS"
```

The build uses the [pinned LLVM release](../platform/llvm/release) with upstream Clang and the C906 compiler of [nanokvm-llvm](https://github.com/dormancygrace/nanokvm-llvm) where the T-Head extensions are used. The kernel uses `-O2` with ThinLTO and `-mno-strict-align` (the C906 handles misaligned scalar accesses to normal RAM in hardware); the server `-Os` with full LTO and its recorded execution profile; OpenSSL `-Os`; the TPU runtime `-O3`; scalar `-O2` is the userspace default. [Component profiles](../docs/COMPONENT-BUILD-PROFILES.md) lists each.

On the SG2002, `riscv_hwprobe` reports fast misaligned scalar access and unsupported misaligned vector access. XTheadVector loads and stores require natural alignment for each element. Use byte elements for arbitrary packet or image addresses. The T-Head extension remains available through the vendor extension key.

The kernel uses the ISA extension list supplied by all five board DTBs.
Mount FAT volumes as `vfat` and use inotify for file notifications. The
release omits the legacy `msdos` mount type, dnotify, UTS, IPC and time
namespaces, `memfd_secret` and `process_vm_readv/writev`. System V IPC
remains available. The release printk buffer holds 64 KiB of text and
up to 1024 records. The debug profile doubles both limits.

Kernel, device trees and modules change with the reviewed C906 vector-context, video-clock and memory-profile updates. The AIC8800 driver includes the cfg80211 compatibility patch. U-Boot, the initramfs, FIT images, native media libraries, system service and native tools are built from the pinned inputs. The closed SOPHGO ISP/3A objects are not used: the HDMI receiver's YUV bypasses the ISP's image processing. Go uses its own compiler; the profile applies to its C/C++ interoperability code.

`soc/sg2002/llvm/audit` checks every program the build ran (traced with strace): no GCC, G++, `cc`, `cc1`, `collect2`, GNU `as` or GNU `ld`. Kernel and bootloader builds do not enable floating-point or automatic vector code generation.

APK signatures depend on the signing key; the root filesystem also depends on the current official Alpine 3.25 package versions. They are listed in `release/installed-packages.txt`. Existing installations with the optional C906 overlay require the documented stock-package migration; installing a NanoKVM application update alone does not replace every Alpine package.

Identical hashes show that a build reproduces, not that it works on hardware. Boot-test new U-Boot/FIT images, media capture and encoding, and Wi-Fi on a device before publishing. A passing build does not establish compatibility with hardware variants that were not available for testing.

## Corresponding source

The image contains GPL-licensed code:
- Linux and its modules, U-Boot, the FSBL (BL2);
- BusyBox and f2fs-tools in the initramfs, the BusyBox `devmem` applet and exfatprogs;
- the NanoKVM application (GPL-3.0);
- Alpine packages.

After `soc/sg2002/llvm/build`, run `platform/build.sh -o <boardbuild directory> source` from a clean checkout of the release commit (it refuses a modified tree). It downloads the sources the build took from a component cache. The command writes `NanoKVM-OS-<version>-source.tar.xz` in the boardbuild directory, reproducible for the same inputs. The archive contains:
- the GPL-licensed pinned inputs the LLVM build uses, each checked against its pin: Linux, U-Boot, `osdrv`, the AIC8800 package, the Sipeed SDK paths (FSBL), BusyBox (initramfs and `devmem`) and exfatprogs, plus the BSD-licensed upstream OpenSBI;
- f2fs-tools 1.16.0 (initramfs `fsck.f2fs` and the host `mkfs.f2fs`) and the Buildroot 2026.11 archive, whose `package/f2fs-tools` patches the build applies;
- the license texts of the initramfs userland and the FSBL, from the build;
- this repository at the release commit, with all patches and build scripts, the source commit and `SHA256SUMS`.

musl (MIT) and the LLVM runtimes compiler-rt, libc++ and libunwind (Apache-2.0 with the LLVM exception) need no source offer and are left with their publishers.

The other pinned inputs are not redistributed; see [docs/DISTRIBUTION.md](../docs/DISTRIBUTION.md). The release workflow does not run this optional source export. The v2.0-b7 archive (`NanoKVM-OS-v2.0-b7-platform-source.tar.xz`) covers the kernel, modules and boot images only; it also contains util-linux 2.41.5 and `B7-INITRAMFS.txt`, because that initramfs was assembled before this build existed.

`images/fip.bin` is built from source: BL2 from `fsbl/` of the Sipeed SDK at the `sipeed-sdk` commit in `soc/sg2002/sources.lock` plus `fsbl/*.patch`, with that tree's chip configuration and DDR parameter block, pinned upstream OpenSBI 1.10 as MONITOR and U-Boot as LOADER_2ND (`soc/sg2002/scripts/nanokvm-fip.py`). The FSBL's upstream, [sophgo/fsbl](https://github.com/sophgo/fsbl), is licensed under GPL-2.0; the Sipeed SDK paths in the source archive contain its source. OpenSBI source is separately pinned and included by the source step. See [the OpenSBI port and recovery procedure](../soc/sg2002/opensbi/README.md).

Alpine publishes the build recipes ([aports](https://gitlab.alpinelinux.org/alpine/aports)) and source archives of its packages. The installed versions are listed in `/lib/apk/db/installed` of each image and in `release/installed-packages.txt`.

### Written offer

For each NanoKVM OS release, anyone may request a complete machine-readable copy of the corresponding source for the GPL-licensed components distributed in its image or OS packages, including the matching patches and build scripts. This offer remains valid for at least three years after the last distribution of that version. Open a [source request](https://github.com/dormancygrace/NanoKVM-OS/issues/new) and identify the release tag or package version. Electronic delivery is free. For physical delivery, the charge is limited to the cost of providing the copy.

## Buildroot

Buildroot is a source input only: the LLVM steps take musl's compatibility headers and the f2fs-tools patches from
its pinned archive (`soc/sg2002/llvm/compat`, `f2fs`, `hostfs`). It builds nothing.

## Component optimization profiles

USB audio uses the small core for float Opus encoding with the `smallcore` profile; tinyalsa and the capture helper
use the `audio` profile. Handwritten vendor RVV/assembly remains available. See
[component profiles](../docs/COMPONENT-BUILD-PROFILES.md) for the profile of each component, the reasons for it and
the RustDesk build.

## HDMI-light media runtime

The standard build and `nanokvm` ship the two-library HDMI-light bundle. Open MPI components are linked into `libkvm_mmf.so`; the HDMI receiver's YUV bypasses the ISP's image processing, so no ISP/3A algorithm library is linked or shipped. The native step always selects this bundle.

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
The OS installs Alpine's `i2c-tools` package for I2C diagnostics
(`nanokvm-dev-archive` lists the buses with `i2cdetect`). When installing from the local `release/apk/` repository,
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
