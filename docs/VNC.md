# VNC

**Settings → Remote access → VNC** (administrators) gives the computer's picture, keyboard and mouse to VNC viewers: no browser, one small program. It is off by default.

- **Address.** `<device>::5900`. The port can be changed. The page shows the address, the user name and the password with copy buttons.
- **User name and password.** The name is `vnc`, the password 16 letters and digits, generated when the server is first turned on. They are not an account of the device. **New password** replaces the password and disconnects everybody. Wrong ones count toward the same limit as web logins (Security settings), and a login from a new address is reported by the notifications.
- **Encryption.** Always: sign-in is `X509Plain` of VeNCrypt, TLS 1.2 or newer with the certificate of the web interface (with HTTPS off, the device's generated one), then the name and the password inside it. A viewer shows the device's own certificate once and asks whether to trust it. VNC's own password authentication (DES, eight characters) is not offered, nor is anything without TLS.

## Viewers

A viewer has to know VeNCrypt with `X509Plain`, and the Tight encoding with JPEG or the Open H.264 encoding, in full colour (16 or 32 bits per pixel).

| Viewer | Works | Picture | Checked |
| --- | --- | --- | --- |
| TigerVNC | yes | H.264 or Tight JPEG | 1.13.1: sign-in, picture, keys, mouse, wheel, change of the codec while connected |
| gtk-vnc: gvncviewer, virt-viewer | yes | Tight JPEG | gvncviewer 1.3.1: sign-in, picture. It does not ask about a certificate it does not know: save the device's as `~/.pki/CA/cacert.pem` |
| libvncclient: Remmina and others | depends on the build | Tight JPEG | 0.9.14 of Ubuntu 24.04 does not: it chooses X509Plain, then cannot start TLS with the GnuTLS of the same system |
| TightVNC | no | | 1.3.10 has only the password authentication without TLS |
| macOS Screen Sharing, RealVNC Viewer | not expected to | | not tried; neither is known to have VeNCrypt |

The page says when a viewer left because it does not know the sign-in or takes no picture the device has. For those programs the way in is a browser.

## Picture

The device never encodes for VNC alone, and a VNC viewer never changes the codec of the others.

- **H.264.** When the device codec is H.264 (**Settings → Video**) and the viewer knows encoding 50, it gets the same stream as the remote console. A viewer that falls behind starts again at a new IDR picture; its lag counts toward the Auto bit rate as in the browser.
- **JPEG.** Otherwise it gets the MJPEG capture: on SG2002 only the changed 128×128 tiles ([VIDEO.md](VIDEO.md#mjpeg-changed-tiles-only)), elsewhere whole pictures. Where MJPEG is refused (3840x2160 input on SG2002) such a viewer has no picture until the input changes.

A change of the codec or the resolution reaches a connected viewer at once. Sound is not part of VNC.

## Keyboard and mouse

A viewer gets the keyboard and the mouse with its first key press or mouse movement, as long as no page of the web interface controls the computer, and neither does RustDesk or another VNC viewer. The control button on the remote console takes them back; the VNC viewer then only watches, until no page controls the computer any more. What a viewer holds down is released when it disconnects or loses the control.

- Viewers that send key positions (the QEMU extended key event: TigerVNC, gtk-vnc) need no setting: the computer's own layout decides, as with a keyboard plugged in.
- Viewers that send characters need **Computer's keyboard layout**: the server presses the keys that type the character there, with Shift and AltGr as that layout needs them. A character the layout does not have goes by its place on the US or the Russian keyboard.
- The computer's Caps, Num and Scroll Lock go back to viewers that show them.
- The mouse is the absolute one; with only the relative mouse on, movements are sent as differences. Back, forward and both wheel directions work where the viewer sends them.
- The clipboard is not connected.

## Inside

`server-cpp/src/vnc`: `rfb` (the protocol's pieces, tested by `tests/vnc_rfb_test.cpp`), `vnc` (settings, and the connections on a thread of their own), `viewer` (each viewer's picture and input on the loop thread), `link` (the queue between the two). Settings: `/etc/nkos/vnc.json` (on/off, port, password, layout; mode 0600), part of the settings backup and not of a clone. API: `GET` and `POST /api/vnc` (administrators). At most 16 connections, 4 of them from one address and not signed in; 120 s to sign in; a connection that takes no data for 20 s is closed.
