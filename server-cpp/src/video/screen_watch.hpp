#pragma once

// The screen watch, as the Go server's service/vm/screen_watch.go: it looks at the host's screen for a crash (a
// Windows stop screen or a kernel panic). A thumbnail every 10 s; once the screen has changed and then held still,
// the TPU classifier (nanokvm-screen with the model of nanokvm-model-screen) says what it shows. A stop screen or a
// text console is then read by the OCR when nobody watches the video (its models take the memory a viewer's video
// needs). Crash text produces a notification with the lines read and a screenshot; a sure stop screen can be reported
// without OCR while an unattended video stream holds that memory. Loop thread only.

#include "video/screen_watch_core.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace nkos::video::screen_watch {

// The classifier's model is installed and the OCR is installed and on (ScreenWatchAvailable).
bool available();

// For a caller that asks now (the AI tools), apart from the watch and whether it is on. Loop thread; done comes on
// the loop thread.
//
// The classifier can run: its helper and its model are installed (the OCR is not needed for it).
bool classifier_installed();
// A small picture of the screen as it is now (thumb_width x thumb_height, B, G and R planes), read through a
// capture lease: it starts no stream, counts as no viewer and does not switch on a capture that is off. An empty
// picture when the computer sends no signal; nullopt with the reason when there is none for another cause (the
// capture is off, no picture within 3 s or within the caller's limits).
//
// The caller's limits: its own deadline when that is sooner than the 3 s, and a flag it sets when it stops waiting
// (a timeout of its own, a cancellation; it may set it from any thread). Past either, the read takes no capture
// lease and neither schedules nor starts another try, and gives the lease back; a read that the capture already
// has ends normally.
struct ReadLimits {
	std::optional<std::chrono::steady_clock::time_point> until;
	std::shared_ptr<std::atomic<bool>> given_up;
	// Set by the read when it ended without a picture because of these limits (no time left for the capture to
	// warm up or for another try), not because the capture failed: the caller ran out of time, nothing is wrong.
	std::shared_ptr<std::atomic<bool>> out_of_time;
};
void thumb_now(std::function<void(std::optional<Planes> thumb, std::string error)> done, ReadLimits limits = {});
// What the screen shows now: the classifier's verdict on such a picture (normal, bsod, console, blank or
// firmware, with its score). nullopt with the reason when there is no picture or the TPU is reading the screen.
void classify_now(std::function<void(std::optional<Verdict> verdict, std::string error)> done, ReadLimits limits = {});

// Starts watching (StartScreenWatch), after the capture has started. While the watch is on and a channel takes its
// events, the HDMI idle timeout leaves the capture running: a crash matters most when nobody is watching.
void start();

} // namespace nkos::video::screen_watch
