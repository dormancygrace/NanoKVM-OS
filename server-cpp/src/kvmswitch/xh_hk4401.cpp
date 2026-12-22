#include "kvmswitch/xh_hk4401.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace nkos::kvmswitch::xh_hk4401 {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto first_retry = 500ms, longest_retry = 5000ms;
// A switch that reports every second or two and has said nothing for this long is not there (or not this variant).
constexpr auto silence = 6000ms;
// A variant that reports only its buttons may still answer a command on some units: this long is waited for that.
constexpr auto courtesy_wait = 400ms;

speed_t speed_of(int baud)
{
	switch (baud) {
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
	if (s.device.empty()) return "no serial port is selected for the XH-HK4401";
	if (!valid_variant(s.variant)) return "the XH-HK4401 protocol variant is 1, 2 or 3";
	if (speed_of(s.baud) == B0) return "the XH-HK4401 baud rate must be one of 9600, 19200, 38400, 57600, 115200";
	if (!valid_channels(s.channels)) return "the KVM switch has 2, 4 or 8 channels";
	if (s.confirm_timeout_ms < 200 || s.confirm_timeout_ms > 15000) return "the XH-HK4401 confirmation timeout must be 200 to 15000 ms";
	return "";
}

const char *link_name(Link link)
{
	switch (link) {
	case Link::stopped: return "stopped";
	case Link::offline: return "offline";
	case Link::silent: return "silent";
	default: return "online";
	}
}

Device::Device(Settings settings, Events events) : settings_(std::move(settings)), events_(std::move(events)) {}

Device::~Device() { stop(); }

std::string Device::start()
{
	std::string error = validate(settings_);
	if (error.empty()) lease_ = system::serial_ports::acquire(settings_.device, owner_name, system::serial_ports::Hold::service, error);
	if (!lease_) {
		std::lock_guard lock(mutex_);
		status_.last_error = error;
		return error;
	}
	if (::pipe2(wake_, O_CLOEXEC | O_NONBLOCK) != 0) {
		error = std::string("XH-HK4401: ") + std::strerror(errno);
		lease_.release();
		return error;
	}
	stopping_ = false;
	set_link(Link::offline);
	thread_ = std::thread([this] { run(); });
	return "";
}

void Device::stop()
{
	if (thread_.joinable()) {
		stopping_ = true;
		char b = 1;
		(void)!::write(wake_[1], &b, 1);
		cv_.notify_all();
		thread_.join();
	}
	{
		std::lock_guard lock(mutex_);
		close_port();
		status_.link = Link::stopped;
		status_.confirmed = false;
	}
	for (int &fd : wake_) {
		if (fd >= 0) ::close(fd);
		fd = -1;
	}
	lease_.release();
}

Status Device::status() const
{
	std::lock_guard lock(mutex_);
	return status_;
}

void Device::set_link(Link link, const std::string &error)
{
	bool changed;
	{
		std::lock_guard lock(mutex_);
		changed = status_.link != link || (!error.empty() && status_.last_error != error);
		status_.link = link;
		if (!error.empty()) status_.last_error = error;
		if (link == Link::online) status_.last_error.clear();
		// A switch that cannot be heard confirms nothing.
		if (link != Link::online) status_.confirmed = false;
		if (link == Link::offline) status_.channel = 0;
	}
	cv_.notify_all();
	if (changed && events_.status) events_.status();
}

// Under mutex_ or before the thread runs.
void Device::close_port()
{
	if (fd_ >= 0) {
		::ioctl(fd_, TIOCNXCL);
		::close(fd_);
	}
	fd_ = -1;
}

bool Device::open_port(std::string &error)
{
	int fd = system::serial_ports::open_exclusive(lease_, error);
	if (fd < 0) return false;
	termios t{};
	if (::tcgetattr(fd, &t) != 0) {
		error = settings_.device + ": " + std::strerror(errno);
		::close(fd);
		return false;
	}
	::cfmakeraw(&t);
	t.c_iflag &= ~(IXON | IXOFF | IXANY);
	t.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS | HUPCL);
	t.c_cflag |= CS8 | CLOCAL | CREAD;
	t.c_cc[VMIN] = 0;
	t.c_cc[VTIME] = 0;
	::cfsetispeed(&t, speed_of(settings_.baud));
	::cfsetospeed(&t, speed_of(settings_.baud));
	if (::tcsetattr(fd, TCSANOW, &t) != 0) {
		error = settings_.device + ": " + std::strerror(errno);
		::close(fd);
		return false;
	}
	::tcflush(fd, TCIOFLUSH);
	std::lock_guard lock(mutex_);
	fd_ = fd;
	return true;
}

// The switch said which channel is active.
void Device::report(int channel)
{
	bool by_switch = false, initial = false, changed = false, waited = false;
	{
		std::lock_guard lock(mutex_);
		status_.reports++;
		last_report_ = Clock::now();
		int before = status_.channel;
		bool was_confirmed = status_.confirmed;
		status_.channel = channel;
		if (status_.link != Link::online) {
			status_.link = Link::online;
			status_.last_error.clear();
			changed = true;
		}
		waited = awaited_ != 0;
		if (awaited_) {
			// A command is waiting: its channel confirms it; another channel is the switch still on its way (or
			// refusing), which the waiting command's timeout decides.
			if (channel == awaited_) {
				status_.confirmed = true;
				status_.requested = 0;
				changed = true;
			}
		} else if (status_.requested && channel == status_.requested) {
			// The confirmation of a command that had given up waiting.
			status_.confirmed = true;
			status_.requested = 0;
			changed = true;
		} else if (status_.requested) {
			// Asked for one channel, on another: what was asked did not happen (or was undone at the switch).
			status_.requested = 0;
			status_.confirmed = true;
			by_switch = channel != before;
			changed = true;
		} else {
			status_.confirmed = true;
			initial = initial_;
			by_switch = initial_ || channel != before;
			changed = changed || by_switch || !was_confirmed;
		}
		initial_ = false;
	}
	cv_.notify_all();
	if (by_switch && events_.changed_by_switch) events_.changed_by_switch(channel, initial);
	if (!waited && events_.report) events_.report(channel);
	if (changed && events_.status) events_.status();
}

Result Device::select(int channel, std::string &error)
{
	std::lock_guard one(select_mutex_);
	std::array<std::uint8_t, 16> command;
	Variant variant = static_cast<Variant>(settings_.variant);
	std::size_t size = build_select(variant, channel, command, settings_.channels);
	if (!size) {
		error = "the KVM switch has channels 1 to " + std::to_string(settings_.channels);
		return Result::not_sent;
	}
	std::unique_lock lock(mutex_);
	if (fd_ < 0) {
		error = "the XH-HK4401 on " + settings_.device + " is not connected" + (status_.last_error.empty() ? "" : " (" + status_.last_error + ")");
		return Result::not_sent;
	}
	// From here the channel is not known until the switch says so.
	status_.requested = channel;
	status_.confirmed = false;
	awaited_ = channel;
	awaited_since_ = status_.reports;
	// Sixteen bytes at most into an idle port: written at once or not at all worth waiting for.
	std::size_t sent = 0;
	auto write_deadline = Clock::now() + 500ms;
	while (sent < size) {
		ssize_t n = ::write(fd_, command.data() + sent, size - sent);
		if (n > 0) {
			sent += static_cast<std::size_t>(n);
			continue;
		}
		if (n < 0 && errno == EINTR) continue;
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) && Clock::now() < write_deadline) {
			lock.unlock();
			pollfd p{fd_, POLLOUT, 0};
			::poll(&p, 1, 20);
			lock.lock();
			if (fd_ < 0) break;
			continue;
		}
		break;
	}
	if (sent < size) {
		error = settings_.device + ": the command could not be written";
		awaited_ = 0;
		// Part of a command is none; but what the switch made of it is not known either.
		if (sent == 0) status_.requested = 0;
		lock.unlock();
		if (events_.status) events_.status();
		return Result::not_sent;
	}
	bool periodic = reports_periodically(variant);
	auto wait = periodic ? std::chrono::milliseconds(settings_.confirm_timeout_ms) : std::min(std::chrono::milliseconds(settings_.confirm_timeout_ms), std::chrono::milliseconds(courtesy_wait));
	bool confirmed = cv_.wait_for(lock, wait, [&] { return stopping_ || (status_.confirmed && status_.channel == channel && status_.reports > awaited_since_); });
	confirmed = confirmed && status_.confirmed && status_.channel == channel;
	awaited_ = 0;
	lock.unlock();
	if (events_.status) events_.status();
	if (confirmed) return Result::confirmed;
	if (!periodic) {
		error = "this XH-HK4401 protocol variant does not confirm a change of channel";
		return Result::unconfirmed;
	}
	error = "the XH-HK4401 did not report channel " + std::to_string(channel) + " within " + std::to_string(settings_.confirm_timeout_ms) + " ms";
	return Result::no_report;
}

void Device::run()
{
	auto retry = 0ms;
	bool logged = false;
	Parser parser;
	parser.channels = settings_.channels;
	while (!stopping_) {
		bool open;
		{
			std::lock_guard lock(mutex_);
			open = fd_ >= 0;
		}
		if (!open) {
			if (retry > 0ms) {
				pollfd p{wake_[0], POLLIN, 0};
				::poll(&p, 1, static_cast<int>(retry.count()));
				if (stopping_) break;
			}
			std::string error;
			if (!open_port(error)) {
				if (!logged) log::warn("XH-HK4401 on {}: {}", settings_.device, error);
				logged = true;
				set_link(Link::offline, error);
				retry = retry == 0ms ? first_retry : std::min(retry * 2, std::chrono::milliseconds(longest_retry));
				continue;
			}
			retry = 0ms;
			logged = false;
			parser.reset();
			{
				std::lock_guard lock(mutex_);
				initial_ = true;
				last_report_ = Clock::now();
			}
			set_link(Link::silent);
			log::info("XH-HK4401 on {}: port open, protocol variant {}", settings_.device, settings_.variant);
		}
		int fd;
		{
			std::lock_guard lock(mutex_);
			fd = fd_;
		}
		pollfd fds[2] = {{fd, POLLIN, 0}, {wake_[0], POLLIN, 0}};
		int n = ::poll(fds, 2, 1000);
		if (stopping_) break;
		if (n < 0 && errno != EINTR) continue;
		bool lost = false;
		std::string why;
		bool hangup = n > 0 && (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL));
		if (n > 0 && (fds[0].revents & POLLIN)) {
			std::uint8_t buf[64];
			bool any = false;
			for (;;) {
				ssize_t got = ::read(fd, buf, sizeof buf);
				if (got > 0) {
					any = true;
					// Every report in the bytes, in order: a change and its heartbeat may come in one read.
					for (ssize_t i = 0; i < got; i++)
						if (int channel = parser.feed({buf + i, 1})) report(channel);
					continue;
				}
				if (got < 0 && errno == EINTR) continue;
				if (got < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
					lost = true;
					why = std::strerror(errno);
				}
				break;
			}
			// A hangup with nothing left to read (a pty whose other end is gone reads as nothing, with VMIN 0).
			if (hangup && !any && !lost) {
				lost = true;
				why = "the serial port was disconnected";
			}
		} else if (hangup) {
			lost = true;
			why = "the serial port was disconnected";
		}
		if (lost) {
			{
				std::lock_guard lock(mutex_);
				close_port();
			}
			log::warn("XH-HK4401 on {}: {}", settings_.device, why);
			set_link(Link::offline, settings_.device + ": " + why);
			retry = first_retry;
			continue;
		}
		// A switch that should report and has stopped.
		if (reports_periodically(static_cast<Variant>(settings_.variant))) {
			bool quiet;
			{
				std::lock_guard lock(mutex_);
				quiet = status_.link == Link::online && Clock::now() - last_report_ > silence;
			}
			if (quiet) set_link(Link::silent, "the XH-HK4401 has stopped reporting its channel");
		}
	}
}

} // namespace nkos::kvmswitch::xh_hk4401
