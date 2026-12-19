// SPDX-License-Identifier: GPL-3.0-only
/*
 * libkvm for the NanoKVM Pro: the HDMI picture from the LT6911UXC through
 * the CSI-2 receiver and VIN (/dev/video0, YUYV 4:2:2), encoded to JPEG on
 * the CPU. /proc/lt6911_info gives the source's mode; this library only reads
 * it. The hardware video encoder is not used yet: the video readers report no
 * picture, so viewers use the MJPEG stream.
 *
 * One mutex serializes the readers: they share the capture queue.
 */
#include "kvm_vision.h"

#include <arm_neon.h>
#include <errno.h>
#include <poll.h>
#include <setjmp.h>
#include <stdbool.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>

#include <jpeglib.h>
#include <jerror.h>

#define VIDEO_DEV "/dev/video0"
#define INFO_DIR "/proc/lt6911_info/"
#define NBUF 4
#define MAX_WIDTH 3840
/* A frame is due every 33 ms at 30 Hz. */
#define FRAME_TIMEOUT_MS 200
/* The first frames after a start may hold the previous picture. */
#define START_DISCARD 2
/* Without frames for this many timeouts (1 s) the capture starts again. */
#define STALL_LIMIT 5

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static struct {
	int fd;
	int width, height;	/* the format the queue runs at */
	bool streaming;
	unsigned count;
	void *map[NBUF];
	size_t len[NBUF];
	int discard;
	int misses;	/* timeouts in a row */
} cap = { .fd = -1 };

static struct {
	int width, height, fps;
	struct timespec read_at;
} source;

/*
 * kvmv_hdmi_signal_active() reads these without waiting for an encode to
 * finish; the readers change them under the lock.
 */
static _Atomic int source_width;
static _Atomic bool enabled = true;

static void sleep_ms(long ms)
{
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000 };

	nanosleep(&ts, NULL);
}

static long elapsed_ms(const struct timespec *from)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (now.tv_sec - from->tv_sec) * 1000 + (now.tv_nsec - from->tv_nsec) / 1000000;
}

static int read_info(const char *name)
{
	char path[64], text[16] = "";
	int fd, n;

	snprintf(path, sizeof(path), INFO_DIR "%s", name);
	fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return 0;
	n = read(fd, text, sizeof(text) - 1);
	close(fd);
	return n > 0 ? atoi(text) : 0;
}

static void publish(const char *path, int value, int *last)
{
	FILE *f;

	if (*last == value)
		return;
	f = fopen(path, "w");
	if (!f)
		return;
	fprintf(f, "%d", value);
	if (fclose(f) == 0)
		*last = value;
}

/* The source's mode, read at most every 200 ms. */
static void read_source(void)
{
	static int published_width = -1, published_height = -1, published_fps = -1;

	if (source.read_at.tv_sec && elapsed_ms(&source.read_at) < 200)
		return;
	clock_gettime(CLOCK_MONOTONIC, &source.read_at);
	source.width = read_info("width");
	source.height = read_info("height");
	source.fps = read_info("fps");
	if (source.width < 64 || source.height < 64 || source.width > MAX_WIDTH ||
	    source.width % 2 || source.height % 2)
		source.width = source.height = 0;
	source_width = source.width;
	publish("/run/nanokvm/width", source.width, &published_width);
	publish("/run/nanokvm/height", source.height, &published_height);
	publish("/run/nanokvm/input_fps", source.fps, &published_fps);
}

static void stop_capture(void)
{
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	struct v4l2_requestbuffers req = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP,
	};

	if (cap.fd < 0)
		return;
	if (cap.streaming)
		ioctl(cap.fd, VIDIOC_STREAMOFF, &type);
	for (unsigned i = 0; i < cap.count; i++)
		munmap(cap.map[i], cap.len[i]);
	ioctl(cap.fd, VIDIOC_REQBUFS, &req);
	close(cap.fd);
	cap.fd = -1;
	cap.streaming = false;
	cap.count = 0;
	cap.width = cap.height = 0;
}

static int start_capture(int width, int height)
{
	struct v4l2_format fmt = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE };
	struct v4l2_requestbuffers req = {
		.count = NBUF, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP,
	};
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

	cap.fd = open(VIDEO_DEV, O_RDWR | O_NONBLOCK | O_CLOEXEC);
	if (cap.fd < 0)
		return -1;
	fmt.fmt.pix.width = width;
	fmt.fmt.pix.height = height;
	fmt.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV;
	fmt.fmt.pix.field = V4L2_FIELD_NONE;
	if (ioctl(cap.fd, VIDIOC_S_FMT, &fmt) || (int)fmt.fmt.pix.width != width ||
	    (int)fmt.fmt.pix.height != height || fmt.fmt.pix.bytesperline != (unsigned)width * 2)
		goto fail;
	if (ioctl(cap.fd, VIDIOC_REQBUFS, &req) || req.count < 2)
		goto fail;
	for (cap.count = 0; cap.count < req.count && cap.count < NBUF; cap.count++) {
		struct v4l2_buffer b = {
			.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP, .index = cap.count,
		};

		if (ioctl(cap.fd, VIDIOC_QUERYBUF, &b))
			goto fail;
		cap.map[cap.count] = mmap(NULL, b.length, PROT_READ, MAP_SHARED, cap.fd, b.m.offset);
		if (cap.map[cap.count] == MAP_FAILED)
			goto fail;
		cap.len[cap.count] = b.length;
		if (ioctl(cap.fd, VIDIOC_QBUF, &b)) {
			cap.count++;
			goto fail;
		}
	}
	if (ioctl(cap.fd, VIDIOC_STREAMON, &type))
		goto fail;
	cap.streaming = true;
	cap.width = width;
	cap.height = height;
	cap.discard = START_DISCARD;
	cap.misses = 0;
	return 0;
fail:
	stop_capture();
	return -1;
}

static void requeue(unsigned index)
{
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP, .index = index,
	};

	ioctl(cap.fd, VIDIOC_QBUF, &b);
}

/* The newest finished frame; older ones go back to the queue. */
static int grab(void)
{
	struct pollfd p = { .fd = cap.fd, .events = POLLIN };
	int newest = -1;

	if (poll(&p, 1, FRAME_TIMEOUT_MS) <= 0)
		return -1;
	for (;;) {
		struct v4l2_buffer b = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP };

		if (ioctl(cap.fd, VIDIOC_DQBUF, &b))
			break;
		if (newest >= 0)
			requeue(newest);
		newest = (b.flags & V4L2_BUF_FLAG_ERROR) || b.index >= cap.count ? -1 : (int)b.index;
		if (newest < 0 && b.index < cap.count)
			requeue(b.index);
	}
	return newest;
}

/*
 * The capture as the server asked for it. Results as kvm_vision.h: 0 with a
 * frame index in *index, -1 no picture, -4 the capture is being set up for a
 * new input size.
 */
static int frame(int *index)
{
	read_source();
	if (!enabled || !source.width) {
		stop_capture();
		sleep_ms(100);
		return IMG_NOT_EXIST;
	}
	if (cap.width != source.width || cap.height != source.height) {
		stop_capture();
		if (start_capture(source.width, source.height)) {
			sleep_ms(100);
			return IMG_NOT_EXIST;
		}
		return -4;
	}
	*index = grab();
	if (*index < 0) {
		/* The same mode but no frames: start the capture again. */
		if (++cap.misses >= STALL_LIMIT)
			stop_capture();
		return IMG_NOT_EXIST;
	}
	cap.misses = 0;
	if (cap.discard > 0) {
		cap.discard--;
		requeue(*index);
		return -5;
	}
	return 0;
}

/* stream_size of the server: the input fitted into width x height, never enlarged, even. */
static void output_size(int box_width, int box_height, int *width, int *height)
{
	int w = cap.width, h = cap.height;

	if (box_width > 0 && box_height > 0 && (w > box_width || h > box_height)) {
		if ((long)box_width * h <= (long)box_height * w) {
			h = (int)((long)h * box_width / w);
			w = box_width;
		} else {
			w = (int)((long)w * box_height / h);
			h = box_height;
		}
	}
	*width = w & ~1;
	*height = h & ~1;
}

/*
 * One source row into planar Y, Cb, Cr (4:2:2) at the full width. The
 * capture buffers are mapped cacheable (kernel patch 0030), so the rows are
 * read in place.
 */
static void split_row(const uint8_t *src, int width, uint8_t *y, uint8_t *cb, uint8_t *cr)
{
	int x = 0;
	for (; x + 32 <= width; x += 32) {
		uint8x16x4_t v = vld4q_u8(src + x * 2);
		uint8x16x2_t luma = { { v.val[0], v.val[2] } };

		vst2q_u8(y + x, luma);
		vst1q_u8(cb + x / 2, v.val[1]);
		vst1q_u8(cr + x / 2, v.val[3]);
	}
	for (; x < width; x += 2) {
		y[x] = src[x * 2];
		cb[x / 2] = src[x * 2 + 1];
		y[x + 1] = src[x * 2 + 2];
		cr[x / 2] = src[x * 2 + 3];
	}
}

/*
 * Linear scaling, in 16.16 fixed point: output sample x reads input samples
 * i and i + 1 (the last one twice) with weights 256 - f and f.
 */
static uint32_t scale_step(int in_n, int out_n)
{
	return ((uint32_t)in_n << 16) / out_n;
}

static uint32_t scale_start(uint32_t step)
{
	return step / 2 > 0x8000 ? step / 2 - 0x8000 : 0;
}

/* (a (256 - f) + b f + 128) >> 8 for 8 samples, exactly as the scalar code. */
static inline uint8x8_t lerp8(uint8x8_t a, uint8x8_t b, uint8x8_t f)
{
	uint16x8_t acc = vmull_u8(a, vsub_u8(vdup_n_u8(255), f));

	acc = vaddw_u8(acc, a);
	acc = vmlal_u8(acc, b, f);
	return vrshrn_n_u16(acc, 8);
}

/*
 * Horizontal scaling tables, one set per plane width (luma, chroma): each
 * group of 8 output samples reads a 16-byte window of the input row at
 * base[g]; ia, ib and wf hold the samples' two input positions in it and
 * their weights. Downscaling by up to about 2 fits a group in one window;
 * beyond that, or after a failed allocation, groups is 0 and the scalar loop
 * does the row.
 */
static struct hscale {
	int in_n, out_n, groups;
	uint16_t *base;
	uint8_t *ia, *ib, *wf;
} hscale[2];

static void hscale_setup(struct hscale *h, int in_n, int out_n)
{
	uint32_t step = scale_step(in_n, out_n), pos = scale_start(step);
	int groups = in_n >= 16 ? out_n / 8 : 0;

	if (h->in_n == in_n && h->out_n == out_n)
		return;
	free(h->base);
	free(h->ia);
	*h = (struct hscale){ .in_n = in_n, .out_n = out_n };
	h->base = malloc(sizeof(*h->base) * (groups + 1));
	h->ia = malloc((size_t)groups * 24 + 1);
	if (!h->base || !h->ia)
		return;
	h->ib = h->ia + (size_t)groups * 8;
	h->wf = h->ib + (size_t)groups * 8;
	for (int g = 0; g < groups; g++) {
		uint32_t first = pos >> 16, base = first + 16 > (uint32_t)in_n ? (uint32_t)in_n - 16 : first;

		h->base[g] = (uint16_t)base;
		for (int k = 0; k < 8; k++, pos += step) {
			uint32_t i = pos >> 16, j = i + 1 < (uint32_t)in_n ? i + 1 : i;

			if (j - base > 15)
				return;	/* groups stays 0 */
			h->ia[g * 8 + k] = (uint8_t)(i - base);
			h->ib[g * 8 + k] = (uint8_t)(j - base);
			h->wf[g * 8 + k] = (uint8_t)(pos >> 8);
		}
	}
	h->groups = groups;
}

/* A row scaled from in to out samples, linear. */
static void scale_row(const struct hscale *h, const uint8_t *in, uint8_t *out)
{
	uint32_t step = scale_step(h->in_n, h->out_n), pos;
	int x = h->groups * 8;

	for (int g = 0; g < h->groups; g++) {
		uint8x16_t w = vld1q_u8(in + h->base[g]);
		uint8x8_t a = vqtbl1_u8(w, vld1_u8(h->ia + g * 8));
		uint8x8_t b = vqtbl1_u8(w, vld1_u8(h->ib + g * 8));

		vst1_u8(out + g * 8, lerp8(a, b, vld1_u8(h->wf + g * 8)));
	}
	for (pos = scale_start(step) + (uint32_t)x * step; x < h->out_n; x++, pos += step) {
		uint32_t i = pos >> 16, f = (pos >> 8) & 0xff;
		uint32_t a = in[i], b = in[i + 1 < (uint32_t)h->in_n ? i + 1 : i];

		out[x] = (uint8_t)((a * (256 - f) + b * f + 128) >> 8);
	}
}

/*
 * The capture scaled to width x height, one planar Y, Cb, Cr (4:2:2) row at a
 * time. Linear scaling alone reads two of every k samples when it shrinks by
 * k, and fine detail (text, one-pixel lines) aliases. Shrinking by more than
 * 2 on an axis therefore first averages blocks of kx x ky capture samples
 * (kx and ky whole), and only the rest, at most 2, is linear: the source rows
 * the linear part reads are then block averages, src_w x src_h of them.
 */
struct planes {
	uint8_t *row[3][2];	/* split source rows, two for vertical blending */
	uint8_t *blended;	/* at most a luma row */
	uint16_t *sum;		/* column sums of ky capture rows, when kx or ky > 1 */
	void *mem;
	int src_row[2];
	int width, height;
	int kx, ky, src_w, src_h;
	bool scaled;
};

/*
 * The whole block factor for in -> out samples: 1 up to a shrink by 2, at
 * most 128 so that ky rows of 8-bit samples add up in 16 bits.
 */
static int block_factor(int in_n, int out_n, int even)
{
	int k = in_n > 2 * out_n ? in_n / out_n : 1;

	if (k > 128)
		k = 128;
	while (k > 1 && ((in_n / k) & ~(even - 1)) < out_n)
		k--;
	return k;
}

/*
 * Source row `row` as kx x ky block averages of the capture: the ky capture
 * rows are added column by column (YUYV bytes as they are), then kx columns
 * of each sample make a block.
 */
static void reduce_row(struct planes *p, const uint8_t *frame, int row, uint8_t *y, uint8_t *cb,
		       uint8_t *cr)
{
	int w = p->src_w, kx = p->kx, span = w * kx * 2;
	uint32_t n = (uint32_t)kx * p->ky;
	uint16_t *acc = p->sum;

	memset(acc, 0, sizeof(*acc) * (size_t)span);
	for (int r = row * p->ky; r < (row + 1) * p->ky; r++) {
		const uint8_t *src = frame + (size_t)r * cap.width * 2;
		int i = 0;

		for (; i + 16 <= span; i += 16) {
			uint8x16_t v = vld1q_u8(src + i);

			vst1q_u16(acc + i, vaddw_u8(vld1q_u16(acc + i), vget_low_u8(v)));
			vst1q_u16(acc + i + 8, vaddw_high_u8(vld1q_u16(acc + i + 8), v));
		}
		for (; i < span; i++)
			acc[i] += src[i];
	}
	for (int x = 0; x < w; x++) {
		uint32_t sum = 0;

		for (int k = 0; k < kx; k++)
			sum += acc[(x * kx + k) * 2];
		y[x] = (uint8_t)((sum + n / 2) / n);
	}
	/* A chroma pair covers two luma samples: kx pairs make a block pair. */
	for (int x = 0; x < w / 2; x++) {
		uint32_t b = 0, r = 0;

		for (int k = 0; k < kx; k++) {
			b += acc[(x * kx + k) * 4 + 1];
			r += acc[(x * kx + k) * 4 + 3];
		}
		cb[x] = (uint8_t)((b + n / 2) / n);
		cr[x] = (uint8_t)((r + n / 2) / n);
	}
}

/* Rows a and b blended with weights 256 - f and f (f > 0). */
static void blend(const uint8_t *a, const uint8_t *b, uint32_t f, uint8_t *out, int n)
{
	uint8x8_t w = vdup_n_u8((uint8_t)f);
	int x = 0;

	for (; x + 8 <= n; x += 8)
		vst1_u8(out + x, lerp8(vld1_u8(a + x), vld1_u8(b + x), w));
	for (; x < n; x++)
		out[x] = (uint8_t)((a[x] * (256 - f) + b[x] * f + 128) >> 8);
}

static void load_row(struct planes *p, const uint8_t *frame, int slot, int row)
{
	if (p->src_row[slot] == row)
		return;
	if (p->sum)
		reduce_row(p, frame, row, p->row[0][slot], p->row[1][slot], p->row[2][slot]);
	else
		split_row(frame + (size_t)row * cap.width * 2, cap.width, p->row[0][slot],
			  p->row[1][slot], p->row[2][slot]);
	p->src_row[slot] = row;
}

/*
 * libjpeg's default error_exit ends the process; here an error ends the
 * frame. The encoder runs under the lock, so one static error handler and
 * one output buffer serve it; the buffer grows as needed and stays.
 */
static struct {
	struct jpeg_error_mgr mgr;
	jmp_buf jump;
} jerr;

static struct {
	struct jpeg_destination_mgr mgr;
	JOCTET *buf;
	size_t size, used;
} out;

static void jpeg_fail(j_common_ptr c)
{
	(void)c;
	longjmp(jerr.jump, 1);
}

static void out_init(j_compress_ptr c)
{
	if (!out.buf) {
		out.size = 256 << 10;
		out.buf = malloc(out.size);
		if (!out.buf)
			ERREXIT(c, JERR_OUT_OF_MEMORY);
	}
	out.mgr.next_output_byte = out.buf;
	out.mgr.free_in_buffer = out.size;
}

/* Called when the buffer is full: double it. */
static boolean out_grow(j_compress_ptr c)
{
	JOCTET *bigger = realloc(out.buf, out.size * 2);

	if (!bigger)
		ERREXIT(c, JERR_OUT_OF_MEMORY);
	out.buf = bigger;
	out.mgr.next_output_byte = bigger + out.size;
	out.mgr.free_in_buffer = out.size;
	out.size *= 2;
	return TRUE;
}

static void out_term(j_compress_ptr c)
{
	(void)c;
	out.used = out.size - out.mgr.free_in_buffer;
}

/*
 * The capture's watermark (kvmv_set_watermark), drawn by the CPU into every
 * picture, as the SG2002's VPSS draws it into every output: up to WM_BLOCKS
 * ARGB pictures given for a picture ref_w wide, each scaled to the output
 * (bilinear on premultiplied colour, so transparent pixels do not darken the
 * edges) and placed at a fraction of the free room inside the margin (0 left
 * or top, 1000 right or bottom). The blocks of the last output size are kept
 * as Y, Cb, Cr and their alpha. Everything here runs under lock.
 */
#define WM_BLOCKS 8

static struct wm_block {
	uint32_t *argb;
	int w, h, x_permille, y_permille;
} wm[WM_BLOCKS];
static int wm_count, wm_ref_w, wm_margin;
static unsigned wm_generation;

static struct wm_drawn {
	int x, y, w, h;
	uint8_t *ya, *yv, *ca, *cb, *cr;	/* w x h, then w / 2 x h */
} wm_out[WM_BLOCKS];
static int wm_out_count, wm_out_width, wm_out_height;
static unsigned wm_out_generation;
/* Blocks the last picture could not have: it was withheld then. */
static _Atomic int wm_missing;

/* Pixel (x, y) of block b scaled to sw x sh, as straight-alpha ARGB. */
static uint32_t wm_sample(const struct wm_block *b, int sw, int sh, int x, int y)
{
	float fy = (y + 0.5f) * b->h / sh - 0.5f, fx = (x + 0.5f) * b->w / sw - 0.5f;

	if (fy < 0)
		fy = 0;
	if (fx < 0)
		fx = 0;
	int y0 = (int)fy < b->h - 1 ? (int)fy : b->h - 1, y1 = y0 + 1 < b->h ? y0 + 1 : y0;
	int x0 = (int)fx < b->w - 1 ? (int)fx : b->w - 1, x1 = x0 + 1 < b->w ? x0 + 1 : x0;
	float ty = fy - y0, tx = fx - x0;
	uint32_t p[4] = { b->argb[(size_t)y0 * b->w + x0], b->argb[(size_t)y0 * b->w + x1],
			  b->argb[(size_t)y1 * b->w + x0], b->argb[(size_t)y1 * b->w + x1] };
	float k[4] = { (1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty };
	float a = 0, r = 0, g = 0, bl = 0;

	for (int i = 0; i < 4; i++) {
		float pa = (p[i] >> 24) / 255.0f;

		a += k[i] * pa;
		r += k[i] * pa * (p[i] >> 16 & 0xff);
		g += k[i] * pa * (p[i] >> 8 & 0xff);
		bl += k[i] * pa * (p[i] & 0xff);
	}
	if (a <= 0)
		return 0;
	return (uint32_t)(a * 255 + 0.5f) << 24 | (uint32_t)(r / a + 0.5f) << 16 |
	       (uint32_t)(g / a + 0.5f) << 8 | (uint32_t)(bl / a + 0.5f);
}

static uint8_t wm_clamp(float v)
{
	return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)(v + 0.5f);
}

/*
 * The blocks for an output of width x height, all or none: -1 when a block
 * cannot be made. Nothing is kept then, and the next picture tries again.
 */
static int wm_prepare(int width, int height)
{
	struct wm_drawn made[WM_BLOCKS];
	int n = 0;
	float s;

	if (wm_out_width == width && wm_out_height == height && wm_out_generation == wm_generation)
		return 0;
	for (int i = 0; i < wm_out_count; i++)
		free(wm_out[i].ya);
	wm_out_count = 0;
	wm_out_width = wm_out_height = -1;
	s = (float)width / (wm_ref_w ? wm_ref_w : width);
	for (int i = 0; i < wm_count; i++) {
		const struct wm_block *b = &wm[i];
		struct wm_drawn *d = &made[n];
		int sw = (int)(b->w * s + 0.5f), sh = (int)(b->h * s + 0.5f), m = (int)(wm_margin * s + 0.5f);
		int room_x, room_y;

		sw = (sw < 2 ? 2 : sw > width ? width : sw) & ~1;
		sh = (sh < 2 ? 2 : sh > height ? height : sh) & ~1;
		room_x = width - sw - 2 * m > 0 ? width - sw - 2 * m : 0;
		room_y = height - sh - 2 * m > 0 ? height - sh - 2 * m : 0;
		d->x = m + (int)((int64_t)room_x * b->x_permille / 1000);
		d->y = m + (int)((int64_t)room_y * b->y_permille / 1000);
		d->x = (d->x < 0 ? 0 : d->x > width - sw ? width - sw : d->x) & ~1;
		d->y = (d->y < 0 ? 0 : d->y > height - sh ? height - sh : d->y) & ~1;
		d->w = sw;
		d->h = sh;
		d->ya = malloc((size_t)sw * sh * 2 + (size_t)sw / 2 * sh * 3);
		if (!d->ya) {
			while (n--)
				free(made[n].ya);
			wm_missing = wm_count;
			return -1;
		}
		d->yv = d->ya + (size_t)sw * sh;
		d->ca = d->yv + (size_t)sw * sh;
		d->cb = d->ca + (size_t)sw / 2 * sh;
		d->cr = d->cb + (size_t)sw / 2 * sh;
		for (int y = 0; y < sh; y++)
			for (int x = 0; x < sw; x += 2) {
				float a2 = 0, cb = 0, cr = 0;

				for (int k = 0; k < 2; k++) {
					uint32_t p = wm_sample(b, sw, sh, x + k, y);
					float a = (p >> 24) / 255.0f, r = p >> 16 & 0xff, g = p >> 8 & 0xff,
					      bl = p & 0xff;
					size_t at = (size_t)y * sw + x + k;

					/* JFIF, as the JPEG decoders convert back. */
					d->ya[at] = (uint8_t)(p >> 24);
					d->yv[at] = wm_clamp(0.299f * r + 0.587f * g + 0.114f * bl);
					a2 += a;
					cb += a * (128 - 0.168736f * r - 0.331264f * g + 0.5f * bl);
					cr += a * (128 + 0.5f * r - 0.418688f * g - 0.081312f * bl);
				}
				size_t c = (size_t)y * (sw / 2) + x / 2;

				d->ca[c] = wm_clamp(a2 / 2 * 255);
				d->cb[c] = a2 > 0 ? wm_clamp(cb / a2) : 128;
				d->cr[c] = a2 > 0 ? wm_clamp(cr / a2) : 128;
			}
		n++;
	}
	memcpy(wm_out, made, sizeof(made[0]) * n);
	wm_out_count = n;
	wm_out_width = width;
	wm_out_height = height;
	wm_out_generation = wm_generation;
	wm_missing = 0;
	return 0;
}

static inline uint8_t wm_mix(uint8_t under, uint8_t over, uint8_t a)
{
	return (uint8_t)((under * (255 - a) + over * a + 127) / 255);
}

/* The blocks over output row `row`. */
static void wm_row(int row, uint8_t *y, uint8_t *cb, uint8_t *cr)
{
	for (int i = 0; i < wm_out_count; i++) {
		const struct wm_drawn *d = &wm_out[i];
		int r = row - d->y;

		if (r < 0 || r >= d->h)
			continue;
		for (int x = 0; x < d->w; x++) {
			size_t at = (size_t)r * d->w + x;

			if (d->ya[at])
				y[d->x + x] = wm_mix(y[d->x + x], d->yv[at], d->ya[at]);
		}
		for (int x = 0; x < d->w / 2; x++) {
			size_t at = (size_t)r * (d->w / 2) + x;

			if (d->ca[at]) {
				cb[d->x / 2 + x] = wm_mix(cb[d->x / 2 + x], d->cb[at], d->ca[at]);
				cr[d->x / 2 + x] = wm_mix(cr[d->x / 2 + x], d->cr[at], d->ca[at]);
			}
		}
	}
}

static int planes_init(struct planes *p, int width, int height)
{
	int kx = block_factor(cap.width, width, 2), ky = block_factor(cap.height, height, 1);
	size_t sums = kx > 1 || ky > 1 ? sizeof(uint16_t) * (size_t)cap.width * 2 : 0;
	uint8_t *rows;

	*p = (struct planes){ .src_row = { -1, -1 }, .width = width, .height = height,
			      .kx = kx, .ky = ky, .src_w = (cap.width / kx) & ~1, .src_h = cap.height / ky,
			      .scaled = width != cap.width || height != cap.height };
	/* Block sums, then rows: 2 x 3 split, one blended. */
	p->mem = malloc(sums + (size_t)cap.width * 2 * 2 + (size_t)cap.width);
	if (!p->mem)
		return -1;
	p->sum = sums ? p->mem : NULL;
	rows = (uint8_t *)p->mem + sums;
	for (int slot = 0; slot < 2; slot++) {
		p->row[0][slot] = rows + (size_t)slot * cap.width * 2;
		p->row[1][slot] = p->row[0][slot] + cap.width;
		p->row[2][slot] = p->row[1][slot] + cap.width / 2;
	}
	p->blended = rows + (size_t)cap.width * 4;
	if (p->scaled) {
		hscale_setup(&hscale[0], p->src_w, width);
		hscale_setup(&hscale[1], p->src_w / 2, width / 2);
	}
	/* A picture without the watermark it should have is withheld. */
	if (wm_prepare(width, height)) {
		free(p->mem);
		return -1;
	}
	return 0;
}

/* Output row `row` (rows are asked for in order). */
static void planes_row(struct planes *p, const uint8_t *frame, int row, uint8_t *y, uint8_t *cb,
		       uint8_t *cr)
{
	int src_widths[3] = { p->src_w, p->src_w / 2, p->src_w / 2 };
	uint8_t *dst[3] = { y, cb, cr };

	if (!p->scaled) {
		split_row(frame + (size_t)row * cap.width * 2, p->width, y, cb, cr);
		wm_row(row, y, cb, cr);
		return;
	}
	uint32_t pos = (uint32_t)(((uint64_t)row * p->src_h << 16) / p->height);
	int r0 = pos >> 16, r1 = r0 + 1 < p->src_h ? r0 + 1 : r0;
	uint32_t f = (pos >> 8) & 0xff;

	/* Keep the rows that the next output row needs too. */
	if (p->src_row[1] == r0) {
		uint8_t *t[3] = { p->row[0][0], p->row[1][0], p->row[2][0] };

		for (int k = 0; k < 3; k++) {
			p->row[k][0] = p->row[k][1];
			p->row[k][1] = t[k];
		}
		p->src_row[0] = r0;
		p->src_row[1] = -1;
	}
	load_row(p, frame, 0, r0);
	if (f)
		load_row(p, frame, 1, r1);
	for (int k = 0; k < 3; k++) {
		const uint8_t *in = p->row[k][0];

		if (f) {
			blend(p->row[k][0], p->row[k][1], f, p->blended, src_widths[k]);
			in = p->blended;
		}
		scale_row(&hscale[k > 0], in, dst[k]);
	}
	wm_row(row, y, cb, cr);
}

/*
 * libjpeg takes raw data in whole 8x8 blocks, and a 4:2:2 MCU is 16 luma
 * samples wide: rows are padded to that, and the padding repeats the last
 * visible sample of each plane, so the right edge keeps its value.
 */
static int luma_stride(int width)
{
	return (width + 15) & ~15;
}

static void pad_row(uint8_t *y, uint8_t *cb, uint8_t *cr, int width)
{
	int stride = luma_stride(width);

	memset(y + width, y[width - 1], stride - width);
	memset(cb + width / 2, cb[width / 2 - 1], (stride - width) / 2);
	memset(cr + width / 2, cr[width / 2 - 1], (stride - width) / 2);
}

static int encode(const uint8_t *frame, int width, int height, int quality, kvmv_video_sink sink,
		  uintptr_t context)
{
	struct jpeg_compress_struct c;
	struct planes p;
	uint8_t *band[3][8], *mem;
	int result, stride = luma_stride(width);

	if (planes_init(&p, width, height))
		return IMG_VENC_ERROR;
	/* An 8-row band for libjpeg. */
	mem = malloc((size_t)stride * 2 * 8);
	if (!mem) {
		free(p.mem);
		return IMG_VENC_ERROR;
	}
	for (int i = 0; i < 8; i++) {
		band[0][i] = mem + (size_t)i * stride * 2;
		band[1][i] = band[0][i] + stride;
		band[2][i] = band[1][i] + stride / 2;
	}

	/* The recovery point comes first: creating the compressor can fail too. */
	memset(&c, 0, sizeof(c));
	c.err = jpeg_std_error(&jerr.mgr);
	jerr.mgr.error_exit = jpeg_fail;
	if (setjmp(jerr.jump)) {
		jpeg_destroy_compress(&c);
		free(mem);
		free(p.mem);
		return IMG_VENC_ERROR;
	}
	jpeg_create_compress(&c);
	out.mgr.init_destination = out_init;
	out.mgr.empty_output_buffer = out_grow;
	out.mgr.term_destination = out_term;
	c.dest = &out.mgr;
	c.image_width = width;
	c.image_height = height;
	c.input_components = 3;
	c.in_color_space = JCS_YCbCr;
	jpeg_set_defaults(&c);
	jpeg_set_colorspace(&c, JCS_YCbCr);
	c.raw_data_in = TRUE;
	c.dct_method = JDCT_IFAST;
	c.comp_info[0].h_samp_factor = 2;
	c.comp_info[0].v_samp_factor = 1;
	for (int i = 1; i < 3; i++)
		c.comp_info[i].h_samp_factor = c.comp_info[i].v_samp_factor = 1;
	jpeg_set_quality(&c, quality, TRUE);
	jpeg_start_compress(&c, TRUE);
	while (c.next_scanline < c.image_height) {
		JSAMPARRAY bands[3] = { band[0], band[1], band[2] };

		for (int i = 0; i < 8; i++) {
			int row = (int)c.next_scanline + i;

			planes_row(&p, frame, row < height ? row : height - 1, band[0][i], band[1][i], band[2][i]);
			pad_row(band[0][i], band[1][i], band[2][i], width);
		}
		jpeg_write_raw_data(&c, bands, 8);
	}
	jpeg_finish_compress(&c);
	jpeg_destroy_compress(&c);
	free(mem);
	free(p.mem);
	result = sink(context, out.buf, (uint32_t)out.used, 0, (uint32_t)out.used) ? -3 : IMG_MJPEG_TYPE;
	return result;
}

/*
 * A stream picture publishes its size: mjpeg_* as the MJPEG stream's,
 * stream_* as the size viewers get (RustDesk, diagnostics). A screenshot
 * of another size leaves them alone.
 */
static int read_jpeg(uint16_t width, uint16_t height, uint16_t quality, kvmv_video_sink sink,
		     uintptr_t context, bool stream)
{
	static int published[4] = { -1, -1, -1, -1 };
	int index, w, h, result;

	pthread_mutex_lock(&lock);
	result = frame(&index);
	if (result == 0) {
		output_size(width, height, &w, &h);
		if (stream) {
			publish("/run/nanokvm/mjpeg_width", w, &published[0]);
			publish("/run/nanokvm/mjpeg_height", h, &published[1]);
			publish("/run/nanokvm/stream_width", w, &published[2]);
			publish("/run/nanokvm/stream_height", h, &published[3]);
		}
		if (quality < 10)
			quality = 10;
		if (quality > 100)
			quality = 100;
		result = encode(cap.map[index], w, h, quality, sink, context);
		requeue(index);
	}
	pthread_mutex_unlock(&lock);
	return result;
}

int kvmv_read_mjpeg_sink(uint16_t width, uint16_t height, uint16_t quality,
			 kvmv_video_sink sink, uintptr_t context)
{
	return read_jpeg(width, height, quality, sink, context, true);
}

int kvmv_read_screenshot_sink(uint16_t width, uint16_t height, uint16_t quality,
			      kvmv_video_sink sink, uintptr_t context)
{
	return read_jpeg(width, height, quality, sink, context, false);
}

/* No change map: a bare JPEG of the whole picture, as kvm_vision.h allows. */
int kvmv_read_mjpeg_tiles_sink(uint16_t width, uint16_t height, uint16_t quality,
			       uint8_t key, uint16_t max_tiles, kvmv_video_sink sink, uintptr_t context)
{
	(void)key;
	(void)max_tiles;
	return read_jpeg(width, height, quality, sink, context, true);
}

int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile,
			    uint16_t bitrate, uint8_t fps, kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height; (void)codec; (void)h264_profile;
	(void)bitrate; (void)fps; (void)sink; (void)context;
	sleep_ms(100);
	return IMG_NOT_EXIST;
}

void kvmv_init(uint8_t debug) { (void)debug; }

void kvmv_deinit(void)
{
	pthread_mutex_lock(&lock);
	stop_capture();
	pthread_mutex_unlock(&lock);
}

int kvmv_hdmi_control(uint8_t en)
{
	pthread_mutex_lock(&lock);
	enabled = en != 0;
	if (!enabled)
		stop_capture();
	pthread_mutex_unlock(&lock);
	return 0;
}

/* Never waits for an encode: while a reader holds the lock, its last read counts. */
uint8_t kvmv_hdmi_signal_active(void)
{
	if (!pthread_mutex_trylock(&lock)) {
		read_source();
		pthread_mutex_unlock(&lock);
	}
	return enabled && source_width != 0;
}

/* JPEG is always 4:2:2 here. */
int set_mjpeg_chroma(uint8_t enable_422) { (void)enable_422; return 0; }
uint8_t get_mjpeg_chroma_status(void) { return MJPEG_CHROMA_ACTIVE_422; }

int kvmv_mjpeg_tiles_release(void) { return 0; }
void kvmv_request_keyframe(void) {}
void set_frame_detact(uint8_t on) { (void)on; }
/* The bridge's EDID stays as it is: nothing here writes it. */
int kvmv_edid_maintenance(uint8_t pause) { (void)pause; return -1; }
int kvmv_set_capture_fps(uint8_t fps) { (void)fps; return 0; }
int kvmv_set_first_capture_yuv420(uint8_t want) { (void)want; return 0; }
void kvmv_set_video_session_active(int active) { (void)active; }

int kvmv_set_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
	struct wm_block blocks[WM_BLOCKS] = { 0 };

	if (!argb || count <= 0) {
		count = 0;
	} else {
		if (count > WM_BLOCKS || ref_width < 2 || margin < 0 || !geometry)
			return -EINVAL;
		for (int i = 0; i < count; i++) {
			const int *g = geometry + 4 * i;

			if (g[0] < 2 || g[1] < 2 || g[0] > ref_width || g[2] < 0 || g[2] > 1000 || g[3] < 0 ||
			    g[3] > 1000)
				return -EINVAL;
		}
		for (int i = 0; i < count; i++) {
			const int *g = geometry + 4 * i;
			size_t n = (size_t)g[0] * g[1];

			blocks[i] = (struct wm_block){ malloc(n * sizeof(*argb)), g[0], g[1], g[2], g[3] };
			if (!blocks[i].argb) {
				while (i--)
					free(blocks[i].argb);
				return -ENOMEM;
			}
			memcpy(blocks[i].argb, argb, n * sizeof(*argb));
			argb += n;
		}
	}
	pthread_mutex_lock(&lock);
	for (int i = 0; i < wm_count; i++)
		free(wm[i].argb);
	memcpy(wm, blocks, sizeof(wm));
	wm_count = count;
	wm_ref_w = ref_width;
	wm_margin = margin;
	wm_generation++;
	wm_missing = 0;
	pthread_mutex_unlock(&lock);
	return count;
}

int kvmv_watermark_missing(void) { return wm_missing; }

/* No camera chain is ever open here: no regions are shown, as on a closed chain. */
int kvmv_set_camera_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width,
			      int margin)
{
	(void)argb; (void)geometry; (void)count; (void)ref_width; (void)margin;
	return 0;
}

int kvmv_camera_watermark_missing(void) { return 0; }
/*
 * Without a signal, the input connector's presence pin, which the LT6911
 * driver publishes as hdmi_rx_status: "access" with a cable in, "extract"
 * without. A switched-off source still holds its cable in.
 */
int8_t kvmv_hdmi_source_connected(void)
{
	char text[16] = "";
	int fd, n;

	if (!enabled || kvmv_hdmi_signal_active())
		return -1;
	fd = open(INFO_DIR "hdmi_rx_status", O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	n = read(fd, text, sizeof(text) - 1);
	close(fd);
	if (n <= 0)
		return -1;
	if (!strcmp(text, "access\n"))
		return 1;
	return strcmp(text, "extract\n") ? -1 : 0;
}
int kvmv_set_capture_parked(uint8_t parked) { (void)parked; return 0; }
int kvmv_capture_reclaim_pending(void) { return 0; }

static uint8_t clamp8(int v)
{
	return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v;
}

/*
 * The picture as planar B, G, R, converted as a JPEG decoder converts the
 * stream's YCbCr (JFIF, full range), so the models see what the viewers see.
 */
static int read_bgr(int width, int height, bool scaled, uint8_t *out, uint32_t size)
{
	size_t area = (size_t)width * height;
	struct planes p;
	uint8_t *row;
	int index, result;

	if (!out || size < area * 3)
		return -EINVAL;
	pthread_mutex_lock(&lock);
	result = frame(&index);
	if (result == IMG_NOT_EXIST) {
		result = source.width ? -3 : -10;
		goto out;
	}
	if (result < 0) {
		result = -11;
		goto out;
	}
	if (scaled ? width > cap.width || height > cap.height : width != cap.width || height != cap.height) {
		result = -13;
	} else if (!scaled && width > 1920) {
		result = -14;
	} else if (planes_init(&p, width, height)) {
		result = -ENOMEM;
	} else if (!(row = malloc((size_t)width * 2))) {
		free(p.mem);
		result = -ENOMEM;
	} else {
		uint8_t *cb = row + width, *cr = cb + width / 2;

		for (int y = 0; y < height; y++) {
			uint8_t *b = out + (size_t)y * width, *g = b + area, *r = g + area;

			planes_row(&p, cap.map[index], y, row, cb, cr);
			for (int x = 0; x < width; x++) {
				int l = row[x] << 16, u = cb[x / 2] - 128, v = cr[x / 2] - 128;

				/* 1.402, 0.344136, 0.714136, 1.772 in 16.16. */
				r[x] = clamp8((l + 91881 * v + 32768) >> 16);
				g[x] = clamp8((l - 22554 * u - 46802 * v + 32768) >> 16);
				b[x] = clamp8((l + 116130 * u + 32768) >> 16);
			}
		}
		free(row);
		free(p.mem);
		result = 0;
	}
	requeue(index);
out:
	pthread_mutex_unlock(&lock);
	return result;
}

int kvmv_read_bgr_planar(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	if (!width || !height || width % 2)
		return -EINVAL;
	return read_bgr(width, height, false, out, size);
}

int kvmv_read_bgr_scaled(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	if (width < 32 || width > 1280 || width % 2 || height < 2 || height % 2)
		return -EINVAL;
	return read_bgr(width, height, true, out, size);
}

int kvmv_camera_open(const uint8_t *jpeg, uint32_t size, uint16_t width, uint16_t height,
		     uint16_t kbps, uint8_t fps)
{
	(void)jpeg; (void)size; (void)width; (void)height; (void)kbps; (void)fps;
	return -EIO;
}

int kvmv_camera_push(const uint8_t *jpeg, uint32_t size, uint64_t pts_us)
{
	(void)jpeg; (void)size; (void)pts_us;
	return -EIO;
}

int kvmv_camera_read(kvmv_video_sink sink, uintptr_t context, uint16_t timeout_ms, uint64_t *pts_us)
{
	(void)sink; (void)context; (void)timeout_ms; (void)pts_us;
	return -2;
}

int kvmv_camera_idr(void) { return -1; }

int kvmv_camera_snapshot(kvmv_video_sink sink, uintptr_t context, uint8_t quality, uint16_t timeout_ms)
{
	(void)sink; (void)context; (void)quality; (void)timeout_ms;
	return -2;
}

int kvmv_camera_close(void) { return 0; }
