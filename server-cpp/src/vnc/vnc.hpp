#pragma once

// A VNC server: the picture, the keyboard and the mouse of the computer for VNC viewers (TigerVNC, Remmina, noVNC,
// TightVNC). Off by default; an administrator turns it on, sets the port and gets the password (/etc/kvm/vnc.json).
//
// The picture goes out as the device has it, never encoded again: the H.264 stream to a viewer that knows the Open
// H.264 encoding while the device codec is H.264, else the changed tiles of the MJPEG capture as Tight JPEG
// rectangles. The connections are served on a thread of their own; frames come from the loop thread, input goes to
// it. A viewer takes the input as RustDesk does: when no page of the web interface has it (input/ws.hpp).
//
// Sign-in is VNC's password authentication inside TLS (VeNCrypt X509Vnc) with the certificate of the web
// interface, and without TLS only where the administrator allows it. Docs: docs/VNC.md.

#include "http/router.hpp"

namespace nkos::vnc {

// Starts the server when it is on. Loop thread, once the capture runs.
void start();
// Stops it and closes its connections. Loop thread.
void stop();

// GET and POST /api/vnc (administrators).
void add_routes(http::Router &router);

} // namespace nkos::vnc
