#pragma once

// A KVM switch that is told a channel by keys typed on the keyboard behind it (Scroll Lock twice and a digit, say).
// The keys are the NanoKVM's own: they go through the HID keyboard to the switch's console port. The switch swallows
// them (most pass Scroll Lock on), and says nothing of what it did.
//
// A sequence is written as presses parted by spaces, each the KeyboardEvent.code names of the keys held together,
// joined by "+": "ScrollLock ScrollLock Digit2", "ControlLeft+AltLeft Digit2 Enter".

#include "kvmswitch/switch.hpp"

#include <array>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace nkos::kvmswitch::hotkey {

inline constexpr int max_presses = 16;

struct Settings {
	std::array<std::string, max_channels> keys;  // "" for a channel without a sequence
	int hold_ms = 50;    // how long each press is held
	int pause_ms = 80;   // and the time until the next
	bool operator==(const Settings &) const = default;
};
std::string validate(const Settings &settings);

using KeyReport = std::array<std::uint8_t, 8>;
// The boot keyboard report of each press; "" or what is wrong with the text.
std::string parse(const std::string &text, std::vector<KeyReport> &presses);

class Device : public Switch {
public:
	Device(Settings settings, int channels, bool trusted, Events events);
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
	const Events events_;
	mutable std::mutex mutex_;
	Status status_;
};

} // namespace nkos::kvmswitch::hotkey
