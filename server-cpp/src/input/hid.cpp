#include "input/hid.hpp"
#include "usb/core_hooks.hpp"

#include "common/log.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "common/time.hpp"
#include "storage/storage.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <format>
#include <fcntl.h>
#include <future>
#include <mutex>
#include <optional>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace nkos::input::hid {

namespace {

using namespace std::chrono_literals;
using Bytes = std::vector<std::uint8_t>;

// The device files: keyboard 0, relative mouse 1, absolute mouse 2 (device_prefix: hid.hpp).
std::string hid_path(int index) { return device_prefix + std::to_string(index); }
constexpr auto write_timeout = 50ms;
constexpr const char *not_taken = "the computer did not take the report within 50 ms";

// A write the computer did not take (EAGAIN until the timeout): nothing on it reads the device.
bool not_read(const std::string &error) { return error.ends_with(not_taken); }

bool exists(const std::string &path)
{
	struct stat st{};
	return ::lstat(path.c_str(), &st) == 0;
}

struct Disabled {
	bool keyboard = false, relative = false, absolute = false;
};

// As a USB host, and with USB off, the gadget is unbound: there are no device files and no input reaches the computer.
bool no_gadget() { return exists(std::string(flags_dir) + "/usb.host") || exists(std::string(flags_dir) + "/usb.off"); }

Disabled disabled_functions()
{
	bool all = exists(std::string(flags_dir) + "/disable_hid");
	return {all || exists(std::string(flags_dir) + "/usb.disable_keyboard"),
	        all || exists(std::string(flags_dir) + "/usb.disable_relative"),
	        all || exists(std::string(flags_dir) + "/usb.disable_absolute")};
}

std::optional<Bytes> read_bytes(const std::string &path)
{
	int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
	if (fd < 0) return std::nullopt;
	Bytes out;
	std::uint8_t buf[512];
	for (;;) {
		ssize_t n = ::read(fd, buf, sizeof buf);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		out.insert(out.end(), buf, buf + n);
		if (out.size() > 4096) break;
	}
	::close(fd);
	return out;
}

// GADGET_HID_READ_PROTOCOL of <linux/usb/g_hid.h> (platform/kernel/0094): 0 boot, 1 report.
constexpr unsigned long read_protocol_ioctl = _IOR('g', 0x43, std::uint8_t);

std::string keyboard_protocol()
{
	int fd = ::open(hid_path(0).c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) return {};
	std::uint8_t protocol = 0xff;
	int r = ::ioctl(fd, read_protocol_ioctl, &protocol);
	::close(fd);
	if (r != 0) return {};
	return protocol == 0 ? "boot" : protocol == 1 ? "report" : "";
}

std::string function_dir(const char *function) { return std::string(gadget_dir) + "/functions/" + function; }
bool function_linked(const char *function) { return exists(std::string(gadget_dir) + "/configs/c.1/" + function); }
bool gadget_role()
{
	return !exists(std::string(flags_dir) + "/usb.host") && !exists(std::string(flags_dir) + "/usb.off");
}

// The absolute pointer function's descriptor: with report IDs (the normal profile, which also carries the media and
// system keys) or without (the HID-only profile).
bool absolute_has_report_ids()
{
	auto d = read_bytes(function_dir("hid.GS2") + "/report_desc");
	return d && describe_report_descriptor(*d).report_ids;
}

// One device file, owned by one writer thread.
struct Device {
	int index;  // of its device file (hid_path)
	std::string path() const { return hid_path(index); }
	int fd = -1;
	bool disabled = false;
	// Put before each report write() takes (the absolute pointer's report ID in the normal profile); 0: none.
	std::uint8_t report_id = 0;

	bool ensure_open(std::string &error)
	{
		if (fd >= 0) return true;
		fd = ::open(path().c_str(), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0) {
			error = path() + ": " + std::strerror(errno);
			return false;
		}
		return true;
	}
	void close()
	{
		if (fd >= 0) ::close(fd);
		fd = -1;
	}
	bool write(const Bytes &data, std::string &error)
	{
		if (!report_id) return write_raw(data, error);
		Bytes prefixed;
		prefixed.reserve(data.size() + 1);
		prefixed.push_back(report_id);
		prefixed.insert(prefixed.end(), data.begin(), data.end());
		return write_raw(prefixed, error);
	}
	// A write the host does not take (EAGAIN) is retried until the timeout; a failure closes the device.
	bool write_raw(const Bytes &data, std::string &error)
	{
		if (disabled) return true;
		if (!ensure_open(error)) return false;
		auto deadline = std::chrono::steady_clock::now() + write_timeout;
		for (;;) {
			ssize_t n = ::write(fd, data.data(), data.size());
			if (n == static_cast<ssize_t>(data.size())) return true;
			if (n >= 0) {
				error = "short write";
				break;
			}
			if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
				error = std::strerror(errno);
				break;
			}
			if (std::chrono::steady_clock::now() >= deadline) {
				error = not_taken;
				break;
			}
			std::this_thread::sleep_for(1ms);
		}
		error = path() + ": " + error;
		close();
		return false;
	}
};

std::atomic<bool> keyboard_open{false};
void notify_led_reader();

Bytes keyboard_release() { return Bytes(8, 0); }
Bytes consumer_release() { return {consumer_report_id, 0, 0}; }
Bytes system_release() { return {system_report_id, 0}; }
Bytes relative_release() { return Bytes(5, 0); }
Bytes absolute_release(const Bytes &position)
{
	Bytes r(7, 0);
	if (position.size() >= 5) std::copy(position.begin() + 1, position.begin() + 5, r.begin() + 1);
	return r;
}

bool keyboard_active(const Bytes &r)
{
	if (r.size() != 8) return false;
	if (r[0]) return true;
	for (std::size_t i = 2; i < 8; i++)
		if (r[i]) return true;
	return false;
}

void post_complete(const Report &report, bool ok)
{
	loop::post([reservation = report.complete_reservation ? report.reservation : nullptr, complete = report.complete, ok] {
		if (reservation) reservation->complete(ok);
		if (complete) complete(ok);
	});
}

void post_reset(const std::function<void(control::ReportKind)> &reset, control::ReportKind kind)
{
	if (reset) loop::post([reset, kind] { reset(kind); });
}

// A gated write: under the write lane, only while the reservation still holds (without one: always).
// io (optional) is set when the write was tried: a refused report reaches no device.
bool gated(const std::shared_ptr<control::Reservation> &reservation, const std::function<bool(std::string &)> &write,
           std::string &error, bool *io = nullptr)
{
	if (!reservation) {
		if (io) *io = true;
		return write(error);
	}
	control::lock_write_lane();
	bool ok;
	if (!reservation->valid()) {
		error = "manual input is blocked";
		ok = false;
	} else {
		if (io) *io = true;
		ok = write(error);
	}
	control::unlock_write_lane();
	return ok;
}

} // namespace

struct Lane::State {
	// Keyboard thread.
	bool keyboard_active = false;
	std::shared_ptr<control::Reservation> keyboard_execute;
	std::function<void(control::ReportKind)> keyboard_reset;
	// Mouse thread.
	bool relative_active = false, absolute_active = false;
	Bytes absolute_release_report = Bytes(7, 0);
	bool consumer_active = false, system_active = false;
	std::shared_ptr<control::Reservation> mouse_execute;
	std::function<void(control::ReportKind)> mouse_reset;
};

namespace {

struct Job {
	enum Kind { report, media, close_lane, release_all, open, close_devices, open_retry, hold } kind;
	std::shared_ptr<Lane::State> lane;
	Report data;
	std::function<void(bool ok)> done;  // close_devices, open_retry, release_all: on the writer thread
	Functions which{true, true, true};   // release_all: the devices to release
	bool global = true;                  // release_all: everything, the media and system keys too
};

class Writer {
public:
	explicit Writer(bool mouse) : mouse_(mouse) {}

	void start() { thread_ = std::thread([this] { run(); }); }
	void stop()
	{
		{
			std::lock_guard lock(mutex_);
			stopping_ = true;
		}
		wake_.notify_all();
		if (thread_.joinable()) thread_.join();
	}
	void push(Job job)
	{
		{
			std::lock_guard lock(mutex_);
			jobs_.push_back(std::move(job));
		}
		wake_.notify_one();
	}

private:
	void run()
	{
		for (;;) {
			Job job;
			{
				std::unique_lock lock(mutex_);
				wake_.wait(lock, [&] { return stopping_ || !jobs_.empty(); });
				if (jobs_.empty()) break;
				job = std::move(jobs_.front());
				jobs_.pop_front();
			}
			switch (job.kind) {
			case Job::open: reopen(); break;
			case Job::hold:
				// A change of the USB gadget: the devices closed, this writer held until the change is over.
				for (auto *d : devices()) d->close();
				if (!mouse_) {
					keyboard_open = false;
					notify_led_reader();
				}
				if (job.done) job.done(true);
				reopen();
				break;
			case Job::close_devices:
				for (auto *d : devices()) d->close();
				if (!mouse_) {
					keyboard_open = false;
					notify_led_reader();
				}
				if (job.done) job.done(true);
				break;
			case Job::open_retry: {
				auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
				bool ok = false;
				for (;;) {
					reopen();
					ok = true;
					for (auto *d : devices()) ok = ok && (d->disabled || d->fd >= 0);
					if (ok || std::chrono::steady_clock::now() >= deadline) break;
					std::this_thread::sleep_for(std::chrono::milliseconds(100));
				}
				if (job.done) job.done(ok);
				break;
			}
			case Job::release_all: {
				bool ok = release_everything(job.which, job.global);
				if (job.done) job.done(ok);
				break;
			}
			case Job::close_lane: close_lane(*job.lane); break;
			case Job::report:
				retry_owed();
				if (mouse_) mouse_report(*job.lane, job.data);
				else keyboard_report(*job.lane, job.data);
				break;
			case Job::media:
				retry_owed();
				media_report(*job.lane, job.data);
				break;
			}
		}
		for (auto &d : devices()) d->close();
	}

	std::vector<Device *> devices() { return mouse_ ? std::vector<Device *>{&relative_, &absolute_} : std::vector<Device *>{&keyboard_}; }

	void reopen()
	{
		Disabled d = disabled_functions();
		keyboard_.disabled = d.keyboard;
		relative_.disabled = d.relative;
		absolute_.disabled = d.absolute;
		absolute_.report_id = absolute_has_report_ids() ? pointer_report_id : 0;
		// Without a gadget a missing device file is expected: nothing is opened ahead (a report still tries and fails).
		bool gadget = !no_gadget();
		for (auto *dev : devices()) {
			dev->close();
			std::string error;
			if (gadget && !dev->disabled && !dev->ensure_open(error)) log::error("open {} failed: {}", dev->path(), error);
		}
		if (!mouse_) {
			keyboard_open = keyboard_.fd >= 0;
			notify_led_reader();
		}
	}

	bool write_keyboard(const Bytes &r, std::string &error)
	{
		bool ok = keyboard_.write(r, error);
		if (!ok) {
			keyboard_open = false;
			notify_led_reader();
		} else if (!keyboard_open && keyboard_.fd >= 0) {
			keyboard_open = true;
			notify_led_reader();
		}
		return ok;
	}

	// The reports of a lane queued behind a failed one are stale.
	// The reports queued behind a failed one on its lane: not written. unread: the failed report was not taken by
	// the computer in time, and these are not either.
	int drop_queued(const Lane::State &lane, bool unread)
	{
		int dropped = 0;
		std::lock_guard lock(mutex_);
		for (auto it = jobs_.begin(); it != jobs_.end();) {
			if (it->kind == Job::report && it->lane.get() == &lane) {
				note(it->data, unread ? Outcome::not_read : Outcome::dropped);
				fail(it->data, unread, std::string("not written: an earlier report of this device ") +
				                           (unread ? "was not taken by the computer in time" : "failed"));
				post_complete(it->data, false);
				it = jobs_.erase(it);
				dropped++;
			} else {
				++it;
			}
		}
		return dropped;
	}

	void keyboard_report(Lane::State &lane, Report &r)
	{
		lane.keyboard_execute = r.reservation;
		lane.keyboard_reset = r.reset;
		if (r.data.size() != 8) {
			post_complete(r, false);
			return;
		}
		if (off(r, keyboard_)) return;
		std::string error;
		bool io = false;
		if (!gated(r.reservation, [&](std::string &e) { return write_keyboard(r.data, e); }, error, &io)) {
			if (refused(r, io)) return;
			note(r, not_read(error) ? Outcome::not_read : Outcome::failed);
			fail(r, not_read(error), error);
			log::error("write to {} failed: {}", hid_path(0), error);
			if (int n = drop_queued(lane, not_read(error))) log::debug("dropped {} stale keyboard HID reports after write failure", n);
			std::string cleanup_error;
			// The release goes the way the report did and fails for the same reason: the failure is logged once.
			if (!gated(r.reservation, [&](std::string &e) { return write_keyboard(keyboard_release(), e); }, cleanup_error)) {
				log::debug("release keyboard after write failure failed: {}", cleanup_error);
				lane.keyboard_active = lane.keyboard_active || keyboard_active(r.data);
				post_complete(r, false);
				return;
			}
			lane.keyboard_active = false;
			post_reset(r.reset, control::ReportKind::keyboard);
			post_complete(r, false);
			return;
		}
		lane.keyboard_active = keyboard_active(r.data);
		owed_keyboard_ = false;  // the report is the keyboard's whole state
		note(r, Outcome::written);
		post_complete(r, true);
	}

	void mouse_report(Lane::State &lane, Report &r)
	{
		r.data = normalize_mouse_report(std::move(r.data));
		lane.mouse_execute = r.reservation;
		lane.mouse_reset = r.reset;
		bool io = false;
		auto rel = [&](const Bytes &b, std::string &e) { return gated(r.reservation, [&](std::string &x) { return relative_.write(b, x); }, e, &io); };
		auto abs = [&](const Bytes &b, std::string &e) { return gated(r.reservation, [&](std::string &x) { return write_absolute(b, x); }, e, &io); };
		auto failure = [&](const std::string &write_error) {
			if (refused(r, io)) return;
			note(r, not_read(write_error) ? Outcome::not_read : Outcome::failed);
			fail(r, not_read(write_error), write_error);
			log::error("mouse HID write failed: {}", write_error);
			if (int n = drop_queued(lane, not_read(write_error))) log::debug("dropped {} stale mouse HID reports after write failure", n);
			if (r.data.size() == 5 && r.data[0]) lane.relative_active = true;
			// The failed report's position did not reach the computer: the buttons are released where the pointer
			// was last put by a delivered report.
			if (r.data.size() == 7 && r.data[0]) {
				lane.absolute_active = true;
				lane.absolute_release_report = absolute_release_here();
			}
			// The releases go the way the report did and fail for the same reason: the failure is logged once.
			std::string e;
			if (lane.relative_active || r.data.size() == 5) {
				if (!rel(relative_release(), e)) log::debug("release relative mouse after write failure failed: {}", e);
				else {
					lane.relative_active = false;
					post_reset(r.reset, control::ReportKind::relative_mouse);
				}
			}
			if (lane.absolute_active || r.data.size() == 7) {
				Bytes release = r.data.size() == 7 ? absolute_release_here() : lane.absolute_release_report;
				if (!abs(release, e)) log::debug("release absolute mouse after write failure failed: {}", e);
				else {
					lane.absolute_active = false;
					post_reset(r.reset, control::ReportKind::absolute_mouse);
				}
			}
			post_complete(r, false);
		};
		std::string error;
		if (r.data.size() == 5 ? off(r, relative_) : r.data.size() == 7 && off(r, absolute_)) return;
		if (r.data.size() == 5) {
			if (lane.absolute_active) {
				if (!abs(lane.absolute_release_report, error)) return failure("release of the absolute pointer: " + error);
				lane.absolute_active = false;
				post_reset(r.reset, control::ReportKind::absolute_mouse);
			}
			if (!rel(r.data, error)) return failure(error);
			lane.relative_active = r.data[0] != 0;
			owed_relative_ = false;
			note(r, Outcome::written);
			post_complete(r, true);
		} else if (r.data.size() == 7) {
			if (lane.relative_active) {
				if (!rel(relative_release(), error)) return failure("release of the relative mouse: " + error);
				lane.relative_active = false;
				post_reset(r.reset, control::ReportKind::relative_mouse);
			}
			if (!abs(r.data, error)) return failure(error);
			lane.absolute_release_report = absolute_release(r.data);
			lane.absolute_active = r.data[0] != 0;
			owed_absolute_ = false;
			note(r, Outcome::written);
			post_complete(r, true);
		} else {
			post_complete(r, false);
		}
	}

	bool media_ready() const { return !absolute_.disabled && absolute_.report_id; }

	// Lifts the media and system keys a lane holds; a failure leaves them marked.
	void release_media(Lane::State &lane, const std::shared_ptr<control::Reservation> &reservation)
	{
		std::string error;
		if (lane.consumer_active) {
			if (gated(reservation, [&](std::string &e) { return absolute_.write_raw(consumer_release(), e); }, error))
				lane.consumer_active = false;
			else log::error("release media key failed: {}", error);
		}
		if (lane.system_active) {
			if (gated(reservation, [&](std::string &e) { return absolute_.write_raw(system_release(), e); }, error))
				lane.system_active = false;
			else log::error("release system key failed: {}", error);
		}
	}

	void media_report(Lane::State &lane, Report &r)
	{
		lane.mouse_execute = r.reservation;
		lane.mouse_reset = r.reset;
		bool consumer = r.data.size() == 3 && r.data[0] == consumer_report_id;
		bool system = r.data.size() == 2 && r.data[0] == system_report_id;
		if ((!consumer && !system) || !media_ready()) {
			post_complete(r, false);
			return;
		}
		std::string error;
		bool io = false;
		if (!gated(r.reservation, [&](std::string &e) { return absolute_.write_raw(r.data, e); }, error, &io)) {
			if (refused(r, io)) return;
			bool unread = not_read(error);
			note(r, unread ? Outcome::not_read : Outcome::failed);
			fail(r, unread, error);
			log::error("media key HID write failed: {}", error);
			if (int n = drop_queued(lane, unread)) log::debug("dropped {} stale media key reports after write failure", n);
			// A report the computer did not take pressed nothing; one that failed otherwise may have.
			if (!unread) {
				if (consumer && (r.data[1] || r.data[2])) lane.consumer_active = true;
				if (system && r.data[1]) lane.system_active = true;
			}
			release_media(lane, r.reservation);
			post_complete(r, false);
			return;
		}
		if (consumer) lane.consumer_active = r.data[1] || r.data[2];
		else lane.system_active = r.data[1] != 0;
		(consumer ? owed_consumer_ : owed_system_) = false;  // the report is that report ID's whole state
		note(r, Outcome::written);
		post_complete(r, true);
	}

	void close_lane(Lane::State &lane)
	{
		std::string error;
		if (!mouse_) {
			if (!lane.keyboard_active) return;
			if (!gated(lane.keyboard_execute, [&](std::string &e) { return write_keyboard(keyboard_release(), e); }, error)) {
				log::error("release keyboard on queue close failed: {}", error);
				return;
			}
			post_reset(lane.keyboard_reset, control::ReportKind::keyboard);
			return;
		}
		if (lane.relative_active) {
			if (!gated(lane.mouse_execute, [&](std::string &e) { return relative_.write(relative_release(), e); }, error))
				log::error("release relative mouse on queue close failed: {}", error);
			else post_reset(lane.mouse_reset, control::ReportKind::relative_mouse);
		}
		if (lane.absolute_active) {
			if (!gated(lane.mouse_execute, [&](std::string &e) { return write_absolute(lane.absolute_release_report, e); }, error))
				log::error("release absolute mouse on queue close failed: {}", error);
			else post_reset(lane.mouse_reset, control::ReportKind::absolute_mouse);
		}
		release_media(lane, lane.mouse_execute);
	}

	void note(const Report &r, Outcome outcome)
	{
		if (r.outcome) r.outcome->store(outcome);
	}
	void fail(const Report &r, bool unread, const std::string &what)
	{
		if (!r.failure) return;
		r.failure->not_read = unread;
		r.failure->what = what;
	}

	// A report whose writer asked to know (Report::outcome) and whose function is off: not written, completed with
	// false and that outcome. true when that was done.
	bool off(const Report &r, const Device &device)
	{
		if (!r.outcome || !device.disabled) return false;
		note(r, Outcome::off);
		post_complete(r, false);
		return true;
	}

	// A report whose reservation no longer held when its turn came (no write was tried): it alone completes, with
	// false. Nothing reached a device, so the lane's held keys and buttons are as they were, nothing is released
	// for it, and the reports queued behind it stay: each answers for its own reservation. true when that was done.
	bool refused(const Report &r, bool io)
	{
		if (io) return false;
		note(r, Outcome::refused);
		post_complete(r, false);
		return true;
	}

	// Every write of an absolute mouse report goes through here: the writer knows where the pointer was last put
	// by a delivered report and whether its buttons are up. A failed write leaves the buttons unknown and the
	// position where it was: the failed report's coordinates did not reach the computer. (An absolute mouse that
	// is off takes the report and sends nothing: nothing is learned.)
	bool write_absolute(const Bytes &report, std::string &error)
	{
		bool ok = absolute_.write(report, error);
		if (absolute_.disabled || report.size() != 7) return ok;
		if (ok) last_absolute_ = report;
		absolute_buttons_ = !ok ? Buttons::unknown : report[0] ? Buttons::down : Buttons::up;
		return ok;
	}

	// One release report, up to attempts times (a failed write closes the device; the next one opens it again).
	// A device that is off needs none.
	bool release_device(Device &device, const Bytes &report, int attempts, const char *what)
	{
		if (device.disabled) return true;
		std::string error;
		for (int i = 0; i < attempts; i++) {
			if (i) std::this_thread::sleep_for(100ms);
			error.clear();
			bool ok = &device == &keyboard_   ? write_keyboard(report, error)
			          : &device == &absolute_ ? write_absolute(report, error)
			                                  : device.write(report, error);
			if (ok) return true;
		}
		log::warn("failed to release HID state: release {}: {}", what, error);
		return false;
	}

	// The absolute mouse's release: the buttons up where the pointer is (the position of the last delivered
	// report; the corner only when the writer has delivered none).
	Bytes absolute_release_here() const { return absolute_release(last_absolute_); }

	// A media or system key release (its own report ID), up to attempts times.
	bool release_media_id(const Bytes &report, int attempts, const char *what)
	{
		std::string error;
		for (int i = 0; i < attempts; i++) {
			if (i) std::this_thread::sleep_for(100ms);
			error.clear();
			if (absolute_.write_raw(report, error)) return true;
		}
		log::warn("failed to release HID state: release {}: {}", what, error);
		return false;
	}

	// The release of the named devices of this writer; false when one that is on did not take it. That release
	// stays owed (retry_owed). global: a reset of everything (a control switch): the media and system keys too,
	// and the absolute mouse whatever is known of its buttons. Otherwise only the named devices' own reports, and
	// none for an absolute mouse whose buttons are known to be up: a caller that only moved the pointer changes
	// nothing by releasing.
	bool release_everything(const Functions &which, bool global)
	{
		bool ok = true;
		auto one = [&](bool wanted, Device &device, const Bytes &report, const char *what, bool &owed) {
			if (!wanted) return;
			owed = !release_device(device, report, 3, what);
			ok = ok && !owed;
		};
		if (!mouse_) {
			one(which.keyboard, keyboard_, keyboard_release(), "keyboard", owed_keyboard_);
			return ok;
		}
		one(which.relative, relative_, relative_release(), "relative mouse", owed_relative_);
		if (global || absolute_buttons_ != Buttons::up || owed_absolute_)
			one(which.absolute, absolute_, absolute_release_here(), "absolute mouse", owed_absolute_);
		if (global && which.absolute && media_ready()) {
			// The media keys share the absolute mouse's function. Each report ID on its own: a failed Consumer
			// release must not leave a System key down.
			owed_consumer_ = !release_media_id(consumer_release(), 3, "media key");
			owed_system_ = !release_media_id(system_release(), 3, "system key");
			ok = ok && !owed_consumer_ && !owed_system_;
		}
		return ok;
	}

	// A release that was not written is owed: before the next report of this writer, at most every half second,
	// it is tried once more. A report written to the device (for the media and system keys: of that report ID)
	// meanwhile settles it, since a report carries that whole state, so the release never undoes what a later
	// owner pressed.
	void retry_owed()
	{
		if (!owed_keyboard_ && !owed_relative_ && !owed_absolute_ && !owed_consumer_ && !owed_system_) return;
		auto now = std::chrono::steady_clock::now();
		if (now < owed_retry_at_) return;
		owed_retry_at_ = now + 500ms;
		if (owed_keyboard_) owed_keyboard_ = !release_device(keyboard_, keyboard_release(), 1, "keyboard (owed)");
		if (owed_relative_) owed_relative_ = !release_device(relative_, relative_release(), 1, "relative mouse (owed)");
		if (owed_absolute_) owed_absolute_ = !release_device(absolute_, absolute_release_here(), 1, "absolute mouse (owed)");
		if (!media_ready()) owed_consumer_ = owed_system_ = false;  // the profile has no such keys any more
		if (owed_consumer_) owed_consumer_ = !release_media_id(consumer_release(), 1, "media key (owed)");
		if (owed_system_) owed_system_ = !release_media_id(system_release(), 1, "system key (owed)");
	}

	bool mouse_;
	bool owed_keyboard_ = false, owed_relative_ = false, owed_absolute_ = false, owed_consumer_ = false, owed_system_ = false;
	std::chrono::steady_clock::time_point owed_retry_at_{};
	// The absolute mouse as this writer knows it: the last delivered report (its position is the pointer's) and
	// the buttons, unknown after a failed write.
	enum class Buttons { unknown, up, down };
	Bytes last_absolute_;
	Buttons absolute_buttons_ = Buttons::unknown;
	Device keyboard_{0}, relative_{1}, absolute_{2};
	std::mutex mutex_;
	std::condition_variable wake_;
	std::deque<Job> jobs_;
	bool stopping_ = false;
	std::thread thread_;
};

Writer keyboard_writer(false), mouse_writer(true);

// --- keyboard LEDs -----------------------------------------------------------------------------------------------

LedStatus leds;
std::vector<std::function<void(const LedStatus &)>> led_subscribers;
int led_notify[2] = {-1, -1};
std::atomic<bool> led_stopping{false};
std::thread led_thread;

void notify_led_reader()
{
	if (led_notify[1] >= 0) {
		char b = 1;
		(void)!::write(led_notify[1], &b, 1);
	}
}

void drain(int fd)
{
	char buf[64];
	while (::read(fd, buf, sizeof buf) > 0) {
	}
}

void update_leds(std::uint8_t report)
{
	LedStatus next;
	next.num_lock = report & 1;
	next.caps_lock = report & 2;
	next.scroll_lock = report & 4;
	next.known = true;
	next.updated = WallClock::now();
	next.updated_at = rfc3339nano(next.updated);
	bool same = next.num_lock == leds.num_lock && next.caps_lock == leds.caps_lock &&
	            next.scroll_lock == leds.scroll_lock && next.known == leds.known;
	leds = next;
	if (same) return;
	for (auto &s : led_subscribers) s(led_status());
}

// Waits for the keyboard's output reports (one byte: the LED bitmap) while the keyboard device is open; a change of
// the device wakes it through the notifier.
void read_leds()
{
	int reader = -1;
	while (!led_stopping) {
		if (reader < 0 && keyboard_open) reader = ::open(hid_path(0).c_str(), O_RDONLY | O_CLOEXEC);
		struct pollfd fds[2] = {{led_notify[0], POLLIN, 0}, {reader, POLLIN, 0}};
		int n = ::poll(fds, reader >= 0 ? 2 : 1, -1);
		if (n < 0) continue;
		if (fds[0].revents & POLLIN) {
			drain(led_notify[0]);
			if (!keyboard_open && reader >= 0) {
				::close(reader);
				reader = -1;
			}
			continue;
		}
		if (reader < 0) continue;
		if (fds[1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
			::close(reader);
			reader = -1;
			std::this_thread::sleep_for(100ms);
			continue;
		}
		std::uint8_t buf[64];
		ssize_t got = ::read(reader, buf, sizeof buf);
		if (got > 0) {
			std::uint8_t report = buf[0];
			loop::post([report] { update_leds(report); });
			continue;
		}
		::close(reader);
		reader = -1;
		std::this_thread::sleep_for(100ms);
	}
	if (reader >= 0) ::close(reader);
}

struct LedJson {
	bool keyboardEnabled;
	bool numLock;
	bool capsLock;
	bool scrollLock;
	bool known;
	std::string updatedAt;
};

} // namespace

Lane::Lane() : state_(std::make_shared<State>()) {}

Lane::~Lane()
{
	keyboard_writer.push({Job::close_lane, state_, {}});
	mouse_writer.push({Job::close_lane, state_, {}});
}

void Lane::keyboard(Report report) { keyboard_writer.push({Job::report, state_, std::move(report)}); }
void Lane::mouse(Report report) { mouse_writer.push({Job::report, state_, std::move(report)}); }
void Lane::media(Report report) { mouse_writer.push({Job::media, state_, std::move(report)}); }

// --- capabilities of the USB profile ------------------------------------------------------------------------------

std::vector<std::function<void(const Capabilities &)>> capability_subscribers;
std::string last_capabilities;  // loop thread

// After a change of the gadget or a reopen: tells the subscribers (every connected page) when the capabilities
// differ from the last ones they got. Any thread.
void capabilities_may_have_changed()
{
	loop::post([] {
		auto c = capabilities();
		auto json = capabilities_json(c);
		if (json == last_capabilities) return;
		last_capabilities = json;
		for (auto &s : capability_subscribers) s(c);
	});
}

void release_all()
{
	keyboard_writer.push({Job::release_all, nullptr, {}});
	mouse_writer.push({Job::release_all, nullptr, {}});
}

std::string release_wait(Functions which, std::chrono::milliseconds timeout)
{
	auto k = std::make_shared<std::promise<bool>>(), m = std::make_shared<std::promise<bool>>();
	auto fk = k->get_future(), fm = m->get_future();
	bool keyboard = which.keyboard, mouse = which.relative || which.absolute;
	if (keyboard) keyboard_writer.push({Job::release_all, nullptr, {}, [k](bool ok) { k->set_value(ok); }, which, false});
	if (mouse) mouse_writer.push({Job::release_all, nullptr, {}, [m](bool ok) { m->set_value(ok); }, which, false});
	auto deadline = std::chrono::steady_clock::now() + timeout;
	std::string error;
	auto result = [&](bool asked, std::future<bool> &f, const char *what) {
		if (!asked) return;
		std::string e;
		if (f.wait_until(deadline) != std::future_status::ready) e = std::string("the release of the ") + what + " is not confirmed: its writer is held and sends it when it resumes";
		else if (!f.get()) e = std::string("the release of the ") + what + " was not written: its writer sends it before the next report";
		if (!e.empty()) error += (error.empty() ? "" : "; ") + e;
	};
	result(keyboard, fk, "keyboard");
	result(mouse, fm, "mouse");
	return error;
}

void open()
{
	keyboard_writer.push({Job::open, nullptr, {}});
	mouse_writer.push({Job::open, nullptr, {}});
	capabilities_may_have_changed();
}

std::function<void()> hold_closed()
{
	auto release = std::make_shared<std::promise<void>>();
	auto released = release->get_future().share();
	auto k = std::make_shared<std::promise<void>>(), m = std::make_shared<std::promise<void>>();
	auto fk = k->get_future(), fm = m->get_future();
	keyboard_writer.push({Job::hold, nullptr, {}, [k, released](bool) {
		k->set_value();
		released.wait();
	}});
	mouse_writer.push({Job::hold, nullptr, {}, [m, released](bool) {
		m->set_value();
		released.wait();
	}});
	fk.wait();
	fm.wait();
	return [release] {
		release->set_value();
		capabilities_may_have_changed();
	};
}

void reset_usb_phy(std::function<void(std::string error)> done)
{
	loop::blocking([done = std::move(done)] {
		// restart_phy unbinds and rebinds the gadget and rewrites the drive's name: not while a mount or a
		// composition change writes the same files.
		std::lock_guard gadget(storage::gadget_mutex());
		auto wait_both = [](Job::Kind kind) {
			std::promise<bool> k, m;
			auto fk = k.get_future(), fm = m.get_future();
			keyboard_writer.push({kind, nullptr, {}, [&k](bool ok) { k.set_value(ok); }});
			mouse_writer.push({kind, nullptr, {}, [&m](bool ok) { m.set_value(ok); }});
			return fk.get() && fm.get();
		};
		wait_both(Job::close_devices);
		auto r = process::run({"sh", "/usr/libexec/nanokvm/usb-gadget", "restart_phy"}, {.timeout = std::chrono::seconds(10)});
		std::string error;
		if (!r.ok()) error = "restart usb phy: " + (r.timed_out ? std::string("timeout") : std::to_string(r.exit_code));
		if (!wait_both(Job::open_retry) && error.empty()) error = "reopen HID devices after usb phy reset";
		loop::post([done, error] { done(error); });
	});
}

std::vector<std::uint8_t> normalize_mouse_report(std::vector<std::uint8_t> report)
{
	if (report.size() == 4 || report.size() == 6) report.push_back(0);
	return report;
}

Functions input_functions()
{
	Disabled d = disabled_functions();
	if (no_gadget()) d = {true, true, true};
	return {!d.keyboard, !d.relative, !d.absolute};
}

bool keyboard_usb_enabled() { return function_linked("hid.GS0"); }

DescriptorInfo describe_report_descriptor(const std::vector<std::uint8_t> &d)
{
	DescriptorInfo info;
	std::uint32_t usage_page = 0, logical_max = 0, usage_max = 0;
	bool usage_max_set = false;
	for (std::size_t i = 0; i < d.size();) {
		std::uint8_t prefix = d[i];
		if (prefix == 0xfe) {  // a long item: skipped
			if (i + 1 >= d.size()) break;
			i += 3 + d[i + 1];
			continue;
		}
		std::size_t size = prefix & 3;
		if (size == 3) size = 4;
		if (i + 1 + size > d.size()) break;
		std::uint32_t value = 0;
		for (std::size_t k = 0; k < size; k++) value |= static_cast<std::uint32_t>(d[i + 1 + k]) << (8 * k);
		switch (prefix & 0xfc) {
		case 0x04: usage_page = value; break;   // Usage Page
		case 0x24: logical_max = value; break;  // Logical Maximum
		case 0x84: info.report_ids = true; break;  // Report ID
		case 0x28:  // Usage Maximum
			usage_max = value;
			usage_max_set = true;
			break;
		case 0x80:  // Input: the keyboard's key array (keyboard page, array) ends at its smaller maximum
			if (usage_page == 0x07 && !(value & 0x02)) {
				std::uint32_t top = usage_max_set ? std::min(logical_max, usage_max) : logical_max;
				info.keyboard_max_usage = static_cast<int>(std::max<std::uint32_t>(top, info.keyboard_max_usage));
			}
			break;
		default: break;
		}
		if ((prefix & 0x0c) == 0x00) usage_max_set = false;  // a main item ends the local items
		i += 1 + size;
	}
	return info;
}

Capabilities capabilities()
{
	Capabilities c;
	if (!gadget_role()) return c;
	if (function_linked("hid.GS0")) {
		c.keyboard = true;
		c.keyboard_protocol = keyboard_protocol();
		if (auto d = read_bytes(function_dir("hid.GS0") + "/report_desc")) {
			auto info = describe_report_descriptor(*d);
			if (info.keyboard_max_usage) c.keyboard_max_usage = info.keyboard_max_usage;
		}
	}
	c.media = function_linked("hid.GS2") && absolute_has_report_ids();
	return c;
}

std::string capabilities_json(const Capabilities &c)
{
	return std::format(R"({{"keyboard":{},"keyboardMaxUsage":{},"mediaKeys":{}}})", c.keyboard, c.keyboard_max_usage, c.media);
}

void on_capabilities(std::function<void(const Capabilities &)> subscriber)
{
	capability_subscribers.push_back(std::move(subscriber));
}

LedStatus led_status()
{
	LedStatus s = leds;
	s.keyboard_enabled = keyboard_usb_enabled();
	if (!s.keyboard_enabled) s.known = false;
	if (s.updated_at.empty()) s.updated_at = "0001-01-01T00:00:00Z";
	return s;
}

std::string led_status_json(const LedStatus &s)
{
	std::string out;
	(void)glz::write_json(LedJson{s.keyboard_enabled, s.num_lock, s.caps_lock, s.scroll_lock, s.known, s.updated_at}, out);
	return out;
}

void on_led_status(std::function<void(const LedStatus &)> subscriber) { led_subscribers.push_back(std::move(subscriber)); }

void start()
{
	if (::pipe2(led_notify, O_CLOEXEC | O_NONBLOCK) != 0) log::error("keyboard LED notifier: {}", std::strerror(errno));
	keyboard_writer.start();
	mouse_writer.start();
	led_thread = std::thread(read_leds);
	open();
}

void stop()
{
	keyboard_writer.stop();
	mouse_writer.stop();
	led_stopping = true;
	notify_led_reader();
	if (led_thread.joinable()) led_thread.join();
}

} // namespace nkos::input::hid
