// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * nkos-agent: the USB side of the computer agent (FunctionFS function
 * ffs.agent, created by usb-gadget), for a program on the computer that
 * speaks the IP-KVM OS Services protocol, version 5
 * (https://github.com/jetkvm/os-services, PROTOCOL.md).
 *
 * A FunctionFS function lives as long as the process that holds its control
 * file, so this small program, not the application, holds it: a restart of
 * the application does not touch the keyboard, the mouse and the disks.
 *
 * It answers the two control requests that start a session (RESET, STATUS)
 * and joins the interface's bulk endpoints to the application, which speaks
 * the protocol itself. The application connects to a Unix socket and waits:
 * one connection carries one session. When the computer resets the interface,
 * the connection gets the 16 bytes of the session's token and from then on
 * the bytes of both directions as they are. The application ends a session by
 * closing the connection; the computer ends it with the next RESET, or when
 * the USB device goes, which closes the connection here.
 *
 * Every session has a worker process of its own. Requests on the endpoints
 * block; killing the worker takes them back before the next session starts.
 */
#define _GNU_SOURCE
#include <endian.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/random.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <syslog.h>
#include <unistd.h>

#include <linux/usb/ch9.h>
#include <linux/usb/functionfs.h>

#define FFS_DIR "/run/nanokvm-agent/ffs"
#define SOCK_PATH "/run/nanokvm-agent/link"

#define PROTOCOL_MAJOR 5
#define REQUEST_RESET 0x40
#define REQUEST_STATUS 0x41
#define STATUS_LEN 24
#define TOKEN_LEN 16

enum phase { RESETTING, READY, ACTIVE, FAULTED };

static uint8_t token[TOKEN_LEN];
static int have_token;    /* a RESET came since the function was enabled */
static int admitted;      /* its session was started */
static pid_t worker = -1; /* the running session */
static int waiting = -1;  /* the application's connection for the next session */
static int spoken[2] = { -1, -1 }; /* the worker says here that the application answered */
static int answered;

static void logmsg(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsyslog(LOG_WARNING, fmt, ap);
	va_end(ap);
}

static int write_all(int fd, const uint8_t *p, size_t n)
{
	while (n) {
		ssize_t done = write(fd, p, n);

		if (done < 0 && errno == EINTR)
			continue;
		if (done <= 0)
			return -1;
		p += done;
		n -= done;
	}
	return 0;
}

/* --- the descriptors --- */

struct blob {
	uint8_t b[512];
	size_t n;
};

static void put(struct blob *o, const void *p, size_t n)
{
	memcpy(o->b + o->n, p, n);
	o->n += n;
}

static void put16(struct blob *o, uint16_t v)
{
	v = htole16(v);
	put(o, &v, 2);
}

static void put32(struct blob *o, uint32_t v)
{
	v = htole32(v);
	put(o, &v, 4);
}

static void put_interface(struct blob *o, uint16_t packet)
{
	const uint8_t interface[] = { 9, USB_DT_INTERFACE, 0, 0, 2, 0xff, 0x4a, 0x01, 0 };

	put(o, interface, sizeof interface);
	for (int in = 0; in < 2; in++) {
		const uint8_t endpoint[] = { 7, USB_DT_ENDPOINT, in ? 0x82 : 0x01, USB_ENDPOINT_XFER_BULK };

		put(o, endpoint, sizeof endpoint);
		put16(o, packet);
		put(o, "", 1);
	}
}

/* struct usb_os_desc_header of a feature with one entry, for interface 0 */
static void put_os_header(struct blob *o, uint32_t body, uint16_t index)
{
	put(o, "", 1);
	put32(o, 11 + body);
	put16(o, 0x0100);
	put16(o, index);
	put16(o, 1);
}

static int describe(int ep0)
{
	/* Windows binds WinUSB by the compatible ID, without a driver package,
	 * and programs find the interface by the GUID. */
	static const char name[] = "DeviceInterfaceGUID";
	static const char guid[] = "{0C1B5B0E-7B0B-4E0C-9C39-5D2F6E1A8D47}";
	const uint8_t compatible[24] = { 0, 1, 'W', 'I', 'N', 'U', 'S', 'B' };
	const uint32_t property = 14 + sizeof name + sizeof guid;
	struct blob body = { .n = 0 }, all = { .n = 0 };
	const struct usb_functionfs_strings_head strings = {
		.magic = htole32(FUNCTIONFS_STRINGS_MAGIC), .length = htole32(sizeof strings),
	};

	put_interface(&body, 64);
	put_interface(&body, 512);
	put_os_header(&body, sizeof compatible, 4);
	put(&body, compatible, sizeof compatible);
	put_os_header(&body, property, 5);
	put32(&body, property);
	put32(&body, 1); /* REG_SZ */
	put16(&body, sizeof name);
	put(&body, name, sizeof name);
	put32(&body, sizeof guid);
	put(&body, guid, sizeof guid);

	put32(&all, FUNCTIONFS_DESCRIPTORS_MAGIC_V2);
	put32(&all, 6 * 4 + body.n);
	put32(&all, FUNCTIONFS_HAS_FS_DESC | FUNCTIONFS_HAS_HS_DESC | FUNCTIONFS_HAS_MS_OS_DESC);
	put32(&all, 3); /* the interface and its endpoints, full speed */
	put32(&all, 3); /* and high speed */
	put32(&all, 2);
	put(&all, body.b, body.n);
	return write(ep0, all.b, all.n) == (ssize_t)all.n && write(ep0, &strings, sizeof strings) == sizeof strings;
}

/* --- a session's worker --- */

static int app = -1, ep_out = -1, ep_in = -1;
static unsigned packet = 512;

/* From the computer. A read is one packet: a longer one would wait for more
 * after a message that ends on a packet boundary. */
static void *from_computer(void *arg)
{
	uint8_t b[512];

	(void)arg;
	for (;;) {
		ssize_t n = read(ep_out, b, packet);

		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0 || write_all(app, b, n))
			break;
	}
	_exit(0);
}

static void session(int connection, int say, pid_t parent)
{
	static uint8_t b[16384];
	struct usb_endpoint_descriptor desc;
	pthread_t reader;
	sigset_t none;

	prctl(PR_SET_PDEATHSIG, SIGKILL);
	if (getppid() != parent)
		_exit(1);
	sigemptyset(&none);
	sigprocmask(SIG_SETMASK, &none, NULL);
	app = connection;
	ep_out = open(FFS_DIR "/ep1", O_RDWR | O_CLOEXEC);
	ep_in = open(FFS_DIR "/ep2", O_RDWR | O_CLOEXEC);
	if (ep_out < 0 || ep_in < 0 || ioctl(ep_in, FUNCTIONFS_ENDPOINT_DESC, &desc) < 0)
		_exit(1);
	packet = le16toh(desc.wMaxPacketSize) & 0x7ff;
	if (!packet || packet > 512 || write_all(app, token, sizeof token) ||
	    pthread_create(&reader, NULL, from_computer, NULL))
		_exit(1);
	for (;;) {
		struct pollfd more = { app, POLLIN, 0 };
		ssize_t n = read(app, b, sizeof b);

		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0 || write_all(ep_in, b, n))
			break;
		if (say >= 0) {
			if (write_all(say, b, 1))
				break;
			close(say);
			say = -1;
		}
		/* Whole packets do not end the computer's read; an empty one does. */
		if (n % packet == 0 && poll(&more, 1, 0) == 0 && write(ep_in, b, 0) < 0)
			break;
	}
	_exit(0);
}

static void end_session(void)
{
	if (worker > 0) {
		kill(worker, SIGKILL);
		while (waitpid(worker, NULL, 0) < 0 && errno == EINTR)
			;
	}
	worker = -1;
	if (spoken[0] >= 0)
		close(spoken[0]);
	spoken[0] = -1;
	answered = 0;
}

/* The session of the last RESET starts once the application waits for one. */
static void admit(void)
{
	pid_t parent = getpid();

	if (!have_token || admitted || waiting < 0)
		return;
	if (pipe2(spoken, O_CLOEXEC | O_NONBLOCK) < 0) {
		spoken[0] = spoken[1] = -1;
		return;
	}
	worker = fork();
	if (worker == 0)
		session(waiting, spoken[1], parent);
	close(spoken[1]);
	spoken[1] = -1;
	close(waiting);
	waiting = -1;
	if (worker > 0)
		admitted = 1;
	else
		logmsg("cannot start a session: %m");
}

/* --- the control requests --- */

static enum phase phase(void)
{
	uint8_t c;

	if (!admitted)
		return RESETTING;
	if (!answered && spoken[0] >= 0 && read(spoken[0], &c, 1) == 1)
		answered = 1;
	return answered ? ACTIVE : READY;
}

static void stall(int ep0, const struct usb_ctrlrequest *s)
{
	/* the direction the request does not have */
	uint8_t c = 0;
	ssize_t n = s->bRequestType & USB_DIR_IN ? read(ep0, &c, 0) : write(ep0, &c, 0);

	(void)n;
}

static void setup(int ep0, const struct usb_ctrlrequest *s)
{
	uint8_t status[STATUS_LEN] = "JKV5";
	ssize_t n;

	if (s->bRequestType != 0xc1 || (s->bRequest != REQUEST_RESET && s->bRequest != REQUEST_STATUS) ||
	    le16toh(s->wValue) != PROTOCOL_MAJOR || le16toh(s->wIndex) != 0 || le16toh(s->wLength) < STATUS_LEN) {
		stall(ep0, s);
		return;
	}
	if (s->bRequest == REQUEST_RESET) {
		end_session();
		admitted = 0;
		have_token = getrandom(token, sizeof token, 0) == sizeof token;
		if (!have_token) {
			stall(ep0, s);
			return;
		}
	}
	status[4] = phase();
	if (have_token)
		memcpy(status + 8, token, sizeof token);
	n = write(ep0, status, sizeof status);
	(void)n;
	admit();
}

/* The function went or came: a session needs a new RESET. */
static void reconfigured(void)
{
	end_session();
	have_token = admitted = 0;
}

static int serve_ep0(int ep0)
{
	struct usb_functionfs_event e;
	ssize_t n = read(ep0, &e, sizeof e);

	/* EIDRM: a newer request replaced the one that waited for its answer. */
	if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EIDRM || errno == EL2HLT))
		return 0;
	if (n != sizeof e)
		return -1;
	switch (e.type) {
	case FUNCTIONFS_ENABLE:
	case FUNCTIONFS_DISABLE:
	case FUNCTIONFS_UNBIND:
		reconfigured();
		break;
	case FUNCTIONFS_SETUP:
		setup(ep0, &e.u.setup);
		break;
	}
	return 0;
}

static int listen_socket(void)
{
	struct sockaddr_un addr = { .sun_family = AF_UNIX, .sun_path = SOCK_PATH };
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

	unlink(SOCK_PATH);
	if (fd < 0 || bind(fd, (struct sockaddr *)&addr, sizeof addr) || chmod(SOCK_PATH, 0600) || listen(fd, 4))
		return -1;
	return fd;
}

int main(void)
{
	sigset_t blocked;
	int signals, listener, ep0;

	openlog("nkos-agent", LOG_PID | (isatty(2) ? LOG_PERROR : 0), LOG_DAEMON);
	signal(SIGPIPE, SIG_IGN);
	sigemptyset(&blocked);
	sigaddset(&blocked, SIGCHLD);
	sigaddset(&blocked, SIGTERM);
	sigaddset(&blocked, SIGINT);
	sigprocmask(SIG_BLOCK, &blocked, NULL);
	signals = signalfd(-1, &blocked, SFD_CLOEXEC);
	listener = listen_socket();
	ep0 = open(FFS_DIR "/ep0", O_RDWR | O_CLOEXEC);
	if (signals < 0 || listener < 0 || ep0 < 0 || !describe(ep0)) {
		logmsg("cannot set the USB function up: %m");
		return 1;
	}
	for (;;) {
		/* a connection that waits says nothing: only its end is of interest */
		struct pollfd p[] = {
			{ signals, POLLIN, 0 }, { ep0, POLLIN, 0 }, { listener, POLLIN, 0 }, { waiting, POLLRDHUP, 0 },
		};

		if (poll(p, 4, -1) < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (p[0].revents) {
			struct signalfd_siginfo s;

			if (read(signals, &s, sizeof s) != sizeof s || s.ssi_signo != SIGCHLD)
				break;
			/* The session is over; the computer notices and resets. */
			if (worker > 0 && waitpid(worker, NULL, WNOHANG) == worker)
				worker = -1;
		}
		if (p[1].revents && serve_ep0(ep0)) {
			logmsg("the USB control endpoint failed: %m");
			break;
		}
		if (p[3].revents && waiting == p[3].fd) {
			close(waiting);
			waiting = -1;
		}
		if (p[2].revents) {
			int fd = accept4(listener, NULL, NULL, SOCK_CLOEXEC);

			if (fd >= 0) {
				if (waiting >= 0)
					close(waiting);
				waiting = fd;
				admit();
			}
		}
	}
	end_session();
	unlink(SOCK_PATH);
	return 0;
}
