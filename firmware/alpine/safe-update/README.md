# nkos-safe-update: package updates that roll back unless they are kept

`nkos-safe-update` runs an apk transaction as a trial. If nobody keeps it in time, the device reboots and
the root is exactly as it was before the update. An update that leaves a remote unit running but unreachable
undoes itself.

NanoKVM-Server uses it for the updates it installs when **Install updates on trial** is on; it is off by default
([docs/UPDATES.md](../../../docs/UPDATES.md#undoing-an-update)). It is part of `nanokvm-base`. It needs no
second root and no repartitioning. On the Pro the root is F2FS in a loop device ([Pro](#pro)).

## How it works

The root is F2FS. With `checkpoint=disable`, F2FS commits nothing written after that point until checkpointing
is re-enabled. A reboot, unmount, power loss or reset discards it, and the filesystem mounts as it was when
checkpointing stopped. (Android uses the same mechanism for userdata during OTA updates.)

1. **`begin`** runs under NanoKVM-Server's update lock (`/kvmapp/.os-update/lock`), which the caller passes on
   as descriptor 9. It refuses before any change if:
   - the root isn't F2FS;
   - a trial is already running or unresolved;
   - settings recovery is pending;
   - there's no hardware watchdog;
   - less than 30 % of the root is free.
2. `pending` is written to `/var/lib/nkos-safe-update` and synced, so it is committed. Then
   `mount -o remount,checkpoint=disable:20% /`.
3. A detached **guard** starts:
   - it holds the update lock for the whole window;
   - it stops `nanokvm-watchdog` and feeds `/dev/watchdog0` itself.
4. The caller runs apk, with at most 30 minutes for the transaction. The service restarts in
   `nkos-apply-updates` work as usual. After an error it calls **`failed`**, and the trial rolls back at once.
5. **`applied`** ends the transaction. The file `applied` exists only *inside* the trial, so it survives only if
   the trial is committed. The confirm window (default 15 minutes) starts now.
6. **`confirm`**:
   - wins the decision (below) or refuses;
   - re-enables checkpointing, which commits everything;
   - installs the kernel and the bootloader on `/boot` ([below](#kernel-and-bootloader));
   - tells the guard to disarm (magic close) and restart `nanokvm-watchdog`.
7. **Without a confirm**, the guard reboots at the deadline. The reboot discards the trial.
   - If the shutdown hangs, the guard stops feeding after 120 s and the watchdog resets the board.
   - If the guard itself is killed, the watchdog resets the board.
   - Power loss, a panic (`kernel.panic=10`, `panic_on_oops=1`) or an OOM end the same way.
8. At boot, the `nkos-safe-update` service reads the state on the root:
   - `pending` without `applied` means the trial was **rolled back**;
   - both present means it was **committed**, and only the cleanup was interrupted.

   The result goes to `last` (for the web interface) and `history` in `/var/lib/nkos-safe-update`.

**Confirm or rollback is decided once.**
- `confirm`, `rollback`, `failed` and the deadline race to publish `/run/nkos-safe-update/decision`. It's
  written to a private file and linked into place with `ln`, which fails if the file exists. A decision is
  therefore only ever visible complete, and the first one wins; the other side backs off.
- `confirm` checks the deadline itself before claiming, and again after winning the claim. If time ran out
  while the claim was being published, it hands over to rollback instead of committing.
- If `confirm` wins but can't commit (the remount leaves checkpointing disabled), it hands its decision over
  to a graceful rollback.
- A confirm that dies or stalls gets 240 s; after that the guard stops feeding and the watchdog resets the
  board. The next boot shows from `applied` whether the root was committed.

**The version that began a trial also ends it.** `begin` copies the tool to `/run/nkos-safe-update/tool`, and the
server runs that copy. If the update installs a version without this tool (back to an older Stable), nobody
could keep it, so `applied` keeps it at once; the transaction itself was still covered.

All deadlines are in seconds of uptime, so clock changes (NTP) can't move them. The guard also polls
`/proc/mounts`. If anything re-enables checkpointing behind its back, the trial is committed without a confirm,
so the guard records a warning and stands down.

The `:20%` is how much free space F2FS may hide when checkpointing is disabled, instead of running garbage
collection first. It is not a limit on how much the trial can write: the update has to fit in the free space,
because blocks freed during the trial are only reclaimed at the commit. If space runs out, apk fails and the
trial rolls back.

## Kernel and bootloader

`/boot` is FAT and doesn't roll back, so nothing writes it during a trial. While
`/run/nanokvm/defer-kernel-activation` exists on a root with checkpointing disabled, `activate-kernel` and
`activate-bootloader` leave `/boot` alone and note it ([docs/BOOT.md](../../../docs/BOOT.md)).
- The trial therefore runs the new packages on the old kernel. `begin` links its modules aside, or refuses, and they come back
  before the services restart, because apk removes them with the old `nanokvm-kmod`. They stay after a
  confirm, for `boot.prev`, until an update keeps the modules of a newer kernel.
- `applied` lists the skipped activations in `activate`, on the root and inside the trial. `confirm` runs them after
  the commit. One that fails or is interrupted stays listed, and every boot tries it again.
- A release may lose only some of its modules: an update was cut off, or another package owns a module there. The missing
  files come back from the copy, at boot too. The copy stays until nothing is missing, and no transaction starts before that.
- Without a trial the trigger of the kernel package runs `nkos-safe-update kernel`. It does the same at once: the modules
  come back (the apk commit hook linked them aside, or stopped the transaction), and the kernel is tried as follows.
  From a release up to 5.4.0 `nanokvm-kmod.pre-upgrade` links or renames them. If both failed, the trigger fails.
- A bootloader that can't be installed holds the kernel back. Both stay listed, and the next boot starts with the bootloader.
- A kernel of another release than the running one goes to `boot.once` instead of `boot.sd`, and the next reboot
  tries it once ([docs/BOOT.md](../../../docs/BOOT.md)). `kernel-tried` is on the root before anything is written to
  `/boot`, so a kernel that was armed is always checked.
  - An attempt that can't be prepared, or that a reset interrupts before `/boot` is ready, leaves `boot.sd` alone. It is
    listed in `activate-failed` if there was an error, and the next boot prepares it again.
  - The boot service on the new kernel waits until the server listens and the default route is back (if there was one),
    then installs it as `boot.sd`. It holds the update lock meanwhile. After 300 s it reboots.
  - Any reset before that starts the old `boot.sd`. The boot service sees the old kernel and an attempt from an
    earlier boot, and writes `kernel-failed`. That kernel isn't tried again.
  - A power loss or a restart during the check isn't the kernel's fault: the next boot arms one more attempt.
  - Without `boot.once` the kernel was started from `boot.sd` (a power loss right after it was installed): there is no
    previous kernel to go back to, so the boot service only finishes the installation.
  - Without the packaged bootloader on the card (`/etc/nkos/bootloader-update.disabled`), or for a rebuilt kernel of the
    same release, `boot.sd` is replaced at once, as before.

## Pro

The root is `/dev/loop0`, the F2FS in `/nkos/rootfs.img` on an ext4 partition ([soc/ax630c](../../../soc/ax630c/README.md)).
Only the root rolls back:
- The settings are on the ext4 partition and stay as they are. An update that changes their format has to leave
  something the previous version can read.
- The kernel and the boot chain are in slot B. `activate-kernel` of the Pro leaves it alone during a trial. After the
  commit it runs `nkos-slots stage`, and `nkos-slots` tries that kernel at the next restart and takes it back if it
  does not work ([update.md](../../../soc/ax630c/update.md)). `boot.once` and `kernel-tried` are not used.

A version up to 5.4 made an ext4 root. There the server installs updates directly.

## Usage

```sh
nkos-safe-update start [-t SECONDS] [-- APK ARGS]   # default: apk upgrade
nkos-safe-update status
nkos-safe-update confirm
nkos-safe-update rollback      # reboot now and discard the trial
```

`-t` sets the confirm window (default 900 s, minimum 60 s). The trial runs detached, so a dropped SSH session
doesn't interrupt apk. A plain `apk upgrade` is not on trial.

## Limits

- **Everything written to `/` during the window is lost on rollback:** settings changes, logs, the event log.
  `/data` isn't affected.
- **A failed download fails apk** after the trial has begun, so it ends in a reboot. The server refreshes the
  indexes and resolves the upgrade before `begin`.
- **This kernel has no magic SysRq.** Hard paths therefore rely on the watchdog.

## Tests

`tests/host-test.sh` runs on any Linux host in a few seconds, with no device and no root. It sources the
script with stubs, and drives the guard one round at a time (`guard_step NOW`) with explicit uptimes, so
nothing depends on timing.

`tests/mkrepo.sh` builds an unsigned test repository on the device (apk 3 `mkpkg`/`mkndx`): two versions of a demo
package and a network-breaking one. `NKOS_SU_APK_OPTS` points `start` at it. `tests/manifest.sh` hashes the
whole root, for byte-exact comparisons.

Results on 23 December 2026 in QEMU (x86, F2FS root, FAT `/boot`, a hardware watchdog, `nkos-update` from this tree and
small test packages). A script stood in for the bootloader (`boot.arm`, `boot.once`) and for the kernel release.

| Scenario | Result |
|---|---|
| Nothing to install | no trial |
| Update installed | on trial, `/boot` unchanged, other updates refused |
| Kept, then a hard reset | new version, new boot files |
| Not kept in time | previous version |
| A package script fails | previous version |
| Guard killed | the watchdog resets, previous version |
| Reset in the middle of the transaction | previous version |
| Undone by hand | previous version |
| Trials turned off | installed directly |
| Update to a version without this tool | kept at once, survives a hard reset |
| New kernel, the server comes up | tried once, then installed as `boot.sd` |
| New kernel, the server does not come up | previous kernel, the rest of the update stays, not tried again |

### On a device, the F2FS mechanism

Hardware: a NanoKVM Lite on NanoKVM OS 4.2.1 (kernel 7.3.4), apk-tools 3.0.9, 7728 MiB root, with an earlier
version of this tool. "Scratch image" means an F2FS loop image on `/data`, not the root.

| Test | Result |
| --- | --- |
| Scratch image: writes, `fsync`, rename after `checkpoint=disable`, then a copy of the image mounted read-write | all discarded; `fsck.f2fs` clean |
| Scratch image: `remount,ro` while disabled | refused by the kernel; stays read-write and uncommitted |
| Scratch image: `umount` while disabled | discarded |
| Scratch image: remount without `checkpoint=` (busybox and util-linux, with and without new options) | stays disabled |
| Scratch image: fill until ENOSPC while disabled, then re-enable or discard | writes fail cleanly; re-enable works; discard restores the original files; `fsck` clean |
| Scratch 768 MiB root holding a copy of the real one: disable at 20 %, rewrite all 2409 files under `/usr /lib /bin /sbin /etc /kvmapp` | no failures; `fsck` clean after re-enabling |
| Live root: `checkpoint=disable:10%` and back to `enable` | instant; mount options identical afterwards |
| Live root: disable, write 30 MiB, normal `reboot` | all writes gone; normal boot |
| Watchdog fed by a shell that is then killed with `kill -9` | board reset about 49 s later |
| Trial (demo package 2→1), `confirm`, then an immediate `reboot -n -f` (no sync) | committed |
| Trial reinstalling 165 packages (busybox, musl, openrc, openssh, nanokvm, ...), then `rollback` | root byte-identical to a full sha256 manifest taken before the trial, except logs, ZeroTier runtime files and the history entry |
| Same trial, `reboot -n -f` at step 138/165 (in the middle of `nanokvm`) | byte-identical as above; no `.apk.*` leftovers; no F2FS errors |
| Same trial, `kill -9` of apk at step 41/164 | "apk failed (137); rolling back"; rebooted onto the old root; no `.apk.*` leftovers |
| Trial installing a package that takes every interface down 5 s later, 90 s window, no confirm | unreachable over LAN and ZeroTier, rebooted at the deadline, back on the old root 123 s after start |
| `kill -9` of the guard during a trial | watchdog reset 48 s later; rolled back |
| Unknown package; `-t 10`; `confirm` without a trial; `start` during a trial | refused; the running trial is undisturbed |
| NanoKVM-Server's update lock during a trial | held by the guard |
| `remount,checkpoint=enable` by hand during a trial | detected within one feed interval; warning in the history; watchdog daemon restored |
