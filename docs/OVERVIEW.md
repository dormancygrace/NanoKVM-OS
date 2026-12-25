# Overview page

The **remote console** is the page with the video of the computer's screen and
the control of its keyboard, mouse, power and media: what a server's management
controller calls its virtual or remote console. This page names it so; its
address is `/#/screen`.

A NanoKVM is not always watched: it also runs services, reports the state of the
computer it is attached to, and waits. The overview is a start page for that
use. It shows the state of the device, and the remote screen is one click away.

## The pages around it

Every page has the same navigation, the remote console and the assistant
included: on a wide window they open in the page's place beside it, as the
other pages do.

On a wide window it is at the left, and lists one of two things, so that
neither list is longer than the window:

- the work: **Overview**, **Remote console** and the **assistant** (an
  administrator's), **Terminal**, **Virtual media** and **Event log** (an
  administrator's), and at the bottom a **Settings** row that leads to the
  other list;
- the settings: a row that leads back to the page the settings were opened
  from, a search field that finds the settings pages by their name or the
  name of their group, and the groups of the settings as one tree, one group
  open at a time, with **About** below it.

**Reboot** and **Sign out** are at the bottom of both. A page of the settings
opens the settings list from wherever it is reached (the arrow of a panel, a
link of a card). The event log, the files and the camera are rows of the work at
a settings address: they keep the list they were opened from.

The settings have seven groups:

- **Computer**: Video, Sound, Keyboard and mouse, USB, Power, KVM switch,
  Clipboard and files, Computer sensors;
- **Network**: General, Wi-Fi, Ethernet, Bluetooth, Firewall, VPN;
- **Remote access**: Redfish and IPMI, RustDesk, RTSP, VNC, WebRTC;
- **Monitoring and tasks**: UPS, SNMP, LLDP, Notifications, Scheduled tasks;
- **System**: Device, Users and security, Date and time, Updates and
  packages, Backup and reset, Diagnostics;
- **AI**: Screen text, ZeroClaw, MCP service, Tools;
- **Interface**: Appearance, Toolbar, Graphics.

A row that holds several pages shows them as tabs above the page: Video
(General, Watermark), USB (Mode, Identity), KVM switch (Connection, Channels),
Users and security (Users, LDAP and OpenID Connect, Security), Updates and
packages, Diagnostics (Diagnostics, Event log). Each tab keeps its own address, and the addresses of pages that moved
between groups did not change.

**Sound** has the HDMI audio switch (where the device's receiver captures
audio) and says whether the USB sound card is on. **Keyboard and mouse** has what carries the input to the computer (the USB
gadget, or a CH9329 on a serial port), the system the computer runs and the
mouse jiggler, with how long it waits after the last input and the days and
hours it works in. **Power** has the ATX connection to the computer. **System >
Device** has the device's own screen (an OLED with its layout, or an LCD with
its touch panel and knob, whichever the device reports), its performance and
memory, and its own restart and shutdown. **System > Screensaver**, on a device
with an LCD, is the gallery of its screensavers, each with settings of its
own.

An entry is there whenever the device can do it and the account may. One that
is not set up yet is dimmed and marked "not set up", and its page leads to the
setting: Virtual media without the virtual disk in the USB composition says so
and opens the USB settings. A UPS and the RTSP stream are cards of the
overview and pages of the settings, not entries of the navigation.

**Virtual media** (`/#/media`) is one page with the drives the computer is
given, the images they hold and the form that downloads or uploads an image.
The bar of the remote console keeps them as its two menus, Images and Image
downloader.

**Terminal** opens in the navigation as a group of the settings does, with
its three terminals under it: the shell of the NanoKVM (`/#/terminal/shell`),
the USB serial console (`/#/terminal/usb`; without the serial function in the
USB composition it is dimmed and leads to the USB settings) and a serial port
(`/#/terminal/serial`), whose parameters the page asks. Each opens in the
page's place at once. Above the terminal the same three are tabs, and
**Sessions** lists the running shells. A shell keeps running while another
terminal is open and is attached again on return. `/#/terminal` alone, where
the tile of a phone leads, is the list of the three; nothing is started, and
the password is not asked, before one is chosen. The bar of the remote console
keeps its Terminal menu, which opens the terminal alone in a new tab
(`/#/terminal?popout=1`).

**VPN** is one row of Network: it opens the list of the providers with their
state, and each provider's page opens from that list.

The **assistant**'s page has the chats as a list at the left of the
conversation, each with its date, and a button for a new one; on a window too
narrow for the list, and in the panel beside the remote screen, the History
button opens them. **Settings** opens the model's settings, with Uninstall at
their foot.

The button beside the name of the device folds the navigation into a strip of
icons, which leaves the page the width; the browser remembers it.

The title line of the remote console has two buttons: **Full screen**, where
the console takes the whole screen and the navigation goes, and **Open in a
separate window**, which opens the console alone in a window of its own
(`/#/screen?popout=1`) and takes this one back to the overview, so that the
device does not serve the same screen twice. The terminal has both buttons,
the assistant the second. On a narrow window both take the whole window, as before.

The line above the page has its name, whether the computer is on (with the
host's LEDs on in Computer > Power) and the **Power** button (with the host's
buttons on).

On a window narrower than 768 px, a phone, there are three tabs at the bottom
instead:

- **Host**: the picture of the screen and a button that opens it, **Power**,
  **Virtual media**, **Terminal** and **Event log** as buttons, and what the
  device knows about the computer;
- **Status**: the panels of the device;
- **Settings**: the search field and every group of the settings as a tile. A
  group opens the list of its rows, and a page opens with a Back arrow to
  that list.

A page of the settings opened from the **Host** or the **Status** tab (the
event log, the arrow of a panel) returns there by its Back arrow.

A round button switches between the light and the dark theme: in the lower
right corner of a wide window, at the right end of the title line of a narrow
one.

## The console window

**Open**, the picture of the screen and the rows of the **KVM switch** panel
open the remote console in a window of its own, without tabs, as the consoles
of server management controllers do. The address stays visible in some
browsers: they do not let a page hide it. The overview stays where it was.

- The picture follows the size of the window. The first time the window has the
  shape of the computer's picture; after that it opens with the size it was
  last given. The browser remembers it for each device's address.
- With the window already open, **Open** brings it forward. Its size stays and
  the video is not started again.
- A click with Ctrl (Cmd on a Mac) held, or with the middle button, on
  **Open** or the picture opens the console in a new tab.
- On a phone, a tablet or a window narrower than 768 px, and where the browser
  blocks the window, the console opens in the same page. So does **Remote
  console** in the navigation.

## What the overview shows

- **Remote console**: a small still picture of what the computer shows, renewed
  every few seconds, with an **Open** button. A click on the picture or the
  button opens the remote screen with video and control
  [in a window of its own](#the-console-window).
- **Host**: whether the computer is on (with the host's LEDs on): what its
  power LED says or, where that LED is not connected, that its
  [NanoKVM OS Agent](COMPUTER-AGENT.md) reports. While the agent reports
  ([Computer sensors](HOST-SENSORS.md#on-the-overview)), also what the
  computer is: its name and operating system, model, firmware, processor,
  memory, time since start, IP addresses and serial number. Without either
  there is no panel.
- **Computer sensors**, while that agent reports: up to 12 of the computer's
  own readings as tiles (temperatures, load, memory, fans, disks, network),
  the ones starred in Computer > Computer sensors or the main ones while
  none is starred.
- **KVM switch** (not a viewer's), with a KVM switch in use: its computers as
  rows, each with its mark, number and name. The one on the screen opens the
  remote console at once; another is asked of the switch first, and the
  console opens while the switch changes. The rows of the other computers are
  off while the switch does not answer; a channel switched off in the settings
  has no row.
- **The panels of Settings > Dashboard**: processor, memory, storage, the
  device, video, network interfaces, VPN and the rest. They update while the
  page is open.
- **UPS** (an administrator's), with the UPS service switched on: a card
  beside the remote console with whether the UPS runs on mains or on battery,
  what wants attention (a low battery, one to replace, an overload, the
  bypass), the charge, the runtime, the load and the model, with a way to
  Monitoring and tasks > UPS.
- **Camera and stream** (the RTSP part an administrator's), with the RTSP
  stream switched on or a USB camera attached: whether a program is watching,
  the two RTSP addresses with a button that copies each, and a way to the
  camera's page and to Remote access > RTSP.
- **You can also set up** (an administrator's): UPS, the RTSP stream and ATX
  power control, those that are switched off, each leading to its page. The
  cross hides the line in this browser.
- **Services** (an administrator's): LLDP, SNMP and UPS, those that are
  switched on or run, each with whether it runs and a way to its page; under LLDP the
  first neighbour that announced itself and its port.
- **Recent events** (an administrator's): the five newest entries of the
  event log, with a way to the whole log.

The overview takes no part in the video: it starts no stream, takes no input
and is not counted in the active video sessions. The picture is taken at most once in five seconds however many browsers have the page
open, and only while a page is visible.

A viewer has the picture with the channel of the KVM switch, the power state
and the panels of the device. What the sensors agent reports and the other
NanoKVMs on the network are not given to a viewer.

A panel is there for what is in use. With the capture switched off the
**Remote console** and **Video** panels are not shown, and the other panels
move into their place. The capture is switched on and off in Computer > Video;
the overview does not switch it on by itself. The VPN panel lists the
installed VPNs, OpenVPN (installed with the system) once it has a profile, and
is not shown without one to list; a network interface that is switched off
has no panel.

The **Video** panel shows the device's codec and the transport the remote
console plays or would open with (an administrator's is the device's). While
only the other kind of stream runs (MJPEG, or H.264/H.265) it describes that
one. The encoded size is that of a stream that runs now, a dash without one.
**Video sessions** counts the viewers in browsers, RustDesk clients and the
players of the RTSP stream.

The picture is renewed next to a video session as well. It is taken from a
scaler channel of its own, set up for the one picture: the outputs the video
reads and its encoder are not touched. When a picture cannot be renewed (the
device does not answer, or has none twice in a row) the last one stays, marked
as possibly out of date.

From the remote screen, the navigation or the **Overview** button of the menu
bar leads back.

## Settings as pages

Beside the navigation the settings are pages, not a dialog: the same pages,
each with its own address (`/#/settings/network-wifi`), so the browser's Back
and a bookmark work. `/#/settings` shows every group as a tile and
`/#/settings?g=network` the pages of one group. An address that names no page
opens System > Device.

A page that is at work (an installation, a connection being made) locks the
navigation, as it does in the dialog: the links, the tree, the search results,
the tabs, **Reboot**, **Sign out** and the browser's Back do not leave it until
it is done. An address typed into the browser cannot be held back.

Over the remote screen the settings stay the dialog they were.

## Start page

**Settings > Appearance > Start page** chooses what opens after the sign-in,
for everyone who opens the device:

- **Auto**: the remote console while the capture is on, the overview while it
  is off. The choice is made each time the device is opened.
- **Overview**: the page above.
- **Remote console**: the video at once, with the menu bar over it.

A device installed from an image that has the overview starts with it. A
device that was installed earlier and updated keeps opening the remote screen
until the setting is changed: `/boot/image.json`, which records the first
installation and is not replaced by updates, carries `"start_page"` for new
images. The choice is saved with the other appearance settings and is part of
a settings backup.

The pages have their own addresses whatever the setting: `/#/overview`,
`/#/status` (the Status tab of a narrow window; a wide one shows the overview
there), `/#/screen` and `/#/settings/<page>`.

## API

| Request | Who | Result |
| --- | --- | --- |
| `GET /api/branding` | anyone | includes `startPage`: `auto`, `overview` or `screen` |
| `POST /api/branding/start-page` `{"page": "overview"}` | administrator | saves the start page |
| `GET /api/vm/screen/preview` | signed in | `state` (`ok`, `disabled`, `no-signal`, `unavailable`) and, with `ok`, a JPEG of at most 640 × 360 as base64 in `jpeg`. A request whose `Accept` header ranks `image/jpeg` above `application/json` (`Accept: image/jpeg`, or `image/jpeg, application/json;q=0.9`) gets the JPEG itself for `ok` (`Content-Type: image/jpeg`); the other states are the same JSON. Quality values are honoured: no preference between the two, or `image/jpeg;q=0`, gets JSON |
