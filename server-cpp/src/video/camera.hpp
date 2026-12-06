#pragma once

// A USB camera (UVC) on the port in the host role: its MJPEG pictures passed through to the viewers of
// GET /api/camera/mjpeg (one capture shared by every viewer, stopped with the last), its picture sizes and controls,
// and its microphone (an ALSA card of the same USB device, heard through video/audio). Loop thread.

#include "http/router.hpp"

#include <optional>
#include <string>

namespace nkos::video::camera {

// The ALSA card number of the attached camera's microphone, if it has one (sysfs only).
std::optional<std::string> audio_card();

// Ends the capture and its viewers (a USB role change, shutdown).
void stop();

// GET /api/camera, /api/camera/details, /api/camera/mjpeg; PUT /api/camera/format, /control, /mic.
void add_routes(http::Router &router);

} // namespace nkos::video::camera
