# USB composition and endpoint budget

NanoKVM exposes several independent USB functions through the SG2002 DWC2
controller. The **Settings > Computer > USB > Mode** page (and the toolbar's USB quick
menu, which opens the same panel) starts with the port's mode; in the gadget
mode it reports the active functions and edits a draft against the
controller's endpoint budget. Selecting a preset or changing an individual
switch does not reconnect USB. **Apply** sends the complete composition;
**Discard changes** restores the active values. Applying a composition
without any function turns USB off (it asks first) and applying one with a
function turns it on again.

## USB mode

The port is one of three things, chosen with the switch at the top of the
page and **Apply mode**:

| Mode | The port | What shows below the switch |
| --- | --- | --- |
| Gadget | A device for the computer: keyboard, mouse, disk, network, serial, audio, printer, webcam, NanoKVM OS Agent | The composition |
| Host | A host: devices attach to the NanoKVM | The attached devices |
| Disabled | Unused | Nothing; the composition is kept |

A gadget without any function is Disabled as well. Leaving the gadget mode
asks first: the computer loses the NanoKVM's keyboard, mouse, virtual disk,
USB network and serial console until the mode is Gadget again; video keeps
working. While the port is a host or disabled, nothing changes the
composition, RustDesk's remote access included, and **Identity (VID/PID)** is
not listed.

In the host mode the page lists what is attached (name, vendor and product
ID, port, speed, declared current) and says what the port supplies, which
depends on the board:

- **NanoKVM PCIe**: nothing. Every power input of the board is behind an
  ideal diode.
- **NanoKVM Cube**: the board's 5 V supply, when the Cube is powered through
  its power-only port and has the 5 V link described below. There is no
  current limit and no protection on it.
- **NanoKVM Lite**: its one USB-C port is also its power input. As a host,
  power the board through the 5 V pins of its header; with the 5 V link the
  port then carries the same 5 V, without a current limit or protection.

On the Cube and Lite, the port gets the board's 5 V through a 0 Ω resistor,
R65 on the LicheeRV Nano core board. Some units do not have that link:
[Sipeed's FAQ](https://wiki.sipeed.com/hardware/en/kvm/NanoKVM/faq.html)
describes removing it on early Full units against 5 V feeding back into the
computer. The board cannot sense the port's 5 V, so the page cannot tell
these units apart.

USB 2.0 devices, including self-powered hubs, must see 5 V on upstream
VBUS before they can signal attachment. If the port lacks 5 V, use a USB
power injector that passes the data lines through, isolates upstream VBUS
from its supply, and provides 5 V on the peripheral side. A compliant hub
never supplies power through its upstream port.
See the [USB-IF back-voltage test](https://usb.org/sites/default/files/USB-IFTestProc1_3.pdf#page=113).

The kernel carries the USB host core without class drivers: a device shows
in the list, and a program that talks to it through usbfs (Network UPS
Tools' `usbhid-ups`, for one) can use it; a flash drive or a keyboard
attached to the NanoKVM does nothing by itself.

The mode is two flags next to the composition's in `/etc/nkos/usb`:
`usb.host` (host) and `usb.off` (disabled); neither is the gadget mode.
`usb-gadget` reads them at boot and at every change.

## Multiple image drives

The Images menu offers up to four independent image drives. The computer sees
one by default; an administrator adds the next with **+** in the menu and
removes the last one, while it holds no image, with **Remove Drive N**. Both
reconnect the whole gadget for a moment, so the keyboard, mouse, USB network
and mounted images disconnect briefly: add the drives an installation needs
before it starts. Select **Drive 1–4**, then choose an image from the card, a
file in the browser, an HTTP(S)/SMB address, or network boot. For example, keep the installer in one drive and
a driver ISO in another. Each drive has its own mount, eject and remote
connection. Switching drives or closing the menu keeps browser ISOs connected;
closing their browser page disconnects them.

All drives share one USB mass-storage function and its endpoints. Image
slots 1–4 use LUNs 0, 3, 4 and 5; LUNs 1 and 2 remain the helper and user
disks. Their removable LUNs remain present with no medium when disabled.
The number of image drives is `usb.image_drives` (2–4; absent means one)
next to the composition flags in `/etc/nkos/usb`; `usb-gadget` creates the
LUNs up to it and removes empty ones above it before it links the function,
because a LUN cannot be added to or removed from a linked function. Linux
stops its scan at the first absent LUN, so drives go from the end only: a
drive above the count that still holds a medium stays, with the drives below
it, until it is ejected and USB restarts. Additional image drives start as
empty CD/DVD drives. Mounting or
ejecting an ISO in a CD/DVD drive does not reconnect USB. Changing a drive
between disk and CD/DVD mode reconnects the whole gadget, so every drive and
other USB function briefly disconnects. Mounts are runtime state and end at
a device reboot; changing the USB composition preserves existing image LUNs.

Each remote source owns `/dev/nbd0` through `/dev/nbd3` for its matching image
slot. A failed source or an eject releases that slot alone. Network boot uses
a shared menu server and USB internet sharing; they stay active until the last
network-boot drive is disabled. Its release downloads are shared, and updating
them updates all active network-boot drives.

Storage endpoints accept an optional zero-based `?drive=0..3`, including
`image/mounted`, `image/mount`, `cdrom`, the remote HTTP/SMB and WebSocket
endpoints, remote status/disconnect, and the netboot endpoints. Omitting it
keeps the existing first-drive behavior. The mounted-image response also has
a `drives` array of four backing paths, `driveCount: 4`, per-drive `available`,
`cdroms`, `remoteAvailable`, and `errors` arrays, plus `presented` for the
active gadget binding. Unlinked storage or an unbound gadget returns empty,
unavailable slots even if its backing files remain in configfs. Missing peer
LUNs during a live upgrade do not prevent reading Drive 1. Update the system
components (including the base package), then reboot to provision the new
layout; Apply is disabled for an unchanged composition. An already-working
RustDesk profile remains usable without rebuilding or ejecting its media.
Newly applied profiles require the LUNs of the configured image drives.

A selected-drive request (`?drive=0..3`) fails on a genuine read error in that
drive. The aggregate request (`?all=1`) returns healthy peers and reports each
read error in `errors`; it does not select Drive 1 as an authorization gate.
Extra-drive operations probe their own slot, so an error in Drive 1 does not
prevent ejecting or disconnecting a healthy Drive 2. Status invalidations
queue a trailing read and discard superseded results; a local mount/eject
remains busy until that latest refresh finishes.

The web package requires `nanokvm-web-api=4`. A page connected to an older
server exposes only Drive 1 and checks the advertised contract again before
an extra-drive mutation or browser WebSocket connection. If the old server
loaded NBD with only one device during this boot, the other remote sources
stay disabled until a reboot; existing `nbd0` media is not interrupted. The
configured `nbds_max` count distinguishes that old module from one whose
four devices are still being registered; first attachments serialize module
initialization before opening their devices.
SMB mount negotiation is serialized across helper processes, restoring the
kernel-wide cipher offer before releasing its lock, including after a helper
is killed. Established SMB sessions read in parallel.

The toolbar reads one aggregate snapshot while closed. A drive panel is
created on its first visit and retained across drive/menu changes and
transient unknown USB status, including after a failed composition apply.
A confirmed switch of USB storage off ends the sessions.

Deletion and replacement check all
LUNs; a local image cannot be mounted into another drive while it is in use.
The existing MCP and Redfish virtual-media interfaces address Drive 1.

## Presets and manual selection

| Preset | Functions | IN / OUT | Gives up |
| --- | --- | --- | --- |
| KVM (a new device starts here) | Three HID functions, storage | 4 / 2 | no network adapter on the computer |
| KVM + network | Three HID functions, network, storage | 6 / 3 | the serial console |
| KVM + serial console | Three HID functions, ACM, storage (with the helper disk) | 6 / 3 | the USB network |
| Headless server | ACM, storage (with the helper disk) | 3 / 2 | keyboard and mouse: the console and the helper disk with its script, so the server needs no network |
| RustDesk | Three HID functions, storage, audio | 4 / 3 | what turning RustDesk on switches to; a second speaker on the computer |
| Keyboard and mouse only | Three HID functions | 3 / 1 | everything else |

The keyboard keeps an interrupt OUT endpoint for lock LED reports. The relative
and absolute pointers use only IN endpoints.

The server reads the first UDC's `endpoint_budget` attribute (IN, OUT and
total assignable slots, excluding EP0). A bidirectional slot counts only once
towards the total. On older kernels and while the UDC is absent in host mode
the server uses the board limits. SG2002 has a qualified budget of 6 IN / 7 OUT
and Pro has 7 IN / 7 OUT. These limits do not guarantee FIFO space or bandwidth.
On both boards, everything at once (HID + network + storage +
ACM, 8 IN) does not fit: every preset gives something up, and its description
says what. A fresh install (`usb.dev` and an empty `usb.disk0`) runs the first
preset.

Turning RustDesk's remote access on switches USB to the RustDesk preset
(audio only when RustDesk sends sound) and keeps the composition it replaced
in `/etc/nkos/usb-before-rustdesk.json`, with the one it applied. Turning
remote access off puts the replaced composition back, a composition without
any function included, unless the composition was changed in the meantime:
then it stays and the file goes. Turning RustDesk's sound on while it runs
adds audio and still counts as RustDesk's own change. The identity is not
part of this: it stays what it is.

The expandable manual section controls keyboard, relative mouse, absolute
pointer, network, storage, ACM, audio, printer, webcam and NanoKVM OS Agent
individually, and the
**HID-only compatibility profile (USB 1.1)** switch: older descriptors for
firmware and hosts that reject the composite device, without network, storage,
audio, printer, webcam or NanoKVM OS Agent
(turning one of those on leaves the profile again). Budget usage follows the
draft. Only additions that exceed either limit are disabled; already-selected
functions can always be removed. Over-budget drafts cannot be applied.

For UEFI setup menus that do not recognize the keyboard, disable USB network,
serial console, audio and webcam while using those menus. HID with optional
storage uses per-interface device classes; enabling any of those functions
requires the composite IAD class, which some firmware does not recognize.

USB network and serial are **not mutually exclusive**. For example, keyboard +
network + storage + serial uses 6 IN / 4 OUT.

### Capture a print job

Enable **Printer** in **Settings > Computer > USB > Mode** and apply the gadget composition.
The computer sees a USB printer named **NanoKVM Printer**. Its two independent
IPP-over-USB interfaces use two bulk IN and two bulk OUT endpoints in total.
The default KVM preset plus the printer uses 6 IN / 4 OUT. The USB network
interface is optional. The host sends the document over USB and NanoKVM delivers it through the browser session.

- On macOS, add the USB printer in **Printers & Scanners** and select **AirPrint**.
- On Windows 10 (21H2 or later) and Windows 11, use **Printers & scanners** to
  add the printer with the built-in **Microsoft IPP Class Driver**.
- On Linux, enable the distribution's **ipp-usb** service with CUPS driverless
  printing and DNS-SD discovery. Select **NanoKVM Printer** in the print dialog.
  A Linux system with only the legacy USB printer backend needs ipp-usb for
  this protocol.

Keep the NanoKVM desktop open in an administrator's browser and print from the
connected computer. The first connected administrator tab receives the PDF and
starts a download. **Settings > USB** shows which tab is receiving. If the
browser asks for permission for consecutive downloads, allow it for this site.

With no receiver, the printer reports that it cannot accept jobs. Closing the
receiving tab during a transfer aborts the job. A new tab receives subsequent
jobs. The device keeps only the current document in temporary memory. Earlier
firmware's saved files remain available in **Settings > USB**.

PDF input passes through unchanged. To save selected pages, choose them in the application and
have it send only those pages. NanoKVM captures one copy in the supplied colors.
If a job asks the printer to select pages, make extra copies, or convert to
monochrome, NanoKVM reports those options back to the host. It rejects the job
when the host requires those options (`ipp-attribute-fidelity=true`). With
fidelity false or omitted, it captures the entire document as supplied.
PWG Raster and Apple Raster jobs become multipage PDFs,
and JPEG images are embedded in a PDF. The maximum input and output size is 16 MiB per document. The IPP job
completes once the tab has received the PDF and requested the download. Browser
settings control the final save location.

### Use the browser's camera on the computer

Enable **Webcam** in **Settings > Computer > USB > Mode** and apply the gadget composition.
The computer sees a USB camera named **NanoKVM Camera** (USB Video Class) and
a microphone (USB Audio Class 1, 48 kHz, mono, 16-bit) with no driver to
install. The microphone shares one audio function, **NanoKVM**, with the
speaker when **Audio** is on. Windows lists them as **Microphone (NanoKVM)**
and **Speakers (NanoKVM)**. Every audio interface carries the function name,
and the camera's control and streaming interfaces carry the camera name. The
interface names need an updated kernel and a reboot; a computer may keep
names it cached from an earlier connection.

The webcam uses two isochronous IN endpoints, one for the picture and one
for the sound: the default KVM preset plus the webcam uses
6 IN / 4 OUT. The camera offers two compressed formats:

| Format | Sizes | Frame rates |
|--------|-------|-------------|
| MJPEG (default) | 1920x1080, 1280x720, 960x540, 800x600, 640x480, 640x360, 424x240, 320x240, 320x180, 160x120 | 30, 25, 20, 15, 10, 5 |
| H.264 | the same sizes | 30, 25, 20, 15, 10, 5 |

The USB link carries 4 MB/s. Both formats remain compressed from the browser
through the network and USB: NanoKVM forwards each frame without decoding or
re-encoding it. The application on the computer chooses MJPEG or H.264; YUY2
is not advertised. Host software must accept one of these formats or decode
the compressed stream on the computer.

A device updated without a reboot keeps the camera it had, with its YUY2
descriptor, until USB is reconnected. **Reset HID** in the mouse menu, a
reboot, or a change of the USB composition reconnects USB and builds the camera
with the two formats; the settings page cannot apply an unchanged composition.
`/usr/libexec/nanokvm/usb-gadget restart` does the same when it finds the old descriptor.

The browser scales and crops its camera picture to the size
the application asked for. An H.264 stream starts with a key frame that
carries its sequence and picture parameter sets; the frames after it depend on
the ones before, as in any camera's H.264. Another key frame follows every two
seconds, and at once when NanoKVM drops a frame or the USB controller reports
one lost, so a damaged picture heals within two seconds. A browser that cannot
encode H.264 shows a message and the computer gets the grey picture instead.
Windows keeps the camera name it saw first for a device: a computer that saw
the webcam under an earlier name keeps showing that name until the device is
removed in Device Manager.

In the remote desktop, an administrator turns on **Webcam > Send this
browser's camera and microphone** and picks the camera and the microphone;
the choices are kept in the browser. Turning the switch on asks the browser
for both permissions at once. The browser opens the camera only while an
application on the computer uses it, at the size and rate the application
chose, and the microphone only while an application records; each closes
again when its application stops. Until frames and samples arrive, and
whenever the browser stops sending, the computer gets a plain grey picture
and silence, so applications never see the devices disappear. One browser
sends at a time: turning the webcam on in another browser takes it over.

The browser compresses each frame and NanoKVM forwards it over USB. For MJPEG
the browser adjusts JPEG quality to the available bandwidth at the requested
frame rate. At 1920×1080 and 30 fps its USB budget is about 107 kB per picture.
It can send up to four frames awaiting acknowledgement. If the link fills,
the encoder works from the newest camera picture when a slot opens.
H.264 is encoded at an eighth of a bit per pixel, at most 8 Mbit/s, and every
frame is forwarded once, in order; while USB is busy the browser waits and
then encodes the newest camera picture.
Browsers allow the camera only on HTTPS pages. Chromium-based browsers keep
the full frame rate while the tab is in the background or the window is
covered; other browsers may send fewer frames then.

The browser sends the microphone as uncompressed samples (768 kbit/s) with its
echo cancellation, noise suppression and level control on, so the computer's
own sound played in the same tab does not come back through the microphone.
NanoKVM keeps about 40 ms in a buffer to ride out network jitter and follows
the computer's clock by dropping or repeating single samples. Recording
applications on the computer may apply their own voice processing: a steady
test tone can be removed as noise, speech is not.

### NanoKVM OS Agent

**NanoKVM OS Agent** adds the interface that the program of that name on the
computer connects to: one bulk IN and one bulk OUT endpoint, so the default
KVM preset with it uses 5 IN / 3 OUT. What it gives and how the computer
allows it: [NanoKVM OS Agent](COMPUTER-AGENT.md).

### USB identity

The **Settings > USB > Identity (VID/PID)** page holds what the
computer reads from the
device descriptor: vendor ID, product ID, manufacturer and product strings
and the serial number.
Hosts with a USB allow-list, or endpoint security that objects to a device
called "NanoKVM", need something else there. Two presets, **NanoKVM (factory)**
(`0x3346:0x1009`, `sipeed` / `NanoKVM`) and **Generic composite device**
(the factory IDs with the names `Generic` / `USB Composite Device`), and a
**Custom** choice with the fields by hand. No preset carries another
vendor's ID: a custom vendor or product ID is the user's own, and the page says
so. The serial number is the chip UID while its field is empty (the field
shows the UID as its placeholder); a set one is 1 to 126 letters, digits,
dots, dashes or underscores, because the serial console page puts it into a
shell command and the Linux helper into a udev rule. Presets leave it as it
is. The Linux console helper's udev rule is bound to it: after a change, run
the helper's `apply` again on the host. `bcdDevice` stays the mode flag the
server reads.

The identity is part of the composition: Apply writes it with the rest and
reconnects USB, and it is in the `revision`. It can be changed while USB is
off too: Apply then only writes the files, and USB presents the identity when
it is turned on. `usb-gadget` and `usb-hid` read
`usb.vid`, `usb.pid`, `usb.manufacturer`, `usb.product` and `usb.serialnumber`
in `/etc/nkos/usb` at every start (a missing file is the factory value; see
[Where the flags live](#where-the-flags-live)). The recovery init (inside the
initramfs, which cannot rely on the root file system) reads only files on
`/boot`: `usb.manufacturer`, `usb.product`, `usb.serialnumber` and its own
`usb.idVendor` / `usb.idProduct`. A recovery boot therefore presents the
factory identity unless those files are put on `/boot` by hand. A vendor or product ID
other than the factory one stops the serial console helper's udev rule on
Linux hosts from matching (it names the IDs).

### Disk names

Settings → USB → Identity also configures the SCSI names of virtual
storage: a shared manufacturer (up to 8 printable ASCII characters), and
separate names for mounted images / remote media, the Setup Disk and User Disk
(up to 16 characters each). These are device names presented to the connected
computer, not filesystem labels; changing them does not format a disk.

Clear a field to restore its default. An empty image name follows the media
mode (USB Mass Storage, USB CD/DVD-ROM or Remote ISO). Custom names survive
media changes, reboot and RustDesk preset changes. Apply reconnects USB with
the other identity settings. Some hosts cache names until the device is
rediscovered. The settings remain editable while storage is disabled.

The API uses optional `storageIdentity: {vendor, image, setup, user}` in the
composition request; omitting it preserves existing names. GET returns all
four fields. Values reject control characters, non-ASCII, excessive length
and leading/trailing spaces. Configuration is stored in `usb.storage.vendor`,
`usb.storage.image`, `usb.storage.setup` and `usb.storage.user` under the active
USB flags directory, and participates in the same revision check, snapshot,
rollback and settings recovery as the rest of USB identity.

### User disk

**User disk**, a card below the composition: a writable FAT32 image on the
data partition (`/data/.nanokvm/user-disk.img`, label `NKVMDATA`) that the
computer sees as a third drive of the virtual storage device, for BIOS update
files, profiles and logs. Create it at one of the offered sizes (64 MiB to
4 GiB; the whole image is allocated on the card at once, the data partition
is exFAT; BusyBox `mkfs.vfat -F 32 -s 1|8` lays it out as FAT32 with one
512-byte sector per cluster up to 256 MiB and 4 KiB clusters from 512 MiB),
then turn it on: that is a composition change
(`usb.userdisk` names the image, `usb-gadget` adds `lun.2`, removable,
writable, inquiry string "NanoKVM User Disk"), so the USB devices reconnect.
Formatting anew and deleting are refused while the disk is on. It needs the
virtual disk function (it is another LUN of the same function, so it costs
no endpoints), and the Images menu never lists it: hidden directories under
`/data` are the device's own. Mounting or ejecting a CD/disk image is a
medium put into or taken out of the virtual drive and leaves the other USB
devices alone; an image mounted over another leaves the drive empty for 2.5
seconds in between, so that the computer notices. Only a change of the drive
itself, from a disk to a CD drive or back, or to another SCSI name (a remote
ISO), rebinds the gadget, because a computer reads a drive's type and name
once, when it connects: then the
computer loses and regains the user disk for a moment; what it wrote is on
the image, which the NanoKVM does not touch while the disk is on.

While the disk is off, the file list under the card browses, uploads,
downloads and deletes its files. Files and whole folders can be picked or
dropped onto the list; folders are created first (`mkdir` with
`existsOk=1`), and a name that exists or that FAT32 rejects is skipped and
reported, so an interrupted folder upload can simply be repeated. Existing
files are never overwritten. Dropping a folder preserves empty subfolders;
the folder picker only reports paths containing files. Each request mounts
and unmounts the image, about 0.1 s per small file.

The admin-only `PUT /api/vm/device/virtual` requires all seven explicit boolean
fields, `mode` (`normal` or `hid-only`) and the `revision` returned by GET;
optional `printer` and `webcam` booleans (omitted keeps them as they are); an
optional `userDisk` boolean turns the user disk on or off (omitted keeps it; on
needs the virtual disk and an existing image); an optional `identity` object (`vendorId`, `productId`, `manufacturer`,
`product`, `serialNumber`; an empty field is the factory value, the chip UID
for the serial number) sets the identity, and a request without it keeps the
one in place. The number of image drives stays as it is: GET reports it as
`imageDrives`, and the admin-only `PUT /api/vm/device/virtual/image-drives`
with `{"count": 1..4, "expected": <imageDrives from GET>}` changes it with one
stop/start. It needs the virtual disk, refuses a stale `expected` and a drive
it would remove that holds an image, and answers with the new status.
The optional `expectedVisible` field records how many
image drives were visible at confirmation. If that layout changed during a
USB reconnect, the server returns the same stale-state error before applying
the request.

IDs are `0x0001`–`0xffff`, names 1–126 printable ASCII
characters, a serial number 1–126 letters, digits, dots, dashes or
underscores. GET reports the identity with the set `serialNumber` (empty for
the chip UID), the `chipSerialNumber` and whether it is the factory one.
Missing fields, invalid budgets and stale revisions are rejected (a
composition without any function turns USB off)
before changing flags. Revision comparison and application hold both HID locks.
The legacy POST toggle endpoint remains available for older clients.

Application snapshots the eleven boot flags, the number of image drives, the USB and storage identity files, the user
disk marker and the installed profile, performs one stop/start, checks the
bound controller, the selected configfs links, the third LUN and the identity
the gadget presents, and restores the previous files and composition on
failure. Existing disk-image paths and NCM
selection are preserved when those functions remain enabled. Unchanged drafts
do not rebind. This is runtime failure recovery, not a power-loss-atomic
transaction across multiple files. A lost HTTP response is read back rather than
blindly replaying the mutation.

Individual HID disable flags are `usb.disable_keyboard`,
`usb.disable_relative` and `usb.disable_absolute`; the legacy `disable_hid`
still disables all three. Both scripts create HID function
objects in keyboard/relative/absolute order even when some are not linked. Linux
allocates HID minors when the objects are created, so absolute-only remains
`/dev/hidg2`. Disabled input functions are skipped without device-open retries.

## What the computer reaches over the USB network

The computer the NanoKVM manages is not trusted: a compromised one must not
be able to sign in to, or attack, the KVM that manages it. So over the USB
network (`usb0`) the NanoKVM accepts from the computer only what the USB
features need, and replies to its own connections:

| What | Port | While |
| --- | --- | --- |
| DHCP: the computer's address | UDP 67 | the NanoKVM serves the USB network's DHCP |
| DNS | TCP/UDP 53 | [Internet over USB](USB-INTERNET-SHARING.md) shares a connection |
| The network boot script | TCP 8070 | [network boot](NETBOOT.md) is on |
| The [computer's log](COMPUTER-LOG.md) by syslog or netconsole | UDP 514 by default | the log is received and **The computer over USB** is on |
| The web port (HTTPS, or HTTP when the server runs without TLS) | 443 by default | always, but the server answers only the [sensors agent's report](HOST-SENSORS.md) (`POST /api/host-sensors`), the [computer's log](COMPUTER-LOG.md#through-the-agent) from it (`POST /api/host-logs`) and the [console helper's download](#linux-host-setup-the-console-helper) (`GET /nanokvm-serial-console.sh`) there, and `403` to everything else |

Everything else that the computer opens over USB is dropped: the web
interface, SSH and every other service, and all of IPv6. Internet sharing's
forwarded traffic is a separate chain and is not affected. The host
watchdog's ARP requests are not IP and pass as before.

The rules are an `input` chain in the `inet nkos_usb_internet` table of
[USB Internet sharing](USB-INTERNET-SHARING.md#system-ownership-and-behavior),
loaded with the rest of that table in one `nft -f` transaction by
`nkos-usb-internet` whenever the USB network is set up: at boot, when a
composition with the network is applied, when a USB network setting changes
and at each reconciliation of the watcher. While the network function is
bound the input chain stays: where the NanoKVM gives `usb0` no address of its
own (`rndis.nodhcpd`, a subnet conflict before the first address, an error
before it) it is the table's only chain, and routing set up by hand over
`usb0` is left alone. The server checks the interface a connection arrived on, not
its destination address, which the computer can choose.

**Managing the NanoKVM from that computer.** Settings > Computer > USB > Mode,
under Internet over USB: **Computer can open the NanoKVM over
USB** (off by default, the flag `usb.host_access`) gives the computer
everything again: the input chain is not loaded and the server answers every
request from `usb0`. Turn it on only when the computer is the one you manage
the NanoKVM from. The admin API is `PUT /api/vm/usb-host-access` with
`{"enabled": true, "expectedEnabled": false}`, as for Internet over USB; GET
`/api/vm/usb-internet` reports it as `hostAccess`. With `rndis.nodhcpd` the
NanoKVM gives `usb0` no address of its own, so a USB network configured by
hand also needs this switch.

## Endpoint accounting

The SG2002 controller has seven device endpoint numbers and six configured
non-zero dedicated IN FIFOs. Endpoint zero is the USB control endpoint and is
not included below.

| Function | IN | OUT | Notes |
| --- | ---: | ---: | --- |
| Keyboard | 1 | 1 | Boot-compatible HID keyboard and LED output report |
| Relative mouse | 1 | 0 | Signed movement deltas; browser pointer lock |
| Absolute pointer | 1 | 0 | Direct 0..32767 X/Y mapping |
| RNDIS or NCM network | 2 | 1 | Bulk data plus notification IN endpoint |
| Mass storage | 1 | 1 | Bulk-only transport |
| CDC ACM serial | 2 | 1 | Bulk data plus notification IN endpoint |
| USB printer | 2 | 2 | Two IPP-over-USB interfaces sharing one browser receiver |
| USB audio (UAC1) | 0 | 1 | Adaptive speaker, host volume and mute on endpoint zero |
| Webcam (UVC + UAC1 microphone) | 2 | 0 | Isochronous MJPEG or H.264 stream, one 1024-byte packet every 250 µs (4 MB/s), no interrupt endpoint, controls on endpoint zero; adaptive isochronous 48 kHz mono microphone in the audio function, no controls |

The normal HID + network + disk composition consumes `6 IN / 3 OUT` and is
at the SG2002 IN limit. HID + disk + serial also consumes
`6 IN / 3 OUT` and is valid. HID + network + disk + serial would consume
`8 IN / 4 OUT` and is rejected before the gadget is touched.

Other NanoKVM menus call the absolute pointer a “touchpad”, but its USB descriptor is
an ordinary single-pointer Mouse application with absolute axes. It is not a
Digitizer-class touchpad and has no multitouch contacts or gestures. Keeping
both pointer interfaces is intentional: absolute mode avoids accumulated
coordinate drift during normal remote-desktop work, while relative mode is
useful for firmware, installers and software that captures the pointer.

## Host serial console

Enabling **USB Serial Console** adds a CDC ACM function without rebooting the
NanoKVM. The USB device briefly disconnects and re-enumerates. Linux normally
creates `/dev/ttyACM0` on the managed host; Windows creates a COM port. The
NanoKVM side is `/dev/ttyGS0` and can be selected from the web Terminal menu.

The server bridges the browser and the port itself: it opens the device with
exclusive access (one session per port, and other programs are refused), sets
the line raw with the chosen speed, parity, data bits, stop bits and flow
control (`ttyGS0` is nominal 9600 8N1), and copies bytes both ways. No PTY and
no external program are involved, so there are no terminal-program key
sequences; a second session on the same port, or an unplugged device, ends
with a message. Pastes of any length arrive in order.

When a terminal tab reloads or loses its connection, the server holds the
port for up to a minute. The same tab and sign-in can reconnect to that
session and receive up to 256 KiB of output buffered during the gap.
Expiration or revocation of the sign-in releases the port.

To expose a Linux login after the host kernel has enumerated the USB
device, configure a getty for the resulting `ttyACM` device. Use a persistent
udev rule when stable naming matters. CDC ACM cannot carry BIOS/UEFI output or
kernel messages emitted before the host USB stack loads; those still require
HDMI or a physical motherboard UART with firmware console redirection.

NanoKVM runs no login getty on `/dev/ttyGS0`: it would compete with the
browser terminal for the port. Enabling serial removes such an inittab entry
if one is present.

## Linux host setup: the console helper

The NanoKVM carries a script that sets the login up on the **managed Linux
host**: `nanokvm-serial-console.sh` (source: `firmware/services/`). The USB
settings page shows, while USB serial is enabled, the command that fetches
and runs it, the NanoKVM's USB serial number, and a **Test the console**
button. The host gets the script in one of two ways:

- over the network, from the NanoKVM's web server (`https://<nanokvm>/nanokvm-serial-console.sh`,
  public, `-k` for the self-signed certificate). The copied command checks the
  file with `sha256sum -c` against the SHA-256 the page received over the
  browser's connection before it runs it, so a machine on the path between the
  host and the NanoKVM cannot substitute another script. (A compromised
  NanoKVM serves both and is out of this check's reach.) The page shows the
  commands once it knows the hash. Or
- from the **helper disk**: with USB serial and the virtual disk enabled,
  `usb-gadget` attaches a second, read-only LUN to the virtual drive, a 1440 KiB
  FAT image labelled `NANOKVM` ("NanoKVM Setup Disk") with the script as
  `NanoKVM-Serial-Console-Setup-Linux.sh` and a `README.txt`.
  `mount -o ro /dev/disk/by-label/NANOKVM /mnt` then
  `sh /mnt/NanoKVM-Serial-Console-Setup-Linux.sh`. No network is needed.
  With [NanoKVM OS Agent](COMPUTER-AGENT.md#the-nanokvm-disk) or the sensors on,
  a larger disk with the same name takes its place, which also has the agent's
  setups; `NanoKVM-OS-Agent-Setup-Linux.sh console` there is this script too.

The script, in POSIX sh (dash, busybox ash):

- `plan` (default) and `status` only read. They report the distribution,
  the init system, the kernel's `cdc_acm` driver, the getty, and the NanoKVM
  on the USB bus (by `3346:1009`, with its serial number and `ttyACM` name),
  and print what `apply` would change.
- The serial number goes into a root udev rule, so the script accepts only
  what a NanoKVM can have (letters, digits, `.`, `_`, `-`; up to 126). A
  connected device that reports anything else, or such a `--serial`, ends
  every action with exit code 2 before anything is written.
- `apply` writes `/etc/udev/rules.d/90-nanokvm-serial-console.rules` on
  systemd hosts: a rule that matches the vendor, product **and serial number**,
  marks the port for ModemManager to ignore, and starts
  `serial-getty@<port>.service` for whichever `ttyACMn` the NanoKVM becomes,
  only while it is present. On sysvinit and busybox init (Alpine) it appends
  one respawn line to `/etc/inittab`. Every change goes into a manifest with
  backups under `/var/backups/nanokvm-serial-console/`, a second `apply`
  changes nothing, and `undo` reverts the last change (from `/etc/inittab` it
  removes only its own line, keeping later edits).
- It refuses, and prints the manual steps, in a container, on an immutable or
  read-only system (OSTree, NixOS), without a `cdc_acm` driver or a getty,
  and on init systems it does not handle (runit, OpenRC as PID 1).
- The bootloader's `console=` is out of its scope: CDC ACM cannot carry early
  boot output anyway.
- `--serial SERIAL` binds the rule when the NanoKVM is not plugged in yet; the
  USB page's command includes it. `--vid VID --pid PID` (or `NANOKVM_VID`,
  `NANOKVM_PID`) give the USB identity when it was changed from `3346:1009`;
  the page adds them then.

Hosts without the script: configure a login service on the managed host, not
another getty on NanoKVM's `/dev/ttyGS0`, for example the rule above's
equivalent in `/etc/udev/rules.d/`:

```udev
ACTION=="add", SUBSYSTEM=="tty", KERNEL=="ttyACM[0-9]*", ATTRS{idVendor}=="3346", ATTRS{idProduct}=="1009", ATTRS{serial}=="YOUR-SERIAL", ENV{ID_MM_DEVICE_IGNORE}="1", TAG+="systemd", ENV{SYSTEMD_WANTS}+="serial-getty@%k.service"
```

Use the unit's actual identifiers, reload udev rules, then reconnect the USB
device during a maintenance window. Do not assume numbering stays `ttyACM0`
when other serial devices exist. The USB serial number comes from the chip UID;
`0123456789ABCDEF` is only the normal profile's fallback when no usable UID is
available.

Select `/dev/ttyGS0` in NanoKVM's terminal and press Enter. The line settings
there are nominal: the terminal opens the gadget port at 9600 8N1 without flow
control, and CDC ACM carries bytes at USB speed whatever the rate.

**Test the console** sends one carriage return on `/dev/ttyGS0` from the
NanoKVM and reads the answer for up to five seconds: a login prompt, a
password prompt, an open shell (its prompt ends the text), other text, or
nothing. It refuses while the web terminal holds the port.

## Limits

Virtual ACM is a USB byte stream: its baud setting is not a measurement of
physical UART throughput.

See the [Linux gadget serial documentation](https://docs.kernel.org/usb/gadget_serial.html)
for the host/device distinction and the
[systemd serial getty template](https://github.com/systemd/systemd/blob/main/units/serial-getty%40.service.in)
for the login service.

## Runtime profile changes

Before configuring a profile, the scripts unbind the gadget and remove its
configuration and OS-descriptor links. Functions are then linked in the script's
fixed order, so interface numbers stay stable across profile changes (Windows
reports Code 10 when the network interface moves away from MI_00). Function
objects themselves are reused. The scripts check the UDC state first and never
unbind an already-unbound controller, which the vendor kernel answers with
ENODEV.

`bcdDevice` is a profile hint. If it says HID-only while configured RNDIS, NCM or
mass-storage links exist, the server treats the profile as normal so those
functions remain visible to composition and endpoint-budget checks. A
composition with NanoKVM OS Agent has revisions of its own (`0x0512`,
`0x0513` with the serial console), because Windows asks for the Microsoft OS
descriptors that bind WinUSB once per vendor ID, product ID and revision.

## Touch gestures with the absolute pointer

The absolute pointer accepts these browser gestures:

- Tap: left click; double tap: double left click.
- Keep one finger on the video and tap with a second finger: right click at the
  first finger's pointer position. Lift the second finger within 350 ms and keep
  both fingers within an 8 CSS-pixel movement tolerance.
- Move two fingers the same way: vertical or horizontal scrolling. Small
  stationary jitter does not scroll. Scrolling and pinching suppress the tap
  action.
- Spread or pinch two fingers: zoom the picture up to 800 %, in this browser
  only. While it is zoomed in, two fingers that go the same way move the picture.
  The button at the top right of the picture switches them back to scrolling, and
  the percentage beside it returns to the whole screen.
- Long press: existing right-button hold; lifting releases it.
- Tap, then touch again and move: left-button drag; lifting releases it.

The relative pointer zooms with the same gesture, and two fingers always scroll:
the zoomed picture follows the computer's pointer by itself. The browser looks for
the pointer in the video, because a relative mouse does not know where it is. Over
a moving picture such as a film it estimates the position from the movement sent.

Releasing the first finger after a two-finger gesture does not send a left click.
A cancelled touch or leaving the page releases held buttons. The gestures apply
to the touch input adapter, selected automatically for touch devices.

Toolbar and input handlers follow the applied per-function USB status. A disabled keyboard has no toolbar button, virtual keyboard or key interception. The active mouse mode falls back to an enabled USB function without overwriting the browser preference. The mode chooser appears only when both mice are enabled. Pointer Lock and the relative touchpad guide appear only where applicable. USB composition is the place to change gadget functions.

When the controlling browser disconnects and exactly one viewer remains, that viewer automatically receives control unless it explicitly selected view-only. With several remaining viewers, none is chosen automatically; the same rule is applied as viewers leave. A visible View only / Take control action supplements the lock icon on touch screens.

## Where the flags live

The USB flags are files in `/etc/nkos/usb` on the F2FS root partition:

- the composition: `usb.disk0`, `usb.ncm`, `usb.acm`, `usb.audio`, `usb.printer`, `disable_hid`, `usb.disable_*`, and others;
- the identity, the user disk marker and the USB network settings (`usb.internet`, `usb.host_access`, `rndis.*`).

`usb-gadget`, `usb-hid`, `usb-network` and the server read them there. Each write is a rename followed by a sync of the directory, so a power cut leaves either the old file or the new one. Recovery with preserved settings keeps them with the rest of `/etc/nkos`.

USB flags found on the FAT `/boot` partition are moved to `/etc/nkos/usb` by `/usr/libexec/nanokvm/usb-flags-migrate`:
- **When:** before USB startup and before the application starts. During a live package update, migration waits until the running server stops writing `/boot`. The application requires a base package that supports migration. A migration error prevents startup instead of selecting default USB settings.
- **Which set wins:** whenever `/boot` holds any of them, that set replaces `/etc/nkos/usb`.
- **Power cuts:** the new set and its atomically published manifest are complete before `/boot` is cleaned, and `/boot` is clean before the new set takes the old one's place. A run interrupted at any point is finished by the next one.

**Rollback.** A release that reads the flags from `/boot` finds none there after migration: its gadget comes up with keyboard and mice only, and the composition can be set again in its USB settings. Flags it writes on `/boot` move over again on the next upgrade.

**Card reader.** The flags cannot be edited on the card from a computer: they are on the Linux partition.
