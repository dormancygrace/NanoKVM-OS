// SPDX-License-Identifier: GPL-3.0-only
/*
 * libkvm for the NanoKVM Pro: the HDMI picture from the LT6911UXC through
 * the CSI-2 receiver and VIN. Hantro accepts the raw YUYV buffers over
 * DMA-BUF. JENC produces JPEG 4:2:0.
 *
 * One mutex serializes the readers: they share the capture queue and its
 * newest frame. They wait for a frame, and a JPEG is converted and encoded,
 * without the mutex (leave(), enter()).
 */
#include "kvm_vision.h"
#include "hantro.h"
#include "transform.h"
#include "colour.h"

#include <arm_neon.h>
#include <dirent.h>
#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/videodev2.h>


#define CAPTURE_NODES "/sys/bus/platform/devices/2400000.video-capture/video4linux"
#define INFO_DIR "/proc/lt6911_info/"
#define NBUF 4
#define MAX_WIDTH 4096
/* A frame is due every 33 ms at 30 Hz. */
#define FRAME_TIMEOUT_MS 200
/* The first frames after a start may hold the previous picture. */
#define START_DISCARD 2
/* Without frames for this long the capture starts again. */
#define STALL_US 1000000

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t settled = PTHREAD_COND_INITIALIZER;
/* Readers that use the capture or the JPEG encoder without the lock, and threads that wait to stop them. */
static int outside, stopping;

/* The lock is given up, but stop_capture() waits until enter(). */
static void leave(void)
{
	outside++;
	pthread_mutex_unlock(&lock);
}

static void enter(void)
{
	pthread_mutex_lock(&lock);
	if (!--outside)
		pthread_cond_broadcast(&settled);
}

static struct {
	int fd;
	int width, height;	/* the format the queue runs at */
	bool streaming;
	unsigned count;
	void *map[NBUF];
	int dma[NBUF];
	size_t len[NBUF];
	int discard;
	int64_t frame_at;	/* the last frame, or the start (CLOCK_MONOTONIC, us) */
	int users[NBUF];	/* readers with the frame, and one for newest */
} cap = { .fd = -1 };

/* The streams that share the capture; a screenshot or a picture for a model is neither. */
enum reader { READ_ONCE, READ_VIDEO, READ_MJPEG };
/* The last finished frame, kept until the next one for the stream that has not had it. */
static struct {
	int index;
	unsigned seen;		/* 1 << reader */
	int64_t captured_at;	/* CLOCK_MONOTONIC, us; 0 unknown */
	int64_t grabbed_at;
} newest = { .index = -1 };
static int64_t last_read[READ_MJPEG + 1];
/* A stream without a read for this long no longer shares, and an older frame is not handed out. */
#define SHARE_US 1000000
#define NEWEST_US 150000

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
static bool edid_paused;

static void sleep_ms(long ms)
{
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000 };

	nanosleep(&ts, NULL);
}

static int64_t monotonic_us(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (int64_t)now.tv_sec * 1000000 + now.tv_nsec / 1000;
}

static long elapsed_ms(const struct timespec *from)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (now.tv_sec - from->tv_sec) * 1000 + (now.tv_nsec - from->tv_nsec) / 1000000;
}

static bool read_text(const char *name, char *text, size_t size)
{
	char path[64];
	int fd, n;

	snprintf(path, sizeof(path), INFO_DIR "%s", name);
	fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return false;
	n = read(fd, text, size - 1);
	close(fd);
	if (n <= 0)
		return false;
	text[n] = '\0';
	return true;
}

static int read_info(const char *name)
{
	char text[16];

	return read_text(name, text, sizeof(text)) ? atoi(text) : 0;
}

static bool signal_lost(void)
{
	char text[16];

	return read_text("status", text, sizeof(text)) && !strcmp(text, "disappear\n");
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
	/* Without its power the receiver's driver keeps the last mode. */
	bool lost = signal_lost();
	source.width = lost ? 0 : read_info("width");
	source.height = lost ? 0 : read_info("height");
	source.fps = lost ? 0 : read_info("fps");
	if (source.width < 64 || source.height < 64 || source.width > MAX_WIDTH ||
	    source.width % 2 || source.height % 2)
		source.width = source.height = 0;
	source_width = source.width;
	publish("/run/nanokvm/width", source.width, &published_width);
	publish("/run/nanokvm/height", source.height, &published_height);
	publish("/run/nanokvm/input_fps", source.fps, &published_fps);
}

static void stop_encoders(void);

static void stop_capture(void)
{
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	struct v4l2_requestbuffers req = {
		.flags = V4L2_MEMORY_FLAG_NON_COHERENT,
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP,
	};

	stopping++;
	while (outside)
		pthread_cond_wait(&settled, &lock);
	stopping--;
	pthread_cond_broadcast(&settled);
	stop_encoders();
	image_release();
	newest.index = -1;
	memset(cap.users, 0, sizeof(cap.users));
	if (cap.fd < 0)
		return;
	if (cap.streaming)
		ioctl(cap.fd, VIDIOC_STREAMOFF, &type);
	for (unsigned i = 0; i < cap.count; i++) {
		if (cap.dma[i] >= 0)
			close(cap.dma[i]);
		munmap(cap.map[i], cap.len[i]);
	}
	ioctl(cap.fd, VIDIOC_REQBUFS, &req);
	close(cap.fd);
	cap.fd = -1;
	cap.streaming = false;
	cap.count = 0;
	cap.width = cap.height = 0;
}

/*
 * The capture's video node by its device: its number depends on the order of
 * registration, and the USB webcam or a USB camera may have /dev/video0.
 */
static int open_capture(void)
{
	char path[32];
	struct dirent *d;
	unsigned n;
	char extra;
	int fd = -1;
	DIR *dir = opendir(CAPTURE_NODES);

	if (!dir)
		return -1;
	while (fd < 0 && (d = readdir(dir))) {
		if (sscanf(d->d_name, "video%u%c", &n, &extra) != 1)
			continue;
		snprintf(path, sizeof(path), "/dev/video%u", n);
		fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
	}
	closedir(dir);
	return fd;
}

static int start_capture(int width, int height)
{
	struct v4l2_format fmt = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE };
	struct v4l2_requestbuffers req = {
		.flags = V4L2_MEMORY_FLAG_NON_COHERENT,
		.count = NBUF, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP,
	};
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

	cap.fd = open_capture();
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
		cap.dma[cap.count] = -1;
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
	cap.frame_at = monotonic_us();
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

/* A user less: the last one's frame goes back to the queue. */
static void put(int index)
{
	if (!--cap.users[index])
		requeue(index);
}

static void drop_newest(void)
{
	if (newest.index >= 0)
		put(newest.index);
	newest.index = -1;
}

/* Finished frames out of the queue; the last one becomes newest. */
static void dequeue(void)
{
	for (;;) {
		struct v4l2_buffer b = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP };

		if (ioctl(cap.fd, VIDIOC_DQBUF, &b))
			return;
		if (b.index >= cap.count)
			continue;
		if (b.flags & V4L2_BUF_FLAG_ERROR) {
			requeue(b.index);
			continue;
		}
		drop_newest();
		newest.index = (int)b.index;
		newest.seen = 0;
		newest.captured_at = (b.flags & V4L2_BUF_FLAG_TIMESTAMP_MASK) == V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC
			? (int64_t)b.timestamp.tv_sec * 1000000 + b.timestamp.tv_usec : 0;
		newest.grabbed_at = cap.frame_at = monotonic_us();
		cap.users[b.index] = 1;
	}
}

static int64_t newest_time(void)
{
	return newest.captured_at ? newest.captured_at : newest.grabbed_at;
}

/* The newest frame this reader has not had, or -1. It is the reader's until release(). */
static int take(enum reader who)
{
	dequeue();
	if (newest.index < 0 || (who && newest.seen & 1u << who) || monotonic_us() - newest_time() > NEWEST_US)
		return -1;
	if (who)
		newest.seen |= 1u << who;
	cap.users[newest.index]++;
	return newest.index;
}

/* The queue is short: newest stays out of it only for another stream. */
static void release(int index, enum reader who)
{
	int64_t now = monotonic_us();

	if (who)
		last_read[who] = now;
	put(index);
	for (int i = READ_VIDEO; i <= READ_MJPEG; i++)
		if (i != (int)who && last_read[i] && now - last_read[i] < SHARE_US)
			return;
	drop_newest();
}

/* take(), after waiting for a frame if there is none. */
static int grab(enum reader who)
{
	int64_t end = monotonic_us() + FRAME_TIMEOUT_MS * 1000;
	int index;

	while ((index = take(who)) < 0) {
		struct pollfd p = { .fd = cap.fd, .events = POLLIN };
		int64_t left = end - monotonic_us();

		if (left <= 0 || stopping)
			break;
		leave();
		int ready = poll(&p, 1, (int)(left / 1000) + 1);
		if (ready > 0 && !(p.revents & POLLIN))
			sleep_ms(1);	/* an error, not a frame */
		enter();
	}
	return index;
}

/* Before another try without a picture. A reader calls again at once, so others need the lock now. */
static void wait_input(void)
{
	pthread_mutex_unlock(&lock);
	sleep_ms(100);
	pthread_mutex_lock(&lock);
}

/*
 * The capture as the server asked for it. Results as kvm_vision.h: 0 with a
 * frame index in *index, -1 no picture, -4 the capture is being set up for a
 * new input size.
 */
static int frame(int *index, enum reader who)
{
again:
	while (stopping)
		pthread_cond_wait(&settled, &lock);
	read_source();
	if (edid_paused || !enabled || !source.width) {
		stop_capture();
		wait_input();
		return IMG_NOT_EXIST;
	}
	if (cap.width != source.width || cap.height != source.height) {
		stop_capture();
		/* It may have waited without the lock. */
		if (edid_paused || !enabled || !source.width || start_capture(source.width, source.height)) {
			wait_input();
			return IMG_NOT_EXIST;
		}
		return -4;
	}
	*index = grab(who);
	if (*index < 0) {
		if (stopping)
			goto again;
		/* The same mode but no frames: start the capture again. */
		if (monotonic_us() - cap.frame_at >= STALL_US)
			stop_capture();
		return IMG_NOT_EXIST;
	}
	if (cap.discard > 0) {
		cap.discard--;
		put(*index);
		drop_newest();
		return -5;
	}
	return 0;
}

/*
 * stream_size of the server: the input fitted into width x height, never enlarged, even. The box stands upright for a
 * portrait input.
 */
static void output_size(int box_width, int box_height, int *width, int *height)
{
	int w = cap.width, h = cap.height;

	if (w * 4 <= h * 3) {
		int swap = box_width;

		box_width = box_height;
		box_height = swap;
	}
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
 * The capture watermark (kvmv_set_watermark) consists of up to WM_BLOCKS
 * ARGB pictures given for a picture ref_w wide, each scaled to the output
 * (bilinear on premultiplied colour, so transparent pixels do not darken the
 * edges) and placed at a fraction of the free room inside the margin (0 left
 * or top, 1000 right or bottom). TDP uses a cached BGRA layer. The CPU renderer
 * needs Y, Cb, Cr and their alpha. Everything here runs under lock.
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

/* Limited-range BT.709, as the receiver sends the frame. */
static void video_ycc(float r, float g, float b, float *y, float *cb, float *cr)
{
	*y = 16 + 0.182586f * r + 0.614231f * g + 0.062007f * b;
	*cb = 128 - 0.100644f * r - 0.338572f * g + 0.439216f * b;
	*cr = 128 + 0.439216f * r - 0.398942f * g - 0.040274f * b;
}

/*
 * The blocks for an output of width x height, all or none: -1 when a block
 * cannot be made. Nothing is kept then, and the next picture tries again.
 */
static int wm_prepare(int width, int height, bool planes)
{
	struct wm_drawn made[WM_BLOCKS] = {0};
	int n = 0;
	float s;

	if (wm_out_width == width && wm_out_height == height && wm_out_generation == wm_generation &&
	    (!planes || !wm_out_count || wm_out[0].ya))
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
		if (!planes) {
			d->ya = NULL;
			n++;
			continue;
		}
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
					      bl = p & 0xff, l, u, v;
					size_t at = (size_t)y * sw + x + k;

					video_ycc(r, g, bl, &l, &u, &v);
					d->ya[at] = (uint8_t)(p >> 24);
					d->yv[at] = wm_clamp(l);
					a2 += a;
					cb += a * u;
					cr += a * v;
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
	if (wm_prepare(width, height, true)) {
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

struct session {
	struct encoder *encoder;
	unsigned codec, width, height, profile, fps, bitrate, frames;
	enum encoder_path path;
};

static struct session video, jpeg;
static _Atomic bool force_key;

static void stop_session(struct session *s)
{
	encoder_close(s->encoder);
	*s = (struct session){0};
}

static void stop_encoders(void)
{
	stop_session(&video);
	stop_session(&jpeg);
}

/* One output row of planes_row() as YUYV. */
static void pack_row(struct planes *p, const uint8_t *src, int row, int w, uint8_t *dst)
{
	uint8_t planar[MAX_WIDTH * 2];
	uint8_t *y = planar, *u = planar + w, *v = u + w / 2;

	planes_row(p, src, row, y, u, v);
	for (int j = 0; j < w; j += 2) {
		dst[2*j] = y[j];
		dst[2*j+1] = u[j/2];
		dst[2*j+2] = y[j+1];
		dst[2*j+3] = v[j/2];
	}
}

/* Only materialize a second YUYV frame for scaling, padding or the overlay. */
static int render(uint8_t *dst, const uint8_t *src, int w, int h)
{
	int stride = ((w + 15) & ~15) * 2;
	if (w == cap.width && h == cap.height && !wm_count) {
		for (int i = 0; i < h; i++)
			memcpy(dst + i * stride, src + i * w * 2, w * 2);
		return 0;
	}
	struct planes p;
	if (planes_init(&p, w, h))
		return -1;
	for (int i = 0; i < h; i++, dst += stride)
		pack_row(&p, src, i, w, dst);
	free(p.mem);
	return 0;
}

static void convert_jpeg(uint8_t *dst, const uint8_t *src, int w, int h)
{
	int stride = (w + 15) & ~15;
	uint8_t *chroma = dst + (size_t)stride * ((h + 15) & ~15);

	for (int i = 0; i < h; i += 2, dst += 2 * stride, chroma += stride, src += w * 4)
		jpeg_rows(dst, dst + stride, chroma, src, src + w * 2, w);
}

/* The same scaled and with the watermark. The encoder's buffer is uncached, so rows are finished before they go there. */
static int render_jpeg(uint8_t *dst, const uint8_t *src, int w, int h)
{
	int stride = (w + 15) & ~15;
	uint8_t *chroma = dst + (size_t)stride * ((h + 15) & ~15);
	struct planes p;

	if (planes_init(&p, w, h))
		return -1;
	for (int i = 0; i < h; i += 2, dst += 2 * stride, chroma += stride) {
		uint8_t rows[2][MAX_WIDTH * 2];

		pack_row(&p, src, i, w, rows[0]);
		pack_row(&p, src, i + 1, w, rows[1]);
		jpeg_rows(dst, dst + stride, chroma, rows[0], rows[1], w);
	}
	free(p.mem);
	return 0;
}

/* Composite the static blocks once per layout. TDP blends that layer with
 * the live frame. Both source and result use straight alpha. */
static uint32_t over(uint32_t upper, uint32_t lower)
{
	unsigned a = upper >> 24, b = lower >> 24;
	if (!a)
		return lower;
	if (a == 255 || !b)
		return upper;
	unsigned wa = a * 255, wb = b * (255 - a), sum = wa + wb;
	uint32_t result = ((sum + 127) / 255) << 24;
	for (int shift = 0; shift < 24; shift += 8) {
		unsigned v = ((upper >> shift) & 255) * wa + ((lower >> shift) & 255) * wb;
		result |= ((v + sum / 2) / sum) << shift;
	}
	return result;
}

/*
 * TDP turns the layer into YCbCr with JFIF's matrix. The frame under it is
 * limited-range BT.709, so the layer gets the RGB that this matrix turns into
 * the right codes. Pure green would need 275 there: clamped, it comes out
 * about 20 levels darker.
 */
static uint32_t tdp_colour(uint32_t p)
{
	float y, cb, cr;

	video_ycc(p >> 16 & 0xff, p >> 8 & 0xff, p & 0xff, &y, &cb, &cr);
	cb -= 128;
	cr -= 128;
	return (p & 0xff000000) | (uint32_t)wm_clamp(y + 1.402f * cr) << 16 |
	       (uint32_t)wm_clamp(y - 0.344136f * cb - 0.714136f * cr) << 8 | wm_clamp(y + 1.772f * cb);
}

static void draw_layer(uint32_t *pixels, int stride, int left, int top, int height)
{
	memset(pixels, 0, (size_t)stride * height * sizeof(*pixels));
	for (int i = 0; i < wm_out_count; i++) {
		const struct wm_drawn *d = &wm_out[i];
		for (int y = 0; y < d->h; y++) {
			uint32_t *row = pixels + (y + d->y - top) * stride + d->x - left;
			for (int x = 0; x < d->w; x++)
				row[x] = over(wm_sample(&wm[i], d->w, d->h, x, y), row[x]);
		}
	}
	for (size_t i = 0; i < (size_t)stride * height; i++)
		if (pixels[i])
			pixels[i] = tdp_colour(pixels[i]);
}

static int export_frame(int index)
{
	if (cap.dma[index] < 0) {
		struct v4l2_exportbuffer exp = {
			.type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .index = index, .flags = O_CLOEXEC,
		};
		if (ioctl(cap.fd, VIDIOC_EXPBUF, &exp))
			return -1;
		cap.dma[index] = exp.fd;
	}
	return cap.dma[index];
}

static int transform_frame(int index, int w, int h, uint8_t *bgr)
{
	struct overlay osd = { .x = w, .y = h, .generation = wm_generation, .draw = draw_layer };
	if (wm_count) {
		if (wm_prepare(w, h, false))
			return -1;
		int right = 0, bottom = 0;
		for (int i = 0; i < wm_out_count; i++) {
			const struct wm_drawn *d = &wm_out[i];
			if (d->x < osd.x)
				osd.x = d->x;
			if (d->y < osd.y)
				osd.y = d->y;
			if (d->x + d->w > right)
				right = d->x + d->w;
			if (d->y + d->h > bottom)
				bottom = d->y + d->h;
		}
		osd.width = right - osd.x;
		osd.height = bottom - osd.y;
	}
	int rc = image_transform(export_frame(index), cap.width, cap.height, w, h,
				 wm_count ? &osd : NULL, bgr);
	wm_missing = rc < 0 ? wm_count : 0;
	return rc;
}

static int open_session(struct session *s, struct session want)
{
	if (s->encoder && (s->codec != want.codec || s->width != want.width || s->height != want.height ||
	    s->profile != want.profile || s->fps != want.fps || s->bitrate != want.bitrate || s->path != want.path))
		stop_session(s);
	if (!s->encoder) {
		*s = want;
		s->encoder = encoder_open(s->codec, s->width, s->height, s->profile, s->fps, s->bitrate, s->path);
	}
	return s->encoder ? 0 : -1;
}

static int encode_video(int index, unsigned codec, unsigned w, unsigned h, unsigned profile,
			unsigned fps, unsigned bitrate, kvmv_video_sink sink, uintptr_t context)
{
	struct session *s = &video;
	bool direct = w == (unsigned)cap.width && h == (unsigned)cap.height && !wm_count && !(w & 15) &&
		      cap.len[index] >= (size_t)w * 2 * ((h + 15) & ~15u);
	enum encoder_path path = direct ? INPUT_VIN : INPUT_RENDER;

	if ((wm_count || w != (unsigned)cap.width || h != (unsigned)cap.height) &&
	    image_supported(cap.width, cap.height, w, h, wm_count != 0))
		path = INPUT_NV12;
	if (open_session(s, (struct session){ .codec = codec, .width = w, .height = h, .profile = profile,
					      .fps = fps, .bitrate = bitrate, .path = path }))
		return -2;
	int dmafd = -1;
	if (path != INPUT_RENDER) {
		dmafd = direct ? export_frame(index) : transform_frame(index, w, h, NULL);
		if (dmafd < 0) {
			stop_session(s);
			return -2;
		}
	} else if (render(encoder_input(s->encoder), cap.map[index], w, h)) {
		return -2;
	}
	bool key = __c11_atomic_exchange(&force_key, false, __ATOMIC_RELAXED) || !s->frames || s->frames >= fps * 2;
	int rc = encoder_start(s->encoder, dmafd, 0, key);
	if (!rc)
		rc = encoder_finish(s->encoder, sink, context);
	if (rc < 0)
		stop_session(s);
	else
		s->frames = key ? 1 : s->frames + 1;
	return rc;
}

/*
 * The frame in JFIF's colours (colour.h) into the encoder's free input. A
 * plain conversion runs without the lock. The scaler, the blender and the
 * watermark are shared, so their work stays under it.
 */
static int fill_jpeg(int index, int w, int h)
{
	uint8_t *dst = encoder_input(jpeg.encoder);

	if (w == cap.width && h == cap.height && !wm_count) {
		leave();
		convert_jpeg(dst, cap.map[index], w, h);
		enter();
		return 0;
	}
	if (image_supported(cap.width, cap.height, w, h, wm_count != 0))
		return image_to_jpeg(transform_frame(index, w, h, NULL), w, h, dst);
	return render_jpeg(dst, cap.map[index], w, h);
}

/*
 * The CPU's work on a picture and JENC's together take longer than a frame of
 * a large input. A stream whose reader comes straight back therefore gets its
 * next picture filled while this one is encoded, if a frame arrives by then.
 * This one is handed over after that, up to one conversion later. Not beside a
 * video stream, which needs the CPU.
 */
static struct {
	bool ready;		/* in the encoder's free input */
	int64_t taken_at;	/* when it was captured */
	int64_t returned_at;	/* the last stream read; 0 after an error */
} ahead;
#define AHEAD_GAP_US 4000
#define AHEAD_MAX_AGE_US 50000

static void fill_ahead(int w, int h)
{
	struct pollfd p[2] = {
		{ .fd = cap.fd, .events = POLLIN },
		{ .fd = encoder_descriptor(jpeg.encoder), .events = POLLIN },
	};

	leave();
	int ready = poll(p, 2, FRAME_TIMEOUT_MS);
	enter();
	if (ready <= 0 || !(p[0].revents & POLLIN) || stopping)
		return;
	int index = take(READ_MJPEG);
	if (index < 0)
		return;
	unsigned generation = wm_generation;
	ahead.taken_at = newest_time();
	ahead.ready = !fill_jpeg(index, w, h) && generation == wm_generation;
	release(index, READ_MJPEG);
}

/* Whether the picture filled during the last read is still the one to send. */
static bool take_ahead(uint16_t box_width, uint16_t box_height)
{
	int w, h;

	if (!ahead.ready || !jpeg.encoder || monotonic_us() - ahead.taken_at > AHEAD_MAX_AGE_US)
		return false;
	read_source();
	if (edid_paused || !enabled || cap.width != source.width || cap.height != source.height)
		return false;
	output_size(box_width, box_height, &w, &h);
	return (unsigned)(w & ~3) == jpeg.width && (unsigned)h == jpeg.height;
}

/* stream_* has one record of what was written: the MJPEG and the video reader both write it. Under the lock. */
static void publish_stream_size(int width, int height)
{
	static int published_width = -1, published_height = -1;

	publish("/run/nanokvm/stream_width", width, &published_width);
	publish("/run/nanokvm/stream_height", height, &published_height);
}

/*
 * A stream picture publishes its size: mjpeg_* as the MJPEG stream's,
 * stream_* as the size viewers get (RustDesk, diagnostics). A screenshot
 * of another size leaves them alone.
 */
static int read_jpeg(uint16_t width, uint16_t height, uint16_t quality, kvmv_video_sink sink,
		     uintptr_t context, bool stream)
{
	/* The lock is given up in between, and there is one JPEG encoder. Taken before the lock. */
	static pthread_mutex_t one = PTHREAD_MUTEX_INITIALIZER;
	static int published[2] = { -1, -1 };
	enum reader who = stream ? READ_MJPEG : READ_ONCE;
	int index = -1, w, h, result;

	pthread_mutex_lock(&one);
	pthread_mutex_lock(&lock);
	bool hurry = stream && !video.encoder && monotonic_us() - ahead.returned_at < AHEAD_GAP_US;
	bool filled = hurry && take_ahead(width, height);
	ahead.ready = false;
	ahead.returned_at = 0;
	result = filled ? 0 : frame(&index, who);
	if (result)
		goto out;
	output_size(width, height, &w, &h);
	w &= ~3;
	if (stream) {
		publish("/run/nanokvm/mjpeg_width", w, &published[0]);
		publish("/run/nanokvm/mjpeg_height", h, &published[1]);
		publish_stream_size(w, h);
	}
	if (quality < 10)
		quality = 10;
	if (quality > 100)
		quality = 100;
	if (!filled) {
		result = open_session(&jpeg, (struct session){ .width = w, .height = h, .path = INPUT_RENDER }) ||
			 fill_jpeg(index, w, h) ? -2 : 0;
		release(index, who);
	}
	if (!result)
		result = encoder_start(jpeg.encoder, -1, quality, false);
	if (!result) {
		if (hurry)
			fill_ahead(w, h);
		leave();
		result = encoder_finish(jpeg.encoder, sink, context);
		enter();
	}
	if (result < 0) {
		stop_session(&jpeg);
		ahead.ready = false;
	} else if (stream) {
		ahead.returned_at = monotonic_us();
	}
out:
	pthread_mutex_unlock(&lock);
	pthread_mutex_unlock(&one);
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

/* Of the last video picture; only the thread that reads the video uses them. */
static int32_t video_capture_us = -1, video_encode_us = -1;

void kvmv_video_times(int32_t *capture_us, int32_t *encode_us)
{
	*capture_us = video_capture_us;
	*encode_us = video_encode_us;
}

int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile,
			    uint16_t bitrate, uint8_t fps, kvmv_video_sink sink, uintptr_t context)
{
	int index, w, h;
	if (codec != 1 && codec != 2)
		return -6;
	pthread_mutex_lock(&lock);
	int result = frame(&index, READ_VIDEO);
	if (!result) {
		output_size(width, height, &w, &h);
		w &= ~3;
		int64_t captured = newest.captured_at, start = monotonic_us(), age = start - captured;
		result = encode_video(index, codec, w, h, h264_profile, fps ? fps : 60,
				      bitrate ? bitrate : 8000, sink, context);
		release(index, READ_VIDEO);
		if (result >= 0) {
			video_capture_us = captured && age >= 0 && age < 1000000 ? (int32_t)age : -1;
			video_encode_us = (int32_t)(monotonic_us() - start);
			publish_stream_size(w, h);
		}
	}
	pthread_mutex_unlock(&lock);
	return result;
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

/* Keep the shared ABI. JENC emits only 4:2:0. */
int set_mjpeg_chroma(uint8_t enable_422) { return enable_422 ? -EOPNOTSUPP : 0; }
uint8_t get_mjpeg_chroma_status(void) { return 0; }

int kvmv_mjpeg_tiles_release(void) { return 0; }
void kvmv_request_keyframe(void) { force_key = true; }
void set_frame_detact(uint8_t on) { (void)on; }
/* Stop VIN before the bridge drops the link. Preserve the user's HDMI
 * setting and let the next frame reopen capture at the new source size. */
int kvmv_edid_maintenance(uint8_t pause)
{
	pthread_mutex_lock(&lock);
	edid_paused = pause != 0;
	if (edid_paused)
		stop_capture();
	source.read_at.tv_sec = 0;
	pthread_mutex_unlock(&lock);
	return 0;
}
int kvmv_set_capture_fps(uint8_t fps) { (void)fps; return 0; }
int kvmv_set_first_capture_yuv420(uint8_t want) { (void)want; return 0; }
void kvmv_set_video_session_active(int active)
{
	if (!active) {
		pthread_mutex_lock(&lock);
		stop_session(&video);
		pthread_mutex_unlock(&lock);
	}
}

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
	ahead.ready = false;	/* filled without it */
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
	char text[16];

	if (!enabled || kvmv_hdmi_signal_active() || !read_text("hdmi_rx_status", text, sizeof(text)))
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
 * The picture as planar B, G, R for the models and the preview: full range,
 * from the capture's limited-range BT.709.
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
	result = frame(&index, READ_ONCE);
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
	} else if (!scaled && (width > 4096 || height > 4096)) {
		result = -14;
	} else if (image_supported(cap.width, cap.height, width, height, true)) {
		result = transform_frame(index, width, height, out) < 0 ? -EIO : 0;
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
				/* 1.1644, 1.7927, 0.2132, 0.5329, 2.1124 in 16.16. */
				int l = (row[x] - 16) * 76309 + 32768, u = cb[x / 2] - 128, v = cr[x / 2] - 128;

				r[x] = clamp8((l + 117489 * v) >> 16);
				g[x] = clamp8((l - 13975 * u - 34925 * v) >> 16);
				b[x] = clamp8((l + 138438 * u) >> 16);
			}
		}
		free(row);
		free(p.mem);
		result = 0;
	}
	release(index, READ_ONCE);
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
