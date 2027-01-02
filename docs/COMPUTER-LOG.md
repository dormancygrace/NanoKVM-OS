# Computer log

The NanoKVM can keep the log of the computer it manages. What the computer reported before a crash can then be read
while the computer is down. This is the computer's log; the NanoKVM's own are described in [Logs](LOGS.md).

It is off until you turn it on in **Settings > Computer > Computer log**.

| Mode | The log comes from |
| --- | --- |
| Off | nowhere; no port is open. What was collected before stays |
| Without the agent | syslog and netconsole over the network, which Linux and many other systems can send |

Open the log from the navigation, from the computer's card on the overview or from the button of the remote console.
These show while the log is on. New entries appear by themselves. Filter by level, program and text, load older
entries, or download the log as a text file.

## Setting it up

1. Choose **Without the agent**.
2. Under **Who may send**, enter the computer's address or network, one a line, at most 16. An empty list lets nobody
   send. For a computer that uses the [USB network](USB-INTERNET-SHARING.md), turn on **The computer over USB**
   instead: its address does not matter then.
3. Run the commands that the page shows on the computer. Each ends with a test message.

If an address that is not in the list sends something, the page names it and offers to add it. With the
[firewall](FIREWALL.md) on, a stranger's messages do not get that far.

**rsyslog** sends the system log. Messages are in the RFC 5424 format, with the time zone:

```
*.warning action(type="omfwd" target="192.168.1.10" port="514" protocol="udp" template="RSYSLOG_SyslogProtocol23Format")
```

A system that has only systemd's journal needs the rsyslog package for this.

**netconsole** sends the kernel's messages, and it does so from the kernel, so a kernel panic gets out when no program
runs any more. It sends Ethernet frames straight to the NanoKVM's MAC address:

- The computer and the NanoKVM must be in the same network, or connected by the USB network.
- Most Wi-Fi cards cannot do it.
- It sends what the kernel prints on its console. `dmesg -n 5` lets warnings through, `dmesg -n 8` everything, until the
  computer restarts. Where the level is lower than 4, as `dmesg -n 1` sets it, the page's test message does not arrive
  either. During a panic the kernel prints everything by itself.
- The page's commands use the extended format (`+`), which carries levels. The plain format is understood too; its
  messages have no level.

The kernel's documentation describes [netconsole](https://docs.kernel.org/networking/netconsole.html) in full.

If a Linux computer sends by both rsyslog and netconsole, the kernel's messages come twice.

Windows and macOS do not send their logs by syslog. A program that sends syslog over UDP can do it for them.

## What is kept

- The newest 2 MiB, in the NanoKVM's memory (`/run/nanokvm/computer-log`), apart from the NanoKVM's own logs. When it
  is full, the oldest quarter goes. A restart of the NanoKVM clears it; a restart of its server does not. Nothing is
  written to storage. The log is not in the diagnostics archive, nor in a backup of the settings.
- Messages from the chosen level up, **Warning** at first. Less important ones are dropped as they arrive, and the page
  shows how many. Messages without a level are always kept.
- Up to 8 KiB of a message. A longer one is cut and marked.
- From each sender 200 messages a second, and 2000 at once. What was dropped above that is counted in the log.
- The time at which a message arrived, by the NanoKVM's clock. Point at it to see the computer's own time: the date as
  it was sent, or for netconsole the seconds since the kernel's start.

## Security

- Only administrators can read the log and change its settings.
- The computer's text is not trusted. Terminal sequences, control characters and invisible formatting characters are
  removed as it arrives, and the page shows it as plain text.
- The server itself checks every sender against the list, whether the firewall is on or not. With the firewall on, the
  port is open only to the addresses in the list.
- Over the USB network the port is open only while the log is on and **The computer over USB** is on. What comes over
  the cable is accepted only then, even from an address in the list.
- Neither syslog nor netconsole is encrypted or signed. Someone in the same network can read the messages, and can send
  some under the computer's address. Use them in a network you trust, or over USB.
- Logs can contain passwords and other secrets that a program wrote there. They are shown as they came.

## For programs

The settings are in `/etc/nkos/computer-log.json`. The routes need an administrator:

| Route | |
| --- | --- |
| `GET /api/computer-log` | entries, the newest 500 by default. `before` and `after` take the `begin` and `end` of an earlier answer, `limit` at most 1000, `level` 0 (emergency) to 7 (debug), `source` a program, `text` a part of the text. `log` changes when the NanoKVM has restarted: positions begin again |
| `GET /api/computer-log/file` | the whole log as text, times in UTC |
| `GET`, `POST /api/computer-log/settings` | `mode` (`off`, `network`), `level`, `port`, `senders`, `usb`; `POST` takes all of them |
