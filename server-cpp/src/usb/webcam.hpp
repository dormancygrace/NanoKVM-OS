#pragma once

// The webcam for the computer: the browser's camera, presented to the computer as the UVC function of the USB
// gadget. nkos-uvc (firmware/services/nkos-uvc.c) owns the function; this bridges one browser to its socket.
//
// WS /api/vm/usb/webcam, admin. The server announces "window N" and the active mode as
// "on FORMAT WIDTH HEIGHT INTERVAL_100NS" or "off"; FORMAT is mjpeg or h264.
// Each binary message holds one compressed frame.
// "ack" releases one slot after the local socket has accepted that frame. Older clients
// send one frame at a time. A new browser takes over and closes the old connection with 4001.

#include "http/router.hpp"

namespace nkos::usb::webcam {

void add_routes(http::Router &router);

} // namespace nkos::usb::webcam
