# NanoKVM OS Agent

NanoKVM OS Agent is a small program on the computer the NanoKVM is plugged into.
It shares that computer's clipboard with the remote console, takes files,
opens a terminal and sends the computer's [sensors](HOST-SENSORS.md).
Everything goes over the USB cable; the computer needs no network.

| Part | Windows 11 and Windows Server 2022 and 2025, x64 (Windows 10 from version 1809, not tested) | Linux, x86-64 and ARM64 | macOS, Apple silicon and Intel |
| --- | --- | --- | --- |
| Clipboard, files, terminal | for each user who signs in | for the desktop user who installs it (X11 or Wayland) | for the user who installs it |
| Sensors | a task of the system, before anyone signs in | with the desktop agent, or alone as a system service | with the agent; [no temperatures or fans](HOST-SENSORS.md#macos) |
| Login console on the USB serial port | no | the [console helper](USB-COMPOSITION.md#linux-host-setup-the-console-helper), in the same setup | no |

The setups are not signed with a certificate of Microsoft or Apple. Windows
may ask before it starts its setup ("More info", "Run anyway"). macOS starts
the setup from the NANOKVM disk; one downloaded with a browser it blocks at a
double click, so start that one in Terminal with `sh`.

The agent for macOS is built for macOS 11 and later and tested on macOS 15 and
26 without a NanoKVM: its connection over USB has not been tried on a Mac yet.

## Setting it up

1. In **Settings > Computer > USB > Mode**, turn on **NanoKVM OS Agent** and
   apply. It takes one bulk IN and one bulk OUT endpoint, so it fits next to
   the keyboard, both pointers and the virtual disk
   ([endpoint budget](USB-COMPOSITION.md)). USB reconnects for a moment.
2. On the computer, open the **NANOKVM** disk ([below](#the-nanokvm-disk)):
   - **Windows:** double-click `NanoKVM-OS-Agent-Setup-Windows.exe`. Its window
     shows the installed version, lets you choose the parts, and installs,
     updates or removes them, in English, Russian or Czech as Windows is. It
     asks for administrator rights.
     On Windows Server without Desktop Experience, and over SSH, the same
     file shows the same choices as a menu in the console.
   - **Linux:** run `sh NanoKVM-OS-Agent-Setup-Linux.sh` in a terminal as the user
     of the desktop, not as root. On a desktop it opens a window, elsewhere a
     menu in the terminal (`menu` asks for the menu on a desktop too). It asks
     once for the administrator's password, among others to let the desktop's
     users open the NanoKVM's USB device. The window needs Python 3 with GTK 4
     (`python3-gi` and `gir1.2-gtk-4.0` on Debian and Ubuntu) and `pkexec`;
     without them there is the menu.
   - **macOS:** double-click `NanoKVM-OS-Agent-Setup-macOS.command`. It opens
     Terminal with the same menu as on Linux. It needs no administrator's
     password. macOS may ask whether the accessory may connect, and whether
     Terminal may open files on a removable volume: allow both.
3. The agent asks on the computer's screen whether to allow this NanoKVM.
   On Windows Server without Desktop Experience and on a Linux desktop
   without GTK 4 the question is a plain system message.
   Compare the fingerprint with the one in **Settings > Computer >
   NanoKVM OS Agent** and allow it only if they are the same. This is needed once.

The page then shows **Connected**, the computer's system and the agent's
version. After a restart of the NanoKVM server the agent takes about half a
minute to connect again; after the cable is plugged in, a second or two. When
NanoKVM OS brings a newer agent, the page says so: run the setup again. The
agent never updates itself.

### The setups on the command line

| | Windows, an administrator's console | Linux | macOS |
| --- | --- | --- | --- |
| Everything | `NanoKVM-OS-Agent-Setup-Windows.exe install` | `sh NanoKVM-OS-Agent-Setup-Linux.sh install` | `sh NanoKVM-OS-Agent-Setup-macOS.command install` |
| Without the sensors | `install --no-sensors` | | |
| The sensors alone | `install --no-user` | `sensors install` (root) | |
| Login console on USB serial | | `console apply`, `console undo` (root) | |
| Remove | `uninstall` | `uninstall`, `sensors uninstall` | `uninstall` |
| What is installed | | `status` | `status` |

On Windows the programs are in `Program Files\NanoKVM`, with two scheduled
tasks: **NanoKVM Sensors** runs as SYSTEM from the start of Windows, and
**NanoKVM OS Agent** runs at the sign-in of each user with that user's rights and
no more. On Linux the agent is in `~/.local/share/nanokvm-agent`, started by
the systemd user unit `nanokvm-agent.service` (without systemd, by the
desktop's autostart). On macOS it is in
`~/Library/Application Support/nanokvm-agent`, started at the user's sign-in by
the launch agent `io.github.dormancygrace.nanokvm-agent`, and writes to
`~/Library/Logs/NanoKVM OS Agent/service.log`. Removing it keeps the list of
the NanoKVMs the user allowed, so that an update by hand does not ask again;
`nanokvm-agent --forget-kvm FINGERPRINT`, run from the agent's directory,
removes one from it while the agent is installed.

### The NANOKVM disk

While the sensors or the agent's USB connection are on, the computer sees a
small read-only disk labelled `NANOKVM` next to the virtual drive, with the
setups, the console helper and a `README.txt`. It is a second LUN of the
virtual drive, so it costs no USB endpoint and needs the virtual disk in the
USB composition. The server puts it together itself
(`server-cpp/src/usb/helper_disk.cpp`, a 16 MiB FAT image in
`/var/lib/nanokvm/helper-disk.img`) and builds it again when the package
`nanokvm-host-sensors` brings a new version. The computer keeps the disk it
has until its USB devices reconnect: the page says so and offers **Reconnect
USB**, and the setups as downloads.

## In the remote console

While the agent is connected, the bar has a **Clipboard and files** button:

- **Copy my clipboard to the computer** and **Copy the computer's clipboard
  here** carry text, up to 64 KB, when they are pressed. Nothing is copied by
  itself, and pictures or files in a clipboard are not carried. The first one
  needs an HTTPS page, because browsers give the clipboard to no other.
- **Send files to the computer** sends up to 256 files at once. Files can also
  be dropped on the computer's screen. The agent saves them in the user's
  Downloads folder, or in the home folder if there is none, and gives a file a
  new name rather than replace one. Folders are not sent. NanoKVM keeps no
  copy: the bytes pass through its memory as fast as the computer takes them.
- **Computer terminal** opens a shell on the computer in a new tab. It is also
  one of the terminals on the **Terminal** page. It ends with the page.

**Keyboard > Paste** uses the computer's clipboard too: the text is put there
and pasted with Ctrl+V (Shift+Insert on Linux, Command+V on macOS). It then
takes any language and symbols at once, whatever keyboard layout the computer
uses, and replaces what was in the computer's clipboard. **Type it with the
keyboard** brings the usual way back, for a sign-in screen or a firmware
setup, which the agent does not reach.

## Removing the agent

**Settings > Computer > NanoKVM OS Agent > Remove the agent** removes it from
the computer. The button is there while the agent is connected and can do it
(from version 1.3.0), and only for administrators. It does what the removal in
the agent's setup does, and nothing else can be named in the request:

- **Windows** shows a window on the computer's screen that asks to confirm,
  then asks for administrator rights. The agent goes for every user of the
  computer, with its sensors; the PawnIO driver stays.
- **Linux** and **macOS** remove the program of the signed-in user and its
  start at the sign-in at once. On Linux, the sensors without a desktop and the
  login console, which the setup installs as root, stay: the setup removes
  them.

The computer keeps its list of allowed NanoKVMs. An agent from Homebrew is
Homebrew's to remove, so the button is not shown for it.

## Who may use it

The three switches in **Settings > Computer > NanoKVM OS Agent** turn each
part on and off for everyone. The clipboard and files are on; the terminal is
off until an administrator turns it on.

- Administrators and users can use the clipboard and send files. A viewer
  cannot.
- The terminal is for administrators, within a few minutes of confirming their
  password. It acts with the rights of the user who is signed in to the
  computer, also while the computer's screen is locked: whoever may open it
  does not need the password of the computer.

The agent recognizes the NanoKVM by a key, which the NanoKVM makes on its
first start: another device in the same USB port has to be allowed anew. The key and the three switches are in
`/etc/nkos/computer-agent.json`, which only root can read. A
[settings backup](SETTINGS-RECOVERY.md) contains them for the same device; a
copy of the settings on another NanoKVM gets a key of its own, and the
computer asks again.

The event log says who opened a terminal, who sent which files and who asked to
remove the agent. What is
copied is never written to a log.

## API

All under `/api/vm/computer-agent`:

| Request | Meaning |
| --- | --- |
| `GET` | Whether the USB function is on, the fingerprint, whether the computer waits for approval, the version, whether it is NanoKVM OS Agent (`ours`), the switches, and what works now |
| `PUT` `{"clipboard","files","terminal"}` | The switches (an administrator) |
| `POST remove` | Asks the agent to remove itself (an administrator). `removable` of the first answer says whether it can, `removal` how far it is: `asked` (it waits for the computer's user), `started`, `declined`, `failed`, `unconfirmed` (the connection ended after it started) |
| `POST clipboard/read` | `{"text","truncated"}` |
| `POST clipboard/write` `{"text"}` | Puts the text into the computer's clipboard |
| WebSocket `files` | The page sends `{"files":[{"name","size"}]}`, then binary messages: the number of the file (32 bits, little endian) and its next bytes, never more than the `credit` messages allow. A `done` message ends each file with its status and path. |
| WebSocket `terminal` | Binary messages are the terminal's bytes both ways; a text message `{"rows","cols"}` is its size. Close code 4411 carries why it ended. |

`status` of the first answer is also `agent` in `GET /api/vm/live-status`.

## Inside

The USB function is a vendor interface (class FF, subclass 4A, protocol 01)
made with FunctionFS. `nkos-agent` holds its endpoints and starts before the
gadget is bound, so a restart of the server does not reconnect USB. The server
talks to it over the socket `/run/nanokvm-agent/link`; one connection is one
session of the protocol. Microsoft OS descriptors bind WinUSB to the interface
on Windows, so no driver is installed there.

The protocol is version 5 of
[IP-KVM OS Services](https://github.com/jetkvm/os-services/blob/main/PROTOCOL.md),
published by JetKVM. NanoKVM OS Agent adds two services to it, the sensors and
its own removal:

- `session.info` carries `"nanokvm_agent": true`, which is how the NanoKVM
  tells it from another program.
- The NanoKVM asks for the sensors with `"nanokvm_sensors": true` in
  `session.config`, and only while they are set to arrive this way.
- Each report is one message of the service `0x4e01`, kind 1: the JSON of
  [Computer sensors](HOST-SENSORS.md#what-the-nanokvm-accepts), at most 64 KiB.
  A longer report is cut at a whole reading.
- `"nanokvm_remove": true` in `session.info` says that the agent can remove
  itself. The NanoKVM asks for it with service `0x4e02`, kind 1, without a
  payload. The agent answers with kind 2, one byte: 1 started, 2 waits for the
  user, 3 declined, 4 failed. The removal stops the agent before it is done,
  so nothing confirms it: the page says that the agent disconnected during the
  removal and how to check.

A program that speaks the protocol without those services, such as JetKVM's own
on a Mac, gives the clipboard, files and terminal; the page then says that the
sensors do not come from it.

## Source and licence

`addons/host-sensors/agent` (Rust) began as JetKVM's
[os-services](https://github.com/jetkvm/os-services), under the MIT licence,
which stays in that directory and in the package. Removed from it: the
picture of the screen and the description of what is on it (NanoKVM OS has the
picture from HDMI) and the update from the Internet. Added: the sensors and the
setups above. `build.sh VERSION OUTPUT` there builds it for Windows and Linux,
`build-macos.sh VERSION OUTPUT` on a Mac for macOS (one program for both
processors); `scripts/build-addon.py` puts them into the setups and the
package. `addons/host-sensors/macos` has a Homebrew formula for the same
program, made and tested with every build and not published yet.
