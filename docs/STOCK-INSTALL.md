# Migrating stock Sipeed firmware to NanoKVM OS

> **NanoKVM Pro owners** — This guide applies only to Lite, Cube and PCIe (SG2002). Do not use these files on a Pro. See the [Pro migration guide](../soc/ax630c/migration.md).

> [!WARNING]
> **Since 4.3.0, the migration erases all files in `/data`**, the third partition of the
> card, disk images included. The stock web updater shows no warning and asks
> nothing: uploading the package starts the migration. Copy your files off first.
> Only the [manual migration](#manual-migration) over SSH can keep them, in
> releases after 5.4.0.

An offline package for the stock updater, or
an installer script run over SSH, replaces stock Sipeed firmware with NanoKVM OS
on the same card. The script also has a [manual mode](#manual-migration), where
you choose what happens to the partitions and settings. Releases with a full SD image include the migration package.
For a clean installation, use the [full SD image](INSTALL.md).

Both methods install the same `nanokvm_X.Y.Z.tar.gz` release asset. This is a
stock **offline application update package**, not an APK. It replaces the stock
operating system and applications with NanoKVM OS. Existing NanoKVM OS devices
must use [package updates](UPDATES.md). The stock updater accepts only numeric
`X.Y.Z` filenames. A beta release therefore uses the same numeric wrapper name
(e.g. `nanokvm_3.7.0.tar.gz` inside release `v3.7.0-beta.2`); the checked
`migration/target-version` and installed OS retain the complete beta version.

## Requirements and retained settings

The migration supports SG2002 NanoKVM Cube/Full, Lite and PCIe with
an MBR card, FAT partition 1, the running stock ext4 root on partition 2, and an
existing exFAT partition 3 mounted at `/data`. It refuses other
layouts, a fourth partition, an unexpected boot device, an existing `dbg.sd`,
insufficient space, or a mounted USB virtual disk/image. Stock shares
partition 3 itself as a USB disk by default and can mount `/data` read-only
while it is exported, including read-only shares created from the stock UI.
The installer detaches that disk, unmounts
`/data` and mounts it writable with a fresh view of the filesystem before
staging files. It refuses when the USB host keeps the disk locked (eject the
NanoKVM disk on the host and try again), `/data` is busy or cannot be mounted
writable, or it is read-only without a raw USB disk explaining that
state. If unmounting fails because `/data` is busy, the USB disk has already
been detached: close files there, then reboot stock before retrying. No
filesystem repair or formatting is attempted during this step.
Detach any other virtual media in the stock UI first; the installer does not
disconnect USB networking for you. `--check` leaves mounts and USB media unchanged.

**Migration package version matters.** The v4.2.0 migration package kept partition
3 in place and used the remaining space in the old stock root for the new
F2FS root. For example, a stock root of 7792 MiB starting on a 4 MiB boundary
produces a 7728 MiB root.
Updating the installed system to 4.2.1 with APK keeps this layout.

**The standard migration erases the files on partition 3 (`/data`).** The
[manual migration](#manual-migration) can keep them. The installer stages its
payload there; once the new system boots, partition 3 is recreated right after
the new 768 MiB root over the rest of the card, to its last 4 MiB boundary, and formatted, so the card has
the partition sizes of a full SD image. Copy wanted files off first. Wi-Fi credentials,
boot network configuration, hostname, the root password, SSH host keys and
`root/.ssh/authorized_keys` are carried over. The existing SSH enabled/disabled
choice is retained. Stock web users, application settings and installed tools
are not migrated. The new web login is **admin / admin** and requires a password
change; that change also updates the root password used by SSH.

**Tailscale is carried over.** The node's state
(`/var/lib/tailscale/tailscaled.state`: its keys, login and preferences) moves
to the new system. If the node is connected to its tailnet when the migration
starts, NanoKVM OS installs Tailscale from the Alpine repository on its first
boot and starts it, retrying until the network and the repository answer. The
device then rejoins its tailnet as the same node, with the same address and
without a new login, as long as its node key has not expired. If the node is not
connected, only the state moves: installing and starting Tailscale on its page
later brings the same node back. If present, `tailscaled.state` must be a
regular file of at most 1 MiB. The installer checks this before detaching the
USB disk. Other files in `/var/lib/tailscale` are not copied.

**Custom SSH server policy is not migrated.** Neither `/boot/sshd_config` nor
changes to `/etc/ssh/sshd_config` are copied. SSH uses the new image's
configuration, so a custom port or keys-only restriction must be reapplied.
Save those options off the card before migrating and adapt them to NanoKVM OS.
Do not copy the old file wholesale: it can remove Alpine's configuration
includes and root-login policy, or reference an unavailable SFTP server.

USB gadget and networking settings (including RNDIS/NCM, DHCP/prefix, HID and
USB identity/storage choices), the Ethernet MAC override, Ethernet disabled
state and static DNS configuration are retained. Without an override the
installer records the Ethernet MAC address the device runs with as
`/boot/eth.mac`, so DHCP reservations keep working; delete the file to get the
address NanoKVM OS derives from the chip (`02:` and 40 bits of its UID hash).
A stock device with no USB
flags keeps its stock composition (HID only); the fresh-image defaults, including
an enabled virtual disk, are not added.

The preflight calculates the actual space requirement: the complete payload,
saved stock boot image and 8 MiB of headroom on `/data`, the recovery FIT plus 1 MiB free on the old boot volume,
and at least 128 MiB of root filesystem headroom. The stock updater also needs
its own download/extraction space on the old root. For a card without a usable
partition 3, install the full SD image instead.

If the preflight reports that partition 3 is not mounted as exFAT at
`/data`, check the mount first. If a USB host installed Ventoy on the
exported virtual disk, partition 3 may contain a nested partition table.
If exFAT is intact, mount it at `/data` and retry. If it was replaced,
back up any files you want to keep, eject the virtual disk on the USB host
and detach it in the stock UI. Unmount any filesystems on partition 3 before
restoring a single exFAT filesystem on **partition 3 only**. Mount it at
`/data` on stock and retry.

## Recovery progress

While stock prepares the migration, before its restart, the OLED (Cube/Full
and PCIe) shows "Preparing", then "Restarting". Stock's own screen program is
paused meanwhile. If preparation stops, the stock services restart (the web UI
reconnects) so that their screen is drawn again in full.

During the recovery boot there is no network, web UI or SSH. On a board with
an OLED the screen shows the step:
- checking the files;
- steps 1 to 3 (boot partition, system files, partitions);
- "Installed" before the restart;
- "Back to stock" when the migration stopped before formatting and stock was
  restored;
- "Power cycle resumes" or "Use a card reader" when it stopped later.

The LEDs show nothing. Diagnostic output is on the UART console; the last step
or error is also saved in partition 3 as `.nanokvm-stock-install/status`.
Board selection can require another reboot.

Allow the migration to finish with power connected. If the device remains
unreachable after a generous wait, power it off and use the
[card-reader procedure](#recover-with-a-card-reader), even without UART. The
saved state on the card determines whether to restore stock or resume migration;
you do not need to identify the interrupted stage before powering off. A power
cut is normally recoverable, subject to the
[storage failure limits](#card-transition-and-interruption-behavior) below.

Elapsed time or an unchanged display alone does not show that rollback to stock
is possible; the saved state on the card decides.

## Offline package

Use a release that includes the migration package:

1. Download `nanokvm_X.Y.Z.tar.gz` and `SHA256SUMS.<tag>` from that NanoKVM OS
   release. Older releases use `SHA256SUMS`. Verify the package against the
   published checksum and keep the package's original filename.
2. Copy the files you want to keep out of `/data`: the migration erases them.
3. In stock Sipeed **2.5.1 or newer**, open the offline application update,
   upload the package, and start the update. This authorizes installation and
   the required reboots.
4. Wait for NanoKVM OS to start and finish board selection. Open
   `https://DEVICE-IP/`, sign in, and change the initial web password.

Stock 2.5.1 and newer start the package's `system/init.d/S95nanokvm` after the
update. Older stock restarts its own `/etc/init.d/S95nanokvm` copy instead; the
package then puts the stock application back a few seconds later and the
migration does not start. The same happens if the device restarts before the
handover. Update the stock application first. The SSH installer
also refuses stock older than 2.5.1.

The package restores the stock updater's own `/root/old` application before
preflight. If preflight refuses the migration, the stock UI remains available.
Read `/var/log/nanokvm-stock-install.log` over SSH for the reason. The offline
controller removes its temporary package when it finishes, including after a
refused preflight. Handoff names include the kernel boot ID. Under its package
lock, a later run removes handoffs from previous boots after an interrupted
installation; current-boot handoffs are retained because another controller may
still use them. Unclassified handoffs or an unavailable kernel boot ID do not
trigger automatic deletion. Uploading again restores the stock UI before checking for an
active installer or replacing a stale package. An existing transaction in
`/data/.nanokvm-stock-install` is kept for inspection and never silently replaced;
do not remove it after recovery has started formatting.

The package shape follows the stock
[offline updater](https://github.com/sipeed/NanoKVM/blob/509a22f6bd94af85bca264d37f2fab70763b60e3/server/service/application/update_offline.go)
and [archive validator](https://github.com/sipeed/NanoKVM/blob/509a22f6bd94af85bca264d37f2fab70763b60e3/server/service/application/archive.go).

## GitHub script over SSH

Enable SSH in stock settings and connect as root. The stock image needs
Python 3.8 or newer. Set `TAG` to an actual release that contains the migration
package; `vX.Y.Z` below is a placeholder. Download the script from the same tag:

```sh
TAG=vX.Y.Z
curl --fail --location --proto '=https' --proto-redir '=https' \
  "https://raw.githubusercontent.com/dormancygrace/NanoKVM-OS/${TAG}/scripts/install-stock.py" \
  -o /tmp/nanokvm-install.py
python3 /tmp/nanokvm-install.py --version "$TAG" --check
```

If a saved script reports HTTP 404 while fetching `SHA256SUMS`, download the
script from the target release tag as shown above and repeat the check. New
releases use `SHA256SUMS.<tag>`.

After the compatibility check succeeds, start the standard migration, which
**erases `/data`**, or continue with the [manual migration](#manual-migration):

```sh
python3 /tmp/nanokvm-install.py --version "$TAG" --yes
```

Without `--yes`, the script only downloads, verifies and checks. Without
`--version`, it selects the latest stable GitHub release and fails if that
release has no migration package. HTTPS certificate verification stays on;
HTTP redirects, missing/duplicate checksums, truncated downloads and unsafe
archive entries are rejected before the package code runs. Release checksums
are fetched over HTTPS; this is not a separate digital-signature format.

Installation runs independently of the SSH connection. Before reboot, its log
is `/var/log/nanokvm-stock-install.log`. During recovery, the last step or error
is `/data/.nanokvm-stock-install/status`. An interrupted migration normally
resumes on power-on. If it appears stalled, follow the
[card-reader procedure](#recover-with-a-card-reader). Board selection can require
an additional reboot.

## Manual migration

For those who want to decide themselves. It needs a release after 5.4.0.
Download the script as above and run:

```sh
python3 /tmp/nanokvm-install.py --version "$TAG" --manual
```

The wizard shows the partitions of the card and asks step by step:

1. Keep `/data` with its files, or erase it.
2. The size of the system partition, `/`.
3. The size of a new `/data`. One that is kept stays as it is.
4. Which settings to carry over.

It then shows the new partitions, with the space that stays unused, and you can
choose again. After that it downloads and verifies the package, runs the
compatibility check and prints the plan. The migration starts only after you
type the confirmation, which is a different phrase when `/data` is to be erased.
Add `--check` to stop after the plan.

The same choices work as options, without questions:

| Option | Values | Default |
| --- | --- | --- |
| `--root-size` | 768 MiB or more, up to the size of the old stock root less 64 to 68 MiB; such as `2048`, `4G` or `max` | 768 MiB, or `max` with `--data keep` |
| `--data` | `keep`: partition 3 stays where it is, with its files. `erase`: a new one follows the system partition. | `erase` |
| `--data-size` | 96 MiB or more; such as `8G` or `max`. Only for a new `/data`. | `max`, the rest of the card |
| `--without` | `network`, `ssh`, `usb` or `tailscale`; repeat it for several | All settings are carried over |

`--yes` then starts the migration at once, **also when it erases `/data`**:

```sh
python3 /tmp/nanokvm-install.py --version "$TAG" --data keep --without usb --yes
```

Without any of these options the script does the standard migration: a 768 MiB
system partition, a new `/data` and all settings.

- **Alignment.** New partitions start and end on 4 MiB boundaries, as on an SD
  image; other sizes are rounded down. A partition 3 that is kept cannot be
  moved. If it is not aligned, the wizard says so.
- **Keeping `/data`.** The system gets the whole old stock root unless you choose
  less. What it does not take stays unused, because partition 3 keeps its place.
  The installer needs free space in `/data` for its files; the first boot removes
  them. A power cut while they are written can damage the filesystem, so keep a
  copy of anything irreplaceable.
- **Without `network`.** The device starts with Ethernet and DHCP, without Wi-Fi.
  Its MAC address, and so its IP address, can change.
- **Without `ssh`.** SSH starts turned off, with new host keys and without your
  authorized keys. Turn it on in the web interface.
- **Without `usb`.** The device starts with the USB defaults of a new SD image.
- **Without `tailscale`.** The node has to be added to the tailnet again.

The web login is **admin / admin** in every case. The [rescue system](RESCUE.md)
works with all of these layouts, and its reinstallation keeps `/data`.

## Card transition and interruption behavior

Stock cards can have only a 16 MiB boot volume, too small for normal NanoKVM OS
kernel updates. The migration therefore prepares a **new 64 MiB FAT boot
volume inside the old root partition**, aligned to 4 MiB, and a new F2FS root
right after it, of 768 MiB or the size chosen in a manual migration. Partition 3
stays in place until the new system's first boot recreates it right after the
root (see above). With `--data keep` it stays for good. For example, with stock p1 at sector 1, size 32768 and p2 at sector 32769,
new p1 begins at 20 MiB and new p2 begins at 84 MiB.

The stock-side installer stores verified payloads, one small settings archive,
the chosen options, the original MBR and the stock boot image on partition 3. It replaces `boot.sd`
with a recovery FIT only after staging and readback succeed. A stock Cube's
16 MiB boot volume cannot hold both images: there the stock `boot.sd` is
compared with its saved copy and removed first, so a power cut in the few
seconds until recovery is written leaves no `boot.sd` (restore it with the
[card-reader procedure](#recover-with-a-card-reader)). A rollback from recovery
likewise removes the recovery image before it writes the stock one back. Stock `fip.bin`
stays in place for that boot. Recovery runs from RAM, checks its embedded
payload hashes, and maps only the planned new filesystem ranges with loop
devices whose kernel-enforced size limits are checked. It formats those ranges,
extracts the new root, restores access settings, flushes and unmounts both
filesystems, and finally changes the two MBR entries. The new boot contains
NanoKVM OS's normal `fip.bin` and automatic-detection `boot.sd`.

The new boot FAT uses the SD image's 512-byte sectors, four sectors per cluster,
four reserved sectors, `boot` label and MBR type `0x0c`. The builder leaves the
hidden-sector field at zero in its hashed template. After verifying that template,
recovery updates only `BPB_HiddSec` to the planned p1 start through the bounded
loop and verifies the resulting header. `uEnv.txt`, the default hostname prefix
and `image.json` are provided; the latter reports `stock-migration` as the image
origin together with the bundled application version. This matches the image's
boot filesystem format.

Before formatting, a payload validation failure can restore the stock boot.
After formatting begins, the stock root is no longer usable: a reboot resumes
recovery with the original saved settings. It never snapshots a partially
written root. The MBR commit is idempotent and rejects an unexpected partition
table. Once the new OS boots, its storage service removes the bounded staging
files. A power cut during exFAT metadata writes on partition 3 can damage the
saved transaction, and a torn final MBR sector can prevent either boot path.
Those cases, or faulty storage, can still require external recovery.

## Recover with a card reader

This procedure requires a **Linux computer**; a Linux live USB also works.
UART is optional. If nothing has come back after a generous wait, power off
before removing the card, then inspect it to choose the appropriate path below.
The original stock `boot.sd` and the migration transaction are on partition 3.

Open partition 3 (exFAT) and its hidden `.nanokvm-stock-install` directory. Do
not accept a prompt to format an unrecognized partition. First verify the saved
transaction, replacing `/path/to/partition3` with the mounted data volume:

```sh
cd /path/to/partition3/.nanokvm-stock-install &&
  sha256sum -c transaction.sha256
```

If every saved file verifies, check whether `formatting` exists in that same
directory. The installer writes and syncs this marker **before** changing any
old-root sectors. The `status` text alone does not determine which path applies.

### Formatting has started: resume migration

If `formatting` exists, **do not restore the stock boot image**. Leave all files
and partitions unchanged, safely eject the card, reinsert it in the NanoKVM and
power on:

- Before the MBR commit, partition 1 still contains the recovery FIT. It restarts
  migration using the original saved transaction, replacing partially written
  boot/root filesystems.
- If the MBR commit completed, the new OS boots and removes the staging files
  during its normal startup.

No new installer upload or staging-directory deletion is needed to resume.

### Formatting has not started: restore stock

If `formatting` is absent, also verify that the card still has its original
partition table. Run the following from the same staging directory after the
checksum check above succeeds. Replace `/dev/sdX` with the **whole card device**:
a USB reader commonly uses `/dev/sdX`, while a built-in SD slot may use
`/dev/mmcblk0`. Do not use a partition such as `/dev/sdX1` or `/dev/mmcblk0p1`.
Both checks must succeed:

```sh
test ! -e formatting &&
  sudo cmp -n 512 mbr.old /dev/sdX
```

Copy `.nanokvm-stock-install/stock-boot.sd` from partition 3 onto partition 1
(the original FAT boot volume), replacing its `boot.sd` (or as `boot.sd`
where the card has none). Leave `fip.bin` and
the partition table unchanged. Flush writes, safely eject the card, reinsert it
in the NanoKVM and power on. This restores the original boot path to the untouched
stock root, even if the interrupted stage was unknown when power was cut.

Keep the transaction for inspection after returning to stock. A new installer
attempt refuses an existing `.nanokvm-stock-install` directory; clear it only
after confirming stock works and the pre-format checks above still pass.

### Missing or damaged state

If a saved file is missing/corrupt or the pre-format table check fails, **do not
restore the stock boot image**. An absent staging directory is not evidence of
a pre-format failure: successful migration also removes it. Leave the card
unchanged and try booting it normally. If it cannot boot or resume because the
transaction or partition table is damaged, copy wanted data off the card and
install a full SD image externally. Restoring the old boot image cannot recover
a formatted stock root. See the
[storage failure limits](#card-transition-and-interruption-behavior) above.

## Build

Build ordinary platform outputs first, then explicitly request the installer:

```sh
platform/build.sh -o /path/to/build stock-installer
```

Outputs are `release/stock-installer/nanokvm_X.Y.Z.tar.gz` and `SHA256SUMS`.
The builder checks the root archive version, cross-compiles the small layout
helper for SG2002, creates the new FAT filesystem, and builds
a recovery FIT with a gzip kernel for stock U-Boot and an LZ4 initramfs. The
root archive stays on `/data`, not in RAM or the small old boot volume.
Host tools are resolved from the selected Buildroot output, including `mcopy`
and `mkfs.fat`, without requiring a previously exported build PATH.

The recovery-only DTB explicitly reserves 512 KiB at `0x80000000` with `no-map`
for the stock OpenSBI, following the pinned
[stock memory map](https://github.com/sipeed/LicheeRV-Nano-Build/blob/d4003f15b35d43ad4842f427050ab2bba0114fa5/build/boards/sg200x/sg2002_licheervnano_sd/memmap.py).
It does not depend on the vendor-only `riscv.fwsz` kernel parameter. The FIT
provides both `config-sg2002_licheervnano_sd` (the
[stock loader selection](https://github.com/sipeed/LicheeRV-Nano-Build/blob/d4003f15b35d43ad4842f427050ab2bba0114fa5/u-boot-2021.10/include/configs/mars-asic.h))
and `config-sg2002_licheervnano_sd_minimal` (the NanoKVM OS loader selection).

The Release workflow builds the installer in pull-request dry runs and whenever
an SD image is included, including releases triggered by a tag. For a release
without an image, `stock_installer` can include the migration package separately.
Public release checksums cover it, and publication retries retain the original
asset bytes.

Lint the scripts with:

```sh
shellcheck soc/sg2002/stock-install/install.sh soc/sg2002/stock-install/init \
  soc/sg2002/stock-install/S95nanokvm soc/sg2002/stock-install/offline-run.sh
```
