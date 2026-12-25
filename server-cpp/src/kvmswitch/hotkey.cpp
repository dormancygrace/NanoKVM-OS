#include "kvmswitch/hotkey.hpp"

#include "ai/keys.hpp"
#include "common/loop.hpp"
#include "input/hid.hpp"

#include <algorithm>
#include <sstream>
#include <thread>

namespace nkos::kvmswitch::hotkey {

namespace {

using namespace std::chrono_literals;

// A report the computer does not take within this is not coming through.
constexpr auto report_timeout = 3s;

std::vector<std::uint8_t> bytes(const KeyReport &r) { return {r.begin(), r.end()}; }

} // namespace

std::string parse(const std::string &text, std::vector<KeyReport> &presses)
{
	presses.clear();
	std::istringstream words(text);
	std::string word;
	while (words >> word) {
		if (presses.size() == max_presses) return "a key sequence has " + std::to_string(max_presses) + " presses at most";
		KeyReport report{};
		std::size_t keys = 0;
		for (std::size_t from = 0; from <= word.size();) {
			auto to = std::min(word.find('+', from), word.size());
			std::string key = word.substr(from, to - from);
			std::uint8_t code = 0;
			if (ai::mcp_modifier(key, code)) {
				report[0] |= code;
			} else if (ai::mcp_key_code(key, code)) {
				if (keys == 6) return "at most six keys are held together";
				report[2 + keys++] = code;
			} else {
				return "unknown key \"" + key.substr(0, 32) + "\" in a key sequence";
			}
			from = to + 1;
		}
		presses.push_back(report);
	}
	return "";
}

std::string validate(const Settings &s)
{
	std::vector<KeyReport> presses;
	for (const auto &text : s.keys) {
		if (text.size() > 512) return "a key sequence is 512 bytes at most";
		if (auto e = parse(text, presses); !e.empty()) return e;
	}
	if (s.hold_ms < 5 || s.hold_ms > 1000) return "a key is held 5 to 1000 ms";
	if (s.pause_ms < 5 || s.pause_ms > 2000) return "the pause between the keys is 5 to 2000 ms";
	return "";
}

Device::Device(Settings settings, int channels, bool trusted, Events events)
	: settings_(std::move(settings)), channels_(channels), trusted_(trusted), events_(std::move(events))
{
}

std::string Device::start()
{
	{
		std::lock_guard lock(mutex_);
		status_ = {};
		status_.link = Link::ready;
	}
	if (events_.status) events_.status();
	return "";
}

void Device::stop()
{
	std::lock_guard lock(mutex_);
	status_.link = Link::stopped;
}

Status Device::status() const
{
	std::lock_guard lock(mutex_);
	return status_;
}

void Device::connected(int)
{
	std::lock_guard lock(mutex_);
	status_.requested = 0;
}

Result Device::select(int channel, std::string &error)
{
	std::vector<KeyReport> presses;
	if (channel < 1 || channel > channels_) {
		error = "the KVM switch has channels 1 to " + std::to_string(channels_);
		return Result::not_sent;
	}
	error = parse(settings_.keys[static_cast<std::size_t>(channel - 1)], presses);
	if (error.empty() && presses.empty()) error = "no key sequence is set for channel " + std::to_string(channel);
	if (!error.empty()) return Result::not_sent;

	auto note = [this](int requested, const std::string &what) {
		std::lock_guard lock(mutex_);
		status_.requested = requested;
		status_.last_error = what;
	};
	for (std::size_t i = 0; i < presses.size(); i++) {
		bool last = i + 1 == presses.size();
		error = input::hid::command_keys(bytes(presses[i]), report_timeout);
		if (!error.empty()) {
			input::hid::command_keys(bytes(KeyReport{}), report_timeout);
			error = "the switch's keys could not be typed: " + error;
			note(i ? channel : 0, error);
			return i ? Result::no_report : Result::not_sent;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(settings_.hold_ms));
		// The switch may act on the press of the last key: its release then has nowhere to go, and everything is
		// released on the computer that is there next in any case.
		auto released = input::hid::command_keys(bytes(KeyReport{}), report_timeout);
		if (!released.empty() && !last) {
			error = "the switch's keys could not be released: " + released;
			note(channel, error);
			return Result::no_report;
		}
		if (loop::stopping() && !last) {
			error = "the server is stopping";
			note(channel, error);
			return Result::no_report;
		}
		if (!last) std::this_thread::sleep_for(std::chrono::milliseconds(settings_.pause_ms));
	}
	note(channel, "");
	if (events_.status) events_.status();
	if (trusted_) return Result::taken;
	error = "a KVM switch that is told by keys does not confirm a change of channel";
	return Result::unconfirmed;
}

} // namespace nkos::kvmswitch::hotkey
