# Logs

The web interface (Settings → System → Diagnostics) shows three logs: the
system log (syslog), the kernel log and the application log of the
NanoKVM server, of the current boot and of earlier ones that were saved.
The log of the computer it manages is apart from them: see [Computer log](COMPUTER-LOG.md).

**The logs are in RAM, at most 2 MiB in all.** A restart of the device clears them; a restart of the server does not.

| | RAM |
|---|---|
| System log | 768 KiB |
| Application log | 768 KiB |
| Kernel log | 192 KiB |
| syslogd's own files, `/run/log/messages` and `messages.0` | 256 KiB |
| The kernel's ring buffer | 64 KiB |

The first three are files in `/run/nanokvm/logs`. The server copies the new lines of syslogd and the kernel there once a
minute and before somebody reads them. When a log is full, its oldest quarter goes.

**What goes where.**

- **System log:** the services' lines, among them DHCP, SSH logins and cron. The NanoKVM init scripts log through
  `logger`. The capture and HDMI-receiver libraries, which use syslog(3), appear as `nanokvm`. RustDesk, Tailscale
  and ZeroTier log here too, as `nanokvm-rustdesk`, `tailscaled` and `zerotier-one`.
- **Application log:** the server's own messages and what the native libraries write to standard error. The server
  also writes its messages to standard output, which the start script discards; it is for a server run by hand.
- **Kernel log:** the kernel's ring. No klogd copies it into the system log.

On the device, read the system log with `tail -f /run/log/messages`. `logread` does not work, as syslogd writes a
file, not its shared-memory buffer.

An Ethernet port without a cable adds nothing to the system log. DHCP on Ethernet runs only while the port has a
link (`ethernet` watches it and logs each change once). Before, udhcpc broadcast a request every second on an
unplugged port, and those lines made up 97 % of the system log.

**Saving to storage** (the SD card, the eMMC on the Pro) is off by default. Turn it on under the logs in Diagnostics, and
choose when to save: every 1 to 60 minutes, or once 256 KiB, 512 KiB or 1 MiB of all logs together are new. The setting
is `/etc/nkos/logs.json`.

| | |
|---|---|
| Place | `/var/log/nanokvm-boots`, the lines sanitized as in the viewer |
| Boots kept | the current boot if saved and up to two earlier saved boots |
| Size | at most 2 MiB a log and boot (18 MiB in all), rewritten from the newest 1 MiB when a file reaches 2 MiB |
| Writes | one append to each log that has new lines, synced; nothing without new lines |

- The server checks the interval or total size once a minute. It also saves when the setting is turned on
  and when the server stops, including at a normal restart or shutdown.
- A log is saved earlier when its new lines would soon no longer fit: 320 KiB of the system log, 480 KiB of the
  application log or 80 KiB of the kernel log.
- A power cut or a hang loses the lines that were not saved. With saving off, only the kernel crashes below and the
  [event log](EVENTS.md) continue to be written to storage.
- Turning saving off leaves the archive in place. On the next boot the last saved boot moves into the first of the
  two history slots. Further boots without saving leave both slots alone. The archive from releases up to 5.4 remains
  readable after the update.

**Kernel crashes** are always kept on storage. A kernel oops panics and
reboots after 10 s, before the logs could be saved. The kernel keeps the dump and its console
output in RAM (pstore/ramoops, set in the device tree: 128 KiB on the SG2002,
48 KiB on the Pro), which a power loss clears and a
reboot normally keeps. The console record takes every message level
(kernel patch 0092), although the serial console prints none (`loglevel=0`),
so a reset by the hardware watchdog after a hang still leaves the kernel's
last messages. On the SG2002 ECC (16 bytes per block) corrects or flags
damaged blocks, and a record may still arrive with blocks marked unrecoverable. At the next
boot the service that prepares the storage (`nanokvm-storage`, on the Pro
`nkos-data`; both use `/usr/libexec/nanokvm/storage-common`) copies them to
`/var/log/nanokvm-crash/<sequence>-<UTC time>/` with `reason` (why the chip
came on: `restart` after a panic or reboot, `watchdog`, `overheat`), syncs
the copy and only then frees the records, keeps the newest five crashes by
sequence (the clock at boot may be wrong) and warns in the boot log; the
diagnostics archive includes them. The records of a reboot or power-off
are discarded only when the chip reports a restart or power-on and the sole
console record ends with the kernel’s restart, power-off or halt message.
Records with unrecoverable ECC damage or an unknown reset cause are kept.

An image installed before this setup keeps its `/etc/conf.d/syslog`
unless it is Alpine's default (`SYSLOGD_OPTS="-t"`). The package update
then moves syslog to `/run/log` and removes the old `/var/log/messages*`.
On an image whose syslog still writes `/var/log`, the server reads the
system log there.

Up to 5.4, Tailscale logged to `/var/log/tailscaled.log` on the card, without
a limit. The update empties that file; a running Tailscale moves to the
system log at its next start. A log set in `/etc/conf.d/tailscale` stays.
