# Starting a NanoKVM Pro from an SD card

A NanoKVM Pro Desk can run NanoKVM OS from a microSD card and leave its eMMC as it is. That helps to try the system, to repair or rewrite the eMMC, or to get back a board whose eMMC no longer starts. The slot of the ATX model is inside the case.

This has not run on a board yet. I checked the image without one, and in an emulator U-Boot's commands read the kernel of both slots from it.

## Make the card

The card needs 1 GB or more, and everything on it is erased. The image takes 892 MB. The system has about 180 MB free on every card, and `/data` gets what is left of the card, only about 50 MB on one of 1 GB. Write `Pro-SD-NanoKVM-OS-<version>.img.xz` with Etcher, Rufus or, on Linux:

```sh
xz -dc Pro-SD-NanoKVM-OS-v6.0.0.img.xz | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress
```

A NanoKVM Pro that runs from its eMMC can write the card itself: **Files → SD card → Write an image → NanoKVM OS, latest release**. It downloads the image to `/data`, checks the SHA-256 that GitHub publishes, and only then changes the card. It also writes other `.img` files from `/data`, packed with gzip, xz or zstd too. An image that a virtual drive has is refused, and the start of the file is read and unpacked before anything on the card changes. The first MiB comes last, after the rest has been read back and compared, so a card whose writing was cut short does not look like a system. If the file changed while it was read, the card gets no first MiB either.

A computer then shows one small volume, `NANOKVM`, with the file `boot.bin`. Leave both as they are.

## Start from the card

The User button is marked `USR`. It sits between the USB-C ports `ATX` and `PWR`, on the back of the Desk and on the slot bracket of the ATX model. The other one, `RST` between `PWR` and `HID`, is the reset button. Sipeed has pictures of the [Desk](https://wiki.sipeed.com/hardware/en/kvm/NanoKVM_Pro/desk_start.html) and the [ATX model](https://en.wiki.sipeed.com/hardware/en/kvm/NanoKVM_Pro/atx_start.html).

1. Disconnect all USB-C cables, because the Pro can get its power from more than one, and put the card in. On the Desk the slot `TF CARD` is on the back, below `HDMI IN`. The first Desk boards do not notice a card that is inserted while they run.
2. Hold the User button, connect the power and release the button after a second or two.

The system on the card is a new installation with its own settings. The web interface starts with `admin` / `admin` and asks for a new password. The first start takes longer, because it makes the data partition. The Ethernet address comes from the chip, as after a full eMMC image, so the router may give another IP address than to the system on the eMMC.

A restart should return to the card. After a power cut the board starts from the eMMC, unless the button is held again.

One thing outside the card changes. The HDMI receiver keeps the monitor profile (EDID) in its own flash, and the first start writes the one of NanoKVM OS there, as every new installation does. The system on the eMMC then shows the connected computer that profile too, until you choose another one there.

## Choose without the button

As root, in the system on either side:

```sh
nkos-boot-from          # where this system started: card or emmc
nkos-boot-from card     # the next restart starts from the card
nkos-boot-from emmc     # the next restart starts from the eMMC
reboot
```

It holds until the power is cut. `nkos-boot-from card` refuses a card without NanoKVM OS: with nothing to start from, the chip waits for a USB download until somebody cuts the power. A damaged card ends the same way, so do this remotely only with a card that has started before.

## The eMMC from the card

The system always runs from `mmcblk0`. Started from the card, that is the card, and the eMMC is `mmcblk1` with the same partition numbers. Updates, settings and `/data` stay on the card.

### Install it there

**Settings → System → Updates → eMMC** puts the system of the card on the eMMC, with its settings, passwords and keys, and then restarts from there. Nothing is downloaded. As root, `nkos-install-emmc install` does the same, and `nkos-install-emmc status` tells what the eMMC holds. **This has not run on a board yet, and neither has the start from a card that it needs.**

- A stock system is erased completely, its files in `/data` too. The `/data` of an earlier NanoKVM OS stays, unless you choose to erase it (`install wipe`). The new system then only mounts it and never formats it. If the volume there cannot be recognized, the installation stops before it changes anything, and you choose between repairing and erasing it.
- It refuses while an update waits for its restart, and when the two boot slots of the card differ.
- U-Boot's headers in both slots go first and come back last, one sector each, after everything else has been read back and compared. In between, the eMMC does not start. After a power cut hold the User button while you connect the power, and install again from the card. `tests/test-install-emmc.py` cuts the power at every write and checks that the eMMC then holds either no system that starts or a whole one.
- The first-stage loader of the eMMC stays if both its copies are the same and it has the security firmware that kernel updates need. Otherwise the one of the card replaces it.

`nkos-boot-from emmc` refuses an eMMC on which the installation did not finish: it checks both sums of U-Boot in each slot. The button in the web interface also refuses while an update or a settings recovery of the system on the card runs or waits for its restart.

### By hand

To inspect the eMMC of a NanoKVM OS or stock system without replaying the ext4 journal, mount it read-only. If the system did not shut down cleanly, the files may be inconsistent.

```sh
mount -t ext4 -o ro,noload /dev/mmcblk1p17 /mnt
```

Unmount it with `umount /mnt` before writing an image.

To replace everything on it with the full image that [`build-image.sh`](README.md#full-emmc-image) makes, stock system and settings included:

```sh
xz -dc nanokvm-pro-emmc.img.xz | dd of=/dev/mmcblk1 bs=4M conv=fsync
```

## How it works

The boot ROM decides from a pin that the User button pulls at power-on. With the button held it looks for `boot.bin` on a FAT volume of the card, and without one it waits for a USB download. It needs nothing on the eMMC.

The card has the partitions of the eMMC at the same places. The FAT volume with `boot.bin` lies in the partition `boot` (p16), which is empty on the eMMC, and a partition table in the first sector names it for the ROM. That sector belongs to the first copy of the first-stage loader, which nothing starts from there.

`boot.bin` is the first-stage loader with one patch, [`boot/spl/sd.patch`](boot/spl/sd.patch). The SDK's own loader for cards reads U-Boot, TF-A and the rest as files, one set of them. This one reads the partitions of the slot, as on the eMMC, so [kernel updates](update.md) with their trial and fallback work on a card too. It trains the DDR itself, as the one of the eMMC does with an empty `ddrinit` partition.

The loader leaves a note in on-chip RAM that it came from a card. U-Boot then reads the card, swaps the two MMC aliases in the kernel's device tree, which makes the card `mmcblk0`, and adds the partitions of the eMMC to the command line. The U-Boot of the image does all this; one from before it starts the eMMC.

Sipeed's [SD card image](https://wiki.sipeed.com/hardware/en/kvm/NanoKVM_Pro/faq.html) and [scpcom's](https://github.com/scpcom/ax620e-bsp-build) start the same way, with files on the FAT volume and the root file system in a second partition.

## A card for files

While the Pro runs from its eMMC, a card in the slot is a second place for files: Files, then SD card. The server mounts it when the page first asks for its files, exFAT or FAT, the largest such partition, without devices, set-user-ID and execution. This has not run on a board yet either.

- **Eject** writes everything to the card and unmounts it. It refuses while a file on the card is open. The card stays unmounted until it is put in again or **Connect** is pressed.
- **Format** erases the card and makes one exFAT volume, `NANOKVM-SD`, that starts at 4 MiB. The request names the card that the page showed by the kernel's number of its insertion, so a card that was exchanged meanwhile is refused.
- **Give to the computer** puts the whole card into a free virtual drive as a USB disk, which the computer can read, change and format. Meanwhile the NanoKVM neither mounts nor formats it. Eject the disk on the computer, then press **Take back**: the server flushes the card and reads its partitions again. If either fails, the page says so and the card stays unavailable until **Take back** succeeds or the card is formatted. Restarting the NanoKVM takes it back as well.
- `.iso` and `.img` files on the card are listed in the Images menu next to those of `/data` and go into a virtual drive from there, without a copy on the eMMC.
- **Automatic copies** go to the folder `NanoKVM` on the card. Each kind has its own switch, and all are off at first. A new card gets everything at once, and an ejected card is left alone. Old copies make room for new ones, 64 MiB stay free, and files that are not from the NanoKVM are never touched. With such files in `NanoKVM/logs` no logs are copied until you move them.
  - `settings`: a backup every day or week, encrypted with a password you choose. The last 10 stay. **Settings → System → Backup & reset** restores one. The password is kept on the NanoKVM in `/etc/nkos/card-copies.json`, which only root can read.
  - `crashes`: the videos that the incident recorder saved, up to 20, and `kernel-crashes`, the logs of the NanoKVM's own kernel crashes. They stay on the card after they are deleted on the NanoKVM. A kernel crash appears on the card only when all of its files are there.
  - `logs`: the system, kernel and application logs of the last three starts, every 10 minutes, without the lines that may hold a password or key. They are not encrypted.
- A card pulled out without ejecting loses what was not written yet. The server looks every five seconds, drops its mount, and takes the card and the images on it out of the virtual drives.
- A card that starts NanoKVM OS is shown as such. Its files are not, and it can only be formatted.

Nothing of this appears when the Pro runs from the card, or on Lite, Cube and PCIe, whose system is on the card itself.
