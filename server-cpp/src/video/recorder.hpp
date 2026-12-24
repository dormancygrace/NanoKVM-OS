#pragma once

// The incident recorder: the last minutes of the H.264/H.265 stream kept in memory, to see afterwards what happened on
// the computer's screen. Off by default; an administrator turns it on (/etc/kvm/recorder.json). It never writes the
// pictures to the card: they are gone with the server or the power, unless downloaded as MP4 (clip_store.hpp, mp4.hpp).
//
// The recorder is a background subscriber of the device stream (Subscriber::background): the encoder then runs without
// viewers, but a viewer who needs another codec gets it. Holding keeps what is recorded and records nothing more.
//
// The memory is a limit by size, not by time: 64 MiB, or 128 MiB on a device with 512 MiB and more. It grows as the
// recording does, and gives way when the device runs short of memory or the encoder gets no video memory.

#include "http/router.hpp"

namespace nkos::video::recorder {

// Starts recording when it is on. Loop thread, once the capture runs.
void start();
// Lets the encoder go for background work on the TPU (videogate.hpp) when nobody watches: the crash watch reads a
// stopped screen then. The recording goes on once the work has ended. Loop thread.
void give_way();
// Ends the downloads and the recording. Loop thread.
void stop();

// GET and POST /api/stream/recorder, GET /api/stream/recorder/download (administrators).
void add_routes(http::Router &router);

} // namespace nkos::video::recorder
