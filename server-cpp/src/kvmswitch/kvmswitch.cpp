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
#include <condition_variable>
#include <mutex>
#include <thread>

namespace nkos::kvmswitch {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
namespace hid = input::hid;

std::mutex setup_mutex;   // one change of the setting at a time
// One change of where the input goes at a time, shared with a change of the HID transport.
std::timed_mutex &switch_mutex = hid::transition_mutex();
std::mutex state_mutex;   // the rest
Config in_force;
std::shared_ptr<Switch> device;
std::string phase;         // "", "releasing", "switching", "settling"
std::string last_warning;
// What the page says of a change made at the switch itself, until the next one asked for here.
int last_channel = 0;      // the channel last known to be connected, 0: none
int manual_channel = 0;    // the channel the switch's own buttons chose, 0: the last change was not theirs
int manual_previous = 0;
std::string manual_at;     // when, UTC
// Where the input goes. It is given to a computer only on evidence that came after the last change: the switch's
// own report of the channel, or a person saying which computer is on the screen.
int target = 0;            // the channel the input is open towards; 0: none yet
bool unknown = false;      // which computer is connected is not known: the input stays stopped
bool elsewhere = false;    // the switch's last report named a port that the setting does not have
int pending = 0;           // the channel asked for and not established; 0: none
// Names the hold that is in force: another one with every switch that leaves the computer unknown, so that a
// confirmation meant for an earlier one is told from one for this.
std::uint64_t transition = 0;
// A failed write restores the previous hold. Never issue the ID seen during that attempt again.
std::uint64_t last_issued = 0;
// The switch's reports that change something are dealt with on a thread of their own: the device's thread must go
// on reading, and the work waits for whatever is changing the input now.
bool reconcile_queued = false;
bool reconciler_stop = false;
std::condition_variable reconcile_cv;
std::thread reconciler;

struct Saved {
	bool enabled = false;
	std::string device = "/dev/ttyS2";
	int variant = 3;
	int baud = xh_hk4401::default_baud;
	std::array<std::string, max_channels> names;
	int channels = xh_hk4401::default_channels;
	std::array<bool, max_channels> channelEnabled = each_channel(true);
	std::array<std::string, max_channels> colors;
	int confirmTimeoutMs = 3000;
	int settleMinMs = 500;
	int settleTimeoutMs = 6000;
	std::string kind = kind_name(Kind::xh_hk4401);
	std::string address = tesmart::Settings{}.address;
	int addressPort = tesmart::default_port;
	std::array<std::string, max_channels> keys;
	int keyHoldMs = hotkey::Settings{}.hold_ms;
	int keyPauseMs = hotkey::Settings{}.pause_ms;
	bool buttonNext = true;
	std::string buttonOutput = button::Settings{}.output;
	std::array<std::string, max_channels> buttonOutputs;
	int buttonPressMs = button::Settings{}.press_ms;
	int buttonPauseMs = button::Settings{}.pause_ms;
	bool trusted = false;
};

std::string to_json(const Config &c)
{
	Saved s{c.enabled, c.device.device, c.device.variant, c.device.baud, c.names, c.device.channels, c.channel_enabled, c.colors, c.device.confirm_timeout_ms, c.settle_min_ms, c.settle_timeout_ms,
	        kind_name(c.kind), c.network.address, c.network.port, c.keys.keys, c.keys.hold_ms, c.keys.pause_ms,
	        c.button.next, c.button.output, c.button.outputs, c.button.press_ms, c.button.pause_ms, c.trusted};
	std::string out;
	(void)glz::write<glz::opts{.prettify = true}>(s, out);
	return out + "\n";
}

std::shared_ptr<Switch> current_device()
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
		// What the chip says after it is asked now: an answer from before the switch says nothing of this computer.
		auto before = link->status().info_samples;
		link->poll_now();
		auto until = Clock::now() + 700ms;
		for (;;) {
			auto s = link->status();
			if (s.info_samples > before) return s.state == input::ch9329::State::ready && s.info_known && s.info.usb_connected;
			if (Clock::now() >= until || loop::stopping()) return std::nullopt;
			std::this_thread::sleep_for(20ms);
		}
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
		// A state that cannot be read is not a computer that is there.
		if (ready && *ready) return true;
		if (Clock::now() >= limit || loop::stopping()) return false;
		std::this_thread::sleep_for(50ms);
	}
}

// Steps 1 to 4. Step 12 is the owner's (InputOwner): the input comes back only when the computer is known.
void stop_input(const char *why)
{
	hid::block_input(true);
	input::control::cancel_operation(why);
	if (hooks.revoke_input) hooks.revoke_input();
	hid::barrier();
}

// Whoever holds switch_mutex and has stopped the input: at its end the input is open exactly when the computer it
// goes to is known.
struct InputOwner {
	~InputOwner()
	{
		bool hold;
		{
			std::lock_guard lock(state_mutex);
			hold = unknown;
		}
		hid::block_input(hold);
	}
};

// Steps 9 to 11 on the computer that is now connected; the warning for what did not work.
std::string arrive(const Config &c, bool &usb)
{
	std::string warning;
	set_phase("settling");
	usb = settle(c);
	if (!usb) warning = "the new computer's USB did not come up within " + std::to_string(c.settle_timeout_ms) + " ms";
	// All up on the new computer. A release that cannot be written yet stays owed and is written by the writers
	// when the computer takes it. With no computer there (a channel with nothing on it) there is nothing to write
	// it to, and nothing of ours is held on one that comes later: the writers have forgotten the old one.
	if (usb)
		if (auto e = hid::release_all_wait(3s); !e.empty()) warning = "the keys could not be released on the new computer yet: " + e;
	hid::barrier();
	return warning;
}

// Which computer is connected is not known from here on: the input stays stopped (InputOwner sees to it), under a
// new name. asked: the channel that was asked for, 0 when none applies.
void hold_input(int asked)
{
	std::lock_guard lock(state_mutex);
	unknown = true;
	pending = asked;
	transition = ++last_issued;
}

// The switch's own buttons chose channel: for the page and the journal.
void note_manual(const Config &c, int channel)
{
	int previous;
	{
		std::lock_guard lock(state_mutex);
		previous = last_channel;
		last_channel = channel;
		manual_channel = channel;
		manual_previous = previous;
		manual_at = std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
	}
	log::info("KVM switch: channel {} was selected at the switch", channel);
	if (hooks.changed_at_switch) {
		auto at = static_cast<std::size_t>(channel - 1);
		hooks.changed_at_switch(channel, previous, at < c.names.size() ? c.names[at] : std::string());
	}
}

// The channel the switch itself says it is on now, 0 when it has not said since the last command.
int reported_channel(const std::shared_ptr<Switch> &d)
{
	if (!d) return 0;
	auto s = d->status();
	return s.confirmed ? s.channel : 0;
}

// The input is stopped and channel is where the switch is: settles on it, and on whatever the switch's buttons
// choose meanwhile (a press during the settling is one more change, not lost), then gives the input to the channel
// it ended on. Returns that channel; 0 when the switch was still on another channel after the last round: nothing
// is settled then, the input stays stopped, and its next report is settled on in turn. Under switch_mutex.
int settle_on(const Config &c, const std::shared_ptr<Switch> &d, int channel, bool &usb, std::string &warning)
{
	for (int round = 0;; round++) {
		// From here the computer is another one, or not known to be the same.
		hid::forget_target();
		warning = arrive(c, usb);
		int now = reported_channel(d);
		if (!now || now == channel) break;
		note_manual(c, now);
		if (round >= 4 || loop::stopping()) {
			hold_input(0);
			warning = "the switch went on changing its channel";
			return 0;
		}
		channel = now;
	}
	{
		std::lock_guard lock(state_mutex);
		target = channel;
		last_channel = channel;
		unknown = false;
		pending = 0;
	}
	return channel;
}

// The switch said a channel that is not where the input goes: its buttons were used, or it answers late to a
// command that had given up, or it speaks for the first time.
void reconcile()
{
	std::unique_lock busy(switch_mutex);
	Config c;
	std::shared_ptr<Switch> d;
	int was, asked;
	bool held, away;
	{
		std::lock_guard lock(state_mutex);
		c = in_force;
		d = device;
		away = elsewhere;
		was = target;
		asked = pending;
		held = unknown;
	}
	int channel = reported_channel(d);
	if (!channel && away && !held) {
		log::warn("KVM switch: it is on a port that the setting does not have; the input is stopped");
		stop_input("the computer was switched");
		InputOwner owner;
		hold_input(0);
		hid::forget_target();
		set_phase("");
		return;
	}
	// Whatever held switch_mutex before has dealt with it.
	if (!channel || (!held && channel == was)) return;
	if (!held && was == 0) {
		log::info("KVM switch: channel {} is active", channel);
	} else if (held && channel == asked) {
		log::info("KVM switch: channel {} is reported after all", channel);
	} else if (held && channel == was) {
		log::info("KVM switch: it stayed on channel {}", channel);
	} else {
		note_manual(c, channel);
	}
	stop_input("the computer was switched");
	InputOwner owner;
	// What the old computer holds cannot be released any more; nothing known of it applies to this one.
	bool usb = false;
	std::string warning;
	settle_on(c, d, channel, usb, warning);
	if (!warning.empty()) log::warn("KVM switch: {}", warning);
	set_warning(warning);
	set_phase("");
}
// (a round that did not settle leaves the input held; the report that follows starts the next)

void reconciler_run()
{
	std::unique_lock lock(state_mutex);
	for (;;) {
		reconcile_cv.wait(lock, [] { return reconcile_queued || reconciler_stop; });
		if (reconciler_stop) return;
		reconcile_queued = false;
		lock.unlock();
		reconcile();
		lock.lock();
	}
}

// Every report of the switch, on the device's thread: nothing to do while it says what is already so. 0: a port that
// the setting does not have.
void on_report(int channel)
{
	std::lock_guard lock(state_mutex);
	elsewhere = channel == 0;
	if ((channel ? !unknown && channel == target : unknown) || reconciler_stop) return;
	if (!reconciler.joinable()) reconciler = std::thread(reconciler_run);
	reconcile_queued = true;
	reconcile_cv.notify_one();
}

void stop_reconciler()
{
	std::thread t;
	{
		std::lock_guard lock(state_mutex);
		reconciler_stop = true;
		t = std::move(reconciler);
	}
	reconcile_cv.notify_all();
	if (t.joinable()) t.join();
	std::lock_guard lock(state_mutex);
	reconciler_stop = false;
	reconcile_queued = false;
}

std::shared_ptr<Switch> make_device(const Config &c)
{
	Events events;
	events.report = [](int channel) { on_report(channel); };
	events.status = [] {
		if (hooks.status_changed) hooks.status_changed(status_json());
	};
	int channels = c.device.channels;
	switch (c.kind) {
	case Kind::tesmart: return std::make_shared<tesmart::Device>(c.network, channels, std::move(events));
	case Kind::hotkey: return std::make_shared<hotkey::Device>(c.keys, channels, c.trusted, std::move(events));
	case Kind::button: return std::make_shared<button::Device>(c.button, channels, c.trusted, hooks.press_output, std::move(events));
	case Kind::xh_hk4401: break;
	}
	return std::make_shared<xh_hk4401::Device>(c.device, std::move(events));
}

// Why the setting's outputs cannot be a switch's buttons, "" when they can.
std::string outputs_refused(const Config &c)
{
	if (c.kind != Kind::button) return "";
	if (!hooks.press_output) return "this board has no outputs for a button";
	for (const char *output : {"power", "reset"})
		if (button::uses(c.button, output) && hooks.output_refused)
			if (auto why = hooks.output_refused(output); !why.empty()) return why;
	return "";
}

void set_in_force(const Config &c, std::shared_ptr<Switch> d)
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

const char *link_name(Link link)
{
	switch (link) {
	case Link::stopped: return "stopped";
	case Link::offline: return "offline";
	case Link::silent: return "silent";
	case Link::ready: return "ready";
	default: return "online";
	}
}

const char *kind_name(Kind kind)
{
	switch (kind) {
	case Kind::tesmart: return "tesmart";
	case Kind::hotkey: return "hotkey";
	case Kind::button: return "button";
	default: return "xh-hk4401";
	}
}

std::optional<Kind> kind_named(const std::string &name)
{
	for (Kind kind : {Kind::xh_hk4401, Kind::tesmart, Kind::hotkey, Kind::button})
		if (name == kind_name(kind)) return kind;
	return std::nullopt;
}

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
	// A switch that is off need not have usable settings yet, but what is saved is checked all the same: of the kind
	// in use everything, of the others what would not be readable again.
	if (c.kind != Kind::xh_hk4401 && (c.device.channels < 2 || c.device.channels > max_channels))
		return "the KVM switch has 2 to " + std::to_string(max_channels) + " channels";
	if (auto e = hotkey::validate(c.keys); !e.empty()) return e;
	if (auto e = button::validate(c.button); !e.empty()) return e;
	switch (c.kind) {
	case Kind::tesmart: return tesmart::validate(c.network);
	case Kind::xh_hk4401: return xh_hk4401::validate(c.device);
	default: return "";
	}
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
	auto kind = kind_named(s.kind);
	if (!kind) {
		if (error) *error = config_file + ": unknown kind of KVM switch \"" + s.kind + "\"";
		return {};
	}
	c.kind = *kind;
	c.network = {s.address, s.addressPort};
	c.keys = {s.keys, s.keyHoldMs, s.keyPauseMs};
	c.button = {s.buttonNext, s.buttonOutput, s.buttonOutputs, s.buttonPressMs, s.buttonPauseMs};
	c.trusted = s.trusted;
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
	auto d = make_device(c);
	if (auto e = outputs_refused(c); !e.empty()) log::error("KVM switch: {}", e);
	if (auto e = d->start(); !e.empty()) log::error("KVM switch: {}", e);
	set_in_force(c, d);
}

void stop()
{
	std::lock_guard lock(setup_mutex);
	auto d = current_device();
	if (d) d->stop();
	stop_reconciler();
	if (!d) return;
	set_in_force(current(), nullptr);
}

std::string apply(const Config &next)
{
	if (auto e = validate(next); !e.empty()) return e;
	std::lock_guard lock(setup_mutex);
	// Not while the computers are being switched.
	std::unique_lock quiet(switch_mutex, 15s);
	if (!quiet) return "the KVM switch is busy with another change";
	Config old = current();
	auto old_device = current_device();
	if (next == old) return "";
	bool device_changes = next.enabled != old.enabled || next.kind != old.kind || !(next.device == old.device) || !(next.network == old.network) ||
	                      !(next.keys == old.keys) || !(next.button == old.button) || next.trusted != old.trusted;
	std::string error;
	if (!device_changes) {
		// Names and times only.
		if (!save(next, error)) return error;
		set_in_force(next, old_device);
		if (hooks.status_changed) hooks.status_changed(status_json());
		return "";
	}
	bool on_port = next.enabled && next.kind == Kind::xh_hk4401;
	bool same_port = old_device && on_port && old.kind == Kind::xh_hk4401 && old.device.device == next.device.device;
	if (next.enabled)
		if (auto e = outputs_refused(next); !e.empty()) return e;
	if (on_port && !same_port)
		if (auto conflict = system::serial_ports::conflict(next.device.device); !conflict.empty()) return conflict;
	auto restore = [&] {
		if (!same_port) return;
		auto again = make_device(old);
		if (auto e = again->start(); !e.empty()) log::error("KVM switch: {}", e);
		set_in_force(old, again);
	};
	if (same_port) {
		old_device->stop();
		old_device.reset();
		set_in_force(old, nullptr);
	}
	std::shared_ptr<Switch> next_device;
	if (next.enabled) {
		next_device = make_device(next);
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
	bool held;
	{
		// The reader of the switch starts again; what was known of its channel does not carry over. A hold of
		// the input does, while there is a switch: a changed setting is no evidence of which computer is
		// connected, so the hold stays (under a new name, for a pending channel the new setting still has)
		// until the switch reports or a person confirms. Turning the switch off ends it: nothing is in front
		// of the computer any more.
		std::lock_guard lock(state_mutex);
		target = 0;
		last_channel = 0;
		manual_channel = 0;
		elsewhere = false;
		unknown = unknown && next.enabled;
		if (unknown) transition = ++last_issued;
		if (!unknown || pending > next.device.channels) pending = 0;
		held = unknown;
	}
	hid::block_input(held);
	set_warning("");
	if (hooks.status_changed) hooks.status_changed(status_json());
	return "";
}

std::string select(int channel, bool force, Outcome *outcome)
{
	Outcome local;
	Outcome &out = outcome ? *outcome : local;
	out = {};
	// A moment's wait: a report that is being looked at and changes nothing holds this no longer.
	std::unique_lock busy(switch_mutex, 150ms);
	if (!busy) return "the KVM switch is busy with another change";
	// The setting and the device of one moment: a change of the setting waits for switch_mutex.
	Config c = current();
	auto d = current_device();
	if (channel < 1 || channel > c.device.channels) return "the KVM switch has channels 1 to " + std::to_string(c.device.channels);
	if (!c.channel_enabled[static_cast<std::size_t>(channel - 1)]) return "channel " + std::to_string(channel) + " is turned off";
	if (!d) return "the KVM switch is not enabled";
	struct Done {
		~Done() { set_phase(""); }
	} done;
	set_warning("");

	// Steps 1 to 6.
	set_phase("releasing");
	stop_input("the computer is being switched");
	InputOwner owner;
	if (auto e = hid::release_all_wait(3s); !e.empty()) {
		if (!force)
			return "the keys and buttons held on the current computer could not be released (" + e + "); it was not switched away from";
		log::warn("KVM switch forced although the release failed: {}", e);
	}
	// Steps 7 and 8.
	std::string error;
	// From the moment the command goes out the computer is not known, and the status says so; a command that
	// could not be written changes nothing, and what was so before is so again.
	bool was_unknown;
	int was_pending;
	std::uint64_t was_transition;
	{
		std::lock_guard lock(state_mutex);
		was_unknown = unknown;
		was_pending = pending;
		was_transition = transition;
	}
	hold_input(channel);
	set_phase("switching");
	auto result = d->select(channel, error);
	if (result == Result::not_sent) {
		std::lock_guard lock(state_mutex);
		unknown = was_unknown;
		pending = was_pending;
		transition = was_transition;
		return error;
	}
	out.switched = true;
	{
		// Asked for here: what the switch's buttons did before is no longer the news.
		std::lock_guard lock(state_mutex);
		manual_channel = 0;
	}
	hid::forget_target();
	bool usb = false;
	if (result == Result::no_report) {
		auto s = d->status();
		if (s.confirmed && s.channel == channel) {
			// Its report came as the wait ended.
			result = Result::confirmed;
		} else {
			// The command went out and the switch did not say that it followed. A report of another channel that
			// came during the wait proves nothing (the unit may have been on its way): the input stays stopped
			// until a report that comes after the wait says where it is, or a person does.
			set_warning(error);
			log::warn("KVM switch: {}", error);
			return error + "; which computer is connected is not known, and the input is stopped until the switch reports or the computer is confirmed";
		}
	}
	if (result == Result::unconfirmed) {
		// This switch never says that it followed: a person has to.
		out.needs_confirmation = true;
		out.warning = error + "; the input is stopped until the computer on the screen is confirmed";
		set_warning(out.warning);
		log::warn("KVM switch: channel {}: {}", channel, out.warning);
		return "";
	}
	// Steps 9 to 12, on the channel the switch reported (or is taken to have followed to).
	bool reported = result == Result::confirmed;
	int final = settle_on(c, d, channel, usb, out.warning);
	out.usb_ready = usb;
	if (!final) {
		error = "channel " + std::to_string(channel) + " was selected, but " + out.warning + "; the input is stopped until it reports where it is or the computer is confirmed";
		set_warning(error);
		log::warn("KVM switch: {}", error);
		return error;
	}
	if (final != channel) {
		// Its buttons were used while the computer settled: what was asked for is not what is connected.
		error = "channel " + std::to_string(channel) + " was selected, and then channel " + std::to_string(final) + " at the switch itself";
		set_warning(error);
		log::warn("KVM switch: {}", error);
		return error;
	}
	d->connected(channel);
	out.confirmed = reported;
	set_warning(out.warning);
	if (!out.warning.empty()) log::warn("KVM switch: channel {}: {}", channel, out.warning);
	else log::info("KVM switch: switched to channel {}", channel);
	return "";
}

std::string confirm(int channel, std::uint64_t id)
{
	std::unique_lock busy(switch_mutex, std::try_to_lock);
	if (!busy) return "the KVM switch is busy with another change";
	Config c = current();
	auto d = current_device();
	if (!d) return "the KVM switch is not enabled";
	if (channel < 1 || channel > c.device.channels) return "the KVM switch has channels 1 to " + std::to_string(c.device.channels);
	{
		std::lock_guard lock(state_mutex);
		if (!unknown && !d->blind()) return "the connected computer is known; there is nothing to confirm";
		// A question answered late: the switch was told something else since.
		if (id != (unknown ? transition : 0)) return "the switch was changed again since that question; look at the screen and confirm once more";
	}
	struct Done {
		~Done() { set_phase(""); }
	} done;
	stop_input("the computer was switched");
	InputOwner owner;
	bool usb = false;
	std::string warning;
	int final = settle_on(c, d, channel, usb, warning);
	if (final) d->connected(final);
	if (final && final != channel) warning = "channel " + std::to_string(final) + " was selected at the switch itself meanwhile";
	set_warning(warning);
	if (!warning.empty()) log::warn("KVM switch: channel {}: {}", final, warning);
	return "";
}

int channel_now()
{
	std::shared_ptr<Switch> d;
	{
		std::lock_guard lock(state_mutex);
		d = device;
		// One that never says where it is: where the input goes was established otherwise.
		if (d && d->blind()) return unknown ? 0 : target;
	}
	return d ? d->status().channel : 0;
}

bool uses_output(const std::string &output)
{
	std::lock_guard lock(state_mutex);
	return in_force.enabled && in_force.kind == Kind::button && button::uses(in_force.button, output);
}

std::string status_json()
{
	Config c;
	std::shared_ptr<Switch> d;
	std::string now, warning, manual = "null";
	int input_to = 0, asked = 0;
	bool held = false;
	std::uint64_t id = 0;
	{
		std::lock_guard lock(state_mutex);
		id = transition;
		input_to = target;
		asked = pending;
		held = unknown;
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
	Status s;
	if (d) s = d->status();
	std::string names, enabled, colors, keys, outputs;
	for (int i = 0; i < c.device.channels; i++) {
		auto at = static_cast<std::size_t>(i);
		names += (i ? "," : "") + quote(c.names[at]);
		enabled += std::string(i ? "," : "") + (c.channel_enabled[at] ? "true" : "false");
		colors += (i ? "," : "") + quote(c.colors[at]);
		keys += (i ? "," : "") + quote(c.keys.keys[at]);
		outputs += (i ? "," : "") + quote(c.button.outputs[at]);
	}
	std::string settings = std::format(R"("kind":{},"address":{},"addressPort":{},"keys":[{}],"keyHoldMs":{},"keyPauseMs":{},"buttonNext":{},"buttonOutput":{},)"
	                                   R"("buttonOutputs":[{}],"buttonPressMs":{},"buttonPauseMs":{},"trusted":{},"blind":{},)",
	                                   quote(kind_name(c.kind)), quote(c.network.address), c.network.port, keys, c.keys.hold_ms, c.keys.pause_ms, c.button.next,
	                                   quote(c.button.output), outputs, c.button.press_ms, c.button.pause_ms, c.trusted, c.kind == Kind::hotkey || c.kind == Kind::button);
	std::string video = "null";
	if (hooks.video_signal)
		if (auto v = hooks.video_signal()) video = *v ? "true" : "false";
	return std::format(R"({{{}"enabled":{},"device":{},"variant":{},"baud":{},"confirmTimeoutMs":{},"settleMinMs":{},"settleTimeoutMs":{},)"
	                   R"("names":[{}],"channelEnabled":[{}],"colors":[{}],"manual":{},"channels":{},"link":{},"lastError":{},"channel":{},"confirmed":{},"requested":{},"switching":{},)"
	                   R"("warning":{},"confirms":{},"videoSignal":{},"target":{},"inputHeld":{},"pending":{},"pendingId":{}}})",
	                   settings, c.enabled, quote(c.device.device), c.device.variant, c.device.baud, c.device.confirm_timeout_ms, c.settle_min_ms,
	                   c.settle_timeout_ms, names, enabled, colors, manual, c.device.channels, quote(link_name(s.link)), quote(s.last_error),
	                   s.channel, s.confirmed, s.requested, quote(now), quote(warning),
	                   c.kind == Kind::tesmart || (c.kind == Kind::xh_hk4401 && xh_hk4401::reports_periodically(static_cast<xh_hk4401::Variant>(c.device.variant))), video, held ? 0 : input_to, held, held ? asked : 0, held ? id : 0);
}

} // namespace nkos::kvmswitch
