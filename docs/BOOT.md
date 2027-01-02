# Boot chain, console and recovery

## Chain

1. **Boot ROM** (SG2002 mask ROM). It loads `fip.bin` from the FAT boot
   partition of the SD card (`/boot` in Linux) by that file name.
2. **FSBL** (BL2, in `fip.bin`, built from source: `soc/sg2002/fsbl/README.md`):
   DDR init, then OpenSBI and U-Boot from the same file. Its console banner
   is `FSBL Jb2829:nanokvm-os:sipeed-sdk <commit>`; the stock FSBL prints a
   Git hash and a build time instead.
3. **OpenSBI** (M-mode, see `soc/sg2002/opensbi/README.md`). It boots without
   a banner (`FW_OPTIONS=0x1`); Linux logs the SBI version.
4. **U-Boot** (S-mode). It reads `uEnv.txt`. If the boot partition holds an
   empty `boot.arm`, it deletes that file and boots `boot.once` (see One-shot
   image); otherwise, or if any of these steps fails, it loads `boot.sd`,
   checks its hashes and boots it. If `boot.sd` cannot be read or
   fails its hash check, it tries `boot.prev`, the image the last kernel
   update replaced; if that fails too, it resets the board, so the ROM's UART
   window comes back every few seconds (see Recovery).
5. **Linux** from `boot.sd` (a FIT: lz4 kernel, initramfs, board device tree),
   then the root file system on `mmcblk0p2`.

`nanokvm-bootloader` carries `fip.bin`; its trigger puts it on the boot
partition (`activate-bootloader`), so devices get a new bootloader with an
ordinary update. The kernel package rewrites `boot.sd`
(`nanokvm-activate-kernel`). The new image is written as `boot.new`, read
back from the card and renamed over `boot.sd`, so `boot.sd` is always there;
the result is read back again.
Both scripts sync the directory and then the file after a rename. FAT changes
the entry of a replaced file only when the file itself is written back, up to
half a minute later, and its old clusters are free by then.
Before that, the image being replaced is copied to `boot.prev`, but only when
it is known to be good: its hash, recorded in `boot.sd.sha256` when it was
installed, matches the card (a `boot.sd` with no records is the image the
device booted from). A damaged `boot.sd` therefore never replaces a good
`boot.prev`, and a wrong installed image is replaced by a copy of
`boot.prev`. A transaction that leaves the image unchanged writes nothing. `boot.prev`
keeps the previous kernel. An update leaves the modules of the running kernel on
the root, which is the one that `boot.prev` gets: apk would remove them with the
package, so its commit hook links them aside first (`nkos-safe-update keep`), and
without that copy the transaction does not start. From a release up to 5.4.0,
whose hook does not do this, `nanokvm-kmod.pre-upgrade` keeps them. The package
trigger puts them back. While a new kernel waits for its start or after it has
failed, `boot.prev` is still an older one, whose modules are gone.

An update on trial (`firmware/alpine/safe-update`) runs on a root mounted
with F2FS `checkpoint=disable`, which a reboot rolls back; `/boot` is not
part of that. While `/run/nanokvm/defer-kernel-activation` exists on such a
root, `nanokvm-activate-kernel` still checks the board profile, the kernel
release and its modules, but writes nothing to `/boot`: it records the
release in `/run/nanokvm/kernel-activation-deferred` and succeeds. `activate-bootloader` does the same.
`nkos-safe-update` sets the flag, and runs both activations once the update is
kept and committed. It also keeps the modules of the kernel the update
replaces, for the trial itself and for `boot.prev`.

## Services and helpers

On SG2002 and Pro, OpenRC starts services in dependency order. Use
`rc-service` for service operations. The server and the services share
commands in `/usr/libexec/nanokvm`. Their filenames do not set boot order.
On SG2002 the base and application packages require matching helper
interfaces so that an upgrade cannot leave the server calling removed paths.

For scripts and scheduled jobs that used the old numbered entry points,
use the following commands as root.

| Previous command under /etc/init.d | Now |
| --- | --- |
| `S95nanokvm restart` | `rc-service nanokvm-app restart` |
| `S03usbdev restart` | `rc-service nanokvm-usb restart` |
| `S30eth restart` or `S30wifi restart` | `rc-service nanokvm-network restart` |

On the Pro the first two were `nkos-server` and `nkos-usb` up to 5.4.0.

A service has the same name on every device. Most are one file for all chips
(`firmware/alpine/openrc`, listed in `platform/packages.list`), and a chip adds
what has to start before them in `/etc/conf.d`. `nanokvm-watchdog` is a file of
the chip: the boot loader of the Pro starts its watchdog, which the service then
takes over. The `nkos-*` services of the Pro are for its two slots and its
hardware.

Restarting the network service affects both Ethernet and Wi-Fi and can
disconnect a remote session. Restarting USB disconnects the gadget.
The files in `/usr/libexec/nanokvm` are internal implementation details.

## Start without video

The application (`nanokvm-app`), USB HID (`nanokvm-usb`) and the runtime
policy (`nanokvm-policy` before the server, `nanokvm-policy-late` after it)
need the storage setup and `nanokvm-board`, which fails only when the
settings recovery it runs first fails (docs/SETTINGS-RECOVERY.md): then the
restored configuration cannot be used and they stay stopped. The board's
hardware steps (configuration, identity, receiver detection) and the media
modules do not stop them: if one fails, the board warns and the server
still starts, without video if need be, so settings, updates, ATX power and
the keyboard and mouse stay reachable. The receiver model is probed once
per chip and kept (`/var/lib/nanokvm/device/hdmi_version`, with the chip UID in
`/var/lib/nanokvm/device/hdmi_uid`); a boot does not touch I2C4 for it again, and
`/usr/libexec/nanokvm/hardware re-detect` probes it anew. The probe distinguishes bus errors from missing addresses. It accepts LT6911D only after
three replies at 0x2b paired with three negative answers at 0x44. On an uncached PCIe
start, three consecutive I2C failures (`ETIMEDOUT` or `EAGAIN`) trigger a short
reset. If the next probe fails the same way, boot tries one extended reset.
With a dead bus this holds up the start, network included, for 11 to 17 seconds,
at every boot until the model is known. If it remains unknown, automatic capture
retries identification at runtime, every second at first and then every 10 seconds,
and selects the receiver protocol and interrupt edge once the bus responds.
The hardware watchdog needs only the storage setup: its daemon feeds it on its own timer, so a failed
application does not turn into a reboot loop.

## One-shot image

`boot.once` is a boot image for one boot, for trying a kernel. It is armed
by a second file, an empty `boot.arm`. When U-Boot finds an empty
`boot.arm`, it deletes it (`fatrmempty`, patch 0016), and only when the
deletion succeeded does it load and start `boot.once`. Whatever ends that boot (a panic before `/init`, a
reset, a power cycle), the next one starts `boot.sd`, which the trial never
touched. An image that fails its hash check is not started, and the request
is already used up. When `boot.arm` cannot be deleted (a write error),
`boot.once` is not started and `boot.sd` boots.

U-Boot never deletes `boot.once` itself. Its FAT driver frees a file's
clusters before it removes the directory entry, so a power cut in between
would leave an entry that points at free clusters. An empty file has no
clusters: deleting `boot.arm` is one write of its directory entry, and a
power cut leaves the request either still armed or used up. For the same
reason `fatrmempty` deletes only a regular file of zero length whose start
cluster is zero. Anything else called `boot.arm` (a file with content, a
directory, an entry that still owns a cluster) stays as it is, nothing is
written, and `boot.sd` boots.

Whoever arms a trial writes `boot.once` completely, then creates
`boot.arm`, and removes `boot.once` from Linux afterwards; without
`boot.arm` a leftover `boot.once` is never booted.

A new kernel is tried this way when its release differs from the running one:
from the package trigger (`nkos-safe-update kernel`), or once an update on
trial is kept (docs/UPDATES.md). `activate-kernel once` writes the files.
On the boot that follows, `nkos-safe-update` waits until the server listens and
the default route is back, then installs the image as `boot.sd`. If that does
not happen within 5 minutes, it reboots into the previous kernel. A power loss
during the check is not held against the kernel: it is tried once more.

A kernel that hangs before `/init` without panicking still needs a power
cycle: the bootloader does not arm the watchdog.

## What the ROM does

The ROM reports each step on the UART console:

- **Every boot** first offers about 1 s to a UART download (`URPL`), then
  initializes the SD card (`SDI`) and loads `fip.bin` (`BS/SD`).
- **`fip.bin` missing:** it tries SPI NAND (`SNF`), waits about 1 s for a USB
  download (`USBI`, `USBW/1000`), tries eMMC (absent on these boards), reports
  `Boot failed (8)`, and about 5 s later its watchdog resets the board. The
  cycle repeats every 8.6 s. It does not look for any other file name.
- **`fip.bin` with a bad header:** `PARAM1 magic` error, then
  `DL cancelled. Load flash.` It skips the USB window, fails on eMMC and the
  watchdog resets it: the same loop, with the UART window only.
- **`fip.bin` cut short:** the FSBL starts and initializes DDR, then fails
  the OpenSBI checksum (`monitor_cksum`), and the loop is the same as for a
  bad header.

So a damaged `fip.bin` never boots, and the board never stops retrying: a
download at the start of the next cycle always gets a chance.

## U-Boot console and uEnv.txt

U-Boot boots at once (`bootdelay` is -2): there is no countdown to stop on the
serial console. Before it would start, it reads `uEnv.txt` on the boot
partition and takes two variables from it, ignoring any other:

- `bootdelay=1` opens a one-second window to stop autoboot with a key on the
  serial console (115200 8N1); `0` stops only on a key already sent.
- `extraargs=...` is appended to the kernel command line.

The file can be edited from Linux or, with the card in a reader, from a PC.
Images write a commented template.

The boot log on the serial console is short on purpose (each character costs
87 us at 115 200 baud): the ROM's own lines, the FSBL banner and
`DDR BIST PASS`, the U-Boot banner, then Linux. Errors still print. The
details (FIT images and hashes, `N bytes read`, relocation) are `debug()`
output: a U-Boot built with `DEBUG` defined in the file concerned prints
them again, as an FSBL with `LOG_LEVEL := 3` prints its step marks.

## Boot logo

After `uEnv.txt`, U-Boot loads `oled-logo.bin` from the boot partition and
draws it on the OLED with `nkoled`, about 0.6 s after the FSBL starts
(1.5 to 2 s after power-on, behind the ROM's UART window); the logo
stays until kvm_system takes over the display. Without the file the display
stays dark. The file holds the panel's initialization and the logo frame as
I2C writes (`soc/sg2002/scripts/gen-oled-boot-logo.py`, the same commands as
kvm_system). `nanokvm-bootloader` carries one per board in
`/usr/lib/nanokvm/bootloader/oled`; `activate-bootloader` copies the
board's own when the package is installed or upgraded on a selected board,
and `activate-kernel` when it activates a board's boot image, so a new card
shows its logo from the first boot after the board is selected. Beta, Lite and PCIe have their
panel on GPIO I2C, which `nkoled` drives; Alpha's is on a hardware I2C
controller, so Alpha has no logo. The logo adds about 15 ms to the boot.

## Testing a FIP without writing it

The SDK's ROM UART download tool (target `cv181x`, 1500000 baud), given a
directory with the candidate `fip.bin` and an empty `partition_sd.xml`, loads
the FIP into RAM at the ROM's UART window; nothing is written to the card.
Start it, then reset the board. Its U-Boot starts with the SD pads that the
ROM sets only for an SD boot left unset; before reading the card, set them:

```
mw.l 03001038 0 1       # SD0_PWR_EN mux
mw.l 030001f4 1209 1    # SD power
mw.l 03001a04 44 5      # CMD and D0-D3 pads
mmc rescan
```

These are the values the ROM leaves after a normal SD boot (the CLK pad
`0x03001a00` reads 0x48 in both cases). Then `run bootcmd` boots Linux from
the card.

Our U-Boot has `CONFIG_BOOTDELAY=-2`; the delay comes from `uEnv.txt` on
the card, which this U-Boot cannot read before the pads are set. It
therefore cannot be stopped: its `bootcmd` fails, it resets, and the board
boots the card's own FIP, which looks like a successful test. For a test
that needs the prompt, build the candidate once more with
`CONFIG_BOOTDELAY=5` (OpenSBI and the other components stay byte-identical;
compare `images/opensbi/fw_dynamic.bin`) and check the console for
`Hit any key to stop autoboot` and no second `FSBL` line.

## Updating fip.bin

`nanokvm-bootloader` installs `/usr/lib/nanokvm/bootloader/fip.bin`.
After the transaction its trigger (`/usr/libexec/nanokvm/activate-bootloader`):

1. does nothing when `/boot/fip.bin` already has the package's SHA-256, when
   `/etc/nkos/bootloader-update.disabled` exists, or during image assembly;
   it refuses while recovery is active (`/boot/rec`);
2. writes `/boot/fip.new`, flushes it and checks its SHA-256 as read from the
   card (direct I/O, not the page cache); on a mismatch it removes it and
   leaves `fip.bin` alone;
3. renames `fip.bin` to `fip.prev` (after removing an older `fip.prev`), then
   `fip.new` to `fip.bin`, flushing after each step, and checks the result;
4. asks for a reboot.

If activation fails after moving the old file, it attempts to restore
fip.prev and still reports failure. If rollback also fails, repair
/boot/fip.bin before rebooting.

No rename replaces an existing file. Between completed, flushed steps the
boot partition has the old `fip.bin`, the new one, or none; with none the ROM also offers its
USB window. `fip.prev` is what recovery puts back. The ROM ignores both other
names. FAT is not journaled: a power cut during a metadata write can also
damage the filesystem, so these steps cannot guarantee power-loss safety.

## Recovery

**SSH when the server does not start:** SSH is off by default, and the web UI
is where it is turned on. If the server does not listen steadily on its own
ports within 3 minutes after the application service started,
`nanokvm-rescue` starts SSH anyway, also with the default root password,
since an image can fail on some board before anyone logged in. It logs this
(also to the kernel log), marks it in `/run/nanokvm/ssh-rescue` once sshd
runs, and the SSH settings show it with a button to stop SSH. It lasts until
the next restart. Turning SSH on or off during the boot ends a rescue that is
still waiting.

**With a card reader:** remove the card, copy a good `fip.bin` to its FAT boot
partition, verify the hash.

**Without one, over UART** (works for a missing, a bad-header and a truncated
`fip.bin`): run the ROM UART download tool with a
good FIP; it catches the next cycle of the ROM's loop, with no power cycle.
Set the pads, `run bootcmd`, and in Linux put the good file back
(`mv /boot/fip.prev /boot/fip.bin`, or copy one over SSH). From that U-Boot
alone: `fatload mmc 0:1 0x85000000 fip.prev; fatwrite mmc 0:1 0x85000000
fip.bin ${filesize}`.

**Over USB:** when `fip.bin` is missing, the ROM also waits 1 s per cycle for
a USB download (VID:PID 3346:1000). NanoKVM OS does not support this path.

Do not attempt OTP/eFuse changes.

The assembled SD image is for a separate test card or a deliberately approved
reimage; writing it erases the destination card's partition table and files.
A FIP-only upgrade preserves the installed OS and user data.
