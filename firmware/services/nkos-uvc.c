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
 * formats and frames S03usbdev configured: MJPEG, H.264 and YUYV), queues
 * frames while the computer streams (MJPEG and YUYV at the committed rate,
 * H.264 as they come), and takes frames from the application over a Unix
 * socket. The application learns from the same socket when the computer
 * starts and stops streaming and in which format, size and rate, so the
 * browser's camera runs only while the computer uses it. Without fresh frames
 * of the right format and size the computer gets a mid-grey picture.
 *
 * Socket protocol (/run/nkos-uvc.sock, stream, one client at a time):
 *   client -> nkos-uvc: frames, each a little-endian u32 length and then
 *                       mjpeg: a baseline JPEG,
 *                       h264:  an Annex B access unit, either a key frame
 *                              (SPS, PPS and an IDR picture) or a frame that
 *                              depends on the frames before it. Each goes to
 *                              the computer once, in the order received; while
 *                              the USB queue is full nothing more is read,
 *                       yuyv:  width * height * 2 bytes of YUYV 4:2:2,
 *                       always of exactly the streamed size;
 *   nkos-uvc -> client: lines "on FORMAT WIDTH HEIGHT INTERVAL_100NS" and
 *                       "off", the current state first, and "key": the next
 *                       H.264 frame must be a key frame (after "on", after a
 *                       frame that was dropped or lost on USB, and after grey).
 *                       Until it comes, dependent frames are dropped.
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
#define READY_PATH "/run/nkos-uvc/ready"
#define FUNC_DIR "/sys/kernel/config/usb_gadget/g0/functions/uvc.0"
#define NBUFS 4
#define MAX_FORMATS 4
#define MAX_FRAMES 16 /* per format */
#define MAX_INTERVALS 8
#define MAX_FRAME (4u << 20)
#define STALE_NS 2000000000LL /* a browser frame older than this gives way to grey */
/*
 * f_uvc sizes its requests from the interval VIDIOC_S_PARM sets: a frame is
 * spread over interval / service interval requests, and that many plus 32 are
 * queued at once. The DWC2 isochronous descriptor ring has 256 entries and
 * drops what does not fit. 1/30 s at 250 us is 134 + 32 requests, so this one
 * interval is used for YUYV: at a slower committed rate the frame goes out
 * sooner and filler packets follow, and a frame larger than 134 packets takes
 * more of them.
 */
#define REQUEST_INTERVAL 333333
/*
 * MJPEG and H.264 use full packets and finish before the next camera picture.
 * At 1/30 s every H.264 frame, however small, would take 33.5 ms on the bus,
 * longer than a frame lasts at 30 frames per second.
 */
#define FAST_REQUEST_INTERVAL 50000
/* A lost key-frame request is repeated while dependent frames keep coming. */
#define KEY_RETRY_NS 500000000LL

enum kind { MJPEG, H264, YUYV };
static const char *const kind_name[] = { "mjpeg", "h264", "yuyv" };

struct frame {
	unsigned width, height;
	uint32_t size; /* the kernel's buffer for one frame */
	unsigned nint;
	uint32_t interval[MAX_INTERVALS]; /* 100 ns units, as the descriptors list them */
};

struct format {
	enum kind kind;
	uint32_t fcc;
	unsigned nframes;
	struct frame frames[MAX_FRAMES];
};

static struct format formats[MAX_FORMATS];
static unsigned nformats;
static uint32_t max_payload;

static int vfd = -1, lfd = -1, cfd = -1, tfd = -1;
static struct uvc_streaming_control probe, commit;
static int pending_cs;      /* control a SET_CUR data stage is for, 0 if none */
static uint8_t error_code;  /* VC request error code control */
static unsigned ctrl_len; /* 26 bytes for UVC 1.0, 34 from UVC 1.1 (bcdUVC) */

static int streaming;
static enum kind cur_kind;
static unsigned cur_w, cur_h;
static uint32_t cur_interval;
static size_t buf_size;
static void *bufs[NBUFS];
static int buf_free[NBUFS];

/* Latest frame from the client, and the grey placeholder for the current size. */
static uint8_t *latest;
static size_t latest_len;
static int64_t latest_ns;
static int64_t jpeg_due, jpeg_alarm, queued_picture_ns;
static int queued_fresh;
static uint8_t *grey;
static size_t grey_len;

/* Partial frame being read from the client. */
static uint8_t *rx;
static size_t rx_have, rx_need;
static uint8_t rx_hdr[4];
static size_t rx_hdr_have;

/* H.264 goes out once and in order: a frame may depend on the one before. */
static int rx_ready;         /* the whole frame in rx waits for a free buffer */
static int need_key;         /* the chain is broken: only a key frame is taken */
static int h264_live;        /* the client's pictures go out, not grey */
static int64_t h264_ns;      /* when the last one was queued */
static int64_t key_asked_ns; /* when "key" was last sent */
static unsigned h264_frames, h264_keys, h264_lost, h264_asked;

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

/* ---- H.264 ------------------------------------------------------------------- */

struct bits {
	uint8_t *p; /* RBSP being written */
	size_t n;   /* whole bytes */
	unsigned acc, have;
};

static void put(struct bits *b, uint32_t v, unsigned n)
{
	while (n--) {
		b->acc = b->acc << 1 | ((v >> n) & 1);
		if (++b->have == 8) {
			b->p[b->n++] = (uint8_t)b->acc;
			b->acc = b->have = 0;
		}
	}
}

static void put_ue(struct bits *b, uint32_t v)
{
	unsigned len = 0;
	for (uint32_t x = v + 1; x; x >>= 1)
		len++;
	put(b, 0, len - 1);
	put(b, v + 1, len);
}

static void put_trailing(struct bits *b)
{
	put(b, 1, 1);
	while (b->have)
		put(b, 0, 1);
}

/* A NAL unit: start code, header, the RBSP with emulation prevention. */
static size_t put_nal(uint8_t *o, uint8_t header, const uint8_t *rbsp, size_t n)
{
	size_t k = 0;
	unsigned zeros = 0;
	o[k++] = 0, o[k++] = 0, o[k++] = 0, o[k++] = 1, o[k++] = header;
	for (size_t i = 0; i < n; i++) {
		if (zeros >= 2 && rbsp[i] <= 3) {
			o[k++] = 3;
			zeros = 0;
		}
		o[k++] = rbsp[i];
		zeros = rbsp[i] ? 0 : zeros + 1;
	}
	return k;
}

/*
 * Grey for H.264: SPS, PPS and one IDR slice, Baseline profile, CAVLC. Every
 * macroblock is I_16x16 with DC prediction and no residual, so with no
 * neighbours, or grey ones, it predicts 128 in luma and chroma. That makes
 * each macroblock the same 8 bits: mb_type 3 "00100", chroma prediction DC
 * "1", mb_qp_delta 0 "1", and the luma DC block with no coefficients "1".
 * Sizes that are not multiples of 16 are cropped. `scratch` holds the RBSP.
 */
static size_t make_grey_h264(uint8_t *o, uint8_t *scratch, unsigned w, unsigned h)
{
	unsigned mw = (w + 15) / 16, mh = (h + 15) / 16;
	size_t n = 0;
	struct bits b = { .p = scratch };

	put(&b, 66, 8);   /* profile_idc: Baseline */
	put(&b, 0xc0, 8); /* constraint_set0 and 1: Constrained Baseline */
	put(&b, 40, 8);   /* level_idc 4.0: 8192 macroblocks, 1920x1080 at 30 */
	put_ue(&b, 0);    /* seq_parameter_set_id */
	put_ue(&b, 0);    /* log2_max_frame_num_minus4 */
	put_ue(&b, 2);    /* pic_order_cnt_type */
	put_ue(&b, 1);    /* max_num_ref_frames */
	put(&b, 0, 1);    /* gaps_in_frame_num_value_allowed_flag */
	put_ue(&b, mw - 1);
	put_ue(&b, mh - 1);
	put(&b, 1, 1); /* frame_mbs_only_flag */
	put(&b, 1, 1); /* direct_8x8_inference_flag */
	int crop = mw * 16 != w || mh * 16 != h;
	put(&b, (uint32_t)crop, 1);
	if (crop) { /* in units of 2 samples for 4:2:0 */
		put_ue(&b, 0);
		put_ue(&b, (mw * 16 - w) / 2);
		put_ue(&b, 0);
		put_ue(&b, (mh * 16 - h) / 2);
	}
	put(&b, 0, 1); /* vui_parameters_present_flag */
	put_trailing(&b);
	n += put_nal(o + n, 0x67, b.p, b.n);

	b = (struct bits){ .p = scratch };
	put_ue(&b, 0); /* pic_parameter_set_id */
	put_ue(&b, 0); /* seq_parameter_set_id */
	put(&b, 0, 1); /* entropy_coding_mode_flag: CAVLC */
	put(&b, 0, 1); /* bottom_field_pic_order_in_frame_present_flag */
	put_ue(&b, 0); /* num_slice_groups_minus1 */
	put_ue(&b, 0); /* num_ref_idx_l0_default_active_minus1 */
	put_ue(&b, 0); /* num_ref_idx_l1_default_active_minus1 */
	put(&b, 0, 3); /* weighted_pred_flag, weighted_bipred_idc */
	put_ue(&b, 0); /* pic_init_qp_minus26 (se 0) */
	put_ue(&b, 0); /* pic_init_qs_minus26 (se 0) */
	put_ue(&b, 0); /* chroma_qp_index_offset (se 0) */
	put(&b, 0, 3); /* deblocking_filter_control_present, constrained_intra_pred, redundant_pic_cnt_present */
	put_trailing(&b);
	n += put_nal(o + n, 0x68, b.p, b.n);

	b = (struct bits){ .p = scratch };
	put_ue(&b, 0); /* first_mb_in_slice */
	put_ue(&b, 7); /* slice_type: I, all slices */
	put_ue(&b, 0); /* pic_parameter_set_id */
	put(&b, 0, 4); /* frame_num */
	put_ue(&b, 0); /* idr_pic_id */
	put(&b, 0, 2); /* no_output_of_prior_pics_flag, long_term_reference_flag */
	put_ue(&b, 0); /* slice_qp_delta (se 0) */
	for (size_t i = 0; i < (size_t)mw * mh; i++)
		put(&b, 0x27, 8);
	put_trailing(&b);
	n += put_nal(o + n, 0x65, b.p, b.n);
	return n;
}

struct reader {
	const uint8_t *p;
	size_t n, pos; /* in bits */
	int bad;
};

static uint32_t get(struct reader *r, unsigned n)
{
	uint32_t v = 0;
	while (n--) {
		if (r->pos >= r->n) {
			r->bad = 1;
			return 0;
		}
		v = v << 1 | ((r->p[r->pos / 8] >> (7 - r->pos % 8)) & 1);
		r->pos++;
	}
	return v;
}

static uint32_t get_ue(struct reader *r)
{
	unsigned zeros = 0;
	while (!get(r, 1)) {
		if (r->bad || ++zeros > 31) {
			r->bad = 1;
			return 0;
		}
	}
	return ((1u << zeros) - 1) + get(r, zeros);
}

static int32_t get_se(struct reader *r)
{
	uint32_t k = get_ue(r);
	return k & 1 ? (int32_t)((k + 1) / 2) : -(int32_t)(k / 2);
}

/* The picture size an SPS (RBSP after the NAL header) describes; 0 if none. */
static int sps_size(const uint8_t *rbsp, size_t n, unsigned *w, unsigned *h)
{
	struct reader r = { .p = rbsp, .n = n * 8 };
	unsigned profile = get(&r, 8);
	get(&r, 16); /* constraint flags, level_idc */
	get_ue(&r);  /* seq_parameter_set_id */
	unsigned chroma = 1, separate = 0;
	if (profile == 100 || profile == 110 || profile == 122 || profile == 244 || profile == 44 || profile == 83 ||
	    profile == 86 || profile == 118 || profile == 128 || profile == 138 || profile == 139 || profile == 134 ||
	    profile == 135) {
		chroma = get_ue(&r);
		if (chroma == 3)
			separate = get(&r, 1);
		get_ue(&r); /* bit_depth_luma_minus8 */
		get_ue(&r); /* bit_depth_chroma_minus8 */
		get(&r, 1); /* qpprime_y_zero_transform_bypass_flag */
		if (get(&r, 1)) { /* seq_scaling_matrix_present_flag */
			for (unsigned i = 0; i < (chroma != 3 ? 8u : 12u); i++) {
				if (!get(&r, 1))
					continue;
				int last = 8, next = 8;
				for (unsigned j = 0; j < (i < 6 ? 16u : 64u) && next; j++) {
					next = (last + get_se(&r) + 256) % 256;
					last = next ? next : last;
				}
			}
		}
	}
	get_ue(&r); /* log2_max_frame_num_minus4 */
	uint32_t poc = get_ue(&r);
	if (poc == 0) {
		get_ue(&r);
	} else if (poc == 1) {
		get(&r, 1);
		get_se(&r);
		get_se(&r);
		uint32_t cycle = get_ue(&r);
		for (uint32_t i = 0; i < cycle && !r.bad; i++)
			get_se(&r);
	}
	get_ue(&r); /* max_num_ref_frames */
	get(&r, 1); /* gaps_in_frame_num_value_allowed_flag */
	uint32_t mw = get_ue(&r) + 1, mh = get_ue(&r) + 1;
	unsigned frame_mbs_only = get(&r, 1);
	if (!frame_mbs_only)
		get(&r, 1); /* mb_adaptive_frame_field_flag */
	get(&r, 1); /* direct_8x8_inference_flag */
	uint32_t cl = 0, cr = 0, ct = 0, cb = 0;
	if (get(&r, 1)) {
		cl = get_ue(&r);
		cr = get_ue(&r);
		ct = get_ue(&r);
		cb = get_ue(&r);
	}
	if (r.bad || mw > 512 || mh > 512)
		return 0;
	unsigned array_type = separate ? 0 : chroma;
	unsigned ux = array_type == 1 || array_type == 2 ? 2 : 1;
	unsigned uy = (array_type == 1 ? 2 : 1) * (2 - frame_mbs_only);
	uint64_t fw = (uint64_t)mw * 16, fh = (uint64_t)mh * 16 * (2 - frame_mbs_only);
	if ((uint64_t)ux * (cl + cr) >= fw || (uint64_t)uy * (ct + cb) >= fh)
		return 0;
	*w = (unsigned)(fw - (uint64_t)ux * (cl + cr));
	*h = (unsigned)(fh - (uint64_t)uy * (ct + cb));
	return 1;
}

/*
 * An Annex B access unit of exactly w x h: a key frame (an SPS and an IDR
 * picture) or one that depends on earlier frames (slices of a non-IDR
 * picture; its SPS, if it repeats one, is checked the same way).
 */
enum { H264_BAD, H264_KEY, H264_DELTA };

static int h264_kind(const uint8_t *p, size_t n, unsigned w, unsigned h)
{
	int sps = 0, idr = 0, slice = 0;
	size_t i = 0;
	if (n < 4 || p[0] || p[1] || !(p[2] == 1 || (p[2] == 0 && p[3] == 1)))
		return H264_BAD;
	while (i + 3 < n) {
		/* the next start code */
		if (!(p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1)) {
			i++;
			continue;
		}
		size_t s = i + 3, e = s;
		while (e + 2 < n && !(p[e] == 0 && p[e + 1] == 0 && (p[e + 2] == 1 || p[e + 2] == 0)))
			e++;
		if (e + 2 >= n)
			e = n;
		if (s < e) {
			unsigned type = p[s] & 0x1f;
			if (type == 5)
				idr = 1;
			if (type == 1)
				slice = 1;
			if (type >= 2 && type <= 4)
				return H264_BAD; /* data partitioning: no decoder here takes it */
			if (type == 7 && !sps) {
				uint8_t rbsp[256];
				size_t k = 0;
				unsigned zeros = 0;
				for (size_t j = s + 1; j < e && k < sizeof(rbsp); j++) {
					if (zeros >= 2 && p[j] == 3) {
						zeros = 0;
						continue;
					}
					rbsp[k++] = p[j];
					zeros = p[j] ? 0 : zeros + 1;
				}
				unsigned sw, sh;
				if (!sps_size(rbsp, k, &sw, &sh) || sw != w || sh != h)
					return H264_BAD;
				sps = 1;
			}
		}
		i = e;
	}
	if (idr)
		return sps && !slice ? H264_KEY : H264_BAD;
	return slice ? H264_DELTA : H264_BAD;
}

/* ---- per format -------------------------------------------------------------- */

static int frame_ok(const uint8_t *p, size_t n)
{
	switch (cur_kind) {
	case MJPEG:
		return jpeg_ok(p, n, cur_w, cur_h);
	case H264:
		return h264_kind(p, n, cur_w, cur_h) != H264_BAD;
	case YUYV:
		return n == (size_t)cur_w * cur_h * 2;
	}
	return 0;
}

static uint8_t *scratch;

static size_t make_placeholder(uint8_t *o)
{
	switch (cur_kind) {
	case MJPEG:
		return make_grey(o, cur_w, cur_h);
	case H264:
		return make_grey_h264(o, scratch, cur_w, cur_h);
	case YUYV: /* Y, U, Y, V all 128 */
		memset(o, 0x80, (size_t)cur_w * cur_h * 2);
		return (size_t)cur_w * cur_h * 2;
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
		snprintf(b, sizeof(b), "on %s %u %u %u\n", kind_name[cur_kind], cur_w, cur_h, cur_interval);
	else
		snprintf(b, sizeof(b), "off\n");
	client_send(b);
}

static int queue_data(int i, const uint8_t *src, size_t len);

/* The chain is broken here: a frame still waiting belongs to the old one. */
static void ask_key(void)
{
	need_key = 1;
	rx_ready = 0;
	key_asked_ns = now_ns();
	h264_asked++;
	client_send("key\n");
}

/* Hand the waiting H.264 frame to the kernel once it has a free buffer. */
static void h264_pump(void)
{
	if (!rx_ready)
		return;
	for (int i = 0; i < NBUFS; i++) {
		if (!buf_free[i])
			continue;
		rx_ready = 0;
		if (queue_data(i, rx, rx_need) < 0) {
			ask_key();
			return;
		}
		h264_live = 1;
		h264_ns = now_ns();
		h264_frames++;
		return;
	}
}

/* A whole H.264 frame is in rx. One that cannot go out breaks the chain. */
static void h264_frame(void)
{
	int kind = rx_need <= buf_size ? h264_kind(rx, rx_need, cur_w, cur_h) : H264_BAD;
	if (kind != H264_KEY && (need_key || kind == H264_BAD)) {
		/* Frames encoded before the request arrived are still on the way. */
		if (!need_key || now_ns() - key_asked_ns > KEY_RETRY_NS)
			ask_key();
		return;
	}
	if (kind == H264_KEY)
		h264_keys++;
	need_key = 0;
	rx_ready = 1;
	h264_pump();
}

static void client_read(void)
{
	/* The frame in rx goes out first; a client that left meanwhile is dropped. */
	if (rx_ready)
		goto drop;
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
			if (rx_need == 0 || rx_need > MAX_FRAME) {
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
		 * match the streamed format and size would break the computer's
		 * decoder. */
		if (streaming && cur_kind == H264) {
			h264_frame();
			if (cfd < 0)
				return;
			if (rx_ready)
				return; /* reading goes on when the frame is queued */
		} else if (streaming && rx_need <= buf_size && frame_ok(rx, rx_need)) {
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
	rx_ready = 0;
	need_key = 1;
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
	rx_ready = 0;
	need_key = 1; /* a new client starts with a key frame */
	client_state();
	if (streaming && cur_kind == H264)
		ask_key();
}

/* ---- streaming control ----------------------------------------------------- */

/* fmt and fi count from 0, the descriptors' indexes from 1. */
static void fill_ctrl(struct uvc_streaming_control *c, unsigned fmt, unsigned fi, unsigned ii)
{
	const struct frame *f = &formats[fmt].frames[fi];
	memset(c, 0, sizeof(*c));
	c->bmHint = 1;
	c->bFormatIndex = (uint8_t)(fmt + 1);
	c->bFrameIndex = (uint8_t)(fi + 1);
	c->dwFrameInterval = f->interval[ii];
	c->dwMaxVideoFrameSize = f->size;
	c->dwMaxPayloadTransferSize = max_payload;
	c->bmFramingInfo = 3;
	c->bPreferedVersion = 1;
	c->bMaxVersion = 1;
}

/* The format the computer asked for, its nearest frame and interval. */
static void clamp_ctrl(struct uvc_streaming_control *dst, const struct uvc_streaming_control *req)
{
	unsigned fmt = req->bFormatIndex >= 1 && req->bFormatIndex <= nformats ? req->bFormatIndex - 1u : 0;
	const struct format *F = &formats[fmt];
	unsigned fi = req->bFrameIndex >= 1 && req->bFrameIndex <= F->nframes ? req->bFrameIndex - 1u : 0;
	unsigned ii = 0;
	uint32_t best = UINT32_MAX;
	for (unsigned i = 0; i < F->frames[fi].nint; i++) {
		uint32_t v = F->frames[fi].interval[i];
		uint32_t d = v > req->dwFrameInterval ? v - req->dwFrameInterval : req->dwFrameInterval - v;
		if (d < best) {
			best = d;
			ii = i;
		}
	}
	fill_ctrl(dst, fmt, fi, ii);
}

static int set_format(void)
{
	struct v4l2_format f = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT };
	const struct format *F = &formats[commit.bFormatIndex - 1u];
	const struct frame *fr = &F->frames[commit.bFrameIndex - 1u];
	f.fmt.pix.width = fr->width;
	f.fmt.pix.height = fr->height;
	f.fmt.pix.pixelformat = F->fcc;
	f.fmt.pix.field = V4L2_FIELD_NONE;
	if (ioctl(vfd, VIDIOC_S_FMT, &f) < 0) {
		logmsg("S_FMT %s %ux%u: %s", kind_name[F->kind], fr->width, fr->height, strerror(errno));
		return -1;
	}
	struct v4l2_streamparm sp = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT };
	sp.parm.output.timeperframe.numerator = F->kind == YUYV ? REQUEST_INTERVAL : FAST_REQUEST_INTERVAL;
	sp.parm.output.timeperframe.denominator = 10000000;
	if (ioctl(vfd, VIDIOC_S_PARM, &sp) < 0) {
		logmsg("S_PARM: %s", strerror(errno));
		return -1;
	}
	cur_kind = F->kind;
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
		fill_ctrl(&d, c->bFormatIndex - 1u, 0, 0);
		memcpy(r.data, &d, ctrl_len);
		r.length = (int)ctrl_len;
		break;
	}
	case UVC_GET_MAX: {
		struct uvc_streaming_control d;
		const struct format *F = &formats[c->bFormatIndex - 1u];
		fill_ctrl(&d, c->bFormatIndex - 1u, F->nframes - 1, F->frames[F->nframes - 1].nint - 1);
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

static int queue_data(int i, const uint8_t *src, size_t len)
{
	memcpy(bufs[i], src, len);
	struct v4l2_buffer b = { .index = (unsigned)i, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .memory = V4L2_MEMORY_MMAP };
	b.bytesused = (unsigned)len;
	if (cur_kind != YUYV) {
		int64_t ns = now_ns();
		b.timestamp.tv_sec = ns / 1000000000LL;
		b.timestamp.tv_usec = ns % 1000000000LL / 1000;
	}
	b.field = V4L2_FIELD_NONE;
	if (ioctl(vfd, VIDIOC_QBUF, &b) < 0) {
		logmsg("QBUF: %s", strerror(errno));
		return -1;
	}
	buf_free[i] = 0;
	return 0;
}

/* The newest MJPEG or YUYV frame, or grey; for H.264 always grey. */
static int queue_buffer(int i)
{
	if (latest_len && now_ns() - latest_ns < STALE_NS)
		return queue_data(i, latest, latest_len);
	return queue_data(i, grey, grey_len);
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
	rx_ready = 0;
	if (cur_kind == H264)
		logmsg("stream off: %u H.264 frames, %u key; %u lost on USB, %u key requests", h264_frames, h264_keys,
		       h264_lost, h264_asked);
	else
		logmsg("stream off");
	client_state();
}

static void stream_on(void)
{
	if (streaming)
		stream_off();
	if (!commit.bFrameIndex)
		fill_ctrl(&commit, 0, 0, 0);
	if (set_format() < 0)
		return;
	grey_len = make_placeholder(grey);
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
	rx_ready = h264_live = 0;
	need_key = 1;
	h264_frames = h264_keys = h264_lost = h264_asked = 0;
	for (int i = 0; i < (cur_kind == YUYV ? NBUFS : 1); i++)
		queue_buffer(i);
	int type = V4L2_BUF_TYPE_VIDEO_OUTPUT;
	if (ioctl(vfd, VIDIOC_STREAMON, &type) < 0) {
		logmsg("STREAMON: %s", strerror(errno));
		streaming = 1; /* so stream_off cleans up */
		stream_off();
		return;
	}
	if (cur_kind == MJPEG) {
		jpeg_due = now_ns() + (int64_t)cur_interval * 100;
		jpeg_alarm = queued_picture_ns = 0;
		queued_fresh = 0;
	} else {
		struct itimerspec its;
		its.it_interval.tv_sec = cur_interval / 10000000u;
		its.it_interval.tv_nsec = (long)(cur_interval % 10000000u) * 100;
		its.it_value = its.it_interval;
		timerfd_settime(tfd, 0, &its, NULL);
	}
	logmsg("stream on %s %ux%u, %u us per frame", kind_name[cur_kind], cur_w, cur_h, cur_interval / 10);
	client_state();
	if (cur_kind == H264)
		ask_key();
}

static void dequeue_all(void)
{
	for (;;) {
		struct v4l2_buffer b = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .memory = V4L2_MEMORY_MMAP };
		if (ioctl(vfd, VIDIOC_DQBUF, &b) < 0)
			break;
		if (b.index < NBUFS)
			buf_free[b.index] = 1;
		/* A missed isochronous transfer: the kernel marks the frame bad
		 * and the computer drops it, and with it what depends on it. */
		if ((b.flags & V4L2_BUF_FLAG_ERROR) && streaming && cur_kind == H264) {
			h264_lost++;
			if (!need_key)
				ask_key();
		}
	}
	h264_pump();
}

static void tick(void)
{
	uint64_t n;
	jpeg_alarm = 0;
	if (read(tfd, &n, sizeof(n)) < 0 || !streaming || cur_kind == MJPEG)
		return;
	dequeue_all();
	if (cur_kind == H264) {
		if (h264_live && now_ns() - h264_ns < STALE_NS)
			return;
		/* No pictures from the client: grey at the committed rate, and
		 * its next picture must be a key frame. */
		if (h264_live) {
			h264_live = 0;
			ask_key();
		}
	}
	for (int i = 0; i < NBUFS; i++)
		if (buf_free[i]) {
			queue_buffer(i);
			break;
		}
}

/* A new browser JPEG wakes poll itself. Allow a little arrival jitter around
 * each frame boundary. If the camera stalls, keep delivering its last frame
 * and then the grey placeholder at the host's negotiated rate. */
static void service_mjpeg(void)
{
	int slot = -1, queued = 0;
	for (int i = 0; i < NBUFS; ++i) {
		if (buf_free[i])
			slot = i;
		else
			queued++;
	}
	if (queued >= 2)
		return; /* DQBUF wakes us when a slot becomes available. */

	int64_t now = now_ns();
	int64_t interval = (int64_t)cur_interval * 100;
	int64_t grace = interval / 8 < 4000000 ? interval / 8 : 4000000;
	int fresh = latest_len && latest_ns != queued_picture_ns;
	int64_t when = jpeg_due + (fresh ? -grace : queued_fresh ? grace : 0);
	if (now >= when) {
		if (queue_buffer(slot) == 0) {
			queued_fresh = fresh;
			queued_picture_ns = latest_ns;
		}
		jpeg_due = (jpeg_due > now - grace ? jpeg_due : now - grace) + interval;
		when = jpeg_due + (queued_fresh ? grace : 0);
	}
	if (jpeg_alarm != when) {
		struct itimerspec its = { .it_value = { when / 1000000000LL, when % 1000000000LL } };
		timerfd_settime(tfd, TFD_TIMER_ABSTIME, &its, NULL);
		jpeg_alarm = when;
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

/* The formats in descriptor order (bFormatIndex 1, 2, ...), their frames
 * in bFrameIndex order and the kernel's buffer size for each. */
static int load_formats(void)
{
	nformats = 0;
	for (unsigned k = 0;; k++) {
		struct v4l2_fmtdesc fd = { .index = k, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT };
		if (ioctl(vfd, VIDIOC_ENUM_FMT, &fd) < 0)
			break;
		if (k >= MAX_FORMATS) {
			logmsg("more than %u formats", MAX_FORMATS);
			return -1;
		}
		struct format *F = &formats[k];
		F->fcc = fd.pixelformat;
		if (fd.pixelformat == V4L2_PIX_FMT_MJPEG)
			F->kind = MJPEG;
		else if (fd.pixelformat == V4L2_PIX_FMT_H264)
			F->kind = H264;
		else if (fd.pixelformat == V4L2_PIX_FMT_YUYV)
			F->kind = YUYV;
		else {
			logmsg("format %u: unknown pixel format %08x", k + 1, fd.pixelformat);
			return -1;
		}
		F->nframes = 0;
		for (unsigned i = 0;; i++) {
			struct v4l2_frmsizeenum fs = { .index = i, .pixel_format = F->fcc };
			if (ioctl(vfd, VIDIOC_ENUM_FRAMESIZES, &fs) < 0)
				break;
			if (i >= MAX_FRAMES) {
				logmsg("%s: more than %u frames", kind_name[F->kind], MAX_FRAMES);
				return -1;
			}
			struct frame *f = &F->frames[i];
			f->width = fs.discrete.width;
			f->height = fs.discrete.height;
			struct v4l2_format t = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT };
			t.fmt.pix.width = f->width;
			t.fmt.pix.height = f->height;
			t.fmt.pix.pixelformat = F->fcc;
			if (ioctl(vfd, VIDIOC_TRY_FMT, &t) < 0 || !t.fmt.pix.sizeimage || t.fmt.pix.sizeimage > MAX_FRAME) {
				logmsg("%s %ux%u: no buffer size", kind_name[F->kind], f->width, f->height);
				return -1;
			}
			f->size = t.fmt.pix.sizeimage;
			f->nint = 0;
			for (unsigned j = 0;; j++) {
				struct v4l2_frmivalenum fi = { .index = j, .pixel_format = F->fcc,
							       .width = f->width, .height = f->height };
				if (ioctl(vfd, VIDIOC_ENUM_FRAMEINTERVALS, &fi) < 0)
					break;
				if (j >= MAX_INTERVALS) {
					logmsg("%s %ux%u: more than %u intervals", kind_name[F->kind], f->width, f->height,
					       MAX_INTERVALS);
					return -1;
				}
				/* discrete.numerator/denominator seconds -> 100 ns */
				f->interval[f->nint++] =
					(uint32_t)((uint64_t)fi.discrete.numerator * 10000000u / fi.discrete.denominator);
			}
			if (!f->nint) {
				logmsg("%s %ux%u: no frame intervals", kind_name[F->kind], f->width, f->height);
				return -1;
			}
			F->nframes++;
		}
		if (!F->nframes) {
			logmsg("%s: no frames", kind_name[F->kind]);
			return -1;
		}
		nformats++;
	}
	return nformats ? 0 : -1;
}

/* Only an attached worker holds the write lock. The kernel drops it even if
 * the worker crashes, so a stale file cannot acknowledge the next startup. */
static int is_ready(void)
{
	int fd = open(READY_PATH, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return 0;
	struct flock lock = { .l_type = F_RDLCK, .l_whence = SEEK_SET };
	int ready = fcntl(fd, F_GETLK, &lock) == 0 && lock.l_type == F_WRLCK;
	close(fd);
	return ready;
}

static int attach(void)
{
	vfd = find_node();
	if (vfd < 0)
		return -1;
	if (load_formats() < 0) {
		logmsg("no usable formats on the video node");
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
	fill_ctrl(&probe, 0, 0, 0);
	fill_ctrl(&commit, 0, 0, 0);
	char list[128] = "";
	for (unsigned k = 0; k < nformats; k++)
		snprintf(list + strlen(list), sizeof(list) - strlen(list), "%s%s %u", k ? ", " : "",
			 kind_name[formats[k].kind], formats[k].nframes);
	logmsg("attached, frames: %s; %u-byte payloads", list, max_payload);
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
	/* Untouched pages cost nothing: a frame uses what its size needs. */
	latest = malloc(MAX_FRAME);
	rx = malloc(MAX_FRAME);
	grey = malloc(MAX_FRAME);
	scratch = malloc(MAX_FRAME);
	tfd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
	lfd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (!latest || !rx || !grey || !scratch || tfd < 0 || lfd < 0)
		return 1;
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	strcpy(a.sun_path, SOCK_PATH);
	unlink(SOCK_PATH);
	if (bind(lfd, (struct sockaddr *)&a, sizeof(a)) < 0 || chmod(SOCK_PATH, 0600) < 0 || listen(lfd, 2) < 0) {
		logmsg("%s: %s", SOCK_PATH, strerror(errno));
		return 1;
	}
	int ready_fd = open(READY_PATH, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	if (ready_fd < 0) {
		logmsg("%s: %s", READY_PATH, strerror(errno));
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
			if (lockf(ready_fd, F_TLOCK, 0) < 0) {
				logmsg("mark UVC ready: %s", strerror(errno));
				return 1;
			}
			absent = 0;
		}
		struct pollfd p[4] = {
			{ .fd = vfd, .events = POLLPRI | POLLOUT },
			{ .fd = tfd, .events = POLLIN },
			{ .fd = lfd, .events = POLLIN },
			{ .fd = cfd, .events = rx_ready ? 0 : POLLIN },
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
			if (lockf(ready_fd, F_ULOCK, 0) < 0)
				return 1;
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
		if (streaming && cur_kind == MJPEG)
			service_mjpeg();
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

int main(int argc, char **argv)
{
	if (argc == 2 && !strcmp(argv[1], "--ready"))
		return is_ready() ? 0 : 1;
	if (argc != 1)
		return 2;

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
