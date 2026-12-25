#pragma once

// The watermark, as the Go server's common/watermark.go and service/vm/watermark.go: up to 8 PNG blocks the VPSS
// draws into every stream (H.264, H.265, MJPEG, screenshots, previews), placed at a fraction of the free room inside
// a margin and scaled from a 1920-pixel-wide reference. /etc/nkos/watermark.json holds all of it (pictures included).
// GET/POST /api/vm/video/watermark (admin).
//
// The USB camera has a watermark of its own, the same in kind: /etc/nkos/camera_watermark.json, GET/POST
// /api/camera/watermark (admin), drawn on the camera's pictures (video/camera.cpp). A device that had one watermark
// for both gets the camera's file as a copy of the capture's.

#include "http/router.hpp"

namespace nkos::video::watermark {

// Gives the saved watermarks to the native library. At start (after kvmv_init, before any stream), synchronously.
void apply_at_start();
// The capture's saved watermark is not the one the native library has (giving it failed, or none was given yet):
// pictures made for people that must carry it are withheld. Any thread.
bool unapplied();
// The capture's saved watermark is on and has blocks (whether or not the native library has it). Any thread.
bool active();
// Counts changes of the capture's watermark (with the capture switches, the preview's picture is stale after one).
std::uint64_t changes();
// The same three for the camera's watermark.
bool camera_unapplied();
bool camera_active();
std::uint64_t camera_changes();

void add_routes(http::Router &router);

} // namespace nkos::video::watermark
