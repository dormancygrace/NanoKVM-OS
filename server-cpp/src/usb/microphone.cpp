#include "usb/microphone.hpp"

#include "auth/session.hpp"
#include "common/loop.hpp"
#include "common/process.hpp"
#include "http/server.hpp"
#include "http/websocket.hpp"

#include <cerrno>
#include <csignal>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <optional>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace nkos::usb::microphone {
namespace {

const char *const helper = "/kvmapp/system/bin/usb-audio-capture";
// 100 ms of 48 kHz mono S16LE.
constexpr std::size_t max_message = 9600;

// The gadget's microphone card: a UAC1 gadget card with a playback device (the speaker's card only captures).
std::optional<std::string> playback_card()
{
	DIR *d = ::opendir("/sys/class/sound");
	if (!d) return std::nullopt;
	std::optional<std::string> found;
	while (dirent *e = ::readdir(d)) {
		std::string name = e->d_name;
		if (name.rfind("card", 0) != 0) continue;
		std::string number = name.substr(4);
		if (number.empty() || number.size() > 3 || number.find_first_not_of("0123456789") != std::string::npos)
			continue;
		std::ifstream f("/sys/class/sound/" + name + "/id");
		std::string id;
		std::getline(f, id);
		struct stat st{};
		if (id == "UAC1Gadget" && ::stat(("/sys/class/sound/pcmC" + number + "D0p").c_str(), &st) == 0) {
			found = number;
			break;
		}
	}
	::closedir(d);
	return found;
}

// The helper with one end of a socket pair as its stdin and stdout; -1 when it cannot start.
pid_t start_helper(const std::string &card, int &fd)
{
	int sv[2];
	if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) != 0) return -1;
	pid_t child = ::fork();
	if (child == 0) {
		::dup2(sv[1], 0);
		::dup2(sv[1], 1);
		struct sigaction sa{};
		sa.sa_handler = SIG_DFL;
		for (int s : {SIGPIPE, SIGTERM, SIGINT, SIGHUP}) ::sigaction(s, &sa, nullptr);
		sigset_t none;
		sigemptyset(&none);
		::sigprocmask(SIG_SETMASK, &none, nullptr);
		process::cloexec_inherited();
		::execl(helper, helper, "--play", card.c_str(), static_cast<char *>(nullptr));
		::_exit(127);
	}
	::close(sv[1]);
	if (child < 0) {
		::close(sv[0]);
		return -1;
	}
	::fcntl(sv[0], F_SETFL, O_NONBLOCK);
	fd = sv[0];
	return child;
}

void end_helper(pid_t pid, bool wait_now)
{
	if (pid <= 0) return;
	::kill(pid, SIGKILL);
	auto reap = [pid] {
		int status = 0;
		while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
		}
	};
	if (wait_now) return reap();
	loop::blocking(reap);
}

struct Bridge;
// The browser that has the microphone; loop thread only.
Bridge *current = nullptr;
void release(int code, const char *reason);

struct Bridge final : http::WsHandler {
	http::WebSocket *ws = nullptr;
	int fd = -1;
	pid_t pid = -1;
	http::FdWatch watch = 0;
	std::string lines;   // a partial line from the helper
	std::string pending; // the rest of a message the helper has not taken yet (keeps samples aligned)

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		ws->max_message = max_message;
		auto card = playback_card();
		if (!card) return ws->close(1011, "The microphone is not enabled in the USB composition");
		// The previous helper is gone before this one opens the card.
		release(4001, "Another browser took the microphone over");
		pid = start_helper(*card, fd);
		if (pid < 0) return ws->close(1011, "Cannot start the microphone");
		watch = http::watch_fd(fd, http::FdCallbacks{[this] { readable(); }, [this] { flush(); },
		                                             [this] { watch = 0; fd = -1; ws->close(1011, "The microphone stopped"); }});
		if (!watch) {
			::close(fd);
			fd = -1;
			return ws->close(1011, "Cannot start the microphone");
		}
		current = this;
	}

	// "on" and "off" lines go to the browser as they are.
	void readable()
	{
		char buf[256];
		ssize_t n = ::recv(fd, buf, sizeof(buf), MSG_DONTWAIT);
		if (n <= 0) {
			if (n < 0 && (errno == EAGAIN || errno == EINTR)) return;
			return ws->close(1011, "The microphone stopped");
		}
		lines.append(buf, static_cast<std::size_t>(n));
		for (std::size_t end; (end = lines.find('\n')) != std::string::npos; lines.erase(0, end + 1))
			ws->send(http::make_message(std::string_view(lines).substr(0, end), false));
		if (lines.size() > 256) ws->close(1011, "Invalid microphone state");
	}

	void flush()
	{
		if (watch == 0 || pending.empty()) return;
		ssize_t n = ::send(fd, pending.data(), pending.size(), MSG_DONTWAIT | MSG_NOSIGNAL);
		if (n < 0) {
			if (errno == EAGAIN || errno == EINTR) return http::want_writable_fd(watch);
			return ws->close(1011, "The microphone stopped");
		}
		pending.erase(0, static_cast<std::size_t>(n));
		if (!pending.empty()) http::want_writable_fd(watch);
	}

	void received(http::WebSocket &socket, std::string_view data, bool binary) override
	{
		if (!binary || data.empty() || data.size() % 2) return socket.close(1002, "Invalid microphone samples");
		// The helper reads all the time; a message that finds the previous one still queued is dropped whole.
		if (!pending.empty()) return;
		pending.assign(data);
		flush();
	}

	void closed(http::WebSocket &) override
	{
		if (current == this) current = nullptr;
		if (watch) http::unwatch_fd(watch);
		else if (fd >= 0) ::close(fd);
		watch = 0;
		fd = -1;
		end_helper(pid, false);
		pid = -1;
	}
};

// Closes the current browser's connection (closed() comes later) and ends its helper now, so the card is free.
void release(int code, const char *reason)
{
	Bridge *b = current;
	if (!b) return;
	current = nullptr;
	b->ws->close(code, reason);
	if (b->watch) http::unwatch_fd(b->watch);
	else if (b->fd >= 0) ::close(b->fd);
	b->watch = 0;
	b->fd = -1;
	end_helper(b->pid, true);
	b->pid = -1;
}

} // namespace

void stop() { release(1012, "The USB composition is changing"); }

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.ws("/api/vm/usb/microphone", auth::guarded_ws([](http::Request &, http::Response &) {
		return std::make_shared<Bridge>();
	}, admin));
}

} // namespace nkos::usb::microphone
