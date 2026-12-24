#include "kvmswitch/button.hpp"

#include <algorithm>

namespace nkos::kvmswitch::button {

namespace {

bool known(const std::string &output) { return output == "power" || output == "reset"; }

} // namespace

std::string validate(const Settings &s)
{
	if (s.next && !known(s.output)) return "the switch's button is on the output power or reset";
	for (const auto &output : s.outputs)
		if (!output.empty() && !known(output)) return "a channel's button is on the output power or reset";
	for (const char *output : {"power", "reset"})
		if (std::count(s.outputs.begin(), s.outputs.end(), output) > 1) return "two channels cannot share one button";
	if (s.press_ms < 20 || s.press_ms > 5000) return "a button is pressed for 20 to 5000 ms";
	if (s.pause_ms < 20 || s.pause_ms > 10000) return "the pause between two presses is 20 to 10000 ms";
	return "";
}

bool uses(const Settings &s, const std::string &output)
{
	if (s.next) return s.output == output;
	return std::find(s.outputs.begin(), s.outputs.end(), output) != s.outputs.end();
}

Device::Device(Settings settings, int channels, bool trusted, Press press, Events events)
	: settings_(std::move(settings)), channels_(channels), trusted_(trusted), press_(std::move(press)), events_(std::move(events))
{
}

std::string Device::start()
{
	if (!press_) return "this board has no outputs for a button";
	{
		std::lock_guard lock(mutex_);
		stopping_ = false;
		status_ = {};
		status_.link = Link::ready;
	}
	if (events_.status) events_.status();
	return "";
}

void Device::stop()
{
	std::lock_guard lock(mutex_);
	stopping_ = true;
	status_.link = Link::stopped;
	cv_.notify_all();
}

Status Device::status() const
{
	std::lock_guard lock(mutex_);
	return status_;
}

void Device::connected(int channel)
{
	std::lock_guard lock(mutex_);
	at_ = channel;
	status_.requested = 0;
}

Result Device::select(int channel, std::string &error)
{
	if (channel < 1 || channel > channels_) {
		error = "the KVM switch has channels 1 to " + std::to_string(channels_);
		return Result::not_sent;
	}
	std::unique_lock lock(mutex_);
	bool counted = !settings_.next || at_ != 0;
	int presses = !settings_.next || !at_ ? 1 : (channel - at_ + channels_) % channels_;
	std::string output = settings_.next ? settings_.output : settings_.outputs[static_cast<std::size_t>(channel - 1)];
	if (output.empty()) {
		error = "no button is set for channel " + std::to_string(channel);
		return Result::not_sent;
	}
	int from = at_;
	for (int i = 0; i < presses; i++) {
		if (i) cv_.wait_for(lock, std::chrono::milliseconds(settings_.pause_ms), [this] { return stopping_; });
		if (stopping_) {
			error = "the KVM switch is being stopped";
			status_.last_error = error;
			return i ? Result::no_report : Result::not_sent;
		}
		// Where a press that fails leaves it is not known.
		at_ = 0;
		lock.unlock();
		auto pressed = press_(output, std::chrono::milliseconds(settings_.press_ms));
		lock.lock();
		if (!pressed.error.empty()) {
			error = (pressed.reached ? "the switch's button may not have been pressed properly: " : "the switch's button could not be pressed: ") + pressed.error;
			status_.last_error = error;
			// The switch may have moved, by an earlier press or by this one.
			if (i || pressed.reached) {
				status_.requested = channel;
				return Result::no_report;
			}
			at_ = from;
			return Result::not_sent;
		}
	}
	status_.requested = channel;
	status_.last_error.clear();
	if (settings_.next && counted) at_ = channel;
	lock.unlock();
	if (events_.status) events_.status();
	if (trusted_ && counted) return Result::taken;
	error = counted ? "a KVM switch that is told by its button does not confirm a change of channel"
	                : "the button was pressed once, since the channel the switch was on is not known";
	return Result::unconfirmed;
}

} // namespace nkos::kvmswitch::button
