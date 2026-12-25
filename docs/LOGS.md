# Logs

The web interface (Settings → System → Diagnostics) shows three logs: the
system log (syslog), the kernel log and the application log of the
NanoKVM server, for the current boot and the two before it.

**Live logs are in RAM.** syslogd writes `/run/log/messages` on the tmpfs
`/run`, rotating it at 512 KiB into `messages.0` (at most 1 MiB in all).
The kernel log is the kernel's ring buffer and the application log a 1 MiB
buffer in the server. Nothing of these is written to the SD card directly.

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

**The archive is on the SD card.** Once a minute the server appends the new
lines of each log, sanitized, to `/var/log/nanokvm-boots`:

| | |
|---|---|
| Boots kept | the current one, the previous and the one before (`current`, `previous`, `older`) |
| Size | at most 2 MiB a log and boot (18 MiB in all), rewritten from the newest 1 MiB when a file reaches 2 MiB |
| Writes | the new lines once a minute, synced; a boot record (`boot.json`) after each |

A new boot moves `current` to `previous` and `previous` to `older`; the
oldest is deleted.

**Kernel crashes.** A kernel oops panics and reboots after 10 s, before
the minute's archive write. The kernel keeps the dump and its console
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
