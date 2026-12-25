# Redfish and IPMI

Data centre tools can switch the host on and off through the NanoKVM's ATX connection, read its sensors and open its serial console, as they would with a server's BMC:

- **Redfish** (`fence_redfish`, Ansible's `community.general.redfish_*`, Terraform's `dell/redfish`, `bmclib`).
- **IPMI over LAN** (`ipmitool -I lanplus`, `ipmiconsole`, `fence_ipmilan`).

Both are part of NanoKVM OS and off by default. They are set up in Remote access > Redfish and IPMI, each on its own switch, with one BMC account for both.

While IPMI runs, its tab also shows the IPMI status: the UDP port, open sessions, clients locked out for too many logins, the last power command with its time, and who has the serial console open.

## What it serves

| Request | Redfish (`ResetType`) | IPMI (`ipmitool chassis power …`) | Buttons |
| --- | --- | --- | --- |
| Power state | `PowerState` of `Systems/1` | `status` | none; the power LED |
| On | `On` | `on` | short press, unless the host is on |
| Off | `ForceOff` | `off` | power button held, unless the host is off |
| Shut down | `GracefulShutdown` | `soft` | short press, unless the host is off |
| Reset | `ForceRestart` | `reset` | reset button |
| Power cycle | `PowerCycle` | `cycle` | hold, wait for the LED to go out (≤10 s), 2 s, short press; an error without the short press if the LED stays lit |
| Power button | `PushPowerButton` | — | short press |

- **"Unless the host is on/off"** uses the power LED; a press that changes nothing is skipped.
- **ATX switches** (Computer > Power): with **Host power and reset buttons** off, every power request fails (Redfish answers `ActionNotSupported`); with **Host LEDs** off, the requests behave as with **Power LED connected** off below.
- **Power LED connected** (on by default): turn it off when the NanoKVM's power LED header is not wired to the host. An unwired LED line reads "off" whatever the host does, so a forced power-off would be reported done without a press, and fencing would believe a running host is off. With the setting off, Redfish omits `PowerState`, IPMI answers Get Chassis Status with an error ("not in this state"; IPMI has no "unknown", and "on" would make a fence agent skip a power-on), and every power request presses; a forced power-off of a host that is already off holds the button, which leaves it off. Fence agents (`fence_redfish`, `fence_ipmilan`) read the state before acting, so with the setting off they refuse rather than act blindly; direct requests (`ipmitool chassis power off`, a Redfish `Reset`) press.
- **The hold of a forced power-off** is the power menu's long press, 5 s, unless the settings page sets its own.
- **A press that has started runs its full length** and then lets go of the button, also when the client disconnects or stops waiting; a press cut short would turn a forced power-off into a short press.
- **Redfish** serves `/redfish/v1/` (no login), `Systems/1`, `Chassis/1`, `Managers/1` and `SessionService`; with its own switch also the virtual drive, and the host's sensors while its agent reports them (both below).
  - It accepts HTTP Basic and `X-Auth-Token` sessions (`POST /redfish/v1/SessionService/Sessions`).
  - With Redfish off, `/redfish/` answers 404.
- **IPMI** is IPMI v2.0 / RMCP+ only.
  - Cipher suites 3 and 17; other suites and IPMI v1.5 sessions are refused.
  - It serves Get Device ID, Get Chassis Status, Chassis Control, Get Channel Cipher Suites, the session commands, the sensors and Serial over LAN (both below).
- **Not served:** boot device selection. The NanoKVM cannot tell the host's firmware what to start from: put the virtual drive first in the firmware's boot order once, or choose it in the firmware's boot menu through the web page.

## The host's sensors

A BMC reads a board's sensors itself; the NanoKVM gets them from the Computer sensors agent, which runs in the host's system. While that feature is on (Computer > Computer sensors), Redfish and IPMI pass the readings on, without a switch of their own; with it off, these resources do not exist and IPMI lists no sensors.

| Resource | Holds |
| --- | --- |
| `Chassis/1/Thermal` | temperatures (`ReadingCelsius`) and fans (`Reading` in RPM): what monitoring made for BMCs reads |
| `Chassis/1/Power` | voltages (`ReadingVolts`); no `PowerControl`, since the agent reads the power of single parts, not what the computer draws |
| `Chassis/1/Sensors` | every reading Redfish has a type for, one resource each: temperatures, voltages, currents, power, fans, percentages (load, fan control, levels), frequencies, energy, humidity, flow |

- **All readings are served,** also those the page is set not to show.
- **A sensor keeps its name in `Sensors`:** the member's `Id` is made of the part and the reading's name, the same in every report and after a restart. In the arrays of `Thermal` and `Power` Redfish names a member by its place (`MemberId`), which can change when the agent finds another sensor; each member links to its `Sensors` resource (`RelatedItem`).
- **A silent agent** (the host is off, in its firmware, or the agent stopped) leaves the resources without readings and with `Status.State` `UnavailableOffline`: an old reading never passes for a current one.
- **Not served:** data sizes, throughput, noise and factors (Redfish has no reading type for them).

**Over IPMI** (`ipmitool sdr`, `ipmitool sensor`) the same agent's temperatures, fans, voltages, currents and power are served, as a sensor data repository.

- An IPMI reading is one byte with a scale, so it is coarser than the page's: 1500 RPM may read as 1498. The scale follows the largest value seen; when it changes, clients read the records again.
- A name has at most 16 characters: `CPU` or `MB` for the part, then the sensor's own name, numbered when two would be the same.
- There are no thresholds, since the agent does not know them. A sensor that is gone, or a silent agent, reads as not available, and a sensor keeps its number while the service runs.

## Serial console over IPMI (Serial over LAN)

`ipmitool` and `ipmiconsole` can open the host's serial console through the NanoKVM. Off by default: switch it on in the IPMI tab, where the port and speed are set too.

```
ipmitool -I lanplus -H <device> -U admin -P '<password>' sol activate     # ~. ends it, ~B sends a break
ipmitool -I lanplus -H <device> -U admin -P '<password>' sol deactivate   # ends it for whoever has it open
```

- **Port:** UART1 (the default), UART2, or `/dev/ttyGS0`, the USB serial port, which needs USB serial in the [USB composition](USB-COMPOSITION.md). The host has to have a console there: [USB serial console](USB-SERIAL.md) says how to set one up over USB.
- **Speed:** 9600 to 115200 baud, 8 data bits, no parity, 1 stop bit, no flow control. `ipmitool sol set` does not change it.
- **Shared with the web terminal.** Both can have the same port open at once: both see what the host writes, and both can type. When the terminal already has the port open at another speed or format, Serial over LAN is refused, and the other way round.
- **A port of another function** (the CH9329 input, a KVM switch, a UPS) is not taken away from it: activation fails, and the IPMI status on the page says who has the port. See [Serial port ownership](SERIAL-PORTS.md).
- **One IPMI client at a time**; a second one is told that the console is in use. The session needs the operator privilege and encryption, which `ipmitool` uses by default.
- **Nothing is lost silently:** each packet is confirmed and repeated until it is. The NanoKVM keeps up to 256 KiB of output for a slow client and tells it when more was dropped.
- **When the client goes away** without closing the console, the port is free again after a minute. When the port itself goes (USB unplugged), the IPMI session ends; `ipmitool` notices only by its keepalive, after about a minute and a half.

## The NanoKVM itself in Redfish

| Resource | Holds |
| --- | --- |
| `Managers/1/EthernetInterfaces` | the NanoKVM's own network interfaces: MAC and IP addresses, link, gateway, name servers |
| `Managers/1/NetworkProtocol` | host name, and which of HTTP, HTTPS, IPMI and SSDP are on, with their ports |
| `Managers/1/SerialInterfaces/1` | the port and speed of Serial over LAN |
| `TaskService/Tasks` | insertions of virtual media that take long (below) |

All of them are read-only; the settings are changed on the page.

## Finding the Redfish service

While Redfish is on, the NanoKVM answers tools that search the local network for Redfish services. **Answer searches of the network** in the Redfish tab turns that off.

- **SSDP**, as the Redfish standard describes it: a search for `urn:dmtf-org:service:redfish-rest:1` (also `ssdp:all` and `upnp:rootdevice`) sent to 239.255.255.250, UDP 1900. Only IPv4 searches from the device's own networks are answered, a limited number at a time, and the NanoKVM does not announce itself unasked. The answer holds the address of the service and its UUID. A firewall has to let UDP 1900 in ([Automatic service rules](FIREWALL.md#automatic-service-rules) know it).
- **mDNS**: `_redfish._tcp`, while the device's mDNS is on. See [Finding NanoKVMs on the network](DISCOVERY.md).

```
python3 -c 'import redfish; print(redfish.discover_ssdp())'   # DMTF's python-redfish-library
avahi-browse -rt _redfish._tcp
```

## Virtual media through Redfish

Off by default, with a switch of its own under Advanced: the BMC account can then start the host from an image it names, and the NanoKVM fetches the address it is given.

Redfish controls Drive 1 of the web page's Images menu; the other image drives remain independent. Redfish shows it as `Systems/1/VirtualMedia/1` and, for older clients, as `Managers/1/VirtualMedia/1` (the same drive).

| `Image` of `InsertMedia` | The computer gets | Notes |
| --- | --- | --- |
| `http://…`, `https://…` | a read-only CD/DVD drive | read from the web server as the computer asks for it, as "From URL" on the page; `UserName` and `Password` for HTTP Basic |
| `smb://server/share/path.iso` | a read-only CD/DVD drive | from a file share; `UserName` and `Password` are required |
| `file:///data/NAME.iso` | a read-only CD/DVD drive | an image on the NanoKVM's card, as listed on the page |
| `file:///data/NAME.img` | a writable disk | `WriteProtected` must be `false` or absent |

- **`InsertMedia` answers when the computer has the medium**, or with the reason the image did not connect (not found, no byte ranges, wrong password). It gives up after 45 s.
- **When that takes longer than 8 s**, or the request says `Prefer: respond-async`, the answer is 202 with a task: `Location` is its monitor, which answers 202 until the insertion ends and then with its result. A second `InsertMedia` meanwhile answers 409. Saving the settings leaves the task and its address as they are; another BMC user name or password forgets the tasks, and their addresses are not used again.
- **One medium at a time.** With a medium in the drive, whoever put it there, `InsertMedia` answers 409: eject first. `EjectMedia` takes out a local image (forced, like a drive's button) and ends a remote one, also one a browser serves. The image of network boot stays; turn network boot off on its page.
- **What is shown** in the resource is the address without its query and never the credentials.
- **Works with** Ansible's `community.general.redfish_command` (`VirtualMediaInsert`, `VirtualMediaEject`) and `redfish_info`, the `sushy` library, `bmclib` and `gofish`, Terraform's `dell/redfish` (`redfish_virtual_media` and `redfish_power` resources; its `redfish_virtual_media` *data source* needs a Dell iDRAC), and the DMTF Redfish-Service-Validator. OpenStack Ironic's and Metal3's `redfish-virtual-media` boot does not work: it also sets the boot device through Redfish, which is not served.

```
curl -k -u 'admin:<password>' -H 'Content-Type: application/json' -d '{"Image":"https://server/install.iso"}' \
  https://<device>/redfish/v1/Systems/1/VirtualMedia/1/Actions/VirtualMedia.InsertMedia
curl -k -u 'admin:<password>' -H 'Content-Type: application/json' -d '{}' \
  https://<device>/redfish/v1/Systems/1/VirtualMedia/1/Actions/VirtualMedia.EjectMedia
```

## Accounts and security

- **One BMC account for both protocols, separate from the web accounts.**
  - User name: 1–16 characters.
  - Password: 8–20 bytes, the IPMI limit.
  - The `/redfish/` routes take no web login; the server checks the BMC account, as any BMC does.
- **The password is kept as written** in `/etc/nkos/bmc/config.json` (root only). RMCP+ uses it as the key of its login handshake.
- **RMCP+ gives out a password hash.** It sends a hash of the password to anyone who starts a login (RAKP message 2), so an attacker who can reach UDP 623 can guess the password offline. Hence IPMI is off until turned on. Use a long password used nowhere else, and open the port only to trusted networks.
- **IPMI answers are larger than the requests.** The ASF pong and RAKP message 2 are 2–3 times the size of their requests, which can be abused for reflection from forged addresses. This is inherent to the protocol.
- **Login limits.**
  - Redfish refuses a client for a minute after 5 failed logins. The client is the connection's address (for IPv6, its /64); an `X-Forwarded-For` header is ignored. Each attempt is counted before the password is compared, so parallel requests cannot get more guesses. Behind a reverse proxy of your own (nginx, Tailscale Serve), all clients share the proxy's address and its limit.
  - Redfish refuses state-changing requests that are not JSON (`Content-Type: application/json`) or that a browser marks as cross-site, so another web page cannot use credentials the browser has cached.
  - IPMI refuses a client for a minute after 20 logins in a minute, failed or not. A wrong password shows only on the client's side, and each login hands out a hash. The table of clients is bounded, since UDP addresses can be forged.
- **Security notifications** (Settings > Notifications, Logins) cover both protocols, as the web login: a lockout, and a login from an address the BMC user has not logged in from before (`admin (Redfish)`, `admin (IPMI)`). The IPMI limit counts all logins (see above), so it has its own message: login attempts limited, not failed logins.
- **Power control does not wait for the browser's input control.** A fence agent must be able to switch the host off whoever holds the keyboard.

## How it works

- **Redfish** runs in the web server itself, on its port and certificate: no extra process. A change of settings applies at once and ends the open Redfish sessions; fence agents log in for each action.
- **IPMI** runs in the web server too, as a UDP listener that exists only while IPMI is switched on.
  - It listens on UDP 623 (configurable). A change of the account, port or hold restarts it and ends its sessions; other changes leave it alone.
  - A packet whose handling fails is dropped and logged; the server and its video go on.
  - It presses the buttons through the same power logic as Redfish, and never opens a GPIO line itself.
  - A power action is answered at once and then carried out, since a forced power-off holds the button for longer than `ipmitool` waits.
- **BMC operations are exclusive:** Redfish and IPMI share a server-side guard for the whole operation. An overlapping BMC action fails as busy; Redfish returns HTTP 503. IPMI acknowledges queued commands before execution, so execution failures appear in the application log.
- **The buttons and LEDs are the web page's:** the same GPIO lines, pulse lock and LED monitor.

The `nanokvm-base` package provides the name `nanokvm-ipmi` of the former add-on. NanoKVM Lite has no ATX lines: power requests fail there, and Redfish omits `PowerState`.

## Trying it

```
curl -k -u 'admin:<password>' https://<device>/redfish/v1/Systems/1
curl -k -u 'admin:<password>' -H 'Content-Type: application/json' -d '{"ResetType":"PowerCycle"}' \
  https://<device>/redfish/v1/Systems/1/Actions/ComputerSystem.Reset
ipmitool -I lanplus -H <device> -U admin -P '<password>' chassis power status
ipmitool -I lanplus -H <device> -U admin -P '<password>' sdr
```

## Source and development

The IPMI protocol and its listener are in `server-cpp/src/bmc/ipmi.cpp`, Serial over LAN in `ipmi_sol.cpp`, the sensor repository in `ipmi_sensors.cpp`. Redfish is in `redfish.cpp`, its tasks in `redfish_tasks.cpp`, the manager's resources in `redfish_manager.cpp`, and the answers to SSDP searches in `ssdp.cpp`. The shared configuration and power operations are in `config.cpp` and `service.cpp`. The serial port shared with the web terminal is `server-cpp/src/system/serial_terminal.cpp`. Both protocols use the same shared BMC implementation.
