# Computer log

The NanoKVM can keep the log of the computer it manages. What the computer reported before a crash can then be read
while the computer is down. This is the computer's log; the NanoKVM's own are described in [Logs](LOGS.md).

It is off until you turn it on in **Settings > Computer > Computer log**.

| Mode | The log comes from |
| --- | --- |
| Off | nowhere; no port is open. What was collected before stays |
| Through the agent | [NanoKVM OS Agent](COMPUTER-AGENT.md) on the computer: the logs of Windows, the systemd journal of Linux, or a part of the log of macOS |
| Without the agent | syslog and netconsole over the network, which Linux and many other systems can send |
| Both ways | both. The agent tells more of the system; netconsole still sends when it crashes. What a Linux computer sends both ways is in the log twice |

Open the log from the navigation, from the computer's card on the overview or from the button of the remote console.
These show while the log is on. New entries appear by themselves. Filter by level, program and text, load older
entries, or download the log as a text file.

## Through the agent

Choose **Through the agent**. The page says whether the agent sends the log. It needs version 1.4.0 of the agent: run
its setup on the computer again when the page asks for it. Nothing else has to be set up, and no port is open.

| | Read | By |
| --- | --- | --- |
| Windows | the event logs **System** and **Application**, with the program, the event's number and its text in the system's language. The **Security** log is never read | the sensors part of the agent, so that part has to be installed |
| Linux | the systemd journal, the kernel's messages among them | the agent, as the user of the desktop. Who is not in the group `systemd-journal` (or `adm`, `wheel`) gives a part of it only, and the page says so |
| macOS | the unified log, ranked as below, and the reports of kernel panics and crashed programs | the agent, as its user, who has to be an administrator of the Mac. For others the page says that the agent cannot read the log |

The log goes over the agent's USB connection while a user is signed in to the desktop. When [Computer
sensors](HOST-SENSORS.md) are set to **USB network**, the sensors agent, a service of the system, sends it over that
network when the other connection is not there: on a server, and before anyone signs in. The USB serial port does not
carry the log.

macOS writes thousands of errors an hour that are of no concern, and knows no warnings. So the agent ranks its entries
by where they come from, and sends the first five of a kind in ten minutes with the number of the others:

| Level | macOS |
| --- | --- |
| Critical | the report of a kernel panic, which macOS writes after the restart |
| Error | the kernel's errors and faults, and reports of crashed programs |
| Warning | why the computer was last shut down, as the kernel tells it |
| Notice | faults of other programs |
| Info, debug | errors of other programs, and what the sandbox did not allow |

- At first, and after a restart of the NanoKVM, come the entries of the last day, 500 at most.
- From macOS come entries of the last day only, also after a longer break; reports come from the whole break.
- While the connection is away the computer keeps its log, and the agent goes on where it stopped.
- If the computer writes more than can be sent, the oldest waiting entries are left out, and the log says how many.
- The agent cannot send the last moments before a crash. On Linux netconsole does, so choose **Both ways**; what the
  system wrote to its disk comes after the restart.

## Without the agent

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

## When the computer crashes

Turn on **Save when the computer crashes** in the same settings. The NanoKVM then writes a copy of the log to its card at
each of these:

| Sign | Needs |
| --- | --- |
| a blue screen or a kernel panic on the screen | text recognition, installed and on in **AI > Text recognition** |
| the [host watchdog](HOST-SENSORS.md#host-watchdog) finds that the computer does not respond | the watchdog, with the computer sensors over the USB network |
| Windows notes after its restart that it was not shut down (events 41 and 6008), or macOS has the report of a kernel panic | the agent |
| a Linux kernel sends its panic | netconsole |

- Signs within ten minutes are one crash, and so is what the computer writes about it after its restart. The first sign
  gives the crash its time and name.
- The copy is made five seconds after the sign. When the agent is back after the restart, what has come since is added
  once, two minutes later and up to 512 KiB, unless the NanoKVM's server has restarted in between. What the agent sends
  in the first 45 seconds does not count as its return.
- The newest 5 copies are kept, compressed, in `/var/lib/nanokvm/computer-logs`. None is made when less than 32 MiB would
  stay free. The settings page lists them, to open, download or delete.
- Switching **Save when the computer crashes** or the log off also stops a copy or an addition that is still to come, even
  if it is switched on again at once. A copy has all that is in memory, also from before the switching on.
- What the agent finds in the computer's log at the first question is for reading only. A crash that it tells of may be
  old, so it makes no event and no copy.

The [event log](EVENTS.md) opens the computer's log at the moment of a crash: the saved copy, or without one what is
still in memory, up to a quarter of an hour after the crash. What the computer itself tells of a crash is an event too,
also while nothing is saved. The event has no text of the log.

## For the assistant

The assistant and [MCP clients](MCP.md) can read the log with the tool `computer_log`, once an administrator allows it
in **AI > Tools**. It is off at first for both. Entries that look like passwords or keys are hidden from it, as in the
NanoKVM's own logs, and its search does not find them; that cannot find every secret. The tool marks the text as the computer's, which is not to be followed.
The tool lists saved copies in `crashes`. If the selected copy is gone, the tool reports it as unavailable.

## What is kept

- The newest 2 MiB, in the NanoKVM's memory (`/run/nanokvm/computer-log`), apart from the NanoKVM's own logs. When it
  is full, the oldest quarter goes. A restart of the NanoKVM clears it; a restart of its server does not. Nothing is
  written to storage but the copies at a crash. The log is not in the diagnostics archive, nor in a backup of the settings.
- Messages from the chosen level up, **Warning** at first. Less important ones are dropped as they arrive, and the page
  shows how many. Messages without a level are always kept.
- Up to 8 KiB of a message. A longer one is cut and marked.
- From each sender of syslog or netconsole 200 messages a second, and 2000 at once. What was dropped above that is
  counted in the log.
- The time at which a message arrived, by the NanoKVM's clock. Point at it to see the computer's own time: the date as
  it was sent, or for netconsole the seconds since the kernel's start. For entries from the agent the page shows the
  computer's time, and the one of their arrival when you point at it.

## Security

- Only administrators can read the log and change its settings.
- The computer's text is not trusted. Terminal sequences, control characters and invisible formatting characters are
  removed as it arrives, and the page shows it as plain text.
- The agent reads the log only while the NanoKVM asks for it. Every program on the computer could pass itself off as
  the agent of the USB network, so what arrives there is the word of the computer and no proof.
- On Windows the two event logs are given only to users of the computer who may read them in the Event Viewer too, and
  not over the network.
- The server itself checks every sender against the list, whether the firewall is on or not. With the firewall on, the
  port is open only to the addresses in the list.
- Over the USB network the port is open only while the log is on and **The computer over USB** is on. What comes over
  the cable is accepted only then, even from an address in the list.
- Neither syslog nor netconsole is encrypted or signed. Someone in the same network can read the messages, and can send
  some under the computer's address. Use them in a network you trust, or over USB.
- Logs can contain passwords and other secrets that a program wrote there. They are shown, and saved at a crash, as they came.

## For programs

The settings are in `/etc/nkos/computer-log.json`. The routes need an administrator:

| Route | |
| --- | --- |
| `GET /api/computer-log` | Returns the newest 500 entries by default. Use the previous `begin` for `before` or the previous `end` for `after`. Filters include `level` from 0 (emergency) to 7 (debug), `source` for a program and `text` for a substring. The maximum `limit` is 1000. Set `crash` to a crash ID to read its log. The response field `saved` indicates a saved copy. Start paging again when `log` changes, for example after a restart or when switching between memory and a saved copy. |
| `GET /api/computer-log/file` | Downloads the whole log as text with times in UTC. With `crash`, downloads the saved copy or the same range in memory as on the crash page. |
| `POST /api/computer-log/saved/delete` | deletes the copy with this `id` |
| `GET`, `POST /api/computer-log/settings` | `mode` (`off`, `agent`, `network`, `both`), `level`, `port`, `senders`, `usb`, `save`; `POST` takes all of them. `saved` in the answer lists the copies. `agent` in the answer: `waiting`, `old`, `ok`, `limited` or `unavailable` |

How the agent sends the log is in [NanoKVM OS Agent](COMPUTER-AGENT.md#inside), and over the USB network in [Computer
sensors](HOST-SENSORS.md#what-the-nanokvm-accepts).
