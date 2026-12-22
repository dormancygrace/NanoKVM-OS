#include "input/ch9329.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace nkos::input::ch9329 {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using hid::Delivery;

constexpr auto poll_interval = 1000ms;     // the chip's state while the wire is idle
constexpr auto idle_before_poll = 100ms;   // no poll right behind a report
constexpr auto first_retry = 200ms, longest_retry = 5000ms;

// The turn this thread holds (a writer takes it before its write; the link's own thread around what it sends).
thread_local const Link *turn_of = nullptr;

speed_t speed_of(int baud)
{
	switch (baud) {
	case 1200: return B1200;
	case 2400: return B2400;
	case 4800: return B4800;
	case 9600: return B9600;
	case 19200: return B19200;
	case 38400: return B38400;
	case 57600: return B57600;
	case 115200: return B115200;
	default: return B0;
	}
}

} // namespace

std::string validate(const Settings &s)
{
	if (s.device.empty()) return "no serial port is selected for the CH9329";
	// 14400 is in the chip's list but not a rate the UART driver's termios offers.
	if (speed_of(s.baud) == B0) return "the CH9329 baud rate must be one of 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200";
	if (s.address == broadcast_address) return "the CH9329 address 255 is the broadcast address, which the chip does not answer";
	if (s.response_timeout_ms < 50 || s.response_timeout_ms > 2000) return "the CH9329 answer timeout must be 50 to 2000 ms";
	if (s.keyboard_max_usage < 0x65 || s.keyboard_max_usage > 0xDD) return "the largest CH9329 key usage must be 0x65 to 0xDD";
	return "";
}

const char *state_name(State state)
{
	switch (state) {
	case State::stopped: return "stopped";
	case State::connecting: return "connecting";
	case State::ready: return "ready";
	case State::recovering: return "recovering";
	default: return "offline";
	}
}

Link::Link(Settings settings, Events events) : settings_(std::move(settings)), events_(std::move(events)) {}

Link::~Link() { stop(); }

std::string Link::start()
{
	std::string error = validate(settings_);
	if (error.empty()) lease_ = system::serial_ports::acquire(settings_.device, owner_name, system::serial_ports::Hold::service, error);
	if (!lease_) {
		// Not started: reports fail, and the status says why.
		std::lock_guard lock(state_mutex_);
		status_.last_error = error;
		return error;
	}
	if (::pipe2(wake_, O_CLOEXEC | O_NONBLOCK) != 0) {
		error = std::string("CH9329: ") + std::strerror(errno);
		lease_.release();
		return error;
	}
	stopping_ = false;
	set_state(State::connecting);
	thread_ = std::thread([this] { run(); });
	return "";
}

void Link::stop()
{
	if (thread_.joinable()) {
		stopping_ = true;
		{
			std::lock_guard lock(state_mutex_);
			state_cv_.notify_all();
		}
		char b = 1;
		(void)!::write(wake_[1], &b, 1);
		thread_.join();
	}
	// A writer inside its turn has seen the wake and is leaving: the port is closed behind it.
	if (lease_) {
		take(service);
		close_port();
		give();
	}
	set_state(State::stopped);
	for (int &fd : wake_) {
		if (fd >= 0) ::close(fd);
		fd = -1;
	}
	lease_.release();
}

// --- the turn -----------------------------------------------------------------------------------------------------

void Link::take(Who who)
{
	std::unique_lock lock(turn_mutex_);
	waiting_[who]++;
	turn_cv_.wait(lock, [&] {
		if (busy_) return false;
		if (who == service) return true;
		if (waiting_[service]) return false;
		// Both writers wait: the one that did not have the last turn goes.
		int other = who == keyboard ? mouse : keyboard;
		return !waiting_[other] || last_ != who;
	});
	waiting_[who]--;
	busy_ = true;
	if (who != service) last_ = who;
	turn_of = this;
}

bool Link::take_if_idle()
{
	std::lock_guard lock(turn_mutex_);
	if (busy_ || waiting_[keyboard] || waiting_[mouse]) return false;
	busy_ = true;
	turn_of = this;
	return true;
}

void Link::give()
{
	{
		std::lock_guard lock(turn_mutex_);
		busy_ = false;
		turn_of = nullptr;
	}
	turn_cv_.notify_all();
}

void Link::lock(bool keyboard_writer) { take(keyboard_writer ? keyboard : mouse); }
void Link::unlock() { give(); }

// --- state --------------------------------------------------------------------------------------------------------

void Link::set_state(State state, const std::string &error)
{
	bool changed;
	{
		std::lock_guard lock(state_mutex_);
		changed = status_.state != state || (!error.empty() && status_.last_error != error);
		status_.state = state;
		if (!error.empty()) status_.last_error = error;
		if (state == State::ready) status_.last_error.clear();
		state_ = state;
		state_cv_.notify_all();
	}
	if (changed && events_.changed) events_.changed();
}

LinkStatus Link::status() const
{
	std::lock_guard lock(state_mutex_);
	return status_;
}

bool Link::wait_ready(std::chrono::milliseconds timeout)
{
	std::unique_lock lock(state_mutex_);
	return state_cv_.wait_for(lock, timeout, [&] { return status_.state == State::ready; });
}

void Link::poll_now()
{
	std::lock_guard lock(state_mutex_);
	poll_asked_ = true;
	state_cv_.notify_all();
}

// A pause of the link's thread: false when the link is stopping.
bool Link::sleep(std::chrono::milliseconds duration)
{
	std::unique_lock lock(state_mutex_);
	state_cv_.wait_for(lock, duration, [&] { return stopping_.load(); });
	return !stopping_;
}

hid::BackendCapabilities Link::capabilities() const
{
	hid::BackendCapabilities c;
	std::lock_guard lock(state_mutex_);
	// What the chip is known to take; before it answered for the first time, what a chip in its factory mode takes.
	bool known = status_.info_known || status_.config_known;
	bool keyboard = !status_.config_known || status_.config.keyboard();
	bool mouse_on = known ? mouse_ : true, media_on = known ? media_ : true;
	c.keyboard = keyboard;
	c.keyboard_max_usage = settings_.keyboard_max_usage;
	c.relative = c.absolute = mouse_on;
	c.buttons = mouse_on ? button_mask : 0;
	c.wheel = mouse_on;
	c.pan = false;
	c.consumer = c.system = media_on;
	c.leds = keyboard;
	return c;
}

// --- the port -----------------------------------------------------------------------------------------------------

bool Link::open_port(std::string &error)
{
	close_port();
	int fd = system::serial_ports::open_exclusive(lease_, error);
	if (fd < 0) return false;
	termios t{};
	if (::tcgetattr(fd, &t) != 0) {
		error = settings_.device + ": " + std::strerror(errno);
		::close(fd);
		return false;
	}
	// Raw, 8 data bits, no parity, one stop bit, no flow control of either kind, modem lines ignored.
	::cfmakeraw(&t);
	t.c_iflag &= ~(IXON | IXOFF | IXANY);
	t.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS | HUPCL);
	t.c_cflag |= CS8 | CLOCAL | CREAD;
	t.c_cc[VMIN] = 0;
	t.c_cc[VTIME] = 0;
	speed_t speed = speed_of(settings_.baud);
	::cfsetispeed(&t, speed);
	::cfsetospeed(&t, speed);
	if (::tcsetattr(fd, TCSANOW, &t) != 0) {
		error = settings_.device + ": " + std::strerror(errno);
		::close(fd);
		return false;
	}
	::tcflush(fd, TCIOFLUSH);
	fd_ = fd;
	parser_.reset();
	return true;
}

void Link::close_port()
{
	if (fd_ >= 0) {
		::ioctl(fd_, TIOCNXCL);
		::close(fd_);
	}
	fd_ = -1;
	parser_.reset();
}

// What waits in the port before a command goes out is nobody's answer: no command is outstanding.
void Link::drain_input()
{
	std::uint8_t buf[128];
	for (;;) {
		ssize_t n = ::read(fd_, buf, sizeof buf);
		if (n > 0) {
			std::lock_guard lock(state_mutex_);
			status_.stray_frames++;
			continue;
		}
		if (n < 0 && errno == EINTR) continue;
		break;
	}
	parser_.reset();
}

// The answer did not come: the command may or may not have been carried out, and its answer may still arrive.
void Link::lost_answer()
{
	quiet_until_ = Clock::now() + std::chrono::milliseconds(settings_.response_timeout_ms);
	if (events_.leds) events_.leds(false, {});
	set_state(State::recovering, "the CH9329 did not answer in time");
}

void Link::port_lost(const std::string &error)
{
	close_port();
	if (events_.leds) events_.leds(false, {});
	{
		std::lock_guard lock(state_mutex_);
		status_.info_known = false;
	}
	set_state(State::offline, error);
}

// One command and its answer, inside a turn with the port open.
Delivery Link::transact(std::uint8_t command, std::span<const std::uint8_t> data, Frame &reply, std::string &error)
{
	std::array<std::uint8_t, max_frame> frame;
	std::size_t size = build(settings_.address, command, data, frame);
	if (!size) {
		error = "the CH9329 command cannot be sent";
		return Delivery::unsupported;
	}
	if (fd_ < 0) {
		error = "the CH9329 port is not open";
		return Delivery::not_sent;
	}
	drain_input();
	auto started = Clock::now();
	// The frame's time on the wire, and as much again in hand, to get it out.
	auto write_deadline = started + std::chrono::microseconds(2 * wire_microseconds(size, settings_.baud)) + 100ms;
	std::size_t sent = 0;
	auto wait = [&](short events, Clock::time_point deadline, std::string &why) {
		// 1: ready; 0: the deadline passed; -1: the link is stopping or the port is gone.
		for (;;) {
			auto now = Clock::now();
			if (now >= deadline) return 0;
			auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count() + 1;
			pollfd fds[2] = {{fd_, events, 0}, {wake_[0], POLLIN, 0}};
			int n = ::poll(fds, 2, static_cast<int>(ms));
			if (n < 0) {
				if (errno == EINTR) continue;
				why = std::strerror(errno);
				return -1;
			}
			if (stopping_ || (fds[1].revents & POLLIN)) {
				why = "the CH9329 link is stopping";
				return -1;
			}
			if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
				// A hangup with bytes still to read is read out first.
				if (!(fds[0].revents & POLLIN) || (events & POLLOUT)) {
					why = "the serial port was disconnected";
					return -2;
				}
			}
			if (fds[0].revents & events) return 1;
		}
	};
	while (sent < size) {
		ssize_t n = ::write(fd_, frame.data() + sent, size - sent);
		if (n > 0) {
			sent += static_cast<std::size_t>(n);
			continue;
		}
		std::string why;
		int r = -3;
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) r = wait(POLLOUT, write_deadline, why);
		else if (n < 0 && errno == EINTR) continue;
		else why = n == 0 ? "nothing was written" : std::strerror(errno);
		if (r == 1) continue;
		if (r == 0) why = "the serial port did not take the command in time";
		error = settings_.device + ": " + why;
		bool stopping = r == -1 && stopping_;
		if (sent == 0) {
			// Nothing left the server.
			if (!stopping) port_lost(error);
			return Delivery::not_sent;
		}
		// Part of a frame is no command: the chip drops it (or answers an error that is not ours to take).
		if (!stopping) {
			if (r == 0) lost_answer();
			else port_lost(error);
		}
		return Delivery::not_sent;
	}
	last_io_ = Clock::now();
	auto deadline = last_io_ + std::chrono::milliseconds(settings_.response_timeout_ms);
	std::uint8_t buf[96];
	for (;;) {
		ssize_t n = ::read(fd_, buf, sizeof buf);
		if (n > 0) {
			std::span<const std::uint8_t> rest(buf, static_cast<std::size_t>(n));
			while (!rest.empty()) {
				std::size_t used = 0;
				if (!parser_.feed(rest, used, reply)) break;
				rest = rest.subspan(used);
				std::uint8_t status = 0;
				Match m = address_matches(settings_.address, reply.address) ? match(reply, command, status) : Match::other;
				if (m == Match::other) {
					// Not this command's answer: the chip's own frames (custom HID data), another chip's.
					std::lock_guard lock(state_mutex_);
					status_.stray_frames++;
					continue;
				}
				last_io_ = Clock::now();
				std::lock_guard lock(state_mutex_);
				status_.last_round_trip_us = static_cast<std::uint32_t>(
				    std::chrono::duration_cast<std::chrono::microseconds>(last_io_ - started).count());
				if (m == Match::ok) return Delivery::acknowledged;
				error = std::string("the CH9329 refused the command: ") + status_text(status);
				return Delivery::rejected;
			}
			continue;
		}
		std::string why;
		int r;
		if (n == 0) {
			// VMIN 0: nothing to read. (A pty whose other end is gone reads as an error instead.)
			r = wait(POLLIN, deadline, why);
		} else if (errno == EINTR) {
			continue;
		} else if (errno == EAGAIN || errno == EWOULDBLOCK) {
			r = wait(POLLIN, deadline, why);
		} else {
			why = std::strerror(errno);
			r = -2;
		}
		if (r == 1) continue;
		if (r == 0) {
			error = "the CH9329 did not answer within " + std::to_string(settings_.response_timeout_ms) + " ms";
			lost_answer();
			return Delivery::uncertain;
		}
		error = settings_.device + ": " + why;
		if (!stopping_) port_lost(error);
		// The command went out whole: what became of it is not known.
		return Delivery::uncertain;
	}
}

// --- reports ------------------------------------------------------------------------------------------------------

Delivery Link::write(hid::Stream stream, std::span<const std::uint8_t> report, std::string &error)
{
	auto count = [&](Delivery d) {
		std::lock_guard lock(state_mutex_);
		switch (d) {
		case Delivery::acknowledged: status_.acknowledged++; break;
		case Delivery::rejected: status_.rejected++; break;
		case Delivery::uncertain: status_.uncertain++; break;
		case Delivery::not_sent: status_.not_sent++; break;
		default: break;
		}
		return d;
	};
	if (turn_of != this) {
		error = "CH9329: a report outside a turn";
		return count(Delivery::not_sent);
	}
	State state = state_;
	if (state != State::ready) {
		std::lock_guard lock(state_mutex_);
		status_.not_sent++;
		error = "the CH9329 on " + settings_.device + " is " +
		        (state == State::recovering ? "recovering after a lost answer" : "not connected") +
		        (status_.last_error.empty() ? "" : " (" + status_.last_error + ")");
		return Delivery::not_sent;
	}
	auto caps = capabilities();
	std::array<Payload, 2> payloads;
	int payload_count = 1;
	std::uint8_t command = 0;
	Convert converted = Convert::invalid;
	std::string why;
	switch (stream) {
	case hid::Stream::keyboard:
		command = send_keyboard;
		converted = caps.keyboard ? keyboard_payload(report, settings_.keyboard_max_usage, payloads[0], why) : Convert::unsupported;
		if (!caps.keyboard) why = "the CH9329 is in a mode without a keyboard";
		break;
	case hid::Stream::relative:
		command = send_relative;
		converted = caps.relative ? relative_payloads(report, payloads, payload_count, why) : Convert::unsupported;
		if (!caps.relative) why = "the CH9329 is in a mode without a mouse";
		break;
	case hid::Stream::absolute:
		command = send_absolute;
		converted = caps.absolute ? absolute_payload(report, payloads[0], why) : Convert::unsupported;
		if (!caps.absolute) why = "the CH9329 is in a mode without a mouse";
		break;
	case hid::Stream::consumer:
		command = send_media;
		if (!caps.consumer) why = "the CH9329 is in a mode without media keys";
		else if (report.size() != 2) why = "a media key report is a usage";
		converted = !caps.consumer ? Convert::unsupported
		            : report.size() != 2 ? Convert::invalid
		            : consumer_payload(static_cast<std::uint16_t>(report[0] | report[1] << 8), payloads[0], why);
		break;
	case hid::Stream::system:
		command = send_media;
		if (!caps.system) why = "the CH9329 is in a mode without system keys";
		else if (report.size() != 1) why = "a system key report is one byte";
		converted = !caps.system ? Convert::unsupported
		            : report.size() != 1 ? Convert::invalid
		            : system_payload(report[0], payloads[0], why);
		break;
	}
	if (converted != Convert::ok) {
		error = why;
		return Delivery::unsupported;
	}
	Frame reply;
	for (int i = 0; i < payload_count; i++) {
		Delivery d = transact(command, payloads[i].bytes(), reply, error);
		if (d != Delivery::acknowledged) {
			// The first half of a split movement was carried out: the report as a whole is neither sent nor not.
			if (i > 0 && hid::nothing_sent(d)) d = Delivery::uncertain;
			return count(d);
		}
	}
	if (stream == hid::Stream::absolute) {
		absolute_known_ = true;
		absolute_x_ = static_cast<std::uint16_t>(payloads[0].data[2] | payloads[0].data[3] << 8);
		absolute_y_ = static_cast<std::uint16_t>(payloads[0].data[4] | payloads[0].data[5] << 8);
	}
	return count(Delivery::acknowledged);
}

// --- the link's thread --------------------------------------------------------------------------------------------

// The line is clean when a GET_INFO sent after everything else was discarded is answered: the chip answers in
// order, so whatever late answer was still on its way has come before this one.
bool Link::resync(std::string &error)
{
	Frame reply;
	for (int attempt = 0; attempt < 2; attempt++) {
		if (fd_ < 0 || stopping_) return false;
		// transact() marks the link recovering or offline when it fails; this is that recovery.
		Delivery d = transact(get_info, {}, reply, error);
		if (fd_ < 0) return false;
		Info info;
		if (d == Delivery::acknowledged && parse_info(reply, info)) {
			apply_info(info);
			return true;
		}
		if (d == Delivery::acknowledged) error = "the CH9329 answered GET_INFO with an unexpected frame";
		// The answer's time again before the next try, so its own late answer is not taken for the retry's.
		auto until = Clock::now() + std::chrono::milliseconds(settings_.response_timeout_ms);
		while (!stopping_ && Clock::now() < until) {
			pollfd p{wake_[0], POLLIN, 0};
			::poll(&p, 1, 20);
		}
	}
	return false;
}

void Link::apply_info(const Info &info)
{
	bool was_known, was_connected, reset = false;
	{
		std::lock_guard lock(state_mutex_);
		was_known = status_.info_known;
		was_connected = status_.info.usb_connected;
		status_.info = info;
		status_.info_known = true;
		status_.info_samples++;
	}
	if (events_.leds) events_.leds(info.usb_connected, info);
	// The computer came or went: what it holds is not what was sent before.
	if (was_known && was_connected != info.usb_connected) reset = true;
	if (reset && events_.reset) events_.reset();
	if ((!was_known || reset) && events_.changed) events_.changed();
}

// Everything up, on a chip that is known to listen. The mouse and the media keys of a chip whose mode has none are
// refused by it: that is how the mode is learnt when the configuration could not be read.
bool Link::neutral(std::string &error)
{
	Frame reply;
	bool config_known, has_mouse, has_media;
	{
		std::lock_guard lock(state_mutex_);
		config_known = status_.config_known;
		has_mouse = !config_known || status_.config.mouse();
		has_media = !config_known || status_.config.media();
	}
	const std::uint8_t keys[8] = {};
	if (transact(send_keyboard, keys, reply, error) != Delivery::acknowledged) return false;
	auto optional = [&](bool &has, std::span<const std::uint8_t> data, std::uint8_t command) {
		if (!has) return true;
		Delivery d = transact(command, data, reply, error);
		if (d == Delivery::acknowledged) return true;
		if (d != Delivery::rejected) return false;
		has = false;  // the chip does not have it in this mode
		error.clear();
		return true;
	};
	const std::uint8_t relative[5] = {0x01, 0, 0, 0, 0};
	if (!optional(has_mouse, relative, send_relative)) return false;
	// The buttons up where the pointer was last put; the corner when nothing is known of it.
	const std::uint8_t absolute[7] = {0x02, 0, static_cast<std::uint8_t>(absolute_x_), static_cast<std::uint8_t>(absolute_x_ >> 8),
	                                  static_cast<std::uint8_t>(absolute_y_), static_cast<std::uint8_t>(absolute_y_ >> 8), 0};
	if (!optional(has_mouse, absolute, send_absolute)) return false;
	const std::uint8_t consumer[4] = {0x02, 0, 0, 0}, acpi[2] = {0x01, 0};
	if (!optional(has_media, consumer, send_media)) return false;
	if (!optional(has_media, acpi, send_media)) return false;
	std::lock_guard lock(state_mutex_);
	mouse_ = has_mouse;
	media_ = has_media;
	return true;
}

bool Link::connect(std::string &error)
{
	if (!open_port(error)) return false;
	if (!resync(error)) return false;
	// The chip's mode, read only. A chip that answers this oddly (some answer with more bytes than they announce)
	// is used as it shows itself to be; the line is cleared again behind such an answer.
	Frame reply;
	std::string config_error;
	Config config;
	Delivery d = transact(get_config, {}, reply, config_error);
	bool known = d == Delivery::acknowledged && parse_config(reply, config);
	{
		std::lock_guard lock(state_mutex_);
		status_.config_known = known;
		if (known) status_.config = config;
	}
	if (!known) {
		if (fd_ < 0) return error = config_error, false;
		log::warn("CH9329 on {}: the configuration could not be read ({}); assuming keyboard and mouse", settings_.device,
		          config_error.empty() ? "unexpected answer" : config_error);
		auto until = Clock::now() + std::chrono::milliseconds(settings_.response_timeout_ms);
		while (!stopping_ && Clock::now() < until) {
			pollfd p{wake_[0], POLLIN, 0};
			::poll(&p, 1, 20);
		}
		if (!resync(error)) return false;
	} else if (!config.protocol_mode()) {
		error = "the CH9329 is not in its protocol mode (serial mode " + std::to_string(config.serial_mode & 3) + ")";
		return false;
	} else if (!config.keyboard()) {
		error = "the CH9329 is in its custom HID mode: it has no keyboard or mouse";
		return false;
	}
	if (!neutral(error)) return false;
	return true;
}

void Link::poll_info()
{
	Frame reply;
	std::string error;
	Delivery d = transact(get_info, {}, reply, error);
	Info info;
	if (d == Delivery::acknowledged && parse_info(reply, info)) {
		bool was;
		{
			std::lock_guard lock(state_mutex_);
			was = status_.info.usb_connected;
		}
		// The computer is there again: all up before its input goes on.
		if (!was && info.usb_connected) {
			std::string e;
			if (!neutral(e) && fd_ >= 0 && state_ == State::ready) lost_answer();
		}
		apply_info(info);
	} else if (d == Delivery::acknowledged || d == Delivery::rejected) {
		// An answer, but not a usable one: the line is cleared before anything else is believed.
		lost_answer();
	}
}

void Link::run()
{
	auto retry = 0ms;
	auto next_poll = Clock::now() + poll_interval;
	bool logged_offline = false;
	while (!stopping_) {
		State state = state_;
		if (state == State::connecting || state == State::offline) {
			if (retry > 0ms && !sleep(retry)) break;
			take(service);
			std::string error;
			bool ok = connect(error);
			if (ok) {
				{
					std::lock_guard lock(state_mutex_);
					status_.reconnects++;
				}
				// Before reports are taken: what was queued for the chip's previous life is stale.
				if (events_.reset) events_.reset();
				set_state(State::ready);
				LinkStatus s = status();
				log::info("CH9329 on {} is ready: chip {}, computer {}", settings_.device, version_text(s.info.version),
				          s.info.usb_connected ? "connected" : "not connected");
				retry = 0ms;
				logged_offline = false;
				next_poll = Clock::now() + poll_interval;
			} else {
				close_port();
				if (error.empty()) error = "the CH9329 did not answer";
				if (!stopping_) {
					if (!logged_offline) log::warn("CH9329 on {}: {}", settings_.device, error);
					logged_offline = true;
					set_state(State::offline, error);
				}
				retry = retry == 0ms ? first_retry : std::min(retry * 2, std::chrono::milliseconds(longest_retry));
			}
			give();
			continue;
		}
		if (state == State::recovering) {
			// The lost answer's time, without the wire: reports are refused meanwhile.
			auto now = Clock::now();
			if (now < quiet_until_ && !sleep(std::chrono::duration_cast<std::chrono::milliseconds>(quiet_until_ - now) + 1ms)) break;
			take(service);
			std::string error;
			if (state_ == State::recovering) {
				if (resync(error)) {
					set_state(State::ready);
				} else if (fd_ >= 0 && !stopping_) {
					// The chip is silent: from the start, port and all.
					port_lost(error.empty() ? "the CH9329 does not answer" : error);
					retry = first_retry;
				}
			}
			give();
			continue;
		}
		// Ready: the chip's state while nothing else uses the wire.
		{
			std::unique_lock lock(state_mutex_);
			state_cv_.wait_until(lock, next_poll, [&] { return stopping_ || status_.state != State::ready || poll_asked_; });
			if (stopping_) break;
			if (status_.state != State::ready) continue;
			if (!poll_asked_ && Clock::now() < next_poll) continue;
			poll_asked_ = false;
		}
		if (!take_if_idle()) {
			next_poll = Clock::now() + idle_before_poll;
			continue;
		}
		if (state_ == State::ready && Clock::now() - last_io_ >= idle_before_poll) {
			poll_info();
			next_poll = Clock::now() + poll_interval;
		} else {
			next_poll = Clock::now() + idle_before_poll;
		}
		give();
	}
}

} // namespace nkos::input::ch9329
