// Two independent HTTP byte streams in one configfs FunctionFS function.
// No network listener. Each stream is connected to the same private IPP service.
#include <algorithm>
#include <array>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <endian.h>
#include <cstdlib>
#include <linux/usb/functionfs.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace
{
constexpr char socket_path[] = "/run/nanokvm-ipp/http";
constexpr char ffs[] = "/run/nanokvm-ipp/ffs";
constexpr unsigned char info[] = {10, 0x21, 1, 1, 0, 4, 1, 0, 0, 0};
constexpr char ieee[] = "MFG:NanoKVM;MDL:PDF;CMD:IPP,PDF,PWGRaster,URF,JPEG;CLS:PRINTER;";

bool send_all(int fd, const char *p, size_t n)
{
	while (n) {
		ssize_t done = write(fd, p, n);
		if (done < 0 && errno == EINTR)
			continue;
		if (done <= 0)
			return false;
		n -= done;
		p += done;
	}
	return true;
}

int endpoint(int n)
{
	char path[96];
	snprintf(path, sizeof path, "%s/ep%d", ffs, n);
	return open(path, O_RDWR | O_CLOEXEC);
}

bool describe(int ep0)
{
	// FunctionFS v2 header, followed by four descriptors per interface at both speeds.
	std::array<unsigned char, 20 + 2 * 2 * (9 + sizeof info + 7 + 7)> bytes{};
	unsigned pos = 0;
	auto put32 = [&](unsigned n) {
		for (unsigned i = 0; i < 4; ++i)
			bytes[pos++] = n >> (8 * i);
	};
	auto append = [&](std::initializer_list<unsigned char> b) {
		for (auto v : b)
			bytes[pos++] = v;
	};
	put32(FUNCTIONFS_DESCRIPTORS_MAGIC_V2);
	put32(bytes.size());
	put32(FUNCTIONFS_HAS_FS_DESC | FUNCTIONFS_HAS_HS_DESC);
	put32(8);
	put32(8);
	for (unsigned packet : {64u, 512u}) {
		for (unsigned char i : {0, 1}) {
			append({9, USB_DT_INTERFACE, i, 0, 2, USB_CLASS_PRINTER, 1, 4, 0});
			for (auto v : info)
				bytes[pos++] = v;
			for (unsigned char ep : {1 + 2 * i, 0x82 + 2 * i})
				append({7, USB_DT_ENDPOINT, ep, USB_ENDPOINT_XFER_BULK, static_cast<unsigned char>(packet),
				        static_cast<unsigned char>(packet >> 8), 0});
		}
	}
	usb_functionfs_strings_head strings{htole32(FUNCTIONFS_STRINGS_MAGIC), htole32(sizeof strings), 0, 0};
	return write(ep0, bytes.data(), bytes.size()) == ssize_t(bytes.size()) &&
	       write(ep0, &strings, sizeof strings) == sizeof strings;
}

int connect_engine()
{
	sockaddr_un address{.sun_family = AF_UNIX};
	strcpy(address.sun_path, socket_path);
	int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (s >= 0 && connect(s, reinterpret_cast<sockaddr *>(&address), sizeof address) != 0) {
		close(s);
		return -1;
	}
	return s;
}

// ep files do not implement poll. A blocking USB reader supplies a pollable bounded socket.
[[noreturn]] void channel(unsigned i)
{
	int out = endpoint(1 + 2 * i), in = endpoint(2 + 2 * i), feed[2];
	usb_endpoint_descriptor desc{};
	if (out < 0 || in < 0 || ioctl(in, FUNCTIONFS_ENDPOINT_DESC, &desc) < 0 ||
	    socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, feed) < 0)
		_exit(1);
	unsigned packet = le16toh(desc.wMaxPacketSize) & 0x7ff;
	std::thread([=] {
		std::array<char, 16384> b;
		for (;;) {
			ssize_t n = read(out, b.data(), b.size());
			if (n < 0 && errno == EINTR)
				continue;
			if (n < 0 || !send_all(feed[1], b.data(), n))
				break;
		}
		shutdown(feed[1], SHUT_WR);
	}).detach();
	std::array<char, 16384> b;
	pollfd p[] = {{feed[0], POLLIN, 0}, {-1, POLLIN, 0}};
	for (;;) {
		if (poll(p, 2, -1) < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (p[1].revents) {
			ssize_t n = read(p[1].fd, b.data(), b.size());
			if (n <= 0) {
				close(p[1].fd);
				p[1].fd = -1;
			} else if (!send_all(in, b.data(), n) || (packet && n % packet == 0 && write(in, "", 0) < 0))
				break;
		}
		if (p[0].revents) {
			ssize_t n = read(feed[0], b.data(), b.size());
			if (n <= 0)
				break;
			if (p[1].fd < 0)
				p[1].fd = connect_engine();
			if (p[1].fd < 0 || !send_all(p[1].fd, b.data(), n))
				break;
		}
	}
	_exit(0);
}

void terminate(pid_t &child)
{
	if (child > 0) {
		kill(child, SIGKILL);
		while (waitpid(child, nullptr, 0) < 0 && errno == EINTR) {
		}
	}
	child = -1;
}

void child_signals(pid_t parent)
{
	prctl(PR_SET_PDEATHSIG, SIGKILL);
	if (getppid() != parent)
		_exit(1);
	sigset_t empty;
	sigemptyset(&empty);
	sigprocmask(SIG_SETMASK, &empty, nullptr);
}

bool spawn_channel(pid_t &child, unsigned i)
{
	terminate(child);
	auto parent = getpid();
	child = fork();
	if (!child) {
		child_signals(parent);
		channel(i);
	}
	return child > 0;
}

void setup(int ep0, const usb_ctrlrequest &s, std::array<pid_t, 2> &channels)
{
	unsigned len = le16toh(s.wLength), i = le16toh(s.wIndex);
	if (s.bRequestType == 0xa1 && s.bRequest == 0) {
		unsigned char id[sizeof ieee + 1] = {static_cast<unsigned char>((sizeof ieee + 1) >> 8),
		                                     static_cast<unsigned char>(sizeof ieee + 1)};
		memcpy(id + 2, ieee, sizeof ieee - 1);
		(void)write(ep0, id, std::min<size_t>(len, sizeof id));
	} else if (s.bRequestType == 0xa1 && s.bRequest == 1) {
		unsigned char ready = 0x18; // selected, no error
		(void)write(ep0, &ready, std::min(len, 1u));
	} else if ((s.bRequestType == 0x21 || s.bRequestType == 0x23) && s.bRequest == 2 && i < channels.size() &&
	           !len) {
		spawn_channel(channels[i], i);
		(void)read(ep0, nullptr, 0);
	} else if (s.bRequestType == 0x81 && s.bRequest == USB_REQ_GET_DESCRIPTOR &&
	           le16toh(s.wValue) == 0x2100) {
		(void)write(ep0, info, std::min<size_t>(len, sizeof info));
	} else {
		// The opposite-direction operation stalls this unsupported control transfer.
		if (s.bRequestType & USB_DIR_IN)
			(void)read(ep0, nullptr, 0);
		else
			(void)write(ep0, nullptr, 0);
	}
}
} // namespace

int serve()
{
	sigset_t blocked;
	sigemptyset(&blocked);
	for (int s : {SIGCHLD, SIGTERM, SIGINT})
		sigaddset(&blocked, s);
	sigprocmask(SIG_BLOCK, &blocked, nullptr);
	signal(SIGPIPE, SIG_IGN);
	int signals = signalfd(-1, &blocked, SFD_CLOEXEC);
	int ep0 = endpoint(0);
	if (ep0 < 0 || signals < 0)
		return 1;
	auto parent = getpid();
	pid_t engine = fork();
	if (!engine) {
		child_signals(parent);
		execl("/usr/libexec/nanokvm/nkos-ipp-engine", "nkos-ipp-engine", "-r", "off", "-n", "localhost", "-p",
		      "631", "-d", "/run/nanokvm-ipp/jobs", "-m", "PDF", "-M", "NanoKVM", "-s", "10,10", "-f",
		      "application/pdf,image/pwg-raster,image/urf,image/jpeg", "-c", "/usr/libexec/nanokvm/nkos-ipp",
		      "NanoKVM PDF", nullptr);
		_exit(1);
	}
	if (engine < 0)
		return 1;
	std::array<pid_t, 2> workers{-1, -1};
	pollfd p[] = {{signals, POLLIN, 0}, {ep0, POLLIN, 0}};
	bool enabled = false;
	for (int i = 0; i < 100 && access(socket_path, F_OK) != 0; ++i)
		usleep(20000);
	bool ok = access(socket_path, F_OK) == 0 && describe(ep0);
	while (ok && poll(p, 2, -1) > 0) {
		if (p[0].revents) {
			signalfd_siginfo sig{};
			if (read(signals, &sig, sizeof sig) != sizeof sig || sig.ssi_signo != SIGCHLD)
				break;
			if (waitpid(engine, nullptr, WNOHANG) == engine) {
				engine = -1;
				ok = false;
				break;
			}
			for (unsigned i = 0; i < workers.size(); ++i)
				if (workers[i] > 0 && waitpid(workers[i], nullptr, WNOHANG) == workers[i]) {
					workers[i] = -1;
					if (enabled)
						ok = spawn_channel(workers[i], i) && ok;
				}
		}
		if (p[1].revents) {
			usb_functionfs_event e{};
			if (read(ep0, &e, sizeof e) != sizeof e)
				break;
			if (e.type == FUNCTIONFS_ENABLE) {
				enabled = true;
				for (unsigned i = 0; i < workers.size(); ++i)
					ok = spawn_channel(workers[i], i) && ok;
			} else if (e.type == FUNCTIONFS_DISABLE || e.type == FUNCTIONFS_UNBIND) {
				enabled = false;
				for (auto &w : workers)
					terminate(w);
			} else if (e.type == FUNCTIONFS_SETUP)
				setup(ep0, e.u.setup, workers);
		}
	}
	for (auto &w : workers)
		terminate(w);
	terminate(engine);
	close(ep0);
	return ok ? 0 : 1;
}

int capture(const char *, const char *);
int main(int argc, char **argv)
{
	if (argc == 2 && !strcmp(argv[1], "--usb"))
		return serve();
	if (argc == 2) {
		pid_t parent = getppid();
		if (parent == 1 || prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || getppid() != parent)
			return 1;
		return capture(argv[1], getenv("CONTENT_TYPE"));
	}
	return 2;
}
