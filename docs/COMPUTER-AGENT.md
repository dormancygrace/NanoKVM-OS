# NanoKVM OS Agent

NanoKVM OS Agent is a small program on the computer the NanoKVM is plugged into.
It shares that computer's clipboard with the remote console, takes files,
opens a terminal, and sends the computer's [sensors](HOST-SENSORS.md) and, when
asked, its [log](COMPUTER-LOG.md).
Everything goes over the USB cable; the computer needs no network.

| Part | Windows 11 and Windows Server 2022 and 2025, x64 (Windows 10 from version 1809, not tested) | Linux, x86-64 and ARM64 | macOS, Apple silicon and Intel |
| --- | --- | --- | --- |
| Clipboard, files, terminal | for each user who signs in | for the desktop user who installs it (X11 or Wayland) | for the user who installs it |
| Sensors | a task of the system, before anyone signs in | with the desktop agent, or alone as a system service | with the agent; [no temperatures or fans](HOST-SENSORS.md#macos) |
| The computer's log, when [turned on](COMPUTER-LOG.md#through-the-agent) | the System and Application event logs, with the sensors part | the systemd journal | a part of the unified log, for an administrator |
| Login console on the USB serial port | no | the [console helper](USB-COMPOSITION.md#linux-host-setup-the-console-helper), in the same setup | no |

The setups are not signed with a certificate of Microsoft or Apple. Windows
may ask before it starts its setup ("More info", "Run anyway"). macOS starts
the setup from the NANOKVM disk; one downloaded with a browser it blocks at a
double click, so start that one in Terminal with `sh`.

The agent for macOS is built for macOS 11 and later. It is tested on macOS 15
and 26 without a NanoKVM, and with one on a MacBook Air M5 with macOS 27.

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
     Or install it with [Homebrew](#macos-with-homebrew) instead.
3. The agent asks on the computer's screen whether to allow this NanoKVM.
   On Windows Server without Desktop Experience and on a Linux desktop
   without GTK 4 the question is a plain system message.
   Compare the fingerprint with the one in **Settings > Computer >
   NanoKVM OS Agent** and allow it only if they are the same. This is needed once.

The page then shows **Connected**, the computer's system and the agent's
version. After a restart of the NanoKVM server the agent takes about half a
minute to connect again; after the cable is plugged in, a second or two. When
NanoKVM OS brings a newer agent, the page says so. Update it using the same
method you used to install it. Run the setup again or follow the
[Homebrew instructions](#macos-with-homebrew). The agent never updates itself.

### macOS with Homebrew

```sh
brew install dormancygrace/nanokvm/nanokvm-agent
brew services start nanokvm-agent
```

The [NanoKVM OS tap](https://github.com/dormancygrace/homebrew-nanokvm)
packages the same agent as the NANOKVM disk. Choose one installation method
to avoid running two copies. Homebrew starts the agent when you sign in and
writes its log to `$(brew --prefix)/var/log/nanokvm-agent.log`.

The tap checks the add-on feed daily and tests each new version before
publishing it. To update the Homebrew installation, run `brew upgrade nanokvm-agent` and then
`brew services restart nanokvm-agent`. To remove it, run
`brew services stop nanokvm-agent` and then `brew uninstall nanokvm-agent`.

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
desktop's autostart). On macOS the setup from the NANOKVM disk installs the
agent in `~/Library/Application Support/nanokvm-agent`. The launch agent
`io.github.dormancygrace.nanokvm-agent` starts it when the user signs in.
This installation writes its log to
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

While the agent is connected, the ordinary keys share the clipboard between
this browser and the computer:

- **Ctrl+V** pastes on the computer what was copied here. The page puts it into
  the computer's clipboard first and then presses the keys. Copied files are
  pasted too, into the folder that is open there. Keys pressed meanwhile wait
  for a short text; after files and long texts, which take longer, the page
  pastes only if nothing else was pressed or clicked in between, and otherwise
  says that all is ready to be pasted.
- **Ctrl+C** and **Ctrl+X** copy on the computer, and the text comes to this
  browser's clipboard. For files, a card with their names and **Download**
  appears: a browser cannot put files into its clipboard. Several files or a
  folder come as one ZIP. macOS asks once per folder, such as Downloads or
  Desktop, whether the agent may open files there, and again after an update of
  the agent.
- **The later copy wins.** If somebody copied something at the computer after
  you did here, Ctrl+V pastes that.

Text goes up to 16 MB, files have no limit but the free space of the
computer's disk. Up to 256 files go at once; pack folders into an archive on
the way to the computer. Pictures without a file are not carried. Lines of text
end as the computer's system ends them, CRLF only on Windows. Shift+Insert,
Ctrl+Insert and the terminals' Ctrl+Shift+C and Ctrl+Shift+V work as well.

A Mac copies with Cmd, other computers with Ctrl. When one of the two is a Mac,
the page presses the keys the computer knows: Ctrl+C here is Cmd+C on a Mac
there, and Cmd+C on a Mac here is Ctrl+C on Windows or Linux. Turn this off in
the menu below to send the keys as they are, for example Ctrl+C in the Mac's
Terminal. Both switches are kept in this browser.

If the connection breaks during a transfer, it goes on from where it stopped,
for up to ten minutes. The page has to stay open.

The bar has a **Clipboard and files** button with the same and more:

- **Copy my clipboard to the computer** and **Copy the computer's clipboard
  here**, for a phone or without the keys. The first one carries text and needs
  an HTTPS page, because browsers give the clipboard to no other.
- **Send files to the computer** puts the files into the user's Downloads
  folder, or into the home folder if there is none, and gives a file a new name
  rather than replace one. Files can also be dropped on the computer's screen.
- The two switches: the shared clipboard, and Cmd for Ctrl.
- **Computer terminal** opens a shell on the computer in a new tab. It is also
  one of the terminals on the **Terminal** page. It ends with the page.

NanoKVM keeps no copy: the bytes pass through its memory as fast as the other
side takes them. The computer keeps pasted files in the agent's cache folder
until an hour after something else was copied, a day at most, or until the agent
ends. The speed is that of the NanoKVM's processor: about 4 MB/s on a Cube with
the video open.

With an agent older than 1.3.0 the buttons carry text up to 64 KB, and Ctrl+C
and Ctrl+V are only keys.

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

The agent tells the NanoKVM only that something was copied, not what. It is read
when somebody presses the copy keys or the button in the remote console.

The event log says who opened a terminal, who sent or took which files and who
asked to remove the agent. A copied text is never written to a log.

## API

All under `/api/vm/computer-agent`:

| Request | Meaning |
| --- | --- |
| `GET` | Whether the USB function is on, the fingerprint, whether the computer waits for approval, the version, whether it is NanoKVM OS Agent (`ours`), the switches, and what works now |
| `PUT` `{"clipboard","files","terminal"}` | The switches (an administrator) |
| `POST remove` | Asks the agent to remove itself (an administrator). `removable` of the first answer says whether it can, `removal` how far it is: `asked` (it waits for the computer's user), `started`, `declined`, `failed`, `unconfirmed` (the connection ended after it started) |
| `POST clipboard/read` | `{"text","truncated"}` |
| `POST clipboard/write` `{"text","since"}` | Puts the text into the computer's clipboard. With `since`, how many milliseconds ago it was copied, a later copy at the computer stays, and the answer is `{"kept":true}` |
| `POST clipboard/copy` `{"wait"}` | What the computer copies within so many milliseconds, or has copied already with 0: a text, or an offer of a long text or files |
| `GET clipboard/content/{offer}` | What was offered, as a download. One file that has not changed since goes on from a `Range` with its `ETag` in `If-Range`; without that, or once it changed, all of it is sent |
| WebSocket `files` | The page sends `{"files":[{"name","size"}]}`, then binary messages: the number of the file (32 bits, little endian) and its next bytes, never more than the `credit` messages allow. A `done` message ends each file with its status and path. With `"key"`, the same in each attempt, a broken transfer goes on: `resume` says how much of a file is there already. `"target":"files"` or `"text"` puts them into the clipboard instead of Downloads, and `placed` ends that. |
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
published by JetKVM. NanoKVM OS Agent adds four services to it, the sensors,
its own removal, the exchange of files and long texts, and the computer's log:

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
- `"nanokvm_exchange": true` in `session.info` stands for service `0x4e03`. The
  agent says that something was copied (kind 1), answers what the clipboard has
  (2) and sends an offer as a stream (5, 6), which the NanoKVM paces. Before a
  text or a single file it says the length, the version and where it starts (7):
  at 0 when the file is no longer the version that the browser has a part of. For files
  to the computer, which still go over `file.drop`, the NanoKVM names each batch
  with a key first (17); the agent answers how much of a file it has (3) and
  when the batch is in the clipboard (4). All kinds are in
  `addons/host-sensors/agent/src/protocol/mod.rs`.
- `"nanokvm_logs": true` in `session.info` stands for service `0x4e04`. The
  NanoKVM asks with kind 1, `{"level":4,"after":"CURSOR"}`: the least important
  level and the place in the log to go on from, empty at first. The agent
  answers once with kind 2, as soon as it has entries and after 30 seconds
  without any: `{"after","cursor","state","skipped","entries"}`, at most 200
  entries and 56 KiB. `state` is empty, `limited` or `unavailable`. An entry has
  `t` (ms), `l` (level), `s` (program), `h` (host), `c` (the event's number),
  `m` (text), `x` when it was cut and, on Windows and macOS, `n` when it was
  written after the first question: only those can tell of a new crash. The next question carries the new cursor,
  so nothing is lost when an answer is. Kind 3 ends it. On Windows
  `nanokvm-sensors.exe` reads the event logs; the agent asks it over the named
  pipe `nanokvm-logs`. On macOS the agent runs `log stream` and `log show`.

A program that speaks the protocol without those services, such as JetKVM's own
on a Mac, gives the buttons for the clipboard, files and terminal; the page then
says that the sensors do not come from it.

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
program, made and tested with every build. The
[tap](https://github.com/dormancygrace/homebrew-nanokvm) publishes it from the
signed package.

## Preparing a Windows release for WinGet

The WinGet package ID is `NanoKVM.Agent`. Availability depends on catalog approval.
Both the ordinary setup and WinGet register **NanoKVM OS Agent** in Windows
Installed apps. The fourth version number is the add-on revision, so
`1.3.0-r2` becomes `1.3.0.2`.

The unattended setup (`winget-install`, as administrator) installs both
components on a new computer. It leaves PawnIO alone. Use the interactive
setup if you want that driver for additional readings. An unattended update
keeps the installed components and the sensors task's arguments.

### One-time setup

Save a dedicated [classic GitHub personal access token](https://github.com/microsoft/winget-create/blob/main/doc/token.md)
with only the `public_repo` scope as the Actions secret `WINGET_TOKEN`.
WinGetCreate uses this account to fork `microsoft/winget-pkgs` and open
pull requests. The normal workflow token cannot write to that fork.
The first submission may require the account owner to sign Microsoft's CLA.

### Publishing and retrying

Review `winget-preview` from the add-on build. Release `nanokvm-host-sensors`
as usual. After a successful deployment from main, **APK repository** checks
the public installation URL and SHA-256, then runs WinGetCreate to open one
[WinGet pull request](https://github.com/microsoft/winget-pkgs/pulls?q=is%3Apr+NanoKVM.Agent)
per new version. PR builds, dry runs and documentation deployments cannot submit.
Microsoft reviews each submission separately.

If the secret is missing, the job warns and leaves `winget-manifests` available.
After setting the secret or resolving a transient failure, rerun **APK repository**
from main. It skips versions already in or superseded in the catalog. It also
skips matching PR titles, including closed ones. Resolve a rejection in the
existing PR or release a corrected revision.

Pages keeps up to five Windows installers independently of APK retention.
The latest version in the WinGet catalog and versions under review take
priority. The newest remaining versions fill the other slots. If all five
are protected or GitHub cannot confirm which versions are in use, the
existing installers stay available. Rerun **APK repository** after review
or recovery to publish the deferred installer. Each deployment checks
the saved SHA-256. A changed installer requires a new version or revision.

To check the production artifact, extract `winget-manifests` and select
`manifests/n/NanoKVM/Agent/<version>`. Run `winget validate --manifest <directory>`.
On a clean test machine with local manifests enabled, run
`winget install --manifest <directory> --silent`, check
`winget list --name "NanoKVM OS Agent" --exact` and test removal with
`winget uninstall --name "NanoKVM OS Agent" --exact --silent`.
