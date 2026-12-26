# NanoKVM Pro slot B installation (historical beta)

> This page documents the 5.4 beta releases. From 6.0.0 on, use the [migration package](migration.md). If you already installed a beta, [return to slot A](#return-to-slot-a) first.

To replace the factory system instead of keeping it in slot A, see [Migrating a NanoKVM Pro](https://github.com/dormancygrace/NanoKVM-OS/blob/main/soc/ax630c/migration.md).

This package is for a first installation from Sipeed's running NanoKVM Pro system in slot A. I installed from factory slot A on an AX630C Pro Desk with LT6911UXC after removing the earlier /nkos installation. I verified the return to A and a second start of B. I have not tested recovery after a power cut. Use a test device with local access. Skip this package on SG2002 boards, a modified partition layout, or a system already using /nkos.

The installer overwrites the five boot components in slot B and creates /nkos on the factory root filesystem. It adds an early systemd service on the factory root filesystem (p17). It preserves the boot partitions of A, SPL, DDR initialization and the partition layout. It reads the EIP-130 firmware from the installed SPL, reconstructs BL32 in RAM and requires a byte-for-byte match with the signed build. A different firmware revision stops installation before writes. The archive contains no SPL or full eMMC image.

## Before installation

Save any data you need on another machine, including any previous slot B images. Have a copy of the appropriate factory recovery image, a USB data cable and physical access to the board. Use stable power and wired Ethernet. Confirm that you can sign in to the factory system and that its root login is private. The new system inherits the factory root login and Ethernet address on this installation path. Its SSH host key changes. Verify it locally before trusting a new key.

Download **`5.4.0-pro-beta.3.tar`** and **`SHA256SUMS.v5.4.0`** from [NanoKVM OS v5.4.0](https://github.com/dormancygrace/NanoKVM-OS/releases/tag/v5.4.0). The Pro Desk installer is Beta 3. It requires a first install from slot A and cannot update an earlier beta in place. Later versions take [package updates](https://github.com/dormancygrace/NanoKVM-OS/blob/main/soc/ax630c/update.md).

For a local build, use `sha256sum -c nanokvm-pro-slot-b.tar.sha256` and extract `nanokvm-pro-slot-b.tar` instead. Both archives extract to the same directory.

The archive checksum detects corruption. Authenticate the release separately before running any code as root. Put the archive and checksum in a private directory on the factory filesystem, outside /nkos. With at least 1.75 GiB free after extraction, run as root on the Pro.

```sh
archive=5.4.0-pro-beta.3.tar
awk -v file="$archive" '$2 == file {print $1 "  " file}' SHA256SUMS.v5.4.0 | sha256sum -c - &&
    tar xf "$archive" && cd nanokvm-pro-slot-b && bash install.sh --check
```

The check performs no partition writes. Continue only on success. Do not run a vendor update at the same time.

```sh
bash install.sh --install
```

Wait for confirmation that slot B is ready, then run `reboot`. If installation stops before confirmation, stay in the factory system. Check the reported error and use `/etc/init.d/S99checkboot systemA` before restarting. An interrupted installation can leave an incomplete slot B. The installer refuses to replace an existing /nkos directory.

## After a power cut

The factory SPL forgets the selected slot when power is removed. It starts A first. The factory Linux service `nkos-slot-b.service` checks for a plain A selection and an unused `/nkos/boot-once` marker. It selects B with the vendor boot utility and requests a reboot. Expect an extra startup before NanoKVM OS appears. A normal reboot from a confirmed B goes straight to B.

Each marker permits one attempt. The installer and the service link the marker to `/nkos/attempted` before requesting B. The initramfs in B removes `boot-once`. Once SSH starts or the configured policy skips it, B creates a new marker. If SSH is on and does not start, B creates it when the web server answers. If B fails early, A sees either the same file or no marker and stays in the factory system. A power cut during an unconfirmed boot can also leave the device in A. Check the cause before [starting B again](#start-the-installed-system-again).

The redirect needs the factory bootloader to start Linux. If a serial adapter interrupts autoboot, the service cannot run. I tested the slot register state seen after power loss with a software reset. A physical power cycle remains unverified.

## Return to slot A

On a successful boot the new system confirms B after applying the SSH policy. A disabled SSH service is allowed. Confirmation precedes the web server, except when SSH is on and does not start: then B is confirmed once the web server answers, and without it the device restarts into A after 180 seconds. A new installation starts with SSH off, as on every NanoKVM; an installation that has settings keeps its choice. If SSH is off and the web server fails to start, B remains selected and `nanokvm-rescue` opens SSH for the repair. Keep SSH enabled until you have verified web access after an upgrade. If it cannot confirm, the loader can fall back to A on reset. This depends on a working factory slot and watchdog. To request a return from the installed system, verify that /media/stock/nkos/carrier is absent, then run as root.

```sh
test ! -e /media/stock/nkos/carrier && rm /media/stock/nkos/boot-once && sync && reboot
```

The intermediate boot waits 300 seconds for SSH diagnostics before it restarts into the factory system. Allow additional time for both boots. This keeps the new slot B contents and /nkos files. It does not restore the previous contents of B.

## Start the installed system again

After the return above, sign in to the factory system in A. The following commands select the installation that is already in B. Use them only with the same slot contents and /nkos directory that you just tested.

```sh
test -s /nkos/rootfs.img && test ! -e /nkos/carrier &&
    touch /nkos/boot-once &&
    { test /nkos/boot-once -ef /nkos/attempted || ln -fT /nkos/boot-once /nkos/attempted; } && sync &&
    /etc/init.d/S99checkboot systemB && reboot
```
