// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * nkos-uvc: the user-space half of the USB camera the NanoKVM presents to the
 * computer (configfs function uvc.0, created by S03usbdev).
 *
 * The UVC gadget function keeps the whole composite device off the bus until a
 * process opens its video node and subscribes to UVC_EVENT_SETUP; closing it
 * takes the keyboard and mouse off the bus too. So this small program, not the
 * application, owns the node for as long as the function exists, and a parent
 * process restarts it if it ever dies.
 *
 * It answers the computer's video-streaming requests (probe/commit over the
 * MJPEG frames S03usbdev configured), queues frames at the committed rate
 * while the computer streams, and takes JPEG frames from the application over
 * a Unix socket. The application learns from the same socket when the
 * computer starts and stops streaming and at which size and rate, so the
 * browser's camera runs only while the computer uses it. Without fresh frames
 * of the right size the computer gets a mid-grey picture.
 *
 * Socket protocol (/run/nkos-uvc.sock, stream, one client at a time):
 *   client -> nkos-uvc: frames, each a little-endian u32 length and a baseline
 *                       JPEG of exactly the streamed size;
 *   nkos-uvc -> client: lines "on WIDTH HEIGHT INTERVAL_100NS" and "off",
 *                       the current state first.
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include <linux/usb/ch9.h>
#include <linux/usb/g_uvc.h>
#include <linux/usb/video.h>
#include <linux/videodev2.h>

#define SOCK_PATH "/run/nkos-uvc.sock"
#define FUNC_DIR "/sys/kernel/config/usb_gadget/g0/functions/uvc.0"
#define NBUFS 4
#define MAX_FRAMES 8
#define MAX_INTERVALS 4
#define MAX_JPEG (4u << 20)
#define STALE_NS 2000000000LL /* a browser frame older than this gives way to grey */

struct frame {
	unsigned width, height;
	unsigned nint;
	uint32_t interval[MAX_INTERVALS]; /* 100 ns units, as the descriptors list them */
};

static struct frame frames[MAX_FRAMES];
static unsigned nframes;
static uint32_t max_payload;

static int vfd = -1, lfd = -1, cfd = -1, tfd = -1;
static struct uvc_streaming_control probe, commit;
static int pending_cs;      /* control a SET_CUR data stage is for, 0 if none */
static uint8_t error_code;  /* VC request error code control */
static unsigned ctrl_len; /* 26 bytes for UVC 1.0, 34 from UVC 1.1 (bcdUVC) */

static int streaming;
static unsigned cur_w, cur_h;
static uint32_t cur_interval;
static size_t buf_size;
static void *bufs[NBUFS];
static int buf_free[NBUFS];

/* Latest frame from the client, and the grey placeholder for the current size. */
static uint8_t *latest;
static size_t latest_len;
static int64_t latest_ns;
static uint8_t *grey;
static size_t grey_len;

/* Partial frame being read from the client. */
static uint8_t *rx;
static size_t rx_have, rx_need;
static uint8_t rx_hdr[4];
static size_t rx_hdr_have;

static void logmsg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void logmsg(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vsyslog(LOG_INFO, fmt, ap);
	va_end(ap);
}

static int64_t now_ns(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static uint32_t read_u32_file(const char *path, uint32_t def)
{
	char b[32];
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return def;
	ssize_t n = read(fd, b, sizeof(b) - 1);
	close(fd);
	if (n <= 0)
		return def;
	b[n] = 0;
	return (uint32_t)strtoul(b, NULL, 0);
}

/* ---- grey placeholder JPEG -------------------------------------------------
 * Baseline, 4:2:0, with the Huffman tables of ITU-T T.81 Annex K that encoders
 * write by default, so any decoder takes it. (The Windows Camera app brightens
 * a flat picture: it shows this grey, like any encoder's flat 128, as white.)
 * Every block is DC difference 0 and end of block, so it decodes to
 * level 0, grey 128 after the level shift. That makes every 16x16 MCU the same
 * 32 bits: luminance "00" "1010" four times, then chrominance "00" "00" twice.
 */
static const uint8_t annex_k_dht[] = {
	0xff, 0xc4, 0x01, 0xa2, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a,
	0x0b, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05, 0x05, 0x04, 0x04, 0x00, 0x00,
	0x01, 0x7d, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51,
	0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52,
	0xd1, 0xf0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26,
	0x27, 0x28, 0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47,
	0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67,
	0x68, 0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87,
	0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5,
	0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3,
	0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
	0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6,
	0xf7, 0xf8, 0xf9, 0xfa, 0x01, 0x00, 0x03, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a,
	0x0b, 0x11, 0x00, 0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01,
	0x02, 0x77, 0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07,
	0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33,
	0x52, 0xf0, 0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19,
	0x1a, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46,
	0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66,
	0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85,
	0x86, 0x87, 0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3,
	0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba,
	0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8,
	0xd9, 0xda, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6,
	0xf7, 0xf8, 0xf9, 0xfa,
};

static size_t make_grey(uint8_t *o, unsigned w, unsigned h)
{
	/* SOI, then DQT table 0 with all 64 entries 1 */
	static const uint8_t head[] = { 0xff, 0xd8, 0xff, 0xdb, 0x00, 0x43, 0x00 };
	/* SOS: Y on DC/AC tables 0, Cb and Cr on tables 1 */
	static const uint8_t sos[] = { 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3f, 0x00 };
	static const uint8_t mcu[4] = { 0x28, 0xa2, 0x8a, 0x00 };
	size_t n = 0;
	memcpy(o, head, sizeof(head));
	n += sizeof(head);
	memset(o + n, 1, 64);
	n += 64;
	const uint8_t sof[] = {
		0xff, 0xc0, 0x00, 0x11, 0x08, (uint8_t)(h >> 8), (uint8_t)h, (uint8_t)(w >> 8), (uint8_t)w,
		0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x00, 0x03, 0x11, 0x00,
	};
	memcpy(o + n, sof, sizeof(sof));
	n += sizeof(sof);
	memcpy(o + n, annex_k_dht, sizeof(annex_k_dht));
	n += sizeof(annex_k_dht);
	memcpy(o + n, sos, sizeof(sos));
	n += sizeof(sos);
	size_t mcus = (size_t)((w + 15) / 16) * ((h + 15) / 16);
	for (size_t i = 0; i < mcus; i++, n += 4)
		memcpy(o + n, mcu, 4);
	o[n++] = 0xff;
	o[n++] = 0xd9;
	return n;
}

/* A baseline JPEG of exactly w x h that ends with EOI. */
static int jpeg_ok(const uint8_t *p, size_t n, unsigned w, unsigned h)
{
	if (n < 4 || p[0] != 0xff || p[1] != 0xd8 || p[n - 2] != 0xff || p[n - 1] != 0xd9)
		return 0;
	size_t i = 2;
	while (i + 4 <= n) {
		if (p[i] != 0xff)
			return 0;
		uint8_t m = p[i + 1];
		if (m == 0xff) {
			i++;
			continue;
		}
		size_t len = (size_t)p[i + 2] << 8 | p[i + 3];
		if (m == 0xc0) {
			if (i + 9 > n)
				return 0;
			unsigned fh = (unsigned)p[i + 5] << 8 | p[i + 6];
			unsigned fw = (unsigned)p[i + 7] << 8 | p[i + 8];
			return fw == w && fh == h;
		}
		if ((m >= 0xc1 && m <= 0xcf && m != 0xc4 && m != 0xc8 && m != 0xcc) || m == 0xda)
			return 0; /* not baseline, or scan before a frame header */
		i += 2 + len;
	}
	return 0;
}

/* ---- client --------------------------------------------------------------- */

static void client_send(const char *line)
{
	if (cfd < 0)
		return;
	size_t len = strlen(line);
	if (send(cfd, line, len, MSG_NOSIGNAL | MSG_DONTWAIT) != (ssize_t)len) {
		close(cfd);
		cfd = -1;
	}
}

static void client_state(void)
{
	char b[64];
	if (streaming)
		snprintf(b, sizeof(b), "on %u %u %u\n", cur_w, cur_h, cur_interval);
	else
		snprintf(b, sizeof(b), "off\n");
	client_send(b);
}

static void client_read(void)
{
	for (;;) {
		ssize_t r;
		if (rx_hdr_have < 4) {
			r = recv(cfd, rx_hdr + rx_hdr_have, 4 - rx_hdr_have, MSG_DONTWAIT);
			if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
				return;
			if (r <= 0)
				goto drop;
			rx_hdr_have += (size_t)r;
			if (rx_hdr_have < 4)
				continue;
			rx_need = (size_t)rx_hdr[0] | (size_t)rx_hdr[1] << 8 | (size_t)rx_hdr[2] << 16 | (size_t)rx_hdr[3] << 24;
			if (rx_need == 0 || rx_need > MAX_JPEG) {
				logmsg("client frame of %zu bytes, closing", rx_need);
				goto drop;
			}
			rx_have = 0;
		}
		r = recv(cfd, rx + rx_have, rx_need - rx_have, MSG_DONTWAIT);
		if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
			return;
		if (r <= 0)
			goto drop;
		rx_have += (size_t)r;
		if (rx_have < rx_need)
			continue;
		rx_hdr_have = 0;
		/* Dropped, never truncated: a frame that does not fit or does not
		 * match the streamed size would break the computer's decoder. */
		if (streaming && rx_need <= buf_size && jpeg_ok(rx, rx_need, cur_w, cur_h)) {
			uint8_t *t = latest;
			latest = rx;
			rx = t;
			latest_len = rx_need;
			latest_ns = now_ns();
		}
	}
drop:
	close(cfd);
	cfd = -1;
	rx_hdr_have = 0;
}

static void client_accept(void)
{
	int c = accept4(lfd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
	if (c < 0)
		return;
	if (cfd >= 0)
		close(cfd); /* the newest client wins: a restarted application reconnects */
	cfd = c;
	rx_hdr_have = 0;
	latest_len = 0;
	client_state();
}

/* ---- streaming control ----------------------------------------------------- */

static void fill_ctrl(struct uvc_streaming_control *c, unsigned fi, unsigned ii)
{
	memset(c, 0, sizeof(*c));
	c->bmHint = 1;
	c->bFormatIndex = 1;
	c->bFrameIndex = (uint8_t)(fi + 1);
	c->dwFrameInterval = frames[fi].interval[ii];
	c->dwMaxVideoFrameSize = frames[fi].width * frames[fi].height;
	c->dwMaxPayloadTransferSize = max_payload;
	c->bmFramingInfo = 3;
	c->bPreferedVersion = 1;
	c->bMaxVersion = 1;
}

/* The nearest supported frame and interval to what the computer asked for. */
static void clamp_ctrl(struct uvc_streaming_control *dst, const struct uvc_streaming_control *req)
{
	unsigned fi = req->bFrameIndex >= 1 && req->bFrameIndex <= nframes ? req->bFrameIndex - 1u : 0;
	unsigned ii = 0;
	uint32_t best = UINT32_MAX;
	for (unsigned i = 0; i < frames[fi].nint; i++) {
		uint32_t d = frames[fi].interval[i] > req->dwFrameInterval ? frames[fi].interval[i] - req->dwFrameInterval
									    : req->dwFrameInterval - frames[fi].interval[i];
		if (d < best) {
			best = d;
			ii = i;
		}
	}
	fill_ctrl(dst, fi, ii);
}

static int set_format(void)
{
	struct v4l2_format f = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT };
	unsigned fi = commit.bFrameIndex - 1u;
	f.fmt.pix.width = frames[fi].width;
	f.fmt.pix.height = frames[fi].height;
	f.fmt.pix.pixelformat = V4L2_PIX_FMT_MJPEG;
	f.fmt.pix.field = V4L2_FIELD_NONE;
	if (ioctl(vfd, VIDIOC_S_FMT, &f) < 0) {
		logmsg("S_FMT %ux%u: %s", frames[fi].width, frames[fi].height, strerror(errno));
		return -1;
	}
	/*
	 * f_uvc sizes its requests from this interval: a frame is spread over
	 * interval / service interval requests, and that many plus 32 are queued
	 * at once. The shortest interval of the frame keeps the count under the
	 * DWC2 isochronous descriptor ring (S03usbdev); at a slower committed
	 * rate the frame goes out sooner and filler packets follow.
	 */
	uint32_t shortest = frames[fi].interval[0];
	for (unsigned i = 1; i < frames[fi].nint; i++)
		if (frames[fi].interval[i] < shortest)
			shortest = frames[fi].interval[i];
	struct v4l2_streamparm sp = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT };
	sp.parm.output.timeperframe.numerator = shortest;
	sp.parm.output.timeperframe.denominator = 10000000;
	if (ioctl(vfd, VIDIOC_S_PARM, &sp) < 0) {
		logmsg("S_PARM %u: %s", shortest, strerror(errno));
		return -1;
	}
	cur_w = f.fmt.pix.width;
	cur_h = f.fmt.pix.height;
	buf_size = f.fmt.pix.sizeimage;
	cur_interval = commit.dwFrameInterval;
	return 0;
}

static void respond(struct uvc_request_data *r)
{
	if (ioctl(vfd, UVCIOC_SEND_RESPONSE, r) < 0)
		logmsg("SEND_RESPONSE: %s", strerror(errno));
}

static void handle_setup(const struct usb_ctrlrequest *req)
{
	struct uvc_request_data r;
	memset(&r, 0, sizeof(r));
	r.length = -EL2HLT; /* stall unless answered below */
	pending_cs = 0;

	uint8_t intf = (uint8_t)(req->wIndex & 0xff);
	uint8_t entity = (uint8_t)(req->wIndex >> 8);
	uint8_t cs = (uint8_t)(req->wValue >> 8);
	uint16_t wlen = req->wLength;

	if ((req->bRequestType & USB_TYPE_MASK) != USB_TYPE_CLASS)
		goto out;

	if (intf == UVC_STRING_CONTROL_IDX) {
		/* No camera or processing controls: only the error code. */
		if (entity == 0 && cs == UVC_VC_REQUEST_ERROR_CODE_CONTROL) {
			if (req->bRequest == UVC_GET_CUR) {
				r.data[0] = error_code;
				r.length = 1;
			} else if (req->bRequest == UVC_GET_INFO) {
				r.data[0] = UVC_CONTROL_CAP_GET;
				r.length = 1;
			}
			goto out;
		}
		error_code = entity ? 0x06 /* invalid control */ : 0x05 /* invalid unit */;
		goto out;
	}

	if (cs != UVC_VS_PROBE_CONTROL && cs != UVC_VS_COMMIT_CONTROL) {
		error_code = 0x06;
		goto out;
	}
	error_code = 0;
	struct uvc_streaming_control *c = cs == UVC_VS_PROBE_CONTROL ? &probe : &commit;
	switch (req->bRequest) {
	case UVC_SET_CUR:
		pending_cs = cs;
		r.length = wlen; /* accept the data stage; UVC_EVENT_DATA follows */
		break;
	case UVC_GET_CUR:
		memcpy(r.data, c, ctrl_len);
		r.length = (int)ctrl_len;
		break;
	case UVC_GET_MIN:
	case UVC_GET_DEF: {
		struct uvc_streaming_control d;
		fill_ctrl(&d, 0, 0);
		memcpy(r.data, &d, ctrl_len);
		r.length = (int)ctrl_len;
		break;
	}
	case UVC_GET_MAX: {
		struct uvc_streaming_control d;
		fill_ctrl(&d, nframes - 1, frames[nframes - 1].nint - 1);
		memcpy(r.data, &d, ctrl_len);
		r.length = (int)ctrl_len;
		break;
	}
	case UVC_GET_RES:
		r.length = (int)ctrl_len; /* zeros */
		break;
	case UVC_GET_LEN:
		r.data[0] = (uint8_t)ctrl_len;
		r.length = 2;
		break;
	case UVC_GET_INFO:
		r.data[0] = UVC_CONTROL_CAP_GET | UVC_CONTROL_CAP_SET;
		r.length = 1;
		break;
	default:
		error_code = 0x07; /* invalid request */
		break;
	}
	if (r.length > (int)wlen)
		r.length = wlen;
out:
	respond(&r);
}

static void handle_data(const struct uvc_request_data *d)
{
	struct uvc_streaming_control req;
	memset(&req, 0, sizeof(req));
	memcpy(&req, d->data, d->length < (int)sizeof(req) ? (size_t)d->length : sizeof(req));
	if (pending_cs == UVC_VS_PROBE_CONTROL) {
		clamp_ctrl(&probe, &req);
	} else if (pending_cs == UVC_VS_COMMIT_CONTROL) {
		clamp_ctrl(&commit, &req);
		if (!streaming)
			set_format();
	}
	pending_cs = 0;
}

/* ---- buffers ----------------------------------------------------------------- */

static void free_buffers(void)
{
	for (int i = 0; i < NBUFS; i++) {
		if (bufs[i])
			munmap(bufs[i], buf_size);
		bufs[i] = NULL;
	}
	struct v4l2_requestbuffers rb = { .count = 0, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .memory = V4L2_MEMORY_MMAP };
	ioctl(vfd, VIDIOC_REQBUFS, &rb);
}

static void queue_buffer(int i)
{
	const uint8_t *src = grey;
	size_t len = grey_len;
	if (latest_len && now_ns() - latest_ns < STALE_NS) {
		src = latest;
		len = latest_len;
	}
	memcpy(bufs[i], src, len);
	struct v4l2_buffer b = { .index = (unsigned)i, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .memory = V4L2_MEMORY_MMAP };
	b.bytesused = (unsigned)len;
	b.field = V4L2_FIELD_NONE;
	if (ioctl(vfd, VIDIOC_QBUF, &b) < 0) {
		logmsg("QBUF: %s", strerror(errno));
		return;
	}
	buf_free[i] = 0;
}

static void stream_off(void)
{
	if (!streaming)
		return;
	int type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	ioctl(vfd, VIDIOC_STREAMOFF, &type);
	free_buffers();
	struct itimerspec its = { 0 };
	timerfd_settime(tfd, 0, &its, NULL);
	streaming = 0;
	latest_len = 0;
	logmsg("stream off");
	client_state();
}

static void stream_on(void)
{
	if (streaming)
		stream_off();
	if (!commit.bFrameIndex) {
		fill_ctrl(&commit, 0, 0);
	}
	if (set_format() < 0)
		return;
	grey_len = make_grey(grey, cur_w, cur_h);
	if (grey_len > buf_size) {
		logmsg("buffer of %zu bytes is too small", buf_size);
		return;
	}
	struct v4l2_requestbuffers rb = { .count = NBUFS, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .memory = V4L2_MEMORY_MMAP };
	if (ioctl(vfd, VIDIOC_REQBUFS, &rb) < 0 || rb.count != NBUFS) {
		logmsg("REQBUFS: %s", strerror(errno));
		return;
	}
	for (int i = 0; i < NBUFS; i++) {
		struct v4l2_buffer b = { .index = (unsigned)i, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .memory = V4L2_MEMORY_MMAP };
		if (ioctl(vfd, VIDIOC_QUERYBUF, &b) < 0) {
			logmsg("QUERYBUF: %s", strerror(errno));
			free_buffers();
			return;
		}
		bufs[i] = mmap(NULL, b.length, PROT_READ | PROT_WRITE, MAP_SHARED, vfd, b.m.offset);
		if (bufs[i] == MAP_FAILED) {
			bufs[i] = NULL;
			free_buffers();
			return;
		}
		buf_free[i] = 1;
	}
	streaming = 1;
	latest_len = 0;
	for (int i = 0; i < NBUFS; i++)
		queue_buffer(i);
	int type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	if (ioctl(vfd, VIDIOC_STREAMON, &type) < 0) {
		logmsg("STREAMON: %s", strerror(errno));
		streaming = 1; /* so stream_off cleans up */
		stream_off();
		return;
	}
	struct itimerspec its;
	its.it_interval.tv_sec = cur_interval / 10000000u;
	its.it_interval.tv_nsec = (long)(cur_interval % 10000000u) * 100;
	its.it_value = its.it_interval;
	timerfd_settime(tfd, 0, &its, NULL);
	logmsg("stream on %ux%u, %u us per frame", cur_w, cur_h, cur_interval / 10);
	client_state();
}

static void dequeue_all(void)
{
	for (;;) {
		struct v4l2_buffer b = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .memory = V4L2_MEMORY_MMAP };
		if (ioctl(vfd, VIDIOC_DQBUF, &b) < 0)
			return;
		if (b.index < NBUFS)
			buf_free[b.index] = 1;
	}
}

static void tick(void)
{
	uint64_t n;
	if (read(tfd, &n, sizeof(n)) < 0 || !streaming)
		return;
	dequeue_all();
	for (int i = 0; i < NBUFS; i++)
		if (buf_free[i]) {
			queue_buffer(i);
			break;
		}
}

/* ---- video node ---------------------------------------------------------------- */

/* The gadget's node is the one video device with a function_name attribute:
 * other video drivers are never opened, opening some starts hardware. */
static int find_node(void)
{
	DIR *d = opendir("/sys/class/video4linux");
	if (!d)
		return -1;
	struct dirent *e;
	int fd = -1;
	while ((e = readdir(d))) {
		if (strncmp(e->d_name, "video", 5))
			continue;
		char p[320];
		snprintf(p, sizeof(p), "/sys/class/video4linux/%s/function_name", e->d_name);
		if (access(p, F_OK))
			continue;
		snprintf(p, sizeof(p), "/dev/%s", e->d_name);
		int f = open(p, O_RDWR | O_NONBLOCK | O_CLOEXEC);
		if (f < 0)
			continue;
		struct v4l2_capability cap;
		if (ioctl(f, VIDIOC_QUERYCAP, &cap) == 0 && !strcmp((char *)cap.driver, "g_uvc")) {
			fd = f;
			break;
		}
		close(f);
	}
	closedir(d);
	return fd;
}

static int load_frames(void)
{
	nframes = 0;
	for (unsigned i = 0; i < MAX_FRAMES; i++) {
		struct v4l2_frmsizeenum fs = { .index = i, .pixel_format = V4L2_PIX_FMT_MJPEG };
		if (ioctl(vfd, VIDIOC_ENUM_FRAMESIZES, &fs) < 0)
			break;
		struct frame *f = &frames[nframes];
		f->width = fs.discrete.width;
		f->height = fs.discrete.height;
		f->nint = 0;
		for (unsigned j = 0; j < MAX_INTERVALS; j++) {
			struct v4l2_frmivalenum fi = { .index = j, .pixel_format = V4L2_PIX_FMT_MJPEG,
						       .width = f->width, .height = f->height };
			if (ioctl(vfd, VIDIOC_ENUM_FRAMEINTERVALS, &fi) < 0)
				break;
			/* discrete.numerator/denominator seconds -> 100 ns */
			f->interval[f->nint++] = (uint32_t)((uint64_t)fi.discrete.numerator * 10000000u / fi.discrete.denominator);
		}
		if (f->nint)
			nframes++;
	}
	return nframes ? 0 : -1;
}

static int attach(void)
{
	vfd = find_node();
	if (vfd < 0)
		return -1;
	if (load_frames() < 0) {
		logmsg("no MJPEG frames on the video node");
		close(vfd);
		vfd = -1;
		return -1;
	}
	max_payload = read_u32_file(FUNC_DIR "/streaming_maxpacket", 1024);
	ctrl_len = read_u32_file(FUNC_DIR "/control/header/h/bcdUVC", 0x0110) >= 0x0110 ? 34 : 26;
	static const unsigned ev[] = { UVC_EVENT_CONNECT, UVC_EVENT_DISCONNECT, UVC_EVENT_STREAMON,
				       UVC_EVENT_STREAMOFF, UVC_EVENT_DATA, UVC_EVENT_SETUP };
	for (unsigned i = 0; i < sizeof(ev) / sizeof(ev[0]); i++) {
		struct v4l2_event_subscription s = { .type = ev[i] };
		if (ioctl(vfd, VIDIOC_SUBSCRIBE_EVENT, &s) < 0) {
			logmsg("SUBSCRIBE_EVENT %u: %s", ev[i], strerror(errno));
			close(vfd);
			vfd = -1;
			return -1;
		}
	}
	fill_ctrl(&probe, 0, 0);
	fill_ctrl(&commit, 0, 0);
	logmsg("attached, %u frame sizes, %u-byte payloads", nframes, max_payload);
	return 0;
}

static void detach(void)
{
	stream_off();
	if (vfd >= 0)
		close(vfd);
	vfd = -1;
}

static void handle_events(void)
{
	struct v4l2_event v;
	while (ioctl(vfd, VIDIOC_DQEVENT, &v) == 0) {
		struct uvc_event *u = (void *)&v.u.data;
		switch (v.type) {
		case UVC_EVENT_SETUP:
			handle_setup(&u->req);
			break;
		case UVC_EVENT_DATA:
			handle_data(&u->data);
			break;
		case UVC_EVENT_STREAMON:
			stream_on();
			break;
		/* DISCONNECT comes with every bus reset as well, while the
		 * computer enumerates: the node stays open, as closing it would
		 * take the whole composite device off the bus. */
		case UVC_EVENT_STREAMOFF:
		case UVC_EVENT_DISCONNECT:
			stream_off();
			break;
		default:
			break;
		}
	}
}

static int run(void)
{
	signal(SIGPIPE, SIG_IGN);
	latest = malloc(MAX_JPEG);
	rx = malloc(MAX_JPEG);
	grey = malloc(MAX_JPEG);
	tfd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
	lfd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (!latest || !rx || !grey || tfd < 0 || lfd < 0)
		return 1;
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	strcpy(a.sun_path, SOCK_PATH);
	unlink(SOCK_PATH);
	if (bind(lfd, (struct sockaddr *)&a, sizeof(a)) < 0 || chmod(SOCK_PATH, 0600) < 0 || listen(lfd, 2) < 0) {
		logmsg("%s: %s", SOCK_PATH, strerror(errno));
		return 1;
	}
	int absent = 0;
	for (;;) {
		if (vfd < 0) {
			/* usb-uvc starts this after the gadget is bound and stops
			 * it before unbinding; the node can lag the bind a little.
			 * A node gone for 5 s means the gadget was unbound under
			 * us: leave, and the parent with us. */
			if (attach() < 0) {
				if (++absent > 50) {
					logmsg("no UVC gadget video node, exiting");
					return 0;
				}
				usleep(100000);
				continue;
			}
			absent = 0;
		}
		struct pollfd p[4] = {
			{ .fd = vfd, .events = POLLPRI | POLLOUT },
			{ .fd = tfd, .events = POLLIN },
			{ .fd = lfd, .events = POLLIN },
			{ .fd = cfd, .events = POLLIN },
		};
		if (!streaming)
			p[0].events = POLLPRI;
		if (poll(p, 4, -1) < 0) {
			if (errno == EINTR)
				continue;
			return 1;
		}
		/* An unregistered node polls as ERR|HUP|PRI; the queue alone
		 * reports ERR after a disconnect, with the events to explain it. */
		if (p[0].revents & (POLLHUP | POLLNVAL)) {
			logmsg("video node gone");
			detach();
			continue;
		}
		if (p[0].revents & POLLPRI)
			handle_events();
		if (p[0].revents & POLLOUT)
			dequeue_all();
		if ((p[0].revents & POLLERR) && streaming)
			stream_off();
		if (p[1].revents & POLLIN)
			tick();
		if (p[2].revents & POLLIN)
			client_accept();
		if (cfd >= 0 && (p[3].revents & (POLLIN | POLLHUP | POLLERR)))
			client_read();
	}
}

static volatile sig_atomic_t stopping;
static volatile pid_t worker;

static void on_term(int sig)
{
	(void)sig;
	stopping = 1;
	if (worker > 0)
		kill(worker, SIGTERM);
}

int main(void)
{
	/* A dead nkos-uvc takes every USB function off the bus: the parent only
	 * restarts the worker. SIGTERM to the parent stops both; the parent also
	 * leaves when the worker leaves on its own. */
	openlog("nkos-uvc", LOG_PID | (isatty(2) ? LOG_PERROR : 0), LOG_DAEMON);
	struct sigaction sa = { .sa_handler = on_term };
	sigemptyset(&sa.sa_mask);
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	while (!stopping) {
		pid_t pid = fork();
		if (pid < 0)
			return 1;
		if (pid == 0) {
			signal(SIGTERM, SIG_DFL);
			signal(SIGINT, SIG_DFL);
			return run();
		}
		worker = pid;
		if (stopping)
			kill(pid, SIGTERM);
		int st;
		while (waitpid(pid, &st, 0) < 0 && errno == EINTR)
			;
		worker = 0;
		if (stopping || (WIFEXITED(st) && WEXITSTATUS(st) == 0))
			break;
		logmsg("worker died (status 0x%x), restarting", st);
		sleep(1);
	}
	unlink(SOCK_PATH);
	return 0;
}
