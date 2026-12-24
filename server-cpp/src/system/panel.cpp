#include "system/panel.hpp"

#include "auth/password.hpp"
#include "device/board.hpp"
#include "common/log.hpp"
#include "common/loop.hpp"
#include "config/config.hpp"
#include "http/server.hpp"
#include "kvmswitch/kvmswitch.hpp"
#include "system/atx.hpp"
#include "system/gpio.hpp"
#include "system/journal.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <format>
#include <fstream>
#include <mutex>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

namespace nkos::system::panel {

namespace {

bool lcd()
{
	const auto *b = device::board();
	return b && b->lcd;
}
constexpr const char *socket_path = "/run/nanokvm/panel.sock";
constexpr const char *code_file = "/etc/nkos/lcd_code";
constexpr int wrong_codes_allowed = 3;
constexpr auto lock_time = std::chrono::seconds(60);
constexpr std::chrono::milliseconds short_press{800}, long_press{5000};

int listener = -1;
http::FdWatch listener_watch = 0;

std::mutex code_mutex;
int wrong_codes = 0;
std::chrono::steady_clock::time_point locked_until{};

std::string stored_hash()
{
	std::ifstream in(code_file);
	std::string hash;
	std::getline(in, hash);
	return hash;
}

bool well_formed(std::string_view code)
{
	return code.size() == 4 && std::all_of(code.begin(), code.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// "ok", "wrong" or "locked <seconds>". Slow: it hashes.
std::string check(std::string_view code)
{
	{
		std::lock_guard lock(code_mutex);
		auto now = std::chrono::steady_clock::now();
		if (now < locked_until)
			return std::format("locked {}", std::chrono::ceil<std::chrono::seconds>(locked_until - now).count());
	}
	std::string hash = stored_hash();
	bool right = !hash.empty() && well_formed(code) && auth::verify_password(hash, code);
	std::lock_guard lock(code_mutex);
	if (right) {
		wrong_codes = 0;
		return "ok";
	}
	if (++wrong_codes < wrong_codes_allowed) return "wrong";
	wrong_codes = 0;
	locked_until = std::chrono::steady_clock::now() + lock_time;
	log::warn("mini-display: {} wrong codes, locked for {} s", wrong_codes_allowed, lock_time.count());
	return std::format("locked {}", lock_time.count());
}

std::string status()
{
	Hardware lines = atx::lines();
	int led = -1;
	if (atx::leds_enabled())
		if (auto leds = gpio::current_leds()) led = leds->power ? 1 : 0;
	kvmswitch::Config sw = kvmswitch::current();
	// The panel has room for eight.
	int channels = sw.enabled ? std::min(sw.device.channels, 8) : 0;
	std::string out = std::format("ok {} {} {} {} {}\n", lines.gpio_power.empty() ? 0 : 1, code_set() ? 1 : 0, led, channels,
	                              channels ? kvmswitch::channel_now() : 0);
	for (int i = 0; i < channels; i++) {
		auto at = static_cast<std::size_t>(i);
		std::string name = sw.names[at];
		std::replace(name.begin(), name.end(), '\n', ' ');
		out += std::format("{} {}\n", sw.channel_enabled[at] ? 1 : 0, name);
	}
	return out;
}

std::string press(std::string_view button, std::string_view code)
{
	if (button != "power" && button != "power-long" && button != "reset") return "error unknown button";
	if (auto checked = check(code); checked != "ok") return checked;
	Hardware lines = atx::lines();
	const std::string &device = button == "reset" ? lines.gpio_reset : lines.gpio_power;
	if (device.empty()) return "error the host's buttons are off";
	auto duration = button == "power-long" ? long_press : short_press;
	if (auto error = atx::pulse_line(device, duration); !error.empty()) return "error " + error;
	journal::action("action.button",
	                {{"button", button == "reset" ? "reset" : "power"}, {"seconds", std::format("{:.1f}", duration.count() / 1000.0)}},
	                "mini-display");
	return "ok";
}

std::string channel(std::string_view text)
{
	int n = 0;
	for (char c : text) {
		if (c < '0' || c > '9' || n > 99) return "error invalid channel";
		n = n * 10 + (c - '0');
	}
	if (auto error = kvmswitch::select(n); !error.empty()) return "error " + error;
	log::info("KVM switch set to channel {} at the mini-display", n);
	return "ok";
}

std::string answer(std::string_view request)
{
	auto word = [&request] {
		auto space = request.find(' ');
		std::string_view first = request.substr(0, space);
		request = space == std::string_view::npos ? std::string_view() : request.substr(space + 1);
		return first;
	};
	std::string_view verb = word();
	if (verb == "status") return status();
	if (verb == "unlock") return check(request);
	if (verb == "press") {
		std::string_view button = word();
		return press(button, request);
	}
	if (verb == "channel") return channel(request);
	return "error unknown request";
}

// One request and its answer, on a pool thread: a press and a switch last seconds.
void serve(int fd)
{
	timeval limit{2, 0};
	::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
	char text[128];
	auto length = ::recv(fd, text, sizeof(text), 0);
	if (length > 0) {
		std::string_view request(text, static_cast<std::size_t>(length));
		while (!request.empty() && (request.back() == '\n' || request.back() == '\0')) request.remove_suffix(1);
		std::string reply = answer(request);
		if (::send(fd, reply.data(), reply.size(), MSG_NOSIGNAL) < 0) log::debug("mini-display: {}", std::strerror(errno));
	}
	::close(fd);
}

void accept_one()
{
	int fd = ::accept4(listener, nullptr, nullptr, SOCK_CLOEXEC);
	if (fd < 0) return;
	loop::blocking([fd] { serve(fd); });
}

} // namespace

bool code_set() { return !stored_hash().empty(); }

std::string set_code(std::string_view code)
{
	if (code.empty()) {
		if (::unlink(code_file) && errno != ENOENT) return "the code could not be removed";
	} else {
		if (!well_formed(code)) return "the code is four digits";
		auto hash = auth::hash_password(code);
		if (!hash || !config::atomic_write(code_file, *hash + "\n", 0600)) return "the code could not be saved";
	}
	std::lock_guard lock(code_mutex);
	wrong_codes = 0;
	locked_until = {};
	return "";
}

void start()
{
	if (!lcd()) return;
	::mkdir("/run/nanokvm", 0755);
	// A killed server may leave the socket's name.
	::unlink(socket_path);
	sockaddr_un addr{};
	addr.sun_family = AF_UNIX;
	std::strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);
	listener = ::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	mode_t mask = ::umask(0177);
	bool bound = listener >= 0 && ::bind(listener, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0;
	::umask(mask);
	if (bound && ::listen(listener, 4) == 0) listener_watch = http::watch_fd(listener, [] { accept_one(); });
	if (!listener_watch) {
		log::error("mini-display: cannot listen on {}: {}", socket_path, std::strerror(errno));
		if (listener >= 0) ::close(listener);
		listener = -1;
	}
}

void stop()
{
	if (!listener_watch) return;
	http::unwatch_fd(listener_watch);
	listener_watch = 0;
	listener = -1;
	::unlink(socket_path);
}

} // namespace nkos::system::panel
