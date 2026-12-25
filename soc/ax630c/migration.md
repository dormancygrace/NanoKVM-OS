# Migrating a NanoKVM Pro from the stock system

> [!WARNING]
> The package has migrated one Pro Desk with an LT6911UXC, in about four minutes. I tested it over SSH, not through the page of the stock system, and I tested power cuts only in an emulator. Use a test device with physical access and a copy of Sipeed's `.axp` recovery image.

The package `nanokvm_pro_<version>.tar.gz` replaces Sipeed's system on the eMMC with NanoKVM OS. It rewrites both boot slots and formats the root partition. The result is the [full eMMC image](README.md#full-emmc-image) with your settings, installed from the running stock system without opening the case. To keep the stock system beside NanoKVM OS, use the [slot B installer](slot-b.md) instead.

**There is no way back from the device itself.** Sipeed's `.axp` image returns the stock system through the boot ROM's USB download mode. The USB disk mode of the stock U-Boot is gone after the migration. This package runs only on the stock system. NanoKVM OS then [updates itself](update.md).

## What is erased and what stays

Everything on the eMMC goes: the stock system, its packages, `/root`, `/home` and **all files in `/data`**, disk images included. Copy what you need first. The two first partitions, `spl` and `ddrinit`, are never written.

| Setting | After the migration |
| --- | --- |
| Ethernet MAC address, static address (`/boot/eth.nodhcp`), host name, time zone | Kept |
| SSH host keys, root's `authorized_keys`, SSH on or off | Kept |
| Root password for SSH | Kept if the hash is MD5, bcrypt, SHA-256 or SHA-512. NanoKVM OS cannot check yescrypt (`$y$`). SSH then takes keys only, until you change the web password. |
| Wi-Fi network | Kept if `/etc/wpa_supplicant.conf` has a plain name and passphrase |
| Tailscale | The node keeps its identity. If it is connected, NanoKVM OS installs Tailscale on the first boot. |
| Web login | Starts as `admin` / `admin` and asks for a new password, which also becomes root's |
| WireGuard | Not carried over. If you reach the device only through that tunnel, you lose it: import the configuration again from the local network. |
| Web interface settings, USB settings, custom EDIDs, scripts, `sshd_config` | Not carried over |

If the device already has the slot B installation, all of its settings are carried over instead, with its host name, web login and SSH keys. Root's password still comes from the stock system. [Return to slot A](slot-b.md#return-to-slot-a) first.

## Requirements

- A NanoKVM Pro on the stock system in slot A with the stock partition layout.
- About 1.5 GiB free on `/`, besides the package itself.
- An empty `/data` that can be read completely. Over SSH, `--erase-data` confirms that its files can go.
- Stable power and wired Ethernet.

The package refuses anything else before it writes.

## In the stock web interface

This needs stock application 1.2.16 or newer. Older versions take the package over SSH.

1. Download `nanokvm_pro_<version>.tar.gz` and check it against the `SHA256SUMS` file of the release.
2. Delete the disk images on the device.
3. Upload the package as a manual application update and confirm it. A refusal shows its reason in the update dialog, and in `/var/log/nanokvm-migration.log`.
4. The page loses its connection when the device restarts. Wait a few minutes and open `https://DEVICE-IP/`.

## Over SSH

Copy the package to the device and run as root:

```sh
tar xf nanokvm_pro_<version>.tar.gz
dpkg-deb -e nanokvm_pro_<version>/pikvm_<version>_arm64.deb migration
bash migration/migrate.sh --check
bash migration/migrate.sh --install
```

`--check` writes nothing to the partitions. `--install` prepares the migration and restarts the device. Add `--erase-data` to either one if `/data` has files that can go.

## If the power goes

| When | What happens |
| --- | --- |
| Before the restart | The stock system starts. Run the package again, or `migrate.sh --cancel` to remove what it prepared. |
| After the restart, while the new system is checked | The stock system starts, unchanged. `migrate.sh --status` says that the migration did not run. |
| While slot A and the root partition are written | The device continues on the next start. The first one takes a little longer, because the first stage loader has to give up on slot A. |

## Rescue over the UART

A device that no longer starts either system can still be reached from its UART console (115200 8N1), as long as one slot has its U-Boot. On a Linux computer with that serial port:

```sh
soc/ax630c/tools/uart-rescue.py /dev/ttyUSB0 shell
```

Then restart the device. The script stops U-Boot and starts the kernel of a slot with a root shell in RAM. If the kernel of this slot is damaged, use the other one with `--slot A` or `--slot B`. The shell gets an address by DHCP. It mounts nothing, so it can write partitions back from copies on a web server in the network:

```sh
wget -O /tmp/image http://SERVER/mmcblk0p14.img
sha256sum /tmp/image
dd if=/tmp/image of=/dev/mmcblk0p14 bs=1M conv=fsync
```

I tested the shell, its network, and reading and writing an unused partition on a real Pro. Save the partitions 1 to 16 before the migration if you want this way back. They do not contain the stock root file system: only the `.axp` image brings the whole stock system back.

## How it works

The stock system cannot format the partition it runs from. The migration has two halves, and the state between them is in the `logo_b` partition.

1. **On the stock system**, `tools/migrate.sh` checks the board, the layout and the slot. `tools/migrate-stage.py` puts the compressed root partition into files whose blocks all lie behind the part that will be written. It writes their positions, the checksums and an archive of the settings to `logo_b`, and reads everything back past the page cache. Then the boot images go to slot B, as in the slot B installation. The stock system in slot A is still complete.
2. **In the initramfs of slot B**, `bringup/nkos-migrate` checks everything again and unpacks the new system once without writing it. A mistake up to this point returns to the stock system. Then it records the commit.
3. It clears the U-Boot header of slot A, copies the other images from slot B, and writes the header last. The first stage refuses a slot without that header and starts the other one, so a mix of both systems never runs.
4. It writes the root partition, compares it with its checksum and unpacks the settings.
5. It clears `env`, `logo`, `boot` and `logo_b`, which held the settings, and boots NanoKVM OS. The first boot leaves the system 2 GiB on a 16 GB eMMC or 4 GiB on a larger one, and makes an [exFAT partition for `/data`](README.md) of the rest.

The migration starts only in the restart that the installer asked for: bit 25 of the slot register, which a power cut clears. A forgotten preparation cannot start on its own later.

## Building and testing

`build-release.sh` makes the package after the slot B archive. `build-migration.sh OUT SLOT_B_TAR ROOTFS_IMG VERSION` makes it from finished parts. The archive has the layout of a stock application update: `pikvm`, `kvmcomm` and `nanokvmpro` packages with their checksums. The migration is in the control archive of the first one, and its `preinst` restarts the device before dpkg replaces a stock file.

`tests/test-migration.py` cuts the power at every write of the second half and checks what the device would start.
