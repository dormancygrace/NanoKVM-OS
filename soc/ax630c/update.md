# Updating NanoKVM OS on a Pro

> [!WARNING]
> Updates have run on one Pro Desk with an LT6911UXC: packages with a new kernel, and the return from a kernel whose web interface or watchdog stopped. I tested power cuts only in an emulator.

A Pro takes the same updates as the SG2002: signed APK packages, with one OS version for all devices. An update replaces only the packages that changed. See [NanoKVM OS package updates](../../docs/UPDATES.md) for the Updates page, the command line and the channels. The repository of the Pro is `alpine/v3.25/ax630c`, because its packages differ from those of other chips with the same processor architecture.

## Install an update

Open **Settings → System → Updates**. Without internet access, download `NanoKVM-OS-<tag>-ax630c-offline.tar` from the release on a computer and choose it with **Install update from file**. Releases have this file from the second one with the Pro packages on.

The server and other services restart by themselves. A new kernel needs a restart of the device, and the page asks for it. After that restart the new kernel checks itself for up to five minutes: the web interface has to stay up for half a minute, and the network has to work if it worked before. Keep the power connected and do not restart during this time, because a restart before the check has passed counts as a failure.

Versions up to 5.4.0 Beta 3 have no packages. [Return to factory slot A](slot-b.md#return-to-slot-a) before using the [migration package](migration.md). Back up your files first. Migration erases `/data`.

## Undo an update

With **Advanced → Install updates on trial** turned on, a device installed with a version after 5.4 gets updates **on trial**, as the SG2002 boards do: until you press **Keep update**, any restart or power cut brings back the previous version, and after 15 minutes without an answer the device restarts by itself. See [Undoing an update](../../docs/UPDATES.md#undoing-an-update).

- A new kernel is prepared only after **Keep update**, and its own check follows at the next restart (below).
- Your settings are not part of the trial. They are on the partition beside the root file system, so changes you make during the 15 minutes stay after an undo.
- A device installed with 5.4 or earlier has an ext4 root, which cannot do this. It takes updates at once, as before. To change that, replace the root file system: update to a version after 5.4, restart, and wait until `nkos-slots status` shows only the slot. **An older kernel cannot start the new root.** Then unpack `rootfs.img.gz` from the slot B archive of the same version on the device and run

  ```sh
  cd /media/stock/nkos
  gunzip < /data/rootfs.img.gz > rootfs.img.new && sync && mv rootfs.img.new rootfs.img && sync && reboot
  ```

  Your settings stay. Packages that you installed yourself have to be installed again.

## If something goes wrong with a new kernel

| When | What happens |
| --- | --- |
| Power cut before the restart into the new kernel | The previous kernel starts and prepares the restart again. |
| The new kernel hangs, crashes or does not reach its check | The watchdog restarts the device into the previous kernel. |
| The web interface or the network does not come up with the new kernel | The device restarts into the previous kernel after five minutes. |
| Power cut after the check, while the second slot is written | The new kernel starts and finishes the copy. |

Only the kernel and the boot chain go back. The other packages stay at the new version. The Updates page says when that happened. The first-stage loader and the memory setup (`spl`, `ddrinit`) are never written.

**Beside a stock system** (the [slot B installation](slot-b.md)) NanoKVM OS has only slot B, so a new kernel replaces the old one there. If it does not start, the device ends in the stock system. Your settings stay on the stock root partition.

## How it works

The package `nanokvm-kernel` has the boot images and the modules in `/usr/lib/nanokvm/boot`. Its trigger runs `nkos-slots stage` (`rootfs/nkos-slots`) through `rootfs/activate-kernel`. `bringup/slots.sh` has the copying it shares with the migration.

A power-on always starts slot A, which stays as it is until the new kernel has proved itself.

The trial of the packages is [nkos-safe-update](../../firmware/alpine/safe-update/README.md), the same tool as on the SG2002, on the F2FS in `/nkos/rootfs.img`. During a trial the trigger leaves slot B alone (`rootfs/activate-kernel`), because the slots do not roll back with the root. **Keep update** runs it again.

1. `nkos-slots stage` makes the OP-TEE image with `nkos-optee`: the package has a template without the EIP-130 firmware, which comes from the first-stage loader of the device. The result has to match the checksum of the signed image.
2. The modules go to a directory of their own, `/lib/modules/.sets/ID`, and the boot images to slot B. The initramfs in the kernel partition has the ID of its modules, and at every start it points the link `/lib/modules/RELEASE` to them. The two slots can therefore have the same kernel with other modules, and going back needs no change of the modules. A package with other modules always has another kernel partition, so it goes through the trial too. A trial that runs with other modules than its own fails. U-Boot's header goes last and everything is read back. Then the slot register asks for one start of slot B.
3. In slot B `nkos-boot-ok` leaves the slot unconfirmed while the record in `/nkos/update-state` says `trial`, so any reset returns to slot A.
4. `nkos-slots boot` watches the server and the default route, and no update starts meanwhile. After that it records `commit`, clears the U-Boot header of slot A, copies slot B over it and writes the header back last. The first stage refuses a slot without the header and starts the other one, so a mix of two versions never runs.
5. If slot A starts after the trial, the update has failed. Slot B becomes a copy of slot A again.

`nkos-slots status` shows the running slot and the state of an update. The system log has the messages of `nkos-slots`.

## Building and testing

`build-packages.sh` builds the packages with the steps of the SG2002 (`platform/build.sh`). `packages.list` names the files, and `packages/` has the recipes that differ. `build-rootfs.sh` installs the packages in the image, which is only for the installation and the recovery. The [Release workflow](../../docs/RELEASE-NAMING.md) publishes them with every 5.x release.

`tests/test-slots.py` cuts the power at every write of an update, of its completion and of the way back, and checks what the device would start.
