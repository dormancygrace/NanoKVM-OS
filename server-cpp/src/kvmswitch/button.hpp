#pragma once

// A KVM switch whose buttons are pressed through the board's ATX outputs (Power, Reset), wired to the button's
// contacts instead of to a computer's front panel. Either each output is the button of one channel, or one output is
// the button that goes to the next channel; the switch says nothing.
//
// With one button the channel is reached by counting: that needs the channel it is on. While that is not known the
// button is pressed once and a person says where that led.

#include "kvmswitch/switch.hpp"

#include <array>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>

namespace nkos::kvmswitch::button {

struct Settings {
	bool next = true;  // one button that goes to the next channel; else a button for each channel
	std::string output = "power";  // the next button's: "power" or "reset"
	std::array<std::string, max_channels> outputs;  // each channel's button: "power", "reset" or ""
	int press_ms = 200;
	int pause_ms = 600;  // between two presses of the next button
	bool operator==(const Settings &) const = default;
};
std::string validate(const Settings &settings);
// The outputs the setting uses.
bool uses(const Settings &settings, const std::string &output);

// What came of a press: "" or what went wrong, and then whether the switch may have felt it all the same (the output
// went active and could not be released, or not surely).
struct Pressed {
	std::string error;
	bool reached = false;
};
// Presses the output for that long. Blocking.
using Press = std::function<Pressed(const std::string &output, std::chrono::milliseconds duration)>;

class Device : public Switch {
public:
	Device(Settings settings, int channels, bool trusted, Press press, Events events);
	std::string start() override;
	void stop() override;
	Result select(int channel, std::string &error) override;
	Status status() const override;
	bool reports() const override { return false; }
	bool blind() const override { return true; }
	void connected(int channel) override;

private:
	const Settings settings_;
	const int channels_;
	const bool trusted_;
	const Press press_;
	const Events events_;
	mutable std::mutex mutex_;
	std::condition_variable cv_;
	bool stopping_ = false;
	Status status_;
	int at_ = 0;  // the channel it is on, 0: not known
};

} // namespace nkos::kvmswitch::button
