#include "usb/print_receiver.hpp"
#include "usb/print_delivery.h"
#include "http/server.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>

namespace nkos::usb::printer {
namespace {
struct Receiver final : http::WsHandler {
	http::WebSocket *ws = nullptr;
	int lock = -1, inbox = -1, pdf = -1, reply = -1;
	http::FdWatch inbox_watch = 0, reply_watch = 0;
	off_t offset = 0, size = 0;
	unsigned sequence = 0;

	void opened(http::WebSocket &socket) override
	{
		ws = &socket;
		ws->max_message = 64;
		if (mkdir(NKOS_PRINT_DIR, 0700) && errno != EEXIST)
			return ws->close(1011, "Cannot open print receiver");
		lock = open(NKOS_PRINT_DIR, O_DIRECTORY | O_RDONLY | O_CLOEXEC);
		if (lock < 0) return ws->close(1011, "Cannot open print receiver");
		if (flock(lock, LOCK_EX | LOCK_NB)) {
			bool busy = errno == EWOULDBLOCK;
			close(lock);
			lock = -1;
			return ws->close(busy ? 1013 : 1011, busy ? "Receiver in use" : "Cannot lock print receiver");
		}
		// A killed server releases the lock, but may leave a socket pathname.
		unlink(NKOS_PRINT_SOCKET);
		sockaddr_un addr{.sun_family = AF_UNIX, .sun_path = NKOS_PRINT_SOCKET};
		inbox = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
		if (inbox < 0 || bind(inbox, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)))
			return ws->close(1011, "Cannot bind print receiver");
		inbox_watch = http::watch_fd(inbox, http::FdCallbacks{
		    [this] { incoming(); }, {}, [this] { inbox_watch = 0; inbox = -1; ws->abort(); }});
		if (!inbox_watch) return ws->close(1011, "Cannot start print receiver");
		ws->send(http::make_message("ready", false));
	}

	void incoming()
	{
		char byte;
		iovec iov{&byte, 1};
		alignas(cmsghdr) char control[CMSG_SPACE(sizeof(int) * 2)]{};
		msghdr msg{};
		msg.msg_iov = &iov;
		msg.msg_iovlen = 1;
		msg.msg_control = control;
		msg.msg_controllen = sizeof(control);
		auto n = recvmsg(inbox, &msg, MSG_CMSG_CLOEXEC);
		if (n < 0) return;
		auto *c = CMSG_FIRSTHDR(&msg);
		if (!c || c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_RIGHTS) return;
		int fds[2];
		auto bytes = std::min<size_t>(c->cmsg_len - CMSG_LEN(0), sizeof(fds));
		memcpy(fds, CMSG_DATA(c), bytes);
		struct stat st{};
		if (bytes != sizeof(fds) || n != 1 || byte != 'P' || msg.msg_flags & (MSG_TRUNC | MSG_CTRUNC) ||
		    pdf >= 0 || ws->closing() || fstat(fds[0], &st) || !S_ISREG(st.st_mode) ||
		    st.st_size <= 0 || st.st_size > NKOS_PRINT_MAX) {
			for (size_t i = 0; i < bytes / sizeof(int); ++i) close(fds[i]);
			return;
		}
		pdf = fds[0];
		reply = fds[1];
		// EOF means the engine timed out or stopped. Discard partial data in the tab too.
		reply_watch = http::watch_fd(reply, http::FdCallbacks{
		    [this] { ws->abort(); }, {}, [this] { reply_watch = 0; reply = -1; ws->abort(); }});
		if (!reply_watch) return ws->abort();
		size = st.st_size;
		offset = 0;
		ws->send(http::make_message("print " + std::to_string(++sequence) + " " + std::to_string(size), false));
	}

	bool ready(http::WebSocket &) override { return pdf >= 0 && offset < size; }

	std::optional<http::Message> next(http::WebSocket &socket) override
	{
		if (!ready(socket)) return {};
		size_t chunk = std::min<off_t>(64 * 1024, size - offset);
		auto data = std::make_shared<std::vector<unsigned char>>(http::websocket_headroom + chunk);
		ssize_t n = pread(pdf, data->data() + http::websocket_headroom, chunk, offset);
		if (n <= 0) {
			socket.abort();
			return {};
		}
		offset += n;
		return http::Message{std::move(data), http::websocket_headroom, static_cast<size_t>(n), true};
	}

	void received(http::WebSocket &socket, std::string_view data, bool binary) override
	{
		if (binary || pdf < 0 || offset != size || data != "received " + std::to_string(sequence))
			return socket.close(1002, "Invalid print acknowledgement");
		send(reply, "Y", 1, MSG_NOSIGNAL);
		finish();
	}

	void finish()
	{
		if (pdf >= 0) close(pdf);
		if (reply_watch) http::unwatch_fd(reply_watch);
		else if (reply >= 0) close(reply);
		pdf = reply = -1;
		reply_watch = 0;
	}

	void closed(http::WebSocket &) override
	{
		finish();
		if (inbox_watch) http::unwatch_fd(inbox_watch);
		else if (inbox >= 0) close(inbox);
		if (lock >= 0) {
			unlink(NKOS_PRINT_SOCKET);
			close(lock);
		}
	}
};
}
std::shared_ptr<http::WsHandler> browser_receiver() { return std::make_shared<Receiver>(); }
}
