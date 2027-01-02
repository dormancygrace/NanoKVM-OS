# Computer sensors

The NanoKVM can show what the computer it is plugged into is and how it is doing: its name, system, model, firmware, processor, memory and addresses, and its sensors: temperatures, voltages, fan speeds, power, the load of the processor, memory, disks and network, and whatever else that computer measures. [NanoKVM OS Agent](COMPUTER-AGENT.md), a program on the computer, reads them and sends a report every few seconds over the USB cable. The NanoKVM keeps the last report and shows it on the **overview** and in **Settings > Computer > NanoKVM OS Agent**.

The package `nanokvm-host-sensors`, part of every NanoKVM OS, carries the agent; it is built and published on its own, so a new agent reaches devices with the next package update. The feature is off until a connection is chosen: until then nothing of it runs, the serial port stays free, the report address refuses and no helper disk image is written.

The part of the agent that reads the sensors is `nanokvm-sensors`: a task of the system on Windows (64-bit, 10 and 11), and on Linux (any with `/sys/class/hwmon`) either a child of the desktop agent or a systemd service of its own, for a computer without a desktop. On macOS the agent reads them itself.

## Setting up

1. Open **Computer > NanoKVM OS Agent** and choose how the readings arrive:

   | Mode | The NanoKVM needs | Notes |
   | --- | --- | --- |
   | NanoKVM OS Agent | NanoKVM OS Agent in the USB composition | The reports share the agent's USB connection. It works while a user is signed in to the computer. |
   | USB serial | USB serial in the USB composition | The NanoKVM holds `/dev/ttyGS0` while the mode is set: the web terminal and the console test cannot use that port. |
   | USB network | the USB network in the USB composition | Reports are taken from the USB network only, never from the LAN, Wi-Fi or a VPN. |

   Serial, the USB network and all three HID functions do not fit into the USB endpoint budget together ([USB composition](USB-COMPOSITION.md)); one of the two is enough.
2. On the computer, run the setup from the **NANOKVM** disk, as in [Setting it up](COMPUTER-AGENT.md#setting-it-up). For a server without a desktop, or readings before anyone signs in, choose USB serial or the USB network here, and on Linux install the sensors alone (`sh NanoKVM-OS-Agent-Setup-Linux.sh sensors install`).

   On Windows the setup installs the PawnIO driver when it is missing (a checkbox), copies the program to `Program Files\NanoKVM`, registers a task that starts it as SYSTEM with Windows, and starts it. It writes its state changes to `%ProgramData%\NanoKVM\nanokvm-sensors.log`. The same from an administrator's console: `NanoKVM-OS-Agent-Setup-Windows.exe install` (with the options below, which become the installed program's) and `uninstall`; the driver stays.

The page names the version of the agent that reports, and says when NanoKVM OS brings a newer one: run the setup again to update.

## On the overview

While the agent reports, the overview's **Host** card names the computer the way a server's management controller does: its name and operating system first, then the model, the board (when it has another name), the firmware version and date, the processor with its cores and threads, the memory, the time since the system started, its IP addresses and its serial number. Only what the agent could read is listed. When the agent goes silent the description stays, marked as not fresh, without the time since start: a computer that is off is still that computer.

Beside it the **Computer sensors** card shows up to 12 readings as tiles: the value, a bar where the reading has a top (a share, a temperature), and the part it belongs to. A hot part (80 °C and more) and a nearly full disk, memory or swap (85 % and more) are coloured.

- **Which readings:** in Settings > Computer > NanoKVM OS Agent, **Choose readings** puts a star beside every reading; the starred ones are the card's, in the order they were starred. To clear all stars, including readings the computer no longer reports, select **Choose automatically** and save. While none is starred the card shows the main ones by itself: the processor's temperature and load, the memory in use, a fan, the graphics card, a drive's temperature and used space, the processor's power, the network's download speed, each where the computer has it.
- The checkbox of a reading (whether the page lists it) and its star (whether the overview shows it) are separate.
- Every signed-in user sees both cards; choosing the readings is an administrator's.

## The program

It finds the NanoKVM by itself: the desktop agent asks it for the reports, the serial port is found by the USB IDs, the USB network by the adapter's address prefix (`48:da:35:6d`). While the desktop agent takes the reports they go no other way; otherwise each goes to the serial port when the NanoKVM has one and over the USB network when not. So it needs no setting when the mode changes. On Windows the desktop agent reads the last report from the named pipe `\\.\pipe\nanokvm-sensors`, which the users of the computer may only read; on Linux it runs the script itself (`print`), with the rights of the user. `--help` lists the options (`--serial COMn`, `--network URL`, `--usb-id VID:PID` for a changed USB identity, `--interval SECONDS`), `run` is the agent itself (what the task starts), `--once` prints one report.

## Linux

The Linux part is a POSIX shell script with no dependency beyond the usual tools (`stty`, `dd`, `ip`, and `curl` or `wget` for the USB network). Alone, without the desktop agent, it is installed as root from the same setup:

```
sh NanoKVM-OS-Agent-Setup-Linux.sh sensors install    # options become the service's
sh NanoKVM-OS-Agent-Setup-Linux.sh sensors uninstall
sh NanoKVM-OS-Agent-Setup-Linux.sh sensors status
```

`install` copies the script to `/usr/local/sbin/nanokvm-sensors` and starts it as the systemd service `nanokvm-sensors`. Without systemd it says what to start by hand (`run`).

It reads what the kernel offers in `/sys/class/hwmon`: temperatures, fans, voltages, currents, power, fan control. Drives are named by their model and the processor by its name. From `/proc` and `/sys` come the processor's load (whole and by core, up to 256), its clock, the load average, the memory and swap in use, a battery's charge, and the traffic of the network adapters (those of a device: not bridges, tunnels or the NanoKVM's own). `df` gives the space of the mounted disks, each disk once, at most 16: local file systems only, so that a network share that does not answer cannot stop the agent; ZFS datasets are left out, because a dataset's size is not its pool's.

What the computer is comes from the firmware (`/sys/class/dmi/id`: maker, model, board, serial number, firmware version and date; on boards without it, the device tree's model), `/proc/cpuinfo` and the processor topology, and `ip` (the addresses of global scope, at most 8, of the hardware adapters and of what is built over them: a bridge, a bond, a VLAN. A VPN's adapter, a tunnel, the bridges of containers and virtual machines and the NanoKVM's USB network are left out). A text a board maker left as a placeholder ("To Be Filled By O.E.M.") is not sent. Board sensors (fans, voltages) show only when the kernel driver of the board's sensor chip is loaded, and many systems load none by themselves. The setup of the sensors alone offers to do it (asked in the terminal, `sensors install --drivers` on the command line): it tries `it87`, `nct6775`, `w83627ehf`, `f71882fg` and, for SATA drives, `drivetemp`, the plain way, without forcing a chip id or a resource the firmware reserves; a driver whose chip is not there does not load. Those that loaded are listed in `/etc/modules-load.d/nanokvm-sensors.conf` for the next boots, and `uninstall` removes that file. A chip the kernel's drivers do not know stays without readings. A temperature input with nothing connected (−40 °C and below) is left out.

- **USB serial:** the NanoKVM's `ttyACM` port, found by the USB IDs. A port that is the computer's login console (the [serial console helper](USB-COMPOSITION.md#linux-host-setup-the-console-helper) sets one up) is never used: the reports would be typed into its prompt. One port carries one thing, so a computer with the console on that port sends its sensors over the USB network. The NanoKVM sees it too: when the port answers with a login prompt it stops writing its `nanokvm-ready` line (which the console would take for a login name) and the page says to choose USB network.
- **USB network:** the NanoKVM's adapter, found by its address prefix. A server usually configures no new adapter by itself; the agent then gives the adapter an address of the NanoKVM's own network, `10.X.Y.2/24`, where X and Y are the last two bytes of the adapter's address (the NanoKVM derives its network from the same bytes). That is an address on the NanoKVM's link and nothing else: no route, no DNS, gone with the adapter. A NanoKVM whose USB network prefix was changed needs DHCP on the adapter, or `--network URL`.

## macOS

The agent sends what macOS tells without administrator rights: the model, serial number and firmware, the processor with its cores, the memory, the system's version and the time since it started, the addresses; and as readings the processor's load (whole and by core), the load average, the memory and swap in use, the space of the disks (volumes of one APFS container count once), the traffic of the network adapters and a battery's charge. Temperatures, fans, voltages and power are not read: macOS has no public interface for them.

The reports go over the agent's USB connection only, so choose **NanoKVM OS Agent** as the way they arrive.

## The driver

The agent reads sensors with [LibreHardwareMonitorLib](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor). Graphics cards, memory, drives and network adapters are read through their vendors' and Windows' interfaces. Of the network adapters only the hardware ones that are up are reported (what `Get-NetAdapter -Physical` lists): not a VPN's adapter, a tunnel, a virtual switch or the NanoKVM's own adapter. What the computer is comes from the registry (maker, model, board, firmware, processor), WMI (serial number, cores) and those same adapters' addresses, at most 8; where Hyper-V has bridged a switch to a hardware adapter, the address is taken from the adapter the switch gives the computer. Two parts of one name (two drives of a model, two graphics cards of a kind) are told apart: the second is usually named `NAME #2`. The agent keeps the suffix within the report’s 96-character limit and skips a number already present in a hardware name. Processor and board sensors (temperatures, fans, voltages) need registers that only a kernel driver reaches: [PawnIO](https://pawnio.eu), signed, which the library uses and does not install. The agent carries PawnIO's installer, as LibreHardwareMonitor does, and `install` asks before running it (`--yes`: without asking, `--no-driver`: not at all).

Without the driver, or without administrator rights, the library returns zeros and defaults for those parts. The agent then leaves them out, except the load, and marks the report; the page says that processor and board sensors may be missing.

## What the NanoKVM accepts

The computer is not trusted. A report is one JSON object, a line on the serial port or the body of `POST /api/host-sensors`:

```json
{"v":1,"host":"PC","os":"Windows 11 Pro 26200","agent":"nanokvm-sensors/1 windows","interval":5,
 "system":{"vendor":"ASUS","model":"ROG STRIX B650E-F","bios":"3057 (05/14/2026)","cpu":"AMD Ryzen 7 9700X",
           "arch":"x86_64","cores":8,"threads":16,"memory":67108864000,"uptime":3567600,"addresses":["192.168.10.31"]},
 "sensors":[{"hw":"AMD Ryzen 7 9700X","type":"cpu","name":"Core (Tctl/Tdie)","kind":"temperature","value":51.5}]}
```

- `system` is what the computer is, every member optional: `vendor`, `model`, `board`, `serial`, `bios`, `cpu`, `arch` (texts), `cores`, `threads`, `memory` (bytes), `uptime` (seconds since the system started) and `addresses` (at most 16, each an IP address). A member the NanoKVM does not know is passed over; one that is not what it claims (a text too long, a number out of range, an address that is not one) rejects the report. Agents before 1.1.0 send none, and a NanoKVM OS that does not know it passes it over.

- At most 256 KiB and 1024 readings; texts at most 96 printable characters. Anything else rejects the report.
- `kind` names the quantity and with it the unit (`temperature` °C, `voltage` V, `fan` RPM, `power` W, and the others in `server-cpp/src/usb/host_sensors_core.cpp`). A reading of an unknown kind is dropped, so a newer agent works with an older NanoKVM.
- On the serial port the NanoKVM writes the line `nanokvm-ready` every second while it reads reports. The Linux agent writes a report only after hearing it; the Windows agent reads the port's modem lines instead (the NanoKVM's side raises DSR and carrier while it has the port open). Neither writes to a port nobody reads: a write that is started and cut, repeated for minutes, stops the NanoKVM's USB controller from taking data until the USB devices reconnect.
- Only the last report is kept, in memory. After three of the agent's intervals without a report (at least 15 s) the page says the data is not fresh.

`POST /api/host-sensors` needs no login, because the computer has none. It answers only in USB network mode and only to a peer on the USB network, with a JSON content type (so a web page in the computer's browser cannot post without a preflight). It is, with `POST /api/host-logs`, one of the few requests the NanoKVM serves to the computer over the USB network at all: the rest of the web interface answers it `403` ([what the computer reaches](USB-COMPOSITION.md#what-the-computer-reaches-over-the-usb-network)). The NanoKVM's certificate is its own; for the address found on the USB adapter the agent does not check it: the peer is the device at the other end of the cable and the report holds nothing secret. A URL given with `--network` is checked as usual.

The answer is `204`, or `200` with the line `logs LEVEL CURSOR` while the NanoKVM wants the [computer's log](COMPUTER-LOG.md#through-the-agent) this way. Agents from 1.4.0 then send it to `POST /api/host-logs`, under the same conditions: the Windows agent as the JSON of [NanoKVM OS Agent](COMPUTER-AGENT.md#inside), the Linux one as `application/x-ndjson`, a line `{"after","cursor","state","skipped"}` and then lines of `journalctl -o json`. That answer again says what is wanted next. `400` stands for something else than a log, or for less than 0.3 s since the last request.

## Building

`scripts/build-addon.py --addon nanokvm-host-sensors --dotnet <dotnet>` builds the package: [NanoKVM OS Agent](COMPUTER-AGENT.md#source-and-licence) (Rust; `--agent DIR` takes a finished build), the Linux setup with it inside, the macOS setup when that directory has `nanokvm-agent-macos` (`agent/build-macos.sh` makes it, on a Mac only), and the Windows setup with the sensors (`addons/host-sensors/windows`, .NET Framework 4.7.2, one exe with its libraries inside) with the **latest** release of PawnIO's installer ([namazso/PawnIO.Setup](https://github.com/namazso/PawnIO.Setup)), whose version and SHA-256 are recorded in the package's `source.json`. `--pawnio FILE` uses a local copy instead.

## Host watchdog

A server's BMC resets a host that hangs (iLO's ASR, IPMI's watchdog timer). The NanoKVM can do it with the agent's reports: Computer > NanoKVM OS Agent > Watchdog, off by default.

| Setting | What happens when the watchdog decides the host hung |
| --- | --- |
| Notify only | an event (Settings > Notifications, kind Power; the event log) |
| Press reset | the reset button is pressed, and the event says so |
| Power off and on | the BMC power cycle (hold the power button, wait for the LED, press), and the event says so |

The silence of the agent alone is not a hang: the agent may have been stopped or updated, the host restarted into its firmware or an installer, put to sleep, or switched off. So the watchdog acts only when **all** of this holds:

- **A report armed it,** in this run of the NanoKVM's server and since the USB devices last connected: a host that never ran the agent is never watched.
- **The agent has been silent** for the time set (2 to 60 minutes, 5 by default).
- **The host's power is on,** where the power LED is wired; without the LED this is not checked.
- **The USB link is the one the last report came over, and configured.** A restart, a firmware setup, an installer and a replug enumerate the USB devices anew; sleep suspends them. Each of them disarms the watchdog until the next report. A hung system does neither.
- **The host does not answer** ARP requests on the USB network, sent to the address its reports came from. A living kernel answers them whatever its firewall; that is how a stopped agent on a living host is told from a hang. In that case the event "Sensors agent silent" is recorded and nothing is pressed.

One decision per silence: after it, the watchdog waits for the next report.

**What is never taken for a hang.**
- A question that could not be asked. The server sends the ARP requests itself (three, a second apart, answers awaited for 5 s) and counts those the kernel took: a failed send, fewer requests than three, no socket, or the USB network down on the NanoKVM give the event "Watchdog could not ask the host", and nothing is pressed. Only requests that all went out and stayed unanswered count.
- A change while the host was asked (the question takes seconds): the setting, a report, a restart, sleep, power off. A decision belongs to the setting it was made under: any change of the action or the time ends it, so that "notify" cannot turn into a press and a time made longer is honoured. The setting and the signs are read again right before the press. A decision dropped this way is made anew at the next look, under the setting of then and with the host asked again: a host that hung is still dealt with after the setting was changed.
- A report from before the host's restart: each report is bound to the USB link it came over, read when it is taken in, so it cannot arm the watchdog for the link after a new enumeration.
- A USB link whose life cannot be read.

**Limits.**
- Only with the USB network transport. Over USB serial and the agent's own connection the NanoKVM has no way to ask the host whether it lives, so the watchdog is off there.
- A system whose kernel still answers the network while everything else is stuck is not seen as hung.
- If the agent is stopped and the USB network adapter is disabled on the host as well, the host looks hung.
- After the NanoKVM's own server restarts, the watchdog is armed again by the agent's next report.
