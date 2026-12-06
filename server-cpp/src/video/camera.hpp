#pragma once

// A USB camera (UVC) on the port in the host role: its MJPEG pictures passed through to the viewers of
// GET /api/camera/mjpeg (one capture shared by every viewer, stopped with the last), its picture sizes and controls,
// and its microphone (an ALSA card of the same USB device, heard through video/audio). Loop thread.

#include "http/router.hpp"

#include <functional>
#include <optional>
#include <string>

namespace nkos::video::camera {

// The attached camera's microphone, if it has one: its ALSA card and capture PCM device numbers (sysfs only).
struct Microphone {
	std::string card, device;
};
std::optional<Microphone> microphone();

// Ends the capture and its viewers (shutdown).
void stop();

// Holds the camera closed for a USB gadget or role change: returns once no capture is open, opening or closing,
// and none opens until the returned function is called. Not on the loop thread.
std::function<void()> hold();

// GET /api/camera, /api/camera/details, /api/camera/mjpeg; PUT /api/camera/format, /control, /mic.
void add_routes(http::Router &router);

} // namespace nkos::video::camera
