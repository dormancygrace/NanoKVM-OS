#pragma once

// The webcam for the computer: the browser's camera, presented to the computer as the UVC function of the USB
// gadget. nkos-uvc (firmware/services/nkos-uvc.c) owns the function; this bridges one browser to its socket.
//
// WS /api/vm/usb/webcam, admin. Text from the server: "on WIDTH HEIGHT INTERVAL_100NS" when the computer starts
// streaming, "off" when it stops (the current state first), "ack" after each frame is handed on. Binary from the
// browser: one baseline JPEG of exactly the streamed size per message, the next one only after "ack". The newest
// browser takes the camera over; the previous one is closed with 4001.

#include "http/router.hpp"

namespace nkos::usb::webcam {

void add_routes(http::Router &router);

} // namespace nkos::usb::webcam
