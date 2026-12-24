#pragma once

// The incident recorder: the last minutes of the H.264/H.265 stream kept in memory, to see afterwards what happened on
// the computer's screen. Off by default; an administrator turns it on (/etc/nkos/recorder.json). The pictures stay in
// memory and are gone with the server or the power, unless downloaded as MP4 (clip_store.hpp, mp4.hpp) or saved: with
// save_crashes on, the minutes before a crash that the screen watch saw go to the card (saved_recordings.hpp).
//
// The recorder is a background subscriber of the device stream (Subscriber::background): the encoder then runs without
// viewers, but a viewer who needs another codec gets it. Holding keeps what is recorded and records nothing more.
//
// The memory is a limit by size, not by time: 64 MiB, or 128 MiB on a device with 512 MiB and more. It grows as the
// recording does, and gives way when the device runs short of memory or the encoder gets no video memory.

#include "http/router.hpp"

#include <chrono>
#include <string>
#include <string_view>

namespace nkos::video::recorder {

// Starts recording when it is on. Loop thread, once the capture runs.
void start();
// Lets the encoder go for background work on the TPU (videogate.hpp) when nobody watches: the crash watch reads a
// stopped screen then. The recording goes on once the work has ended. Loop thread.
void give_way();
// Whether a crash on the screen is to be saved: recording and save_crashes are on. Loop thread.
bool saves_crashes();
// Saves the minutes before the crash `message` ("screen.bsod" or "screen.panic") on the screen, which last changed at
// `since`, and the crash itself. The id of the recording, which is complete some seconds later; "" when there is
// nothing to save or a save is running. Loop thread.
std::string save_crash(std::string_view message, std::chrono::steady_clock::time_point since);
// Ends the downloads and the recording. Loop thread.
void stop();

// GET and POST /api/stream/recorder, GET /api/stream/recorder/download, GET /api/stream/recorder/saved/download and
// POST /api/stream/recorder/saved/delete (administrators).
void add_routes(http::Router &router);

} // namespace nkos::video::recorder
