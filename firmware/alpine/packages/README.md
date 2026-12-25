# NanoKVM APK packages

These recipes are intentionally small. They package board specific files
already produced by the NanoKVM build into normal Alpine APKs; Alpine's own
`main` repository continues to provide the ordinary userspace (`community` is
listed too, see [the repository list](../README.md)).

The recipes consume one prepared source archive per package. The helper
`scripts/build-alpine-packages.sh` creates those archives from a payload tree
and invokes `abuild` in dependency order.

## Payload layout

Set `PAYLOAD_ROOT` to a directory containing these subdirectories:

```
keys/                    etc/apk/keys/*.pub (default: firmware/alpine/keys)
base/                    files installed below /
kernel/           FIT, DTB and kernel payload below /usr/lib/nanokvm/boot
kmod/             lib/modules/<kernel-release>/
firmware/         lib/firmware/ and optional usr/share/ data
app/                      kvmapp/ and application files below /
zlib/                     usr/lib/libz.so.1 (zlib-ng) and its license
openssl/                  OpenSSL command, ABI3 libraries, engines, legacy provider and configuration
release/                  etc/nanokvm-release, kvmapp/version and build profile metadata
```

The helper also accepts `PAYLOAD_ROOT/stock/...`. Files containing device
identity, private keys, `/data`, or user settings must not be put in these
payloads; `nanokvm-keys` refuses anything but public keys in `/etc/apk/keys`.
`nanokvm-base` depends on `nanokvm-keys`, which owns the repository keys (see
[signing keys](../README.md#signing-keys)).

## Package versions

Most packages carry the OS release in which their content last changed. The content is the payload tree (paths, modes, links and file
contents), the recipe directory and the signing-policy identifier.
`scripts/package-versions.py` compares their combined fingerprint with
`packages.json` from the previous release. The ECDSA transition in v3.4.0
changes that identifier once, rebuilding every core package:

- an unchanged package keeps its published version, and the release reuses its
  published file instead of rebuilding it;
- most changed packages get the release's APK version;
- `nanokvm-release` always changes, since it carries the release version;
- `nanokvm-kernel` and `nanokvm-kmod` share the upstream Linux version and
  revision. A change to either rebuilds the pair;
- `nanokvm-openssl3` and `nanokvm-exfatprogs1` use the upstream OpenSSL and
  exfatprogs versions. When the upstream version, recipe and payload match
  either published channel, both channels reuse the same signed APK. The
  kernel and modules must match together. Kernel, modules, OpenSSL, exfatprogs
  and musl use the numeric revision in their recipes. Start a new upstream
  version at r0 and increment the revision for changed builds of that version.
  Both channels reuse the same signed file when the revision and content match.

The stable metapackage pins the kernel, modules, OpenSSL and exfatprogs to the
exact tested revisions. This also moves devices from the old OS-derived
revisions to the short sequence in 5.0.1.
The beta metapackage requires the exact versions and revisions of those
components from its build manifest. An ordinary APK upgrade to that beta
selects its tested build even if a newer revision is installed from stable.
The independent add-ons and Alpine dependencies keep their own policies. It provides the old `nanokvm-app` name at its own version, so existing
world selections do not require a separate compatibility package. A device may
therefore show `nanokvm-web` 3.3.0 next to `nanokvm-release` 3.5.0. The packages
step reads the previous repository from `NANOKVM_PREVIOUS`, a URL or a
directory with `packages.json`; without it every package is built. It writes `packages.json` next to the indexes.

The 4.3.2 updater migrates explicit selections of the old OpenSSL, exfatprogs
and i2c-tools packages before upgrading to 5.x. The release depends on
`nanokvm-openssl3`, `nanokvm-exfatprogs1` and Alpine's `i2c-tools` directly.

## Bootloader

`nanokvm-bootloader` carries `fip.bin` (Sophgo FSBL, OpenSBI, U-Boot)
and the licenses of its parts. Its trigger puts the file on the boot partition
without ever leaving it with a partly written `fip.bin`; see
[docs/BOOT.md](../../../docs/BOOT.md#updating-fipbin). A device opts out with
`/etc/nkos/bootloader-update.disabled`.

## zlib-ng in place of Alpine's zlib

`nanokvm-tpu` installs `nanokvm-ocr` and `nanokvm-screen`, the programs
that run models on the TPU, linked statically with Sophgo's runtime (the `tpu`
step, `soc/sg2002/tpu/README.md`). It provides `nanokvm-tpu-abi=1`, which the model
add-ons depend on; the release depends on it, so an update installs it.

`nanokvm-zlib` installs zlib-ng in zlib-compatible mode as `libz.so.1`, which
apk, curl, OpenSSH, kmod and eudev load. Built for the C906 (see
`docs/COMPONENT-BUILD-PROFILES.md`), it inflates about 36% faster than Alpine's
zlib 1.3.2 on the device (measured with zlib-ng 2.3.3), and with the pinned
develop commit `apk verify` of Alpine's python3 package takes 16% less time. The package provides `zlib` and `so:libz.so.1` and replaces `zlib`, so
installing it, or upgrading to a `nanokvm-release` that depends on it, removes
Alpine's `zlib` in the same transaction. `zlib-dev` asks for an exact `zlib`
version and cannot be installed next to it.

The build pins a zlib-ng develop commit (see `platform/sources.lock`): no
zlib-ng release yet exports the zlib 1.3.2 API (`*_z` functions,
`deflateUsed`) that Alpine's zlib 1.3.2 offers. `platform/build.sh` compares
the dynamic symbols of the built library with `nanokvm-zlib/zlib-1.3.2.symbols`
(taken from Alpine's `libz.so.1.3.2`) and fails if any is missing. Move the pin
to the first release that has this API, and refresh the symbol list when
Alpine moves to a newer zlib.

## musl in place of Alpine's musl

`nanokvm-musl` installs musl, the C library and dynamic linker of every
dynamically linked program, as `/lib/ld-musl-riscv64.so.1` with the
`/lib/libc.musl-riscv64.so.1` link. It is the release Alpine 3.25 ships
(`platform/sources.lock`) with Alpine's patches (`platform/musl/0001`-`0006`,
from aports `main/musl`), built as Alpine builds it: rv64gc and musl's own
`-O2` profile. `soc/sg2002/musl/0010` adds `memcpy`, `memmove` and `memset` in
assembly and a word-wise `memcmp`; they use the C906's misaligned scalar
accesses, as the kernel's copies do (`soc/sg2002/kernel` 0045, 0052).

| Function, C906 | Alpine's musl | nanokvm-musl |
|---|---|---|
| `memcpy`, 16 / 200 / 4096 bytes, different alignment | 63 / 359 / 6088 ns | 33 / 148 / 2142 ns |
| `memcpy`, 4096 bytes, same alignment | 2895 ns | 1613 ns |
| `memmove`, 1024 bytes, overlapping | 6556 ns | 558 ns |
| `memset`, 31 / 1024 bytes | 77 / 273 ns | 44 / 240 ns |
| `memcmp`, 200 bytes, equal | 1446 ns | 215 ns |

This is the library of the SG2002. The NanoKVM Pro has the same musl with
Alpine's patches as `/lib/ld-musl-aarch64.so.1`, with string functions of its
own ([soc/ax630c/musl](../../../soc/ax630c/musl/README.md)); its version follows
the OS release.

curl spends 9% less CPU time on an HTTPS download (1120 ms against 1020 ms for
32 MB over loopback). musl's libc-test gives the same 13 known failures with
either library, and a test of every alignment, length up to 300 bytes and
overlap distance, with the buffers next to inaccessible pages, finds no
difference from bytewise copies.

Platform contract: these functions must not be used on strongly ordered
(uncached) mappings, where the C906 traps misaligned accesses. Device registers
are accessed with volatile loads and stores of their own size. On the device
only NanoKVM-Server maps device memory; its uncached mappings are register
windows, and no `memcpy`, `memmove` or `memset` of the C library goes through
them.

The package version follows musl in `platform/sources.lock`. The first NanoKVM
build of 1.2.6 is `nanokvm-musl-1.2.6-r0`. Increment the recipe's `pkgrel`
for each changed build of that musl version across both release channels.
Start at `r0` again for a new upstream version.

The package provides `musl=1.2.6-r7` and `so:libc.musl-riscv64.so.1` and replaces
`musl`, so installing it, or upgrading to a `nanokvm-release` that depends on
it, removes Alpine's `musl` in the same transaction. `musl-utils` and
`musl-fts` depend on the library name and stay. Alpine's matching `musl-dev`
can stay installed because its exact dependency is satisfied. `platform/build.sh` checks
that the library defines every dynamic symbol of Alpine's
(`nanokvm-musl/musl-1.2.6.symbols`, identical in Alpine's `1.2.6-r3` and `1.2.6-r7`).

The runtime carries the libc patches from
[Alpine 3.25's musl 1.2.6-r7](https://gitlab.alpinelinux.org/alpine/aports/-/blob/v3.25.0/main/musl/APKBUILD).
The provided revision matches Alpine 3.25's `musl-dev`. Alpine's
musl security fixes arrive in updates to `nanokvm-musl`. Backport new libc
patches in `platform/musl`, and keep the provided version aligned with the
image's Alpine branch. When updating to a new musl release, update
`platform/sources.lock`, replace the patches and refresh the symbol list.

## OpenSSL runtime

`nanokvm-openssl3` replaces Alpine's `openssl`, `libssl3` and `libcrypto3`
with OpenSSL 3.5.10 LTS from `platform/sources.lock` and the NanoKVM C906 patches.
It provides their package names and ABI3 SONAMEs, so curl, OpenSSH and apk
continue to use their existing linkage. As with `nanokvm-zlib`, the release depends on the named
NanoKVM package at its exact tested version and revision.
Alpine development, static and FIPS packages require an exact upstream package
version and are not supplied by this runtime package.

`soc/sg2002/llvm/tls` applies the patches under `soc/sg2002/crypto/openssl-c906/` and builds with Clang at
`-Os` (`llvm_openssl_optimization`). The profile enables the T-Head vector extension for the explicit vector routines and
disables compiler auto-vectorization. The runtime includes the legacy provider and records the build
flags, LLVM version, upstream checksum and applied patch digests under `/usr/share/nanokvm/openssl/`.
The build logs the SHA-256 of the host Clang executable and saves it in
`$NK_OUT/toolchain.sha256`. Host paths and compiler binary hashes can differ
between builders even when the installed runtime is identical.

The pin follows the OpenSSL 3.5 LTS branch, supported upstream through
8 April 2030. The provided package revision `r100` only outranks
Alpine revisions of the same upstream version. Provider priority does not pin
a newer versioned alias. The exact `nanokvm-openssl3` dependency in
`nanokvm-release` keeps the selected runtime installed across upgrades. Requests requiring a newer library version fail
until NanoKVM publishes a compatible runtime. Do not raise the provided version
without updating the source.

NanoKVM maintainers own OpenSSL security updates for this runtime. They must
review upstream 3.5 LTS security/patch releases, update the source checksum and
provided upstream versions together, rerun compatibility and correctness tests,
and publish a signed OS/package update. An Alpine security update alone does
not update `nanokvm-openssl3`. The upstream monitor
reports patch releases only within 3.5.x and requests review before changing
the qualified pin and package aliases.

Older installations may list `nanokvm-openssl` in APK world. This name now
installs an empty compatibility package depending on `nanokvm-openssl3`.
Fresh installations require the new package directly. Switching back to an
older stable repository restores the runtime shipped by that release, including
Alpine's OpenSSL on releases predating the NanoKVM runtime.

## Sophgo `devmem` dependency

Sophgo `libsys.so` invokes `devmem ADDRESS 32 VALUE` during `CVI_SYS_Init`.
Alpine's BusyBox and busybox-extras do not supply this applet, so the `tools`
step of `platform/build.sh` builds a single-applet BusyBox executable with
`scripts/build-busybox-devmem.sh`.

The build pins upstream BusyBox 1.38.0 (labelled unstable by upstream) and its
source checksum, enables only
the `devmem` applet, and compiles it with `-O2` for RV64GC/musl. The base APK
owns `/usr/sbin/devmem` and carries the BusyBox GPL-2.0 license. It does not
replace Alpine's `/bin/busybox`. The missing command is a confirmed dependency;
restoring it alone does not establish the cause of a particular VI failure.

## Local build

On an Alpine riscv64 or x86_64 builder with `abuild` configured:

```sh
PAYLOAD_ROOT=/path/to/payloads \
  REPODEST=/path/to/repo \
  PACKAGER_PRIVKEY=/path/to/release.key \
  PACKAGER_PUBKEY=/path/to/release.pub \
  ./scripts/build-alpine-packages.sh stock
```

`platform/build.sh payloads` produces `stock` payloads, the only profile the
package builder accepts. Mismatched release metadata is rejected.

The APK repository URL is `REPODEST/stock/recipes`; package files and the
signed index are below its `riscv64` architecture directory. The script does not install
packages, modify a device, or contact the NanoKVM.

The helper copies each recipe to a temporary build directory and runs
`abuild checksum` there before `abuild -r`. This keeps checksums out of the
working tree while retaining normal APKBUILD checksum verification. The final
repository check requires a valid `APKINDEX.tar.gz` and one APK per recipe;
package and index signing use the validated ECDSA key and SHA-256. The v2
archive marker remains `RSA256` because apk-tools uses it to select SHA-256;
the actual algorithm is ECDSA, determined by the EC key. New files are verified
with the EC public key alone. See the [signing policy](../README.md#signing-keys).

The kernel APK stages all board FITs and their hashes below
`/usr/lib/nanokvm/boot` and has an exact dependency on the matching module APK.
On a running OpenRC system its trigger validates the detected board profile,
payload hash and module `vermagic`, runs `depmod`, and writes the selected FIT to
`/boot/boot.sd`. It then creates `/run/reboot-required`; the running kernel is
unchanged until the operator reboots. The trigger skips image assembly, where no
OpenRC softlevel exists and the image builder selects the detection FIT directly.

This makes kernel and module revisions normal signed repository updates while
keeping them in one APK transaction. It does not update the partition table,
filesystem, FIP or bootloader. Those changes continue to use a complete image or
the recovery installer.

The exact BusyBox source archive for the new devmem executable is available at
the checksum-pinned URL in `platform/sources.lock`; use
`scripts/build-busybox-devmem.sh` to reproduce it. `platform/build.sh source`
includes that archive when preparing a release-specific source export.
See the [written source offer](../../../platform/README.md#written-offer) for request instructions. The historical
`soc/sg2002/sources/busybox-1.36.1.tar.bz2` is retained for the devmem executable
shipped with v2.0-b4 and is not an input to new builds.

## Add-ons released on their own

An add-on has a version of its own and releases of its own, `NAME-VERSION-rN`,
apart from the OS releases. The APK repository workflow puts every such
release of the add-ons in `ADDONS` (`scripts/addon_packages.py`) into the
add-on repository on Pages (firmware/alpine/README.md), so devices install and
update an add-on without an OS release. An add-on is never built
with the OS packages: there it would get the release's version, above all of
its own later versions, and an OS release would rebuild and republish it
although it has not changed.

- RustDesk: `addons/rustdesk`, built and released by the RustDesk add-on
  workflow (`.github/workflows/rustdesk.yml`).
- ZeroTier: `firmware/alpine/packages/nanokvm-zerotier`, ZeroTier One's
  agent built from ZeroTier's release archive by
  `scripts/build-zerotier-addon.py`, and released by the ZeroTier add-on
  workflow (`.github/workflows/zerotier.yml`).
- ZeroClaw: `firmware/alpine/packages/nanokvm-zeroclaw`, built from ZeroClaw's
  release archive by `scripts/build-zeroclaw-addon.py`, and released by the
  ZeroClaw add-on workflow (`.github/workflows/zeroclaw.yml`).
- TPU models and the computer sensors' agents: a recipe `addons/NAME/addon.json`
  (version, minimum OS release, metadata, the models or the .NET program,
  files, lifecycle scripts, licenses), built by `scripts/build-addon.py` and
  released by the add-on release workflow (`.github/workflows/addon.yml`;
  Actions → Add-on release → Run workflow).

ZeroTier and ZeroClaw are built for every chip in `CHIPS`
(`scripts/addon_llvm.py`), all under one version, and each chip's package goes
to the add-on repository of that chip. `soc/<chip>/addon_tools.py` has the
compiler and its flags. The RustDesk add-on and the TPU models are the
SG2002's: the Pro has RustDesk and its models in the OS packages.

A package in `RETIRED` (`scripts/addon_packages.py`) is no longer built: an
OS package carries its files, replaces it and provides its name at its own
version, as `nanokvm-base` does for `nanokvm-ipmi`. A world entry with that
name stays satisfied, and the versioned name cannot be installed twice: an
update removes the separate package, and its files change owner, in the same
transaction. Pages keeps serving the package's last releases, for devices on a
release without the OS package's copy and for a rollback to such a release,
whose world still names it.

An add-on states the first NanoKVM OS release it works with: `"os": "3.5.0"`
in its recipe becomes the dependency `nanokvm-os>=3.5.0`, which
`nanokvm-release` provides as `nanokvm-os=VERSION` from 3.5.0 on. Raise it when
the add-on starts to use something newer of the OS. A beta has the APK version
`3.5.0_beta1`, below 3.5.0: a minimum of `3.5.0` excludes the betas of 3.5.0;
name the first beta (`3.5.0_beta1`) when the add-on already works there, and
the stable release satisfies it too. RustDesk states its needs
as capabilities of `nanokvm` instead (`nanokvm-rustdesk-bridge=2`, ...). Each
is the version of one contract between the add-on and the server (bridge 2:
input over the binary control channel, not HTTP requests): increment it in
both recipes together when the two sides stop understanding each other, so
that apk installs the add-on only next to a server it can talk to.

RustDesk, the computer sensors and the screen model (`BASE` in
`scripts/addon_packages.py`) are dependencies of `nanokvm-release`, by name
only: every device and image has them, each keeps its own version, and a new
one reaches devices with the next package update. Their pages switch them on;
nothing of them runs before. Their `nanokvm-os>=VERSION` and the dependency of
`nanokvm-release` on them form a cycle, which apk resolves in one transaction.
Raising the `"os"` of one of them ties rollback to it: a rollback to a release
below the new minimum installs an older version of the package, which Pages
keeps while it is among the newest three, and is refused without one.

The OCR models are installed on request from AI > Text recognition. Before an
install the server refuses any transaction that `apk add --simulate` shows
would upgrade, downgrade, replace or remove an installed package: apk would
meet a model's minimum OS release by upgrading the whole OS.

A new add-on goes into `ADDONS`, gets a recipe and a choice in `addon.yml`.
To release a change, raise the recipe's version and run the workflow from
main; each run of the same version gets the next revision. Publication starts
the Pages workflow to verify the package and sign the common add-on index.
It does not open a pin PR or change the OS source tree.

OS builds, signing and release storage contain only OS packages; the image
build installs the add-ons in `BASE` from the signed add-on repository.
Pages discovers add-ons from their own releases and verifies each APK against
that release's `SHA256SUMS`, then validates its metadata before signing the
index. Keep old add-on release assets available for cached indexes and rollback.
