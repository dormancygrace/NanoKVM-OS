# Clipboard, files and a terminal of the computer

A program on the computer can share its clipboard with the remote console,
take files from it and open a terminal in it. Everything goes over the USB
cable; the computer needs no network and no driver.

The program is [IP-KVM OS Services](https://github.com/jetkvm/os-services) by
JetKVM, an open program for Windows, macOS and Linux. NanoKVM OS speaks its
[protocol](https://github.com/jetkvm/os-services/blob/main/PROTOCOL.md)
(version 5) and does not contain or change the program. It needs Windows 11 on
x64, macOS 12.3 or later on Apple silicon, or Linux on x64, and somebody
signed in to the computer.

## Setting it up

1. In **Settings > Computer > USB > Mode**, turn on **Computer agent** and
   apply. It takes one bulk IN and one bulk OUT endpoint, so it fits next to
   the keyboard, both pointers and the virtual disk
   ([endpoint budget](USB-COMPOSITION.md)). USB reconnects for a moment.
2. Install the program on the computer from its
   [releases](https://github.com/jetkvm/os-services/releases).
3. The program asks on the computer's screen whether to allow this KVM.
   Compare the fingerprint with the one in **Settings > Computer > Clipboard
   and files** and allow it only if they are the same. This is needed once.

The page then shows **Connected**, the computer's system and the program's
version. After a restart of the NanoKVM server the program takes about half a
minute to connect again; after the cable is plugged in, a second or two.

## In the remote console

While the program is connected, the bar has a **Clipboard and files** button:

- **Copy my clipboard to the computer** and **Copy the computer's clipboard
  here** carry text, up to 64 KB, when they are pressed. Nothing is copied by
  itself, and pictures or files in a clipboard are not carried. The first one
  needs an HTTPS page, because browsers give the clipboard to no other.
- **Send files to the computer** sends up to 256 files at once. Files can also
  be dropped on the computer's screen. The program saves them in the user's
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
setup, which the program does not reach.

## Who may use it

The three switches in **Settings > Computer > Clipboard and files** turn each
part on and off for everyone. The clipboard and files are on; the terminal is
off until an administrator turns it on.

- Administrators and users can use the clipboard and send files. A viewer
  cannot.
- The terminal is for administrators, within a few minutes of confirming their
  password. It acts with the rights of the user who is signed in to the
  computer, also while the computer's screen is locked: whoever may open it
  does not need the password of the computer.

The program and the NanoKVM recognize each other by a key, which the NanoKVM
makes on its first start. The key and the three switches are in
`/etc/kvm/computer-agent.json`, which only root can read. A
[settings backup](SETTINGS-RECOVERY.md) contains them for the same device; a
copy of the settings on another NanoKVM gets a key of its own, and the
computer asks again.

The event log says who opened a terminal and who sent which files. What is
copied is never written to a log.

## API

All under `/api/vm/computer-agent`:

| Request | Meaning |
| --- | --- |
| `GET` | Whether the USB function is on, the fingerprint, whether the computer waits for approval, the version, the switches, and what works now |
| `PUT` `{"clipboard","files","terminal"}` | The switches (an administrator) |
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

The program can also send a picture of the screen and describe what is on it.
NanoKVM OS uses neither: the picture comes over HDMI.
