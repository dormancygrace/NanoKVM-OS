# Updating NanoKVM OS on a Pro

> [!WARNING]
> I tested an update and the return from a version that does not work in an emulator, and power cuts in a separate test. Updates have not run on a real Pro yet.

An update replaces the whole system: the boot images and the root file system, always as one set. It is installed beside the running system and tried with the next restart. If the new version does not work, the device goes back to the previous one by itself.

## Install an update

Open **Settings → System → Updates**. **Check for updates** looks at the list of the selected channel, **Install updates** downloads and prepares the new version. Without internet access, download `NanoKVM-OS-Pro-<tag>-update.tar` from the release on a computer and choose it with **Install update from file**.

The running system stays as it is until you restart the device. The new version then checks itself for up to five minutes: the web interface has to stay up for half a minute, and the network has to work if it worked before. Keep the power connected and do not restart during this time, because a restart before the check has passed counts as a failure. The Updates page says when the device had to go back.

The first update needs a version that already has this updater. Versions up to 5.4.0 Beta 3 do not have it. Install those again with the [migration package](migration.md) or the [slot B installer](slot-b.md).

## What stays and what goes

| | After an update |
| --- | --- |
| Settings, accounts, SSH keys, host name, network, `/data` | Kept |
| Alpine packages you installed and services you enabled | Installed and enabled again after the restart, from the repositories. This needs the network. |
| Other changes to system files | Gone, because the root file system is new |
| First stage loader and memory setup (`spl`, `ddrinit`) | Never written |

An update needs about 1.3 GiB of free storage beside `/data`.

## If something goes wrong

| When | What happens |
| --- | --- |
| Power cut before the restart, or before the new version has passed its check | The previous version starts and removes the update. Install it again. |
| The new version hangs, crashes or does not reach its check | The watchdog restarts the device into the previous version. |
| The web interface or the network does not come up | The new version restarts into the previous one after five minutes. |
| Power cut after the check, while the second slot is written | The new version starts and finishes the copy. |

**Beside a stock system** (the [slot B installation](slot-b.md)) NanoKVM OS has only slot B, so an update replaces it there. If the new version does not start, the device ends in the stock system. The previous NanoKVM OS does not come back. Your settings stay on the stock root partition.

## How it works

`rootfs/nkos-slots` does the work, and `bringup/slots.sh` has the copying it shares with the migration.

A power-on always starts slot A, and slot A uses `/nkos/rootfs.img`. This pair stays untouched until the new version has proved itself.

1. The server checks the signature of `SHA256SUMS` in the archive against the release key in `/etc/apk/keys`, then every file against the sums.
2. `nkos-slots stage` makes the OP-TEE image with `nkos-optee`: the archive has a template without the EIP-130 firmware, which comes from the first stage loader of the device. The result has to match the checksum of the signed image.
3. The new root file system goes to `/nkos/trial.img`, the boot images to slot B. U-Boot's header goes last and everything is read back. Then the slot register asks for one start of slot B.
4. `/init` boots `trial.img` in slot B while that file exists. `nkos-boot-ok` leaves the slot unconfirmed, so any reset returns to slot A.
5. `nkos-slots boot` watches the server and the default route. After that it records `commit`, clears the U-Boot header of slot A, copies slot B over it, renames `trial.img` to `rootfs.img` and writes the header back last. The first stage refuses a slot without the header and starts the other one, so a mix of two versions never runs.
6. If slot A starts while the record still says `trial`, the update has failed. Slot B becomes a copy of slot A again.

`nkos-slots status` shows the running slot and the state of an update. The system log has the messages of `nkos-slots`.

## Building and testing

`build-release.sh` makes `nanokvm-pro-update.tar`, and `scripts/sign-pro-update.py` signs it as `NanoKVM-OS-Pro-<tag>-update.tar`. The Pages workflow lists the newest release with such an archive in `pro/stable.json` and `pro/beta.json`.

`tests/test-slots.py` cuts the power at every write of an update, of its completion and of the way back, and checks what the device would start.
