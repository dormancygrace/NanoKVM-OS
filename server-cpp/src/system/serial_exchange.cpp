#include "system/serial_exchange.hpp"

#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

namespace nkos::system::serial_exchange {

namespace {

using Clock = std::chrono::steady_clock;

// The three patterns, each removed in its own pass, by scanning (what a host sends is read on a pool thread's
// small stack, and std::regex recurses once per repeated character):
//   CSI  ESC [ [0-9;?]* [ -/]* [@-~]
//   OSC  ESC ] [^BEL ESC]* (BEL | ESC \)
//   ESC  ESC and one byte other than [ and ]
std::string strip(const std::string &in, std::size_t (*match)(const std::string &, std::size_t))
{
	std::string out;
	for (std::size_t i = 0; i < in.size();) {
		std::size_t n = in[i] == '\x1b' ? match(in, i) : 0;
		if (n) i += n;
		else out += in[i++];
	}
	return out;
}
std::size_t csi(const std::string &in, std::size_t i)
{
	std::size_t j = i + 1;
	if (j >= in.size() || in[j] != '[') return 0;
	j++;
	while (j < in.size() && ((in[j] >= '0' && in[j] <= '9') || in[j] == ';' || in[j] == '?')) j++;
	while (j < in.size() && in[j] >= ' ' && in[j] <= '/') j++;
	return j < in.size() && in[j] >= '@' && in[j] <= '~' ? j + 1 - i : 0;
}
std::size_t osc(const std::string &in, std::size_t i)
{
	std::size_t j = i + 1;
	if (j >= in.size() || in[j] != ']') return 0;
	j++;
	while (j < in.size() && in[j] != '\x07' && in[j] != '\x1b') j++;
	if (j < in.size() && in[j] == '\x07') return j + 1 - i;
	return j + 1 < in.size() && in[j + 1] == '\\' ? j + 2 - i : 0;
}
std::size_t esc(const std::string &in, std::size_t i) { return i + 1 < in.size() && in[i + 1] != '[' && in[i + 1] != ']' ? 2 : 0; }

enum class Written { all, failed, cancelled };

// Writes all of data, waiting for the device to take it (at most a second in all). cancelled is asked before
// every piece: what is not yet written when it says so is not written.
Written write_all(int fd, const std::string &data, const std::function<bool()> &cancelled = {})
{
	auto deadline = Clock::now() + std::chrono::seconds(1);
	std::size_t off = 0;
	while (off < data.size()) {
		if (cancelled && cancelled()) return Written::cancelled;
		ssize_t n = ::write(fd, data.data() + off, data.size() - off);
		if (n > 0) {
			off += static_cast<std::size_t>(n);
			continue;
		}
		if (n < 0 && errno == EINTR) continue;
		if (n < 0 && errno != EAGAIN) return Written::failed;
		auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
		if (left <= 0) return Written::failed;
		pollfd p{fd, POLLOUT, 0};
		::poll(&p, 1, static_cast<int>(std::min<long long>(left, 100)));
	}
	return Written::all;
}

} // namespace

std::string strip_sequences(const std::string &data) { return strip(strip(strip(data, csi), osc), esc); }

namespace {

// Whether what came back is so far only the console repeating what was typed (or nothing visible at all).
bool only_echo(const std::string &data, const std::string &send)
{
	auto visible = [](const std::string &text) {
		std::string out;
		for (char c : strip_sequences(text))
			if (c != '\r' && c != '\n') out += c;
		return out;
	};
	std::string got = visible(data), typed = visible(send);
	return got.size() <= typed.size() && typed.compare(0, got.size(), got) == 0;
}

} // namespace

std::string plain_text(const std::string &data)
{
	std::string clean = strip_sequences(data), out;
	for (std::size_t i = 0; i < clean.size(); i++) {
		unsigned char c = static_cast<unsigned char>(clean[i]);
		if (c == '\r') {
			// \r\n is one line end; a lone \r (a line redrawn in place) starts a new line too.
			if (i + 1 < clean.size() && clean[i + 1] == '\n') continue;
			out += '\n';
		} else if (c == '\n' || c == '\t' || (c >= 0x20 && c != 0x7f)) {
			out += static_cast<char>(c);
		}
	}
	return out;
}

// Before something is sent: how long the port must be quiet for what came before to count as over, and how long
// that is waited for at most.
constexpr auto settle_quiet = std::chrono::milliseconds(60);
constexpr auto settle_limit = std::chrono::milliseconds(400);

Result run(const std::string &device, const std::string &send, std::chrono::milliseconds wait, std::size_t max_bytes,
           const std::function<bool()> &cancelled, std::chrono::milliseconds quiet)
{
	// A call that was cancelled while it waited for the port touches nothing.
	auto given_up = [&] { return cancelled && cancelled(); };
	if (given_up()) return {"cancelled", {}, false};
	int fd = ::open(device.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0) return {errno == ENOENT || errno == ENXIO || errno == ENODEV ? "unavailable" : "error", {}, false};
	termios saved{};
	if (::tcgetattr(fd, &saved) != 0) {
		::close(fd);
		return {"error", {}, false};
	}
	// What the port gets back when the exchange ends is its settings as they were, except the echo. A gadget port
	// keeps its settings between opens, and one that echoes (the default of a port nobody has used yet) answers
	// the host with the host's own output the moment it is opened: a login prompt gets its own banner back as
	// names and passwords. No user of this port wants that echo, so it is not put back.
	saved.c_lflag &= ~(ECHO | ECHONL);
	termios raw = saved;
	raw.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
	raw.c_oflag &= ~OPOST;
	raw.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
	raw.c_cflag &= ~(CSIZE | PARENB);
	raw.c_cflag |= CS8 | CREAD | CLOCAL;
	raw.c_cc[VMIN] = 0;
	raw.c_cc[VTIME] = 0;
	if (::tcsetattr(fd, TCSANOW, &raw) != 0) {
		::close(fd);
		return {"error", {}, false};
	}
	auto done = [&](Result r) {
		::tcsetattr(fd, TCSANOW, &saved);
		::close(fd);
		return r;
	};
	char buf[4096];
	// (cancelled while the line was prepared: nothing is dropped from the port and nothing is typed)
	if (given_up()) return done({"cancelled", {}, false});
	if (!send.empty()) {
		// What was sent before (a banner, an old prompt) is not the answer to this. What the host wrote while the
		// port was closed reaches it a few milliseconds after it is opened, so the port is read until it has been
		// quiet for a moment. Bounded in time and size: a host that prints without pause must not hold the call.
		auto settle_end = Clock::now() + settle_limit;
		for (std::size_t dropped_bytes = 0; dropped_bytes < 256 * 1024 && Clock::now() < settle_end && !given_up();) {
			pollfd p{fd, POLLIN, 0};
			if (::poll(&p, 1, static_cast<int>(settle_quiet.count())) <= 0) break;
			ssize_t n = ::read(fd, buf, sizeof buf);
			if (n <= 0) break;
			dropped_bytes += static_cast<std::size_t>(n);
		}
		Written written = given_up() ? Written::cancelled : write_all(fd, send, cancelled);
		if (written != Written::all) return done({written == Written::cancelled ? "cancelled" : "error", {}, false});
	}
	// The raw bytes are bounded too: a host that floods the port does not grow this without end.
	const std::size_t raw_limit = std::max<std::size_t>(max_bytes * 4, 64 * 1024);
	std::string data;
	bool dropped = false;
	auto deadline = Clock::now() + wait;
	Clock::time_point last_data{};
	std::size_t answered = 0;
	static const std::string query = "\x1b[6n", reply = "\x1b[24;80R";
	while (Clock::now() < deadline) {
		if (given_up()) break;
		auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
		pollfd p{fd, POLLIN, 0};
		if (::poll(&p, 1, static_cast<int>(std::min<long long>(left, 100))) > 0) {
			// Given up while the port was waited for: what ended the wait is neither read nor answered.
			if (given_up()) break;
			ssize_t n = ::read(fd, buf, sizeof buf);
			if (n > 0) {
				data.append(buf, static_cast<std::size_t>(n));
				last_data = Clock::now();
				std::size_t queries = 0;
				for (std::size_t at = data.find(query); at != std::string::npos; at = data.find(query, at + 1)) queries++;
				// (the answer to a cursor query is a write like any other: none after the call was given up)
				for (; answered < queries; answered++)
					if (Written w = write_all(fd, reply, cancelled); w != Written::all)
						return done({w == Written::cancelled ? "cancelled" : "error", {}, false});
				if (data.size() > raw_limit) {
					// The start goes (with it, the count of answered queries starts again on what is left).
					data.erase(0, data.size() - raw_limit / 2);
					answered = 0;
					for (std::size_t at = data.find(query); at != std::string::npos; at = data.find(query, at + 1)) answered++;
					dropped = true;
				}
				continue;
			}
			if (n < 0 && errno != EAGAIN && errno != EINTR) break;
			if (n == 0 && (p.revents & (POLLHUP | POLLERR))) break;
		}
		// After something was sent, the answer is complete once the other end has been quiet for a moment. The
		// echo of what was typed is not an answer yet: a command that prints later is waited for.
		if (!send.empty() && !data.empty() && Clock::now() - last_data > quiet && !only_echo(data, send)) break;
	}
	Result r{"ok", plain_text(data), dropped};
	if (r.text.size() > max_bytes) {
		// The end is kept, from the start of a line where there is one.
		std::size_t from = r.text.size() - max_bytes;
		// (a line end close by: one far away would throw the kept part away with it)
		if (auto nl = r.text.find('\n', from); nl != std::string::npos && nl + 1 < r.text.size() && nl - from < max_bytes / 8) from = nl + 1;
		r.text.erase(0, from);
		r.truncated = true;
	}
	return done(std::move(r));
}

} // namespace nkos::system::serial_exchange
