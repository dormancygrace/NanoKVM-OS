#include "kvmswitch/kvmswitch.hpp"

#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "input/control.hpp"
#include "input/hid.hpp"
#include "input/hid_setup.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <dirent.h>
#include <format>
#include <fstream>
#include <mutex>
#include <thread>

namespace nkos::kvmswitch {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
namespace hid = input::hid;

std::mutex setup_mutex;   // one change of the setting at a time
std::mutex switch_mutex;  // one switch of computers at a time
std::mutex state_mutex;   // the rest
Config in_force;
std::shared_ptr<xh_hk4401::Device> device;
std::string phase;         // "", "releasing", "switching", "settling"
std::string last_warning;
// What the page says of a change made at the switch itself, until the next one asked for here.
int last_channel = 0;      // the channel last known to be connected, 0: none
int manual_channel = 0;    // the channel the switch's own buttons chose, 0: the last change was not theirs
int manual_previous = 0;
std::string manual_at;     // when, UTC

struct Saved {
	bool enabled = false;
	std::string device = "/dev/ttyS2";
	int variant = 3;
	int baud = xh_hk4401::default_baud;
	std::array<std::string, xh_hk4401::max_channels> names;
	int channels = xh_hk4401::default_channels;
	std::array<bool, xh_hk4401::max_channels> channelEnabled{true, true, true, true, true, true, true, true};
	std::array<std::string, xh_hk4401::max_channels> colors;
	int confirmTimeoutMs = 3000;
	int settleMinMs = 500;
	int settleTimeoutMs = 6000;
};

std::string to_json(const Config &c)
{
	Saved s{c.enabled, c.device.device, c.device.variant, c.device.baud, c.names, c.device.channels, c.channel_enabled, c.colors, c.device.confirm_timeout_ms, c.settle_min_ms, c.settle_timeout_ms};
	std::string out;
	(void)glz::write<glz::opts{.prettify = true}>(s, out);
	return out + "\n";
}

std::shared_ptr<xh_hk4401::Device> current_device()
{
	std::lock_guard lock(state_mutex);
	return device;
}

void set_phase(const std::string &p)
{
	{
		std::lock_guard lock(state_mutex);
		phase = p;
	}
	if (hooks.status_changed) hooks.status_changed(status_json());
}

void set_warning(const std::string &w)
{
	std::lock_guard lock(state_mutex);
	last_warning = w;
}

std::string find_udc_state()
{
	if (!udc_state_file.empty()) return udc_state_file;
	std::string found;
	if (DIR *d = ::opendir("/sys/class/udc")) {
		while (dirent *e = ::readdir(d)) {
			if (e->d_name[0] == '.') continue;
			found = std::string("/sys/class/udc/") + e->d_name + "/state";
			break;
		}
		::closedir(d);
	}
	return found;
}

// Whether the computer's USB is there on the transport that carries the input.
std::optional<bool> usb_ready()
{
	if (hooks.usb_ready) return hooks.usb_ready();
	if (auto link = input::hid_setup::link()) {
		link->poll_now();
		auto s = link->status();
		return s.state == input::ch9329::State::ready && s.info_known && s.info.usb_connected;
	}
	std::string path = find_udc_state();
	if (path.empty()) return std::nullopt;
	std::ifstream in(path);
	std::string state;
	if (!(in >> state)) return std::nullopt;
	return state == "configured";
}

// Step 9: the least time first, then until the USB is there or the limit is over. false: it did not come.
bool settle(const Config &c)
{
	auto start = Clock::now();
	auto least = start + std::chrono::milliseconds(c.settle_min_ms), limit = start + std::chrono::milliseconds(c.settle_timeout_ms);
	while (Clock::now() < least && !loop::stopping()) std::this_thread::sleep_for(20ms);
	for (;;) {
		auto ready = usb_ready();
		// A transport that cannot tell is taken at its word after the least time.
		if (!ready || *ready) return true;
		if (Clock::now() >= limit || loop::stopping()) return false;
		std::this_thread::sleep_for(50ms);
	}
}

// Steps 1 to 4, undone by the destructor (step 12).
struct InputPause {
	bool was = hid::input_blocked();
	explicit InputPause(const char *why)
	{
		hid::block_input(true);
		input::control::cancel_operation(why);
		if (hooks.revoke_input) hooks.revoke_input();
		hid::barrier();
	}
	~InputPause() { hid::block_input(was); }
};

// Steps 9 to 11 on the computer that is now connected; the warning for what did not work.
std::string arrive(const Config &c, bool &usb)
{
	std::string warning;
	set_phase("settling");
	usb = settle(c);
	if (!usb) warning = "the new computer's USB did not come up within " + std::to_string(c.settle_timeout_ms) + " ms";
	// All up on the new computer. A release that cannot be written yet stays owed and is written by the writers
	// when the computer takes it.
	if (auto e = hid::release_all_wait(3s); !e.empty() && usb) warning = "the keys could not be released on the new computer yet: " + e;
	hid::barrier();
	return warning;
}

// The switch's own buttons were used: the computer is already another.
void changed_at_switch(int channel, bool initial)
{
	std::unique_lock busy(switch_mutex, std::try_to_lock);
	// A switch asked for here is under way: it deals with whatever the switch ends up on.
	if (!busy) return;
	Config c = current();
	log::info("XH-HK4401: channel {} {}", channel, initial ? "is active" : "was selected at the switch");
	int previous = 0;
	{
		std::lock_guard lock(state_mutex);
		previous = last_channel;
		last_channel = channel;
		if (!initial) {
			manual_channel = channel;
			manual_previous = previous;
			manual_at = std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
		}
	}
	if (!initial && hooks.changed_at_switch) {
		auto at = static_cast<std::size_t>(channel - 1);
		hooks.changed_at_switch(channel, previous, at < c.names.size() ? c.names[at] : std::string());
	}
	InputPause pause("the computer was switched");
	// What the old computer holds cannot be released any more; nothing known of it applies to this one.
	hid::forget_target();
	bool usb = false;
	std::string warning = arrive(c, usb);
	if (!warning.empty()) log::warn("XH-HK4401: {}", warning);
	set_warning(warning);
	set_phase("");
}

std::shared_ptr<xh_hk4401::Device> make_device(const xh_hk4401::Settings &settings)
{
	xh_hk4401::Events events;
	// Off the device's thread: it must go on reading while the computer settles.
	events.changed_by_switch = [](int channel, bool initial) { loop::blocking([channel, initial] { changed_at_switch(channel, initial); }); };
	events.status = [] {
		if (hooks.status_changed) hooks.status_changed(status_json());
	};
	return std::make_shared<xh_hk4401::Device>(settings, std::move(events));
}

void set_in_force(const Config &c, std::shared_ptr<xh_hk4401::Device> d)
{
	std::lock_guard lock(state_mutex);
	in_force = c;
	device = std::move(d);
}

bool save(const Config &c, std::string &error)
{
	if (config::atomic_write(config_file, to_json(c), 0644)) return true;
	error = std::string("could not save the KVM switch setting: ") + std::strerror(errno);
	return false;
}

} // namespace

std::string validate(const Config &c)
{
	for (const auto &name : c.names) {
		if (name.size() > 32) return "a channel name is 32 bytes at most";
		for (unsigned char ch : name)
			if (ch < 0x20 || ch == 0x7f) return "a channel name has no control characters";
	}
	for (const auto &color : c.colors) {
		if (color.empty()) continue;
		if (color.size() != 7 || color[0] != '#' ||
		    !std::all_of(color.begin() + 1, color.end(), [](unsigned char ch) { return std::isxdigit(ch) != 0; }))
			return "a channel colour is written as #rrggbb";
	}
	if (c.settle_min_ms < 0 || c.settle_min_ms > 10000) return "the least settling time is 0 to 10000 ms";
	if (c.settle_timeout_ms < c.settle_min_ms || c.settle_timeout_ms > 60000) return "the settling limit is the least settling time to 60000 ms";
	// A switch that is off need not have usable settings yet, but what is saved is checked all the same.
	return xh_hk4401::validate(c.device);
}

Config load(std::string *error)
{
	if (error) error->clear();
	std::ifstream in(config_file, std::ios::binary);
	if (!in) return {};
	std::string text((std::istreambuf_iterator<char>(in)), {});
	Saved s;
	if (glz::read<glz::opts{.error_on_unknown_keys = false}>(s, text)) {
		if (error) *error = config_file + ": not valid JSON";
		return {};
	}
	Config c;
	c.enabled = s.enabled;
	c.device.device = s.device;
	c.device.variant = s.variant;
	c.device.baud = s.baud;
	c.device.confirm_timeout_ms = s.confirmTimeoutMs;
	c.names = s.names;
	c.device.channels = s.channels;
	c.channel_enabled = s.channelEnabled;
	c.colors = s.colors;
	c.settle_min_ms = s.settleMinMs;
	c.settle_timeout_ms = s.settleTimeoutMs;
	if (auto e = validate(c); !e.empty()) {
		if (error) *error = config_file + ": " + e;
		return {};
	}
	return c;
}

Config current()
{
	std::lock_guard lock(state_mutex);
	return in_force;
}

void start()
{
	std::lock_guard lock(setup_mutex);
	std::string error;
	Config c = load(&error);
	if (!error.empty()) log::error("KVM switch setting ignored: {}", error);
	if (!c.enabled) return set_in_force(c, nullptr);
	auto d = make_device(c.device);
	if (auto e = d->start(); !e.empty()) log::error("XH-HK4401: {}", e);
	set_in_force(c, d);
}

void stop()
{
	std::lock_guard lock(setup_mutex);
	auto d = current_device();
	if (!d) return;
	d->stop();
	set_in_force(current(), nullptr);
}

std::string apply(const Config &next)
{
	if (auto e = validate(next); !e.empty()) return e;
	std::lock_guard lock(setup_mutex);
	// Not while the computers are being switched.
	std::lock_guard quiet(switch_mutex);
	Config old = current();
	auto old_device = current_device();
	if (next == old) return "";
	bool device_changes = next.enabled != old.enabled || !(next.device == old.device);
	std::string error;
	if (!device_changes) {
		// Names and times only.
		if (!save(next, error)) return error;
		set_in_force(next, old_device);
		if (hooks.status_changed) hooks.status_changed(status_json());
		return "";
	}
	bool same_port = old_device && next.enabled && old.device.device == next.device.device;
	if (next.enabled && !same_port)
		if (auto conflict = system::serial_ports::conflict(next.device.device); !conflict.empty()) return conflict;
	auto restore = [&] {
		if (!same_port) return;
		auto again = make_device(old.device);
		if (auto e = again->start(); !e.empty()) log::error("XH-HK4401: {}", e);
		set_in_force(old, again);
	};
	if (same_port) {
		old_device->stop();
		old_device.reset();
		set_in_force(old, nullptr);
	}
	std::shared_ptr<xh_hk4401::Device> next_device;
	if (next.enabled) {
		next_device = make_device(next.device);
		if (auto e = next_device->start(); !e.empty()) {
			restore();
			return e;
		}
	}
	if (!save(next, error)) {
		if (next_device) next_device->stop();
		restore();
		return error;
	}
	set_in_force(next, next_device);
	if (old_device) old_device->stop();
	set_warning("");
	if (hooks.status_changed) hooks.status_changed(status_json());
	return "";
}

std::string select(int channel, bool force, Outcome *outcome)
{
	Outcome local;
	Outcome &out = outcome ? *outcome : local;
	out = {};
	Config c = current();
	if (channel < 1 || channel > c.device.channels) return "the KVM switch has channels 1 to " + std::to_string(c.device.channels);
	if (!c.channel_enabled[static_cast<std::size_t>(channel - 1)]) return "channel " + std::to_string(channel) + " is turned off";
	std::unique_lock busy(switch_mutex, std::try_to_lock);
	if (!busy) return "the KVM switch is busy with another change";
	auto d = current_device();
	if (!d) return "the KVM switch is not enabled";
	struct Done {
		~Done() { set_phase(""); }
	} done;
	set_warning("");

	// Steps 1 to 6.
	set_phase("releasing");
	InputPause pause("the computer is being switched");
	if (auto e = hid::release_all_wait(3s); !e.empty()) {
		if (!force)
			return "the keys and buttons held on the current computer could not be released (" + e + "); it was not switched away from";
		log::warn("KVM switch forced although the release failed: {}", e);
	}
	// Steps 7 and 8.
	set_phase("switching");
	std::string error;
	auto result = d->select(channel, error);
	if (result == xh_hk4401::Result::not_sent) return error;
	out.switched = true;
	{
		// Asked for here: what the switch's buttons did before is no longer the news.
		std::lock_guard lock(state_mutex);
		last_channel = channel;
		manual_channel = 0;
	}
	out.confirmed = result == xh_hk4401::Result::confirmed;
	// From here the computer is another one, or not known to be the same.
	hid::forget_target();
	bool usb = false;
	out.warning = arrive(c, usb);
	out.usb_ready = usb;
	if (result == xh_hk4401::Result::no_report) {
		// The command went out and the switch did not say it followed: which computer is connected is not known.
		// Input resumes with nothing held on whichever it is.
		set_warning(error);
		log::warn("XH-HK4401: {}", error);
		return error + "; which computer is connected is not known";
	}
	if (result == xh_hk4401::Result::unconfirmed && out.warning.empty()) out.warning = error;
	set_warning(out.warning);
	if (!out.warning.empty()) log::warn("XH-HK4401: channel {}: {}", channel, out.warning);
	else log::info("XH-HK4401: switched to channel {}", channel);
	return "";
}

std::string status_json()
{
	Config c;
	std::shared_ptr<xh_hk4401::Device> d;
	std::string now, warning, manual = "null";
	{
		std::lock_guard lock(state_mutex);
		if (manual_channel)
			manual = std::format(R"({{"channel":{},"previous":{},"at":"{}"}})", manual_channel, manual_previous, manual_at);
		c = in_force;
		d = device;
		now = phase;
		warning = last_warning;
	}
	auto quote = [](const std::string &s) {
		std::string out;
		(void)glz::write_json(s, out);
		return out;
	};
	xh_hk4401::Status s;
	if (d) s = d->status();
	std::string names, enabled, colors;
	for (int i = 0; i < c.device.channels; i++) {
		auto at = static_cast<std::size_t>(i);
		names += (i ? "," : "") + quote(c.names[at]);
		enabled += std::string(i ? "," : "") + (c.channel_enabled[at] ? "true" : "false");
		colors += (i ? "," : "") + quote(c.colors[at]);
	}
	std::string video = "null";
	if (hooks.video_signal)
		if (auto v = hooks.video_signal()) video = *v ? "true" : "false";
	return std::format(R"({{"enabled":{},"device":{},"variant":{},"baud":{},"confirmTimeoutMs":{},"settleMinMs":{},"settleTimeoutMs":{},)"
	                   R"("names":[{}],"channelEnabled":[{}],"colors":[{}],"manual":{},"channels":{},"link":{},"lastError":{},"channel":{},"confirmed":{},"requested":{},"switching":{},)"
	                   R"("warning":{},"confirms":{},"videoSignal":{}}})",
	                   c.enabled, quote(c.device.device), c.device.variant, c.device.baud, c.device.confirm_timeout_ms, c.settle_min_ms,
	                   c.settle_timeout_ms, names, enabled, colors, manual, c.device.channels, quote(xh_hk4401::link_name(s.link)), quote(s.last_error),
	                   s.channel, s.confirmed, s.requested, quote(now), quote(warning),
	                   xh_hk4401::reports_periodically(static_cast<xh_hk4401::Variant>(c.device.variant)), video);
}

} // namespace nkos::kvmswitch
