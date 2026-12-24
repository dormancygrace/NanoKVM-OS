# Rescue system

A small system for repairs on the SG2002 devices. It opens a web page on the
device's address when NanoKVM OS itself does not start.

It is part of the kernel image on the boot partition (`boot.sd`) and uses
nothing from the system partition. An update of the kernel replaces it, after
the new image has worked once ([Updates](UPDATES.md)). `boot.prev` holds the
one before.

## When it starts

- The system partition cannot be mounted, also after an automatic repair.
- Three starts in a row failed. A start is good when the web interface answers,
  or when the device is shut down or restarted in order. Switching the power off
  and on during three starts therefore opens it too.
- The boot partition holds an empty file `rescue`. Create it over SSH
  (`touch /boot/rescue`, then restart) or with the card in a computer. It works
  once.

If the kernel itself does not start, the rescue system cannot either. U-Boot
then uses `boot.prev` when `boot.sd` cannot be read ([Boot chain](BOOT.md)).

## The page

Open `http://` and the usual IP address of the device. The rescue system uses
Ethernet only, with the same MAC address, host name and fixed IP address as
NanoKVM OS. A fixed address on a VLAN, and Wi-Fi, do not work. Without a DHCP
server the address is `192.168.90.1`. The serial console shows it and has a
shell.

Sign in as `root` with root's password, which is the web password of the device
owner. If the system partition cannot be read, it is the password at the last
good start, change in the web interface or orderly restart. The page is open to
everyone on the network only if the system has had no good start yet. The
connection is not encrypted.

| Action | What it does |
|---|---|
| Start the main system | Restarts. Happens by itself after 15 minutes without a visitor if the system partition can be read |
| Check and repair the disk | `fsck.f2fs` on the system partition |
| Go back to the previous kernel | Swaps `boot.sd` and `boot.prev`. Again swaps them back. The page says so when the system no longer has the modules of that kernel: video and Wi-Fi then do not work |
| Reset settings | Renames `/etc/nkos`, so that the next start uses the defaults. The network files on the boot partition stay |
| Reinstall NanoKVM OS | Replaces the system partition, with the settings and logs on it, with the one in the `.img.zip` of a release, and writes its kernel and bootloader. The data partition stays, and so does the bootloader if its updates are switched off ([Boot chain](BOOT.md)) |

A reinstallation that breaks off leaves the device without a main system. The
rescue system then starts every time until a repeated one is through, which still
leaves the bootloader alone if its updates were switched off.

To export the whole card over USB instead, hold the User Key while the device
starts.

## Implementation

- `soc/sg2002/boot/init` counts the starts in `/var/lib/nkos-boot/tries` and
  hands over to `soc/sg2002/boot/rescue/rescue`.
- `nanokvm-boot-ok` clears the count, and keeps the MAC address, the host name,
  the hash of root's password and whether bootloader updates are switched off in
  `/boot/rescue.net`. Only root can read `/boot`.
- `activate-kernel` writes the release of `boot.prev` to `/boot/boot.prev.release`.
- BusyBox `httpd` serves `index.html` and the script `api`. Requests that change
  something need the header `X-Rescue: 1`, which other sites cannot send.
- The hardware watchdog runs in the rescue system too.
