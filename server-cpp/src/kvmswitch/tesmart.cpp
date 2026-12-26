#include "kvmswitch/tesmart.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

namespace nkos::kvmswitch::tesmart {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr std::uint8_t select_port = 0x01, ask_port = 0x10, port_is = 0x11;
// It is taken for gone after this many questions without an answer.
constexpr int misses_allowed = 2;

struct Socket {
	int fd = -1;
	~Socket()
	{
		if (fd >= 0) ::close(fd);
	}
};

} // namespace

std::string validate(const Settings &s)
{
	in_addr address{};
	if (::inet_pton(AF_INET, s.address.c_str(), &address) != 1 || address.s_addr == INADDR_ANY || address.s_addr == INADDR_BROADCAST ||
	    IN_MULTICAST(ntohl(address.s_addr)))
		return "the KVM switch's address is an IPv4 address, such as 192.168.1.10";
	if (s.port < 1 || s.port > 65535) return "the KVM switch's TCP port is 1 to 65535";
	return "";
}

int parse_answer(std::span<const std::uint8_t> r)
{
	int port = 0;
	for (std::size_t i = 0; i + 6 <= r.size(); i++)
		if (r[i] == 0xAA && r[i + 1] == 0xBB && r[i + 2] == 0x03 && r[i + 3] == port_is && r[i + 5] == 0xEE) port = r[i + 4] + 1;
	return port;
}

Device::Device(Settings settings, int channels, Events events) : settings_(std::move(settings)), channels_(channels), events_(std::move(events)) {}

Device::~Device() { stop(); }

std::string Device::start()
{
	if (auto e = validate(settings_); !e.empty()) return e;
	wake_ = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
	if (wake_ < 0) return std::string("TESmart: ") + std::strerror(errno);
	stopping_ = false;
	{
		std::lock_guard lock(mutex_);
		status_ = {};
		status_.link = Link::offline;
	}
	thread_ = std::thread([this] { run(); });
	return "";
}

void Device::stop()
{
	if (!thread_.joinable()) return;
	{
		std::lock_guard lock(mutex_);
		stopping_ = true;
	}
	std::uint64_t one = 1;
	(void)!::write(wake_, &one, sizeof one);
	cv_.notify_all();
	thread_.join();
	// A select() that is still out uses the wake too.
	std::lock_guard exchanged(exchange_mutex_);
	::close(wake_);
	wake_ = -1;
	std::lock_guard lock(mutex_);
	status_.link = Link::stopped;
	status_.confirmed = false;
}

Status Device::status() const
{
	std::lock_guard lock(mutex_);
	return status_;
}

// The events of fd, 0 at the deadline or when the switch is being stopped.
int Device::wait(int fd, short events, Clock::time_point deadline)
{
	for (;;) {
		auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count();
		if (left <= 0 || stopping_) return 0;
		pollfd fds[2] = {{fd, events, 0}, {wake_, POLLIN, 0}};
		int n = ::poll(fds, 2, static_cast<int>(left));
		if (n < 0 && errno != EINTR) return 0;
		if (stopping_) return 0;
		if (n > 0 && fds[0].revents) return fds[0].revents;
	}
}

Device::Sent Device::exchange(std::uint8_t command, std::uint8_t argument, int *answer, std::string &error)
{
	std::string where = settings_.address + ":" + std::to_string(settings_.port);
	auto deadline = Clock::now() + exchange_timeout;
	auto failed = [&](const std::string &why) { error = "the KVM switch at " + where + " " + why; };
	Socket s{::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0)};
	sockaddr_in to{};
	to.sin_family = AF_INET;
	to.sin_port = htons(static_cast<std::uint16_t>(settings_.port));
	::inet_pton(AF_INET, settings_.address.c_str(), &to.sin_addr);
	if (s.fd < 0) {
		failed(std::strerror(errno));
		return Sent::nothing;
	}
	if (::connect(s.fd, reinterpret_cast<sockaddr *>(&to), sizeof to) != 0) {
		int e = errno;
		if (e == EINPROGRESS) {
			e = ETIMEDOUT;
			if (wait(s.fd, POLLOUT, deadline)) {
				socklen_t size = sizeof e;
				::getsockopt(s.fd, SOL_SOCKET, SO_ERROR, &e, &size);
			}
		}
		if (e) {
			failed(std::string("cannot be reached: ") + std::strerror(e));
			return Sent::nothing;
		}
	}
	const std::array<std::uint8_t, 6> frame{0xAA, 0xBB, 0x03, command, argument, 0xEE};
	// Six bytes into a new connection: they fit or it is gone.
	if (::send(s.fd, frame.data(), frame.size(), MSG_NOSIGNAL) != static_cast<ssize_t>(frame.size())) {
		failed(std::string("did not take the command: ") + std::strerror(errno));
		return Sent::nothing;
	}
	// An answer to a command is waited for a moment and not used (sources disagree on what it counts from); the
	// connection then closes with nothing left unread.
	std::array<std::uint8_t, 96> in;
	std::size_t got = 0;
	if (!answer) deadline = std::min(deadline, Clock::now() + 300ms);
	while (got < in.size()) {
		if (!wait(s.fd, POLLIN, deadline)) break;
		ssize_t n = ::recv(s.fd, in.data() + got, in.size() - got, 0);
		if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
		if (n <= 0) break;
		got += static_cast<std::size_t>(n);
		if (!answer && got >= frame.size()) break;
		if (answer && (*answer = parse_answer({in.data(), got}))) return Sent::answered;
	}
	if (answer) failed("did not say which channel is active");
	return Sent::unanswered;
}

// It said which channel is active, and no command waits for that.
void Device::heard(int channel)
{
	bool changed;
	{
		std::lock_guard lock(mutex_);
		Status before = status_;
		status_.reports++;
		if (channel > channels_) {
			// Its own buttons chose a port this setting does not have: no computer of ours is connected.
			status_.link = Link::silent;
			status_.confirmed = false;
			status_.channel = 0;
			status_.last_error = "the KVM switch is on channel " + std::to_string(channel) + ", and the setting has " + std::to_string(channels_);
		} else {
			status_.link = Link::online;
			status_.confirmed = true;
			status_.channel = channel;
			status_.requested = 0;
			status_.last_error.clear();
		}
		changed = before.link != status_.link || before.channel != status_.channel || before.confirmed != status_.confirmed;
	}
	if (events_.report) events_.report(channel <= channels_ ? channel : 0);
	if (changed && events_.status) events_.status();
}

void Device::lost(const std::string &error)
{
	bool changed;
	{
		std::lock_guard lock(mutex_);
		changed = status_.link != Link::offline || status_.last_error != error;
		if (status_.link != Link::offline || status_.last_error.empty()) log::warn("KVM switch: {}", error);
		status_.link = Link::offline;
		status_.confirmed = false;
		status_.channel = 0;
		status_.last_error = error;
	}
	if (changed && events_.status) events_.status();
}

void Device::run()
{
	int misses = misses_allowed;  // the first question decides
	while (!stopping_) {
		{
			std::string error;
			int channel = 0;
			// Held until the answer is noted: it is older than a command that waits for this.
			std::lock_guard one(exchange_mutex_);
			if (stopping_) break;
			auto sent = exchange(ask_port, 0, &channel, error);
			if (stopping_) break;
			if (sent == Sent::answered) {
				misses = 0;
				heard(channel);
			} else if (++misses >= misses_allowed) {
				lost(error);
			}
		}
		std::unique_lock lock(mutex_);
		cv_.wait_for(lock, poll_interval, [this] { return stopping_.load(); });
	}
}

Result Device::select(int channel, std::string &error)
{
	if (channel < 1 || channel > channels_) {
		error = "the KVM switch has channels 1 to " + std::to_string(channels_);
		return Result::not_sent;
	}
	std::lock_guard one(exchange_mutex_);
	if (stopping_ || wake_ < 0) {
		error = "the KVM switch is not running";
		return Result::not_sent;
	}
	auto forget = [&] {
		// From here the channel is not known until the switch says so.
		std::lock_guard lock(mutex_);
		status_.requested = channel;
		status_.confirmed = false;
	};
	if (exchange(select_port, static_cast<std::uint8_t>(channel), nullptr, error) == Sent::nothing) return Result::not_sent;
	forget();
	auto deadline = Clock::now() + confirm_timeout;
	int now = 0;
	while (!stopping_) {
		std::string why;
		if (exchange(ask_port, 0, &now, why) == Sent::answered && now == channel) {
			{
				std::lock_guard lock(mutex_);
				status_.reports++;
				status_.link = Link::online;
				status_.channel = channel;
				status_.confirmed = true;
				status_.requested = 0;
				status_.last_error.clear();
			}
			if (events_.status) events_.status();
			return Result::confirmed;
		}
		if (Clock::now() >= deadline) break;
		std::unique_lock lock(mutex_);
		cv_.wait_for(lock, 200ms, [this] { return stopping_.load(); });
	}
	error = "the KVM switch did not report channel " + std::to_string(channel) + (now && now <= channels_ ? "; it says it is on channel " + std::to_string(now) : "");
	return Result::no_report;
}

} // namespace nkos::kvmswitch::tesmart
