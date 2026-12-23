# Serial port ownership

A serial port of the NanoKVM has one user at a time. The server keeps one list of who that is, so that two functions never write to the same wire and a function that is in the way is named instead of being broken.

## Who can hold a port

| Holder | How long | Name shown |
| --- | --- | --- |
| Web terminal on a serial port | while the page is open (a session) | `the serial terminal` |
| IPMI Serial over LAN | while a client has the console open (a session) | `IPMI Serial over LAN` |
| Serial console check and test | while it runs (a session) | `the serial console check`, `the serial console test` |
| Computer sensors (USB serial mode) | while the mode is set (a service) | `the host sensors` |
| UPS driver (NUT) | while the UPS is enabled (a service) | `the UPS driver (NUT)` |
| CH9329 HID transport | while it is the transport (a service) | `CH9329 HID backend` |
| XH-HK4401 KVM switch | while it is enabled (a service) | `XH-HK4401 switch` |

The NUT driver runs outside the server. The server holds its port for it while the UPS is enabled, from the server's start on, so nothing else can take it in between.

The web terminal and [Serial over LAN](BMC.md#serial-console-over-ipmi-serial-over-lan) are the one exception to a single user: both are the host's console for a person, so they open one port together, with the same speed and format. The holder shown is the one that opened it first.

## Rules

- A port is identified by its real path: `/dev/serial0` and `/dev/ttyS1` that lead to the same device are the same port.
- A request for a port that has a holder is refused with the holder's name: `/dev/ttyS1 is reserved by CH9329 HID backend` (a service) or `/dev/ttyS1 is in use by the serial terminal` (a session). Nothing is stopped, closed or taken over to make room.
- A function that is set up with a port that is not free is not started, and nothing falls back to something else: the CH9329 transport does not fall back to the USB gadget, the switch stays off.
- Opening a port takes `flock(LOCK_EX)` and `TIOCEXCL` as well, and refuses a port whose lock file (`/var/lock/LCK..ttyS1`) names a running process. This covers programs outside the server.
- A holder is released when its object ends (a lease that cannot be forgotten), including when the function is turned off or fails to start.

## Where to see it

`GET /api/serial/ports` (administrators) gives every known port, whether it exists, and its holder. The port lists in **Settings > Computer > KVM switch > Connection** offer the header's two UARTs, and the serial terminal's profiles and its port list show a port that a function holds greyed, with the name of that function; such a port cannot be connected to until the function is turned off. A port that is configured and not present stays selectable, so that a cable that is plugged in later is found.

## What the tests check, and what they cannot

`tests/serial_ports_test.cpp` (no hardware): one holder per device including a symbolic-link alias; the conflict texts; a lease that moves and releases; eight threads racing for one port, fifty times; `flock` against a forked process; a lock file with a live and with a dead process; refusing what is not a terminal. The functions' own tests check that each refuses a port that is held (`ch9329_hid_test`, `xh_hk4401_test`).

What needs a device: that the real UARTs of the board accept `TIOCEXCL` as a pty does, and which `/dev/ttyS*` nodes are wired out on the board in use.
