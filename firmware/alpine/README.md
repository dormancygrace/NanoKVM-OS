# NanoKVM Alpine base

This directory contains the first direct Alpine port for NanoKVM. The port uses
the official Alpine 3.25 riscv64 userspace and NanoKVM's SG2002 kernel, DTB and
kernel modules.

## Scope

The first milestone deliberately keeps the current application paths and board
scripts:

- Alpine packages own the normal Linux userspace and install into `/`;
- the matched NanoKVM kernel and modules provide SG2002 board support;
- `/kvmapp` carries the current server, web UI and native vendor libraries;
- `/data` remains exFAT;
- partition 2 remains F2FS;
- OpenRC wrappers call the existing board scripts in a visible order.

There is no A/B partition scheme and no automatic rollback timer. Development
FITs can be loaded manually from U-Boot. The installed migration uses a one-shot
recovery FIT, then replaces itself with the normal Alpine FIT.

## Manual recovery FIT

Build the one-shot recovery FIT with the SHA256 values of the two files placed
on the exFAT update partition:

```sh
./soc/sg2002/scripts/build-alpine-recovery-fit.py \\
  --rootfs-sha256 <alpine-rootfs.tar.gz-sha256> \\
  --boot-sha256 <boot-alpine.sd-sha256>
```

The resulting `work/alpine/recovery/boot-alpine-recovery.sd` validates the
p2 start and size plus the p3 start, formats only p2 as F2FS, installs the
verified Alpine root and atomically replaces p1's `boot.sd`. p3 is read-only
while payloads are verified. Before formatting, recovery briefly mounts p3
read-write and stores a fresh archive of the old `/etc/kvm`; after extraction it
restores those settings with their ownership and modes onto F2FS. p3 is then
mounted read-write at `/data` with `nosuid`, `nodev` and `noexec`. It has no
rollback or A/B state.
The complete path, including the following normal reboot, has been tested on
a device.


Build all update payloads from a prepared Alpine root in one command:

```sh
ROOTFS=/path/to/alpine-root \
BOOT_FIT=/path/to/boot-alpine.sd \
OUTPUT=work/alpine/update \
  ./scripts/build-alpine-update-bundle.sh
```

For a root archive captured with numeric owners from a running device, use
`ROOTFS_ARCHIVE=/path/to/alpine-rootfs.tar.gz` instead of `ROOTFS`.

The builder excludes the contents of `/boot`, `/data` and volatile virtual
filesystems, validates the Alpine and NanoKVM entry points, builds the recovery
FIT with the resulting hashes and verifies the final `SHA256SUMS`. It rejects a
decompressed tar stream above 650 MiB to keep headroom on the 768 MiB F2FS
partition. `nanokvm-stage-update` verifies a complete bundle and free space
before publishing it below `/data/nanokvm-update`; `--activate` installs the
matching recovery FIT but leaves reboot explicit.

- **Checks before activating.** `--activate` first checks what recovery needs: `/boot` is p1 (vfat), the data directory is p3 (exFAT), and p2/p3 start and size are the ones recovery expects.
- **The way back.** It keeps the running image as `/boot/boot.before-recovery`, with its SHA-256 and, in `.for`, the SHA-256 of each recovery FIT activated over it. A copy is used only while `boot.sd` is one of them, so one left by a recovery whose cleanup was cut short is replaced by the image it installed. A recovery that stops before it formats p2 puts that image back and restarts. One that stops later stays at the console, since the old root is gone by then.
- **Power loss.** Recovery records the preserved settings and the root password on `/data` before formatting, so a run after a power cut resumes with them. A successful run removes both records.

`nanokvm-kernel` owns the board FITs and metadata below
`/usr/lib/nanokvm/boot` and depends on the matching module package. Its APK
trigger activates the selected board image in `/boot/boot.sd` and requests a
reboot. This native package path preserves rootfs and settings. The recovery
bundle described above is a separate full-system reinstallation path.

## Repository policy

The default profile is `stock`. Ordinary userspace packages, including BusyBox,
coreutils and LZ4, come from official Alpine repositories. APK installs the
Zstandard shared library when other packages require it. The OpenSSL runtime
is built with the NanoKVM C906 patches.
NanoKVM still supplies its SG2002 kernel, drivers, board firmware and application.

The target repository list is:

1. the signed NanoKVM repository on GitHub Pages, read through its v3 index
   (`https://dormancygrace.github.io/NanoKVM-OS/stable/alpine/v3.25/riscv64/Packages.adb`; see [signing keys](#signing-keys));
2. Alpine v3.25 `main`;
3. Alpine v3.25 `community`, right after `main` and from the same mirror.

A device updated from a release without the `community` line gets it from
`nanokvm-base` (its post-upgrade script). A list that already has a
`community` line of the same Alpine branch, from any mirror, stays as it is,
and so does a list without an Alpine `main` line (a custom setup). The
server adds the line again if it was removed, when it installs Tailscale or
NetBird or a missing package of the network services.

The OpenVPN 2 client (`openvpn`, from `main`) and the network services LLDP,
SNMP and UPS (`lldpd` and `nut` from `community`, `net-snmp` from `main`) are
installed with the system and kept installed; their services are off until
switched on in the settings. They are not dependencies of `nanokvm-release`:
apk resolves an update with the repository list it has before the update, and
a device without the `community` line could not install such a release. The
image selects them next to `nanokvm-release`; a device updated from a release
without them gets them from the server shortly after its first start (see
[updates](../../docs/UPDATES.md#component-versions-and-support)). Tailscale
and NetBird come from `community` and are optional: they are installed on
request. ZeroTier, which Alpine does not package, is the optional
`nanokvm-zerotier` add-on of the NanoKVM repository, also installed on
request.

The NanoKVM repository is a rolling package channel within the selected
stable Alpine branch. New signed revisions become available through ordinary
`apk update` and `apk upgrade`. First-party entries in `/etc/apk/world` normally use unversioned package
names so a newer signed revision can be selected. Exact version constraints are
reserved for an explicit operator hold or a reproducibility test.

Kernel, matching modules and board FITs use the same APK update path. The kernel
trigger activates the board-specific FIT and records that a reboot is required.
The bootloader (`fip.bin`) is updated by the `nanokvm-bootloader` package,
which keeps `/boot/fip.prev` for recovery ([docs/UPDATES.md](../../docs/UPDATES.md));
partition layout and filesystem changes need a full recovery image. Moving to another Alpine stable branch is an explicit system
upgrade rather than an incidental package update.

## Signing keys

apk trusts every public key in `/etc/apk/keys` for every repository; it does
not tie a key to a repository. The NanoKVM release keys are in `keys/`:

| Key | Type | Signs |
|---|---|---|
| `dgrace-6aaddbb6.rsa.pub` | RSA 4096 | Verification of historical packages and indexes only |
| `nkos-release-ec-b8e89b66.pub` | ECDSA P-256 | All new core packages, `APKINDEX.tar.gz` and `Packages.adb` from v3.4.0 |

The package `nanokvm-keys` installs them in `/etc/apk/keys` and owns them, as
`alpine-keys` does for Alpine's keys; `nanokvm-base` depends on it. Because a
package owns the files, a release can add a key, and a key removed from `keys/`
is removed from devices when they update. A key copied by hand stays.

The image build must trust the keys before it can install from the repository,
so the rootfs step copies `keys/` into the root first. When apk then installs
`nanokvm-keys`, it takes over these identical files: `/etc/apk` is not a
protected path, so there is neither a conflict nor an `.apk-new`. Devices
installed before `nanokvm-keys` have the RSA key as a file without an owner;
their update takes it over the same way. (Tested with apk-tools 3.0.8 in a
scratch root on the device.)

### Two indexes

The repository has two indexes of the same abuild packages in `riscv64/`:

- `APKINDEX.tar.gz`, the v2 index, contains the core abuild packages.
- `Packages.adb`, the apk-tools v3 index, the same core packages on Pages.

Add-ons have a repository of their own (below). Pages makes the v3 index anew
and adds, of each add-on `nanokvm-release` depends on (`BASE` in
`scripts/addon_packages.py`), the newest version the channel's OS packages
satisfy; the v2 index has core packages only.

From v3.4.0 both indexes and every newly built core APK are signed only with
ECDSA. APK v2 retains the historical `.SIGN.RSA256.<public-key-name>` marker:
in apk-tools this selects SHA-256; OpenSSL selects ECDSA from the EC public key.
It is **not an RSA signature**. The build rejects non-EC or mismatched signing
keys and verifies new files using the EC public key alone. The integration test
also verifies the signatures directly with OpenSSL, rejects tampered files and
checks upgrades through both index formats. Keeping abuild preserves its
package metadata, dependencies, install scripts and triggers.

Releases up to 3.2 were published on `nkos.pesin.pro`; images from 2.5 on read
`https://nkos.pesin.pro/repos/nanokvm/riscv64/Packages.adb`. From 3.3 on the
repository is on GitHub Pages, at `https://dormancygrace.github.io/NanoKVM-OS/alpine/v3.24/riscv64/Packages.adb`. After `nanokvm-keys` is installed
or upgraded, its script moves either earlier official line there, once the keys
are in place; Alpine's lines and any other line stay as they are. 3.3 is also
published on `nkos.pesin.pro`, so that devices still reading it find the
release that moves them.

apk also checks a downloaded package against the hash in its trusted index.
Independent add-ons may be unsigned; their checked bytes are authenticated by
the ECDSA-signed v3 index of the add-on repository. They do not require an OS
release.

### The add-on repository

Add-ons are in a repository of their own, one for both channels:
`https://dormancygrace.github.io/NanoKVM-OS/addons/v3.24/riscv64/Packages.adb`.
Devices read it from `/etc/apk/repositories.d/nanokvm-addons.list`, a file of
`nanokvm-base` (from 3.5.0), so the update channel, which rewrites the OS line
of `/etc/apk/repositories`, leaves it alone. It holds the newest three releases
of each add-on in `ADDONS` (`scripts/addon_packages.py`) and only a v3 index.
An add-on states the first OS release it works with as `nanokvm-os>=VERSION`
(firmware/alpine/packages/README.md).

`nanokvm-release` depends on RustDesk, the computer sensors and the screen
model (`BASE`) by name, so the image and every device have them, off until
switched on; they keep their own versions and releases. The image build reads
the add-on repository next to its own packages, and devices resolve them from
it. Devices below 3.5.0 have no add-on line: the OS folders hold the
retained versions of the three too, and their v3 indexes offer the newest
one that the channel's OS release satisfies (its `nanokvm-os` minimum and
the server capabilities it needs), so that such a device can update;
other add-ons reach it after that update.

### Publishing a release

Release reviewed changes from main, with device checks appropriate to the
changes before publication:

- **Patch release** (v3.4.1): fixes, whenever needed. In GitHub, Actions →
  Release → Run workflow, kind `patch` and **Use workflow from: main**. Its notes list
  the merged pull requests, and it is published as soon as the sign job is approved.
- **Minor release** (v3.5.0): new features, about once a month. Kind `minor`;
  it stays a draft until its notes are written and it is published.
- **A patch of the current line from a branch**, when main already holds
  changes that should not ship yet: create `release/X.Y` from the newest
  `vX.Y.Z` tag (`git push origin vX.Y.Z:refs/heads/release/X.Y`), merge the
  fix into main and cherry-pick it there, and run a patch release with
  `release/X.Y` selected in **Use workflow from**. Devices follow one
  repository, the newest release, so this
  works only while X.Y is the newest line; the workflow refuses it otherwise.
  It also needs a tag that contains this release workflow (from the first
  release made with it on), since older trees ignore the computed version.

#### Stable and beta channels

Release 4.x from `v4` and 5.x from `main`. Select `stable` for a
production release. On `v4` it updates Legacy. On `main` it updates
Stable. Select `beta` on `main` for a 5.x prerelease.

The OS indexes on Pages have the following prefixes. Append
`v3.24/riscv64/Packages.adb` for existing Alpine 3.24 installations or
`v3.25/riscv64/Packages.adb` for Alpine 3.25 installations on Stable and
Testing. The add-on feed is shared.

| Path | Devices | Release offered |
| --- | --- | --- |
| `alpine/`, `beta/alpine/` | Devices using the original channel URLs | Up to and including the 4.3.2 bridge |
| `legacy/alpine/` | Devices staying on 4.x | Latest stable 4.x |
| `stable/alpine/` | Devices on stable 5.x | Latest stable 5.x |
| `testing/alpine/` | Devices testing 5.x | Latest eligible 5.x beta or stable |

Installing 4.3.2 moves the official repository to Legacy. To upgrade to
5.x, choose **Stable** in **Settings → System → Updates** and confirm the
installation. Users who stay on Legacy continue to receive 4.x updates.
Switching between Stable and Beta on 5.x stays on the installed Alpine branch.
See [Moving from Alpine 3.24 to 3.25](../../docs/UPDATES.md#moving-from-alpine-324-to-325)
for the userspace upgrade. To return to 4.x from 5.x, flash a 4.x SD image.

Pages retains the current and two previous stable releases per NanoKVM major
and Alpine branch, one beta per branch, and the 4.3.2 bridge. Both major lines use the add-on
repository. The 5.x build compares component manifests within its own
major line. A missing manifest can bootstrap a new feed. Other HTTP errors
stop the build.

The UI changes only the official NanoKVM line in `/etc/apk/repositories`, keeps
Alpine and unrelated repositories, and refuses ambiguous/custom NanoKVM feeds.
It clears old offers and refreshes the new channel. Active updates, APK
transactions and notice checks prevent a concurrent switch. Switching alone does not install packages. After selecting Stable with a
prerelease installed, **Install stable version** performs a confirmed rollback
through the detached update helper. APK refreshes and verifies the official
stable index, requires the complete core set, simulates dependency resolution,
then installs a temporary `.nanokvm-stable-rollback` virtual package requiring
exact versions of the core packages. The helper removes this constraint
after the transaction. Before installing, it durably registers a small OpenRC
boot service under `/etc/init.d/nanokvm-rollback-recovery`. After an interrupted
rollback this service removes the constraint offline, even if the restored
stable updater predates channels; it removes itself only after success. Normal
completion removes the service immediately. The new updater also attempts
cleanup before a periodic notice check (without interrupting active updates). Independent add-ons and Alpine packages are not rollback targets;
APK preserves their versions unless dependencies require a change. Existing
world holds remain intact; conflicting holds make the solver refuse the rollback. Normal package scripts
retain protected settings/user data and mark kernel/bootloader changes for
reboot. This is a package rollback, not a disk snapshot: future incompatible
configuration/data migrations must provide a backward migration before a beta
is published. If the web UI is unusable, select the stable repository in
`/etc/apk/repositories` over SSH, then run `nkos-update apk rollback`.

Deploy the updated Pages workflow before publishing the bridge. Verify that
both original feeds offer 4.3.2 and that the Legacy index resolves its full
package set before publishing 5.0.1 to Stable.

Use **Use workflow from** to select the source branch; there is no separate
checkout ref. Every job uses the same commit selected when the run starts.

The Release workflow selects the next version for the chosen branch from public
releases, drafts, Pages-only updates and reserved tags. A patch can publish
immediately after signing. A minor release stays in draft for the maintainer
to review and publish. A pushed OS tag must match `firmware/alpine/release.env`
and point to a commit on the release branch for its major version.

The build job uses a throwaway signing key to assemble the packages, install
them in a fresh root filesystem and build the SD image. The protected signing
job uses the pinned Alpine signer from `platform/sources.lock` and the
`APK_EC_KEY` environment secret. It signs changed APKs and regenerates the v2
and v3 indexes. An unchanged component reuses the exact signed APK recorded in
the previous manifest for its release line. See [package versions](packages/README.md#package-versions).

A pull request that changes the release process, or a dispatch with `dry_run`,
builds with test keys and saves the results as a workflow artifact. For a
local test image, use `make platform`. The [LLVM build](../../platform/README.md#signing-key)
uses `-d` for local test keys and `-u` for separate release signing.

### OS downloads and package publication

| Publication | Destination | Files |
| --- | --- | --- |
| OS release | GitHub Releases | `SHA256SUMS.<tag>`, plus the SD image and stock migration archive when requested |
| OS packages | GitHub Pages channel feeds and package catalog | Signed APK indexes, APK files, release manifests and installed package/license lists |
| Pages-only patch | Git tag and GitHub Pages | OS package update and source commit and checksums linked from `updates/<tag>/` |
| Independent add-on | Shared Pages add-on repository | Signed APKs and add-on index |

Checking **image** includes both the SD image and the stock migration archive.
Use **stock_installer** to include the migration archive on its own. GitHub
also adds its automatic source ZIP and tarball to a public OS release. The
README image badge links to the latest public release that carries an SD
image. A package-only patch keeps that link on the previous image.

For a full OS release, the publisher prepares and verifies the public
downloads in a GitHub draft, then uploads the matching signed package set as
a `pages-candidate-os-<tag>` Actions artifact with 90-day retention. Review
and publish the draft while its candidate is available. A draft stays out of
the Pages feeds and catalog. Publishing it creates or uses its Git tag. The
Pages workflow checks that the tag resolves to the exact commit in the
candidate before activation. Once a candidate exists, retries reuse its
original bytes and verify the draft's checksums. A different build cannot
silently replace the package set for that release.

For a **packages_only** patch, the publisher reserves a Git tag at the build
commit and stages the signed-package candidate.
Pages activates the tagged update without creating a GitHub Release. Add-ons
publish independently through their production workflows.

The APK repository workflow runs the assembler from `main`. It can be
dispatched manually and is scheduled after publication or completion of a
workflow with a production candidate. Each assembly carries forward the
existing catalog and verifies content hashes. Pages retains three published
stable versions per major, the newest beta and the 4.3.2 bridge. Each retained
OS snapshot includes the exact APKs its index references, including unchanged
packages built for an earlier release. The shared add-on store keeps three
versions per add-on and the base add-on versions required by retained OS
images. The current installable version in each OS index is selected for
compatibility with that channel.

Before deployment, CI verifies signatures and checks with Alpine's APK solver
that the OS metapackage and its dependencies resolve from each published
index. A failed check leaves the previous Pages site online. After correcting
a Pages-only deployment failure, dispatch **APK repository** from `main` to
retry. Publish corrections under a new version so clients can verify them against
their signed indexes.

### ECDSA-only signing from v3.4.0

The release and repository workflows no longer read `APK_RSA_KEY`. The signing
policy is part of each core package's content fingerprint, so v3.4.0 rebuilds
all core packages present in that release once; a previous RSA-signed package cannot be reused
as the current release's package. Later releases resume ordinary content reuse.
Historical RSA-signed files and their public key are retained for verification
and rollback; no new RSA signature is created.

Devices on 3.3.x already have the EC key and the Pages repository URL. They
update normally. Devices that still trust **only RSA** must first install a
historical transition release (2.5 through 3.3.x), or install the published EC
public key and current repository URL manually. New indexes cannot be verified
with the RSA key alone; keeping a v2 index does not change this requirement.

### Replacing a key

1. Create the new key on the signing machine, add its public key to `keys/`,
   and publish a release signed with the old key. `nanokvm-keys` ships the new
   key; devices that install the release trust both keys. `platform/build.sh`
   refuses `-e` keys whose public key is not in `keys/`, so a key
   cannot be used before it is shipped.
2. Sign the following releases with the new key. During a transition, sign each
   index with both keys, so that a device that skipped step 1 can still update:
   `Packages.adb` with two `--sign-key` options, and `APKINDEX.tar.gz` with a
   second signature in front, `abuild-sign -t RSA256 -k old.key -p old.pub APKINDEX.tar.gz`
   with an ECDSA key.
   apk-tools 3.0.8 accepts an index with two signatures if it trusts either key.
3. In a later release, remove the old key from `keys/`; updating `nanokvm-keys`
   removes it from devices.

## Existing C906 installations

Removing the tuned repository alone does not replace its higher `pkgrel`
packages. Run the one-time maintenance script from the matching source checkout
on the device, first with `--simulate`, then with `--apply`:

```sh
sh soc/sg2002/scripts/migrate-alpine-stock.sh --simulate
sh soc/sg2002/scripts/migrate-alpine-stock.sh --apply
```

It uses native `apk upgrade --available` for installed packages from the seven
historical overlay origins only (including their library and utility
subpackages), after excluding the known tuned repository. APK may also update dependencies while solving this transaction; review the
simulation first. It preserves APK world constraints, settings and installed
optional packages, and does not request a NanoKVM kernel/app upgrade.
Custom C906 repository URLs must be removed explicitly before running it.
Checksum holds (`package><checksum`) also require explicit operator handling:
APK `--available` clears those holds globally, so the helper refuses to proceed
until they have been released. Reapply any required holds after the transition.
Version constraints remain under the native APK solver.
Packages whose versions are unchanged are reinstalled from the selected
repositories as well: matching `pkgrel` values alone do not prove identical
binaries. The profile is changed to `stock` only after APK succeeds. No partition changes,
rootfs replacement, backup copies or permanent update wrapper are involved.
Subsequent updates use ordinary `apk update` / `apk upgrade`. Do not run an
unrestricted `apk upgrade --available` against a partial set of repositories.

## Development staging commands

The package payloads come from the `payloads` step of `platform/build.sh`,
which writes `OUTPUT/payloads` from `platform/packages.list` and
`soc/sg2002/packages.list`. To build a signed repository from them on an
Alpine builder with a configured `abuild` key:

```sh
PAYLOAD_ROOT=OUTPUT/payloads \
  REPODEST=work/alpine/repo \
  ./scripts/build-alpine-packages.sh stock
```

The repository consumed by APK is
`work/alpine/repo/stock/recipes/riscv64`; its parent
`work/alpine/repo/stock/recipes` is the repository URL because APK appends
the target architecture. This helper writes only the v2 index; the packages
step of `platform/build.sh` also writes the signed v3 index `Packages.adb`.
