# NanoKVM OS package updates

NanoKVM OS uses native APK packages in the writable system root. Routine
updates preserve settings, user data and independently installed packages;
flashing a full SD image is a separate operation that replaces the card.

> **NanoKVM Pro owners** — The Pro takes the same updates from a repository of its own. See [updating a Pro](../soc/ax630c/update.md).

## Moving to named OpenRC services

This update removes numbered commands such as `/etc/init.d/S95nanokvm`.
Check your scripts and scheduled tasks before upgrading. Saved jobs in
`/etc/nkos/cron/crontabs` are preserved and their commands stay unchanged.
Use the [replacement commands for your board](BOOT.md#services-and-helpers).

## Moving from 4.x to 5.x

1. Install the offered updates on 4.x until the device runs **4.3.2**.
   It switches to the **Legacy** channel automatically. Remaining on Legacy
   keeps the device on 4.x even when a new 5.x release is available.
2. In **Settings → System → Updates**, select **Stable** when ready to move
   to 5.x. Review the package changes and confirm the installation.
3. Reboot when prompted. Stable then also offers later majors, such as 6.x.
   Returning to 4.x requires writing a 4.x image to the SD card.

## Moving from Alpine 3.24 to 3.25

NanoKVM OS publishes separate package feeds for the two Alpine branches.
The regular updater stays on the installed branch. Start with a published
Alpine 3.25 SD image or migrate in place once the 3.25 feed for your channel is
available. Offline bundles update packages within one Alpine branch.

For an in-place migration, first bring your NanoKVM OS 5.x installation up to
date on Alpine 3.24. Use a local console for the upgrade. In
`/etc/apk/repositories`, change the official NanoKVM OS Stable
URL and both Alpine URLs from `v3.24` to `v3.25`. Keep the NanoKVM add-on list
in `/etc/apk/repositories.d` as installed. Check any third-party repositories
and package holds before proceeding.

```sh
apk update
apk upgrade --available --simulate
```

Check that the plan upgrades both `alpine-release` and `nanokvm-release` and
preserves your required packages. Run `apk upgrade --available` once the plan
is correct, then reboot. `--available` follows the new repositories and
clears APK checksum holds, so review those holds before running it.

## Updating an existing installation

Read the [current release notes](https://github.com/dormancygrace/NanoKVM-OS/releases/latest).
The native update path supports v2.0-a2 and newer.
Use **Settings → System → Updates** (on a2: **Settings → Updates → Package
updates**), or run as root:

```sh
apk update
apk upgrade
reboot
```

Keep at least 100 MB free on the system partition (`df -h /`) before an update
from the repositories: apk does not check the space, and packages that do not
fit are left at the previous version. If that happens, free some space
and install the updates again.

`apk update` refreshes repository indexes; `apk upgrade` installs the available
updates. The 5.0.1 release has fourteen core packages; the packages released on their own
(RustDesk, the computer sensors, the TPU models) and Alpine dependency updates
are additional.

Reboot when requested to activate updated kernel or bootloader files.
Completed component transactions refresh affected services through
**OpenRC**; an application update briefly disconnects video/control, and no
separate apply command is required. `nanokvm-bootloader` also updates the bootloader on the SD card. It verifies the written file and
keeps `/boot/fip.prev` for recovery; see [bootloader updates](BOOT.md#updating-fipbin).

## A new kernel

The restart after an update tries a new kernel once. If it does not start, or the web
interface or the network does not come up on it within 5 minutes, the device
returns to the previous kernel, and the Updates page says so. The rest of the
update stays. A kernel that hangs early without a message needs the power to be
switched off and on.

On the SG2002 boards this needs the packaged bootloader on the card. If bootloader
updates are disabled and the bootloader on the card differs from the packaged one, a
new kernel replaces the old one at once. So does a rebuilt kernel of the same
release. If a bootloader update fails, the new kernel waits: the next restart
installs the bootloader first.

## Undoing an update

An update is installed for good. To be able to undo one, turn on
**Advanced → Install updates on trial** first. This works on the SG2002 boards, and on a Pro
[installed with a version after 5.4](../soc/ax630c/update.md#undo-an-update).

The Updates page then installs updates **on trial**: from the repositories, from a
file, and back to Stable. The new version runs right
away. Check that everything works and press **Keep update** in the notice or on
the Updates page. The device restarts and returns to the version from before
the update when:

- nobody keeps it within 15 minutes, for example because the update left the
  device unreachable;
- you press **Undo update**;
- the installation fails, or the device loses power or restarts before the
  update is kept.

Everything on the system partition goes back to the moment before the update,
including settings changed since then. On a Pro the settings stay. The data
partition stays as it is. A new kernel or bootloader is written only once the
update is kept.

A trial needs at least 30% of free space on the system partition and the
hardware watchdog. Without them the update is installed directly, and the page
says so before the installation. The setting is stored as
`/etc/nkos/update-trial.enabled`. While an update
waits, other package operations are refused.

`apk upgrade` in a shell installs directly. For a trial over SSH, run
`nkos-safe-update start`, then `nkos-safe-update confirm` or `rollback`
([how it works](../firmware/alpine/safe-update/README.md)).

## Updating a Stable device without internet access

1. On a connected computer, download `NanoKVM-OS-<tag>-offline.tar` from the
   target stable OS release. The signed `minimum-version` file gives the oldest
   supported `nanokvm-release`. An archive for 6.0.0 with a minimum of 5.3.0
   can upgrade 5.3.0 or 5.4.0 directly. On 5.1.2, first install a compatible
   intermediate release. On older builds, switch from Beta to Stable before updating.
2. Open **Settings → System → Updates → Install update from file** on the
   NanoKVM. Choose the intact tar file and confirm its name. The upload
   progress is followed by the usual package installation log.
3. Reboot if the update page requests it.

The archive targets new or changed NanoKVM OS components and bundled modules.
It includes an Alpine package only when the base installation needs it to meet
the dependencies of those components or their libraries. APK reuses installed
libraries that already meet the requirements. Before installation the updater
verifies the archive signature, supported version range, channel and APK transaction.
It reports missing dependencies or conflicting local packages in
the update log. Allow space on the system partition for the upload, unpacking
and installation. Package-only hotfixes on Pages have no GitHub release archive.

### First offline upgrade from a 5.x version without the file picker

NanoKVM OS 5.0.1 predates the file picker. The first upgrade on an isolated
device can use the same archive as a local APK repository. On a trusted
computer, verify the archive against the SHA-256 published with the release,
extract it into an empty directory, and copy the directory to private system
storage on the NanoKVM (for example `/root/offline-update`). Use a newer
stable release on the Stable channel. In an SSH session on the NanoKVM,
check the supported version range, then preview the transaction:

```sh
cd /root/offline-update || exit 1
minimum=$(cat minimum-version) || exit 1
installed=$(apk --no-network --repositories-file=/dev/null query --from=installed --fields=version --format=default nanokvm-release)
installed=${installed#Version: }
set -- nanokvm-release-*.apk
[ "$#" -eq 1 ] && [ -f "$1" ] || exit 1
target=${1#nanokvm-release-}
target=${target%.apk}
case "$installed" in *'_'*|'') exit 1 ;; esac
case "$(apk version -t "$installed" "$minimum")" in '='|'>') ;; *) echo "Requires NanoKVM OS $minimum or newer"; exit 1 ;; esac
[ "$(apk version -t "$installed" "$target")" = '<' ] || exit 1
# Use the already installed NanoKVM packages as the upgrade targets.
set -- $(apk --no-network --repositories-file=/dev/null query --from=installed --fields=name --format=default 'nanokvm' 'nanokvm-*' | sed -n 's/^Name: //p')
[ "$#" -gt 0 ] || exit 1
repo=$PWD/Packages.adb
apk --no-network --no-cache --repositories-file=/dev/null --repository="$repo" upgrade --no-self-upgrade --simulate "$@"
```

Check that the plan upgrades `nanokvm-release` to the expected version
and preserves the packages you want to keep. Once satisfied, run the same
command without `--simulate`. The installed trust keys are used, and the
device's repository configuration stays in place. After a successful
upgrade you can delete the copied directory and reboot if requested.

## Update notices and component versions

**Settings → System → Updates** lists the installed NanoKVM OS packages, the
Alpine release and the running kernel (and the kernel of the next boot, when
an update changed it).

Once a day, and a few minutes after every boot, the device checks the NanoKVM
OS repository for newer versions. The check fetches only the NanoKVM index (a
few KiB), never the Alpine indexes, and installs nothing. When updates are
available, administrators see a dot on the settings button and a notice with
the new versions. **Check for updates daily** on the same page turns the check
off; it is stored as `/etc/nkos/update-check.disabled`.

APK keeps its repository indexes in RAM (a tmpfs on `/var/cache/apk`), so
refreshing them does not write to the SD card. After a boot, apk downloads
them again on first use; **Software → Packages** offers the refresh.

## Packages previously installed from local files

Installing local `.apk` files can leave file pins in `/etc/apk/world`, keeping
those packages at their old versions. **Install updates** in Settings takes
NanoKVM packages pinned this way back to the repositories before it upgrades;
other packages pinned this way are not offered there. Explicit version bounds
remain intact: a bound such as `<2` or `~1.0` still offers the upgrades APK can
install within it. From a shell, replace the core package selections with
repository selections before upgrading:

```sh
apk update
apk add nanokvm-base nanokvm-app nanokvm nanokvm-web nanokvm-release nanokvm-kernel nanokvm-kmod nanokvm-firmware
apk upgrade
reboot
```

The recovery command keeps the old `nanokvm-app` name to clear local-file
checksum selections in `world`. New releases provide it through
`nanokvm-release`; no separate compatibility APK is needed.

## Signed indexes and automatic key migration

`nanokvm-keys` installs and owns the public release keys. Installing or
upgrading it moves the official NanoKVM repository from the earlier URLs on
`nkos.pesin.pro` to GitHub Pages:

```text
https://dormancygrace.github.io/NanoKVM-OS/alpine/v3.24/riscv64/Packages.adb
```

Core packages and both indexes are signed with ECDSA P-256. Devices that trust
only the old RSA key must first install a transition release (2.5 through 3.3.x)
or install the published EC key and current repository URL manually; a device
on a release before 3.3 uses 3.3.0, see
[Component versions and support](#component-versions-and-support). The old
RSA public key stays installed for older packages and rollback.
Custom repositories and C906 overlay entries are left unchanged.

RustDesk, the computer sensors and the TPU models are released on their own and
come from the separately signed add-on index on Pages; they update
independently of OS releases. `nanokvm-release` depends on RustDesk, the
computer sensors and the screen model by name, so every device and the full SD
image have them; each stays off until switched on. The OS indexes offer the
newest version of these three as well, so that a device without the add-on
repository line (before 3.5.0) can update.

## Other migration cases

- **Experimental C906 overlay:** follow the [stock Alpine migration instructions](../firmware/alpine/README.md#existing-c906-installations).
  Updating NanoKVM packages alone does not replace the overlay.
- **Coming from a2 with OpenVPN 3:** the supported client is OpenVPN 2,
  installed with the system; existing profile files are retained.
- **Stock firmware or pre-v2 betas:** use the [stock migration installer](STOCK-INSTALL.md) or the [full SD image](INSTALL.md).
  Legacy `.nkos` packages do not migrate the system to Alpine.
- **Original v2.0-a1 image:** it predates the ready-to-use native update path
  documented here; use the full image for a fresh installation.

## Installing and removing software

Use **Settings → Software → Packages**, or `apk add NAME` / `apk del NAME`.
APK resolves dependencies and verifies signatures. AI → Text recognition
installs and removes the OCR models of each language from the signed add-on
repository, and AI → ZeroClaw the `nanokvm-zeroclaw` add-on from it. Settings → System → Security
installs acme.sh from its upstream release download.

New full SD images use the OS release version. A package-only hotfix does not
require a new image; the latest-image link continues to offer the newest
published image. Component updates preserve the original installation metadata
shown in About, including the original image number. Reflashing is not required
for routine updates.

## Component versions and support

Each package keeps its version until its content changes.
`nanokvm-release` identifies the overall release and requires its selected
component versions. Different installed component versions are therefore normal.

The previous `nkos.pesin.pro` repository stays at 3.3.0, which switches a
device to Pages. Releases before 3.3 receive no fixes, and direct updates from
them are not supported. Such a device must first update to 3.3.0 from
`nkos.pesin.pro` and boot it once with network access, so that 3.3.0 finishes
its one-time repository migrations (removing Alpine `edge/community`
(`@edgecommunity`), and switching Alpine `community` off when nothing needs
it); it can then update to the current release.
A device that skips this step keeps the edge repository line, and every apk
run parses its index.

LLDP and UPS come from Alpine `community`, SNMP and OpenVPN from `main`. apk
resolves an update with the repository list it has before the update, so
`nanokvm-release` does not depend on these packages: a device without the
`community` line could not take such a release. The image installs them next
to `nanokvm-release`. On a device updated from a release without them, the
post-upgrade script of `nanokvm-base` adds the `community` line, and the
server installs the packages that are missing a few minutes after it starts,
in the background, retrying until it succeeds. A package already installed
only as a dependency of another one is added to the APK world, so it stays
when that one is removed; a world entry with a version constraint or a
repository tag stays as it is, and a package the world excludes (`!name`)
stays out. A package that apk recorded as broken (a failed extraction or
install script), whether one of the set or a package they depend on, is
reinstalled with `apk fix`; apk records a requested package as complete when
only the install script of one of its dependencies failed. It refuses an
installation that would change an installed package (that waits for the next
OS update) and adds no service to a runlevel. Once all of them are installed,
complete and selected, and everything they depend on is complete, the server
leaves the set alone: a package removed later on the Software page stays
removed.

## Package publication and retention

Public stable releases with offline-update support include the signed offline bundle, checksums,
and, when built, the SD image and stock migration archive. APKs, indexes and
the downloads of packages released on their own live on GitHub Pages. Their
version tags reserve package revisions without creating GitHub Releases. The
source link such a package installs names the Git tree it was built from; for RustDesk that is its
`nanokvm-rustdesk-VERSION-rN` tag (`addons/rustdesk`), whose third-party
crates are pinned by `Cargo.lock`. No source
archive is published.

Pages keeps the latest stable snapshot of 4.x and of the later majors for each Alpine
branch, including 5.0.2 for devices on Alpine 3.24. Each snapshot retains all
APKs in its index, including unchanged packages. Pages also keeps the latest
version of each add-on and the base add-ons pinned by those snapshots.
Refresh the package index before installing from a cached list. The original
repository addresses continue to serve the 4.3.2 bridge and its required
packages. Beta uses `beta/` only while a newer prerelease is active.
It has no Stable mirror. The former `testing/` path is retired. On older
builds using that path, or after a beta ends, select **Stable** in
**Settings → System → Updates → Advanced** before checking for updates.
There is no general historical rollback selector.

The Pages catalog (`package-store/catalog.json`) and its hash-checked files
are the durable input to the next deployment. Completed production jobs stage
`pages-candidate-*` Actions artifacts (90 days) as transport. The Pages workflow
consumes all outstanding candidates, including those from a completed run
whose later step failed. PR and dry-run artifacts are never candidates. A full OS candidate stays in Actions while its GitHub release is a draft.
Pages imports it once the public release tag matches its source commit.
An APK that a feed serves is stored once, as that feed file; the catalog
records where.

Deployments are serialized, and losing a pending workflow dispatch does not
lose a candidate: the next assembly scans all outstanding artifacts. A missing
catalog, corrupted object, version reused from a different source commit,
or site larger than 950 MB stops publication and leaves the existing site intact. Resolve a
failed Pages deployment within the artifact retention period. For a rejected
rebuild of an existing version, remove the conflicting transport artifact;
never replace the already deployed version's bytes. Publish a new version.
Candidates and catalog snapshots record their full source commit. A signing
retry can reuse the original candidate only for the same commit; rebuilding
the same version from another commit is refused before public release upload.
The complete public draft is uploaded and verified before its package candidate
is uploaded. An interrupted draft upload can therefore be retried with the
matching new assembly. Once the candidate exists, retries only verify and
publish the original downloads; they never mix newly signed files into that pair.

### Bootstrapping Pages from release assets

Running **APK repository** on `main` with `bootstrap=true` imports the retained
OS and add-on versions and their complete package sets from existing Releases.
It does not delete or change those releases. Subsequent deployments use Pages
as their source and fail if the catalog is missing; bootstrap is never an
implicit fallback.

Verify the deployed catalog, signed Stable, Legacy and add-on indexes and their APKs
before separately removing legacy technical/add-on releases. Existing RustDesk
Releases remain as source-only archives so already installed APK source links
continue working; their APKs are removed. Keep the add-on
Git tags, which prevent reusing package revisions and hold the source of the
versions built for Pages.
Migration and cleanup are separate operator actions; ordinary publication
does not delete existing GitHub Releases or change a running device.

To review the one-time cleanup, run `python3 scripts/cleanup-release-packages.py`.
After verification, `--apply` checks every retained Pages object and verifies
the deployed OS indexes for each retained Alpine branch and the shared add-on
index with apk-tools 3 before deleting legacy technical
and add-on releases (except legacy RustDesk source archives). It also removes APKs and package metadata from older
all-in-one OS releases and filters their SHA256SUMS, preserving every public
OS release, image, source archive and migration download. Git tags remain.
The script needs authenticated `gh`, `GH_TOKEN` for API reads, and host `apk`.
Cleanup is never run automatically by CI or by a normal Pages deployment.
