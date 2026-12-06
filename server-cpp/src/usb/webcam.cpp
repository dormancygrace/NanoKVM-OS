#include "usb/webcam.hpp"

#include "auth/session.hpp"
#include "http/server.hpp"
#include "http/websocket.hpp"

#include <array>
#include <cerrno>
#include <cstdint>
#include <deque>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace nkos::usb::webcam {
namespace {

constexpr const char *socket_path = "/run/nkos-uvc.sock";
// The largest frame a browser sends is uncompressed YUY2 1280x720 (1.84 MB); JPEG and H.264 frames are far
// smaller. nkos-uvc takes up to 4 MiB.
constexpr std::size_t frame_window = 4;
constexpr std::size_t max_frame = 2u << 20;

struct Bridge;
// The browser that has the camera; loop thread only.
Bridge *current = nullptr;

struct Bridge final : http::WsHandler {
	http::WebSocket *ws = nullptr;
	int fd = -1;
	http::FdWatch watch = 0;
	std::string lines; // a partial line from nkos-uvc
	std::deque<std::string> pending; // ordered frame tails waiting for the local socket
	std::size_t sent = 0;

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		ws->max_message = max_frame;
		fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
		sockaddr_un addr{};
		addr.sun_family = AF_UNIX;
		std::strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);
		if (fd < 0 || ::connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr))) {
			if (fd >= 0) ::close(fd);
			fd = -1;
			return ws->close(1011, "The webcam is not enabled in the USB composition");
		}
		watch = http::watch_fd(fd, http::FdCallbacks{[this] { readable(); }, [this] { flush(); },
		                                             [this] { watch = 0; fd = -1; ws->close(1011, "The webcam stopped"); }});
		if (!watch) {
			::close(fd);
			fd = -1;
			return ws->close(1011, "Cannot start the webcam");
		}
		if (current) current->ws->close(4001, "Another browser took the webcam over");
		current = this;
		ws->send(http::make_message("window " + std::to_string(frame_window), false));
	}

	// "on FORMAT W H I" and "off" lines go to the browser as they are.
	void readable()
	{
		char buf[256];
		ssize_t n = ::recv(fd, buf, sizeof(buf), MSG_DONTWAIT);
		if (n <= 0) {
			if (n < 0 && (errno == EAGAIN || errno == EINTR)) return;
			return ws->close(1011, "The webcam stopped");
		}
		lines.append(buf, static_cast<std::size_t>(n));
		for (std::size_t end; (end = lines.find('\n')) != std::string::npos; lines.erase(0, end + 1))
			ws->send(http::make_message(std::string_view(lines).substr(0, end), false));
		if (lines.size() > 1024) ws->close(1011, "Invalid webcam state");
	}

	// Normal case: the local socket accepts the header and JPEG directly from
	// the WebSocket receive buffer. Retain only bytes that could not be sent.
	void received(http::WebSocket &socket, std::string_view data, bool binary) override
	{
		if (!binary || data.empty() || pending.size() >= frame_window)
			return socket.close(1002, "Invalid webcam frame");
		auto n = static_cast<std::uint32_t>(data.size());
		std::array<char, 4> header{};
		for (unsigned i = 0; i < header.size(); ++i)
			header[i] = static_cast<char>(n >> (8 * i));

		std::size_t written = 0;
		if (pending.empty()) {
			iovec parts[] = {{header.data(), header.size()}, {const_cast<char *>(data.data()), data.size()}};
			msghdr msg{};
			msg.msg_iov = parts;
			msg.msg_iovlen = 2;
			ssize_t rc = ::sendmsg(fd, &msg, MSG_DONTWAIT | MSG_NOSIGNAL);
			if (rc < 0 && errno != EAGAIN && errno != EINTR)
				return ws->close(1011, "The webcam stopped");
			if (rc > 0) written = static_cast<std::size_t>(rc);
			if (written == header.size() + data.size())
				return ws->send(http::make_message("ack", false));
		}
		auto &tail = pending.emplace_back();
		tail.reserve(header.size() + data.size() - written);
		if (written < header.size())
			tail.append(header.data() + written, header.size() - written);
		tail.append(data.substr(written > header.size() ? written - header.size() : 0));
		http::want_writable_fd(watch);
	}

	void flush()
	{
		while (watch && !pending.empty()) {
			auto &frame = pending.front();
			ssize_t n = ::send(fd, frame.data() + sent, frame.size() - sent, MSG_DONTWAIT | MSG_NOSIGNAL);
			if (n < 0) {
				if (errno == EAGAIN || errno == EINTR) return http::want_writable_fd(watch);
				return ws->close(1011, "The webcam stopped");
			}
			sent += static_cast<std::size_t>(n);
			if (sent < frame.size()) return http::want_writable_fd(watch);
			pending.pop_front();
			sent = 0;
			ws->send(http::make_message("ack", false));
		}
	}

	void closed(http::WebSocket &) override
	{
		if (current == this) current = nullptr;
		if (watch) http::unwatch_fd(watch);
		else if (fd >= 0) ::close(fd);
		watch = 0;
		fd = -1;
	}
};

} // namespace

void add_routes(http::Router &router)
{
	const auth::Guard admin{{"admin"}};
	router.ws("/api/vm/usb/webcam", auth::guarded_ws([](http::Request &, http::Response &) {
		return std::make_shared<Bridge>();
	}, admin));
}

} // namespace nkos::usb::webcam
