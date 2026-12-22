#include "input/hid_setup.hpp"

#include "common/log.hpp"
#include "config/config.hpp"
#include "input/control.hpp"
#include "input/hid.hpp"

#include <glaze/glaze.hpp>

#include <cerrno>
#include <dirent.h>
#include <format>
#include <fstream>
#include <mutex>

namespace nkos::input::hid_setup {

namespace {

using namespace std::chrono_literals;

std::mutex mutex;        // one change at a time
std::mutex state_mutex;  // the two below
Config in_force;
std::shared_ptr<ch9329::Link> active_link;

struct Saved {
	std::string backend = "gadget";
	std::string device = "/dev/ttyS1";
	int baud = 9600;
	int address = 0;
	int keyboardMaxUsage = ch9329::documented_max_usage;
	int responseTimeoutMs = 500;
};

Config from_saved(const Saved &s)
{
	Config c;
	c.backend = s.backend;
	c.ch9329.device = s.device;
	c.ch9329.baud = s.baud;
	c.ch9329.address = static_cast<std::uint8_t>(s.address);
	c.ch9329.keyboard_max_usage = s.keyboardMaxUsage;
	c.ch9329.response_timeout_ms = s.responseTimeoutMs;
	return c;
}

std::string to_json(const Config &c)
{
	Saved s{c.backend, c.ch9329.device, c.ch9329.baud, c.ch9329.address, c.ch9329.keyboard_max_usage, c.ch9329.response_timeout_ms};
	std::string out;
	(void)glz::write<glz::opts{.prettify = true}>(s, out);
	return out + "\n";
}

std::shared_ptr<ch9329::Link> make_link(const ch9329::Settings &settings)
{
	ch9329::Events events;
	events.leds = [](bool known, const ch9329::Info &info) {
		hid::backend_leds(known, info.num_lock, info.caps_lock, info.scroll_lock);
	};
	// The chip was connected again, or the computer behind it came or went: what was queued and what was known of
	// the computer is void.
	events.reset = [] { hid::forget_target(); };
	events.changed = [] { hid::backend_changed(); };
	return std::make_shared<ch9329::Link>(settings, std::move(events));
}

bool save(const Config &c, std::string &error)
{
	if (config::atomic_write(config_file, to_json(c), 0644)) return true;
	error = std::string("could not save the HID backend setting: ") + std::strerror(errno);
	return false;
}

void set_in_force(const Config &c, std::shared_ptr<ch9329::Link> link)
{
	std::lock_guard lock(state_mutex);
	in_force = c;
	active_link = std::move(link);
}

} // namespace

std::string validate(const Config &c)
{
	if (c.backend != "gadget" && c.backend != "ch9329") return "the HID backend is gadget or ch9329";
	if (c.backend == "ch9329") return ch9329::validate(c.ch9329);
	return "";
}

Config load(std::string *error)
{
	if (error) error->clear();
	std::ifstream in(config_file, std::ios::binary);
	if (!in) return {};
	std::string text((std::istreambuf_iterator<char>(in)), {});
	Saved s;
	if (auto e = glz::read<glz::opts{.error_on_unknown_keys = false}>(s, text)) {
		if (error) *error = config_file + ": not valid JSON";
		return {};
	}
	if (s.address < 0 || s.address > 255) {
		if (error) *error = config_file + ": the address is 0 to 254";
		return {};
	}
	Config c = from_saved(s);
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

std::shared_ptr<ch9329::Link> link()
{
	std::lock_guard lock(state_mutex);
	return active_link;
}

void start()
{
	std::lock_guard lock(mutex);
	std::string error;
	Config c = load(&error);
	if (!error.empty()) log::error("HID backend setting ignored (the USB gadget is used): {}", error);
	if (c.backend != "ch9329") return set_in_force(c, nullptr);
	auto link = make_link(c.ch9329);
	// A port that cannot be taken leaves the CH9329 the transport, unconnected: the setting says the input goes
	// there, and it goes nowhere else.
	if (auto e = link->start(); !e.empty()) log::error("CH9329 HID backend: {}", e);
	hid::set_backend(link);
	set_in_force(c, link);
	log::info("HID backend: CH9329 on {} at {} baud", c.ch9329.device, c.ch9329.baud);
}

void stop()
{
	std::lock_guard lock(mutex);
	auto link = hid_setup::link();
	if (!link) return;
	// The writers are still running: they get the gadget back before the link goes.
	hid::set_backend(nullptr);
	link->stop();
	set_in_force(current(), nullptr);
}

namespace {

// Whether a computer has the USB gadget: true too when that cannot be told, so that doubt keeps the caution.
bool gadget_attached()
{
	std::string path = udc_state_file;
	if (path.empty()) {
		if (DIR *d = ::opendir("/sys/class/udc")) {
			while (dirent *e = ::readdir(d)) {
				if (e->d_name[0] == '.') continue;
				path = std::string("/sys/class/udc/") + e->d_name + "/state";
				break;
			}
			::closedir(d);
		}
	}
	if (path.empty()) return true;
	std::ifstream in(path);
	std::string state;
	if (!(in >> state)) return true;
	return state == "configured" || state == "suspended";
}

} // namespace

std::string apply(const Config &next, bool force)
{
	if (auto e = validate(next); !e.empty()) return e;
	std::lock_guard lock(mutex);
	Config old = current();
	auto old_link = link();
	if (next == old) return "";
	// Only the setting changes when both name the gadget.
	if (next.backend == "gadget" && old.backend == "gadget") {
		std::string error;
		if (!save(next, error)) return error;
		set_in_force(next, nullptr);
		return "";
	}

	// Not while the computer behind a KVM switch is being changed: that stops the input too, and gives it back.
	std::unique_lock owner(hid::transition_mutex(), 10s);
	if (!owner) return "the input is busy with a change of computer; try again";

	bool same_port = old_link && next.backend == "ch9329" && old.ch9329.device == next.ch9329.device;
	// A port that is another function's is refused before anything is touched (the link's start decides for good).
	if (next.backend == "ch9329" && !same_port)
		if (auto conflict = system::serial_ports::conflict(next.ch9329.device); !conflict.empty()) return conflict;

	// No input while the transport changes; what an AI client is sending ends; then everything up on the computer
	// that is being left.
	struct Unblock {
		bool was = hid::input_blocked();
		Unblock() { hid::block_input(true); }
		~Unblock() { hid::block_input(was); }
	} unblock;
	control::cancel_operation("the HID backend is being changed");
	if (auto e = hid::release_all_wait(3s); !e.empty()) {
		// A gadget that no computer has enumerated takes no report, and holds nothing down anywhere: there is
		// nothing to release, and nothing to refuse the change for.
		if (old.backend == "gadget" && !gadget_attached()) {
			log::info("HID backend: the USB gadget is not connected to a computer, nothing to release on it");
		} else if (!force) {
			return "the keys and buttons held on the current HID backend could not be released (" + e +
			       "); the change was not made";
		} else {
			log::warn("HID backend change forced although the release failed: {}", e);
		}
	}

	std::shared_ptr<ch9329::Link> new_link;
	auto restore = [&] {
		// Back to what was there: the old link again, on its port.
		if (!same_port) return;
		auto again = make_link(old.ch9329);
		if (auto e = again->start(); !e.empty()) log::error("CH9329 HID backend: {}", e);
		hid::set_backend(again);
		set_in_force(old, again);
	};
	if (same_port) {
		// The same port with other settings: the old link must let it go first.
		hid::set_backend(nullptr);
		old_link->stop();
		old_link.reset();
		set_in_force(old, nullptr);
	}
	if (next.backend == "ch9329") {
		new_link = make_link(next.ch9329);
		if (auto e = new_link->start(); !e.empty()) {
			restore();
			return e;
		}
	}
	std::string error;
	if (!save(next, error)) {
		if (new_link) new_link->stop();
		restore();
		return error;
	}
	hid::set_backend(new_link);
	set_in_force(next, new_link);
	if (old_link) old_link->stop();
	if (next.backend == "ch9329") log::info("HID backend: CH9329 on {} at {} baud", next.ch9329.device, next.ch9329.baud);
	else log::info("HID backend: USB gadget");
	return "";
}

std::string status_json()
{
	Config c = current();
	auto l = link();
	auto quote = [](const std::string &s) {
		std::string out;
		(void)glz::write_json(s, out);
		return out;
	};
	std::string state = "ready", last_error, chip = "null";
	if (c.backend == "ch9329") {
		ch9329::LinkStatus s;
		if (l) s = l->status();
		state = ch9329::state_name(s.state);
		last_error = s.last_error;
		chip = std::format(R"({{"known":{},"version":{},"usbConnected":{},"configKnown":{},"workMode":{},"vid":{},"pid":{},)"
		                   R"("acknowledged":{},"rejected":{},"uncertain":{},"notSent":{},"reconnects":{},"roundTripUs":{}}})",
		                   s.info_known, quote(s.info_known ? ch9329::version_text(s.info.version) : ""),
		                   s.info_known && s.info.usb_connected, s.config_known, s.config_known ? s.config.mode() : -1,
		                   s.config.vid, s.config.pid, s.acknowledged, s.rejected, s.uncertain, s.not_sent, s.reconnects,
		                   s.last_round_trip_us);
	}
	std::string bauds;
	for (int b : ch9329::bauds) {
		if (b == 14400) continue;  // not a rate the UART offers
		bauds += (bauds.empty() ? "" : ",") + std::to_string(b);
	}
	return std::format(R"({{"backend":{},"device":{},"baud":{},"address":{},"keyboardMaxUsage":{},"responseTimeoutMs":{},)"
	                   R"("state":{},"lastError":{},"chip":{},"capabilities":{},"bauds":[{}]}})",
	                   quote(c.backend), quote(c.ch9329.device), c.ch9329.baud, c.ch9329.address, c.ch9329.keyboard_max_usage,
	                   c.ch9329.response_timeout_ms, quote(state), quote(last_error), chip,
	                   hid::capabilities_json(hid::capabilities()), bauds);
}

} // namespace nkos::input::hid_setup
