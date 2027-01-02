// SPDX-License-Identifier: GPL-3.0-only
/*
 * libkvm for the Luckfox PicoKVM Lite (RV1106): the HDMI picture from the
 * TC358743 through the CSI-2 receiver and the VICAP (rkcif), encoded by the
 * VEPU540C (rockchip-vepu540c) to JPEG or H.264. The encoder reads the
 * capture's UYVY buffers over DMA-BUF: no picture is copied or touched by
 * the CPU.
 *
 * A stream smaller than the HDMI input goes through the RGA2 (rockchip-rga)
 * first, which reads the same buffers and writes a smaller NV12 picture for
 * the encoder. The RGA2 also makes the BGR pictures of the screen reader,
 * the only ones the CPU reads. The watermark is drawn by the encoder's
 * on-screen display into the JPEG and video streams, not into the screen
 * reader's pictures. There is no change map.
 *
 * One mutex serializes the readers: they share the capture queue.
 */
#include "kvm_vision.h"

#include <dirent.h>
#include <errno.h>
#include <poll.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <linux/media.h>
#include <linux/media-bus-format.h>
#include <linux/v4l2-subdev.h>
#include <linux/videodev2.h>

#define CAPTURE_DRIVER "rockchip-cif"
#define ENCODER_DRIVER "rockchip-vepu540c"
#define SCALER_DRIVER "rockchip-rga"
#define BRIDGE_NAME "tc358743"
#define NBUF 4
/* What the TC358743 delivers at most, and the encoder's least */
#define MAX_WIDTH 1920
#define MAX_HEIGHT 1200
#define MIN_SIZE 64
/* The subdevices between the bridge and the video node */
#define MAX_CHAIN 4
/* A frame is due every 33 ms at 30 Hz. */
#define FRAME_TIMEOUT_MS 200
/* The first frames after a start may hold the previous picture. */
#define START_DISCARD 2
/* Without frames for this many timeouts (1 s) the capture starts again. */
#define STALL_LIMIT 5
/* The encoder takes a few milliseconds for a frame */
#define ENCODE_TIMEOUT_MS 500
#define SCALE_TIMEOUT_MS 500
/* The RGA2's least width and height, and how far it scales in one pass */
#define SCALE_MIN 34
#define SCALE_FACTOR 16
/*
 * The regions of the encoder's on-screen display, controls of
 * rockchip-vepu540c: left, top, width and height, then the pixels as
 * 0xAARRGGBB words. One word turns a region off.
 */
#define OSD_CONTROL(n) (V4L2_CID_USER_BASE + 0x1260 + (n))
#define OSD_REGIONS 8
#define OSD_HEADER 4
#define OSD_MAX_PIXELS (1 << 20)
/*
 * Place and size of a region are multiples of this, the padding transparent.
 * Rockchip's documents ask for it on some of their encoders, and it costs
 * nothing where it is not needed.
 */
#define OSD_ALIGN 16

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* The capture pipeline, found once: the subdevices in order, then the node */
static struct {
	bool found;
	char bridge[32];
	char video[32];
	struct {
		char path[32];
		unsigned sink, source;	/* pads; the bridge has no sink */
	} sub[MAX_CHAIN];
	unsigned subs;
} pipe_;

static struct {
	int fd;
	int width, height;	/* the format the queue runs at */
	bool streaming;
	unsigned count;
	int dma[NBUF];
	unsigned stride, size;
	int discard;
	int misses;	/* timeouts in a row */
} cap = { .fd = -1 };

static struct {
	int fd;	/* the bridge, kept open */
	int width, height, fps;
	struct v4l2_dv_timings timings;
	struct timespec read_at;
} source = { .fd = -1 };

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

static long elapsed_ms(const struct timespec *from)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (now.tv_sec - from->tv_sec) * 1000 + (now.tv_nsec - from->tv_nsec) / 1000000;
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

/* The node in /dev of a character device, by its number */
static int dev_path(unsigned major_, unsigned minor_, char *path, size_t size)
{
	struct dirent *e;
	struct stat st;
	DIR *d = opendir("/dev");
	int found = -1;

	if (!d)
		return -1;
	while (found && (e = readdir(d))) {
		if (strncmp(e->d_name, "video", 5) && strncmp(e->d_name, "v4l-subdev", 10))
			continue;
		snprintf(path, size, "/dev/%s", e->d_name);
		if (!stat(path, &st) && S_ISCHR(st.st_mode) && major(st.st_rdev) == major_ &&
		    minor(st.st_rdev) == minor_)
			found = 0;
	}
	closedir(d);
	return found;
}

/* The enabled link (or else the only one) that leaves the entity */
static int next_link(int fd, const struct media_entity_desc *entity, struct media_link_desc *out)
{
	struct media_pad_desc pads[8];
	struct media_link_desc links[8];
	struct media_links_enum e = { .entity = entity->id, .pads = pads, .links = links };
	int pick = -1, outgoing = 0;

	if (entity->pads > 8 || entity->links > 8 || ioctl(fd, MEDIA_IOC_ENUM_LINKS, &e))
		return -1;
	for (unsigned i = 0; i < entity->links; i++) {
		if (links[i].source.entity != entity->id)
			continue;
		outgoing++;
		if (links[i].flags & MEDIA_LNK_FL_ENABLED) {
			pick = i;
			break;
		}
		if (pick < 0)
			pick = i;
	}
	if (pick < 0)
		return -1;
	if (!(links[pick].flags & MEDIA_LNK_FL_ENABLED)) {
		if (outgoing != 1)
			return -1;
		links[pick].flags |= MEDIA_LNK_FL_ENABLED;
		if (ioctl(fd, MEDIA_IOC_SETUP_LINK, &links[pick]))
			return -1;
	}
	*out = links[pick];
	return 0;
}

/* From the bridge along the links to the video node */
static int find_pipe_in(int fd)
{
	struct media_entity_desc entity = { .id = MEDIA_ENT_ID_FLAG_NEXT };
	struct media_link_desc link;
	unsigned sink = 0;

	for (;; entity.id |= MEDIA_ENT_ID_FLAG_NEXT) {
		if (ioctl(fd, MEDIA_IOC_ENUM_ENTITIES, &entity))
			return -1;
		if (!strncmp(entity.name, BRIDGE_NAME, strlen(BRIDGE_NAME)))
			break;
	}
	pipe_.subs = 0;
	for (;;) {
		char path[32];

		if (dev_path(entity.dev.major, entity.dev.minor, path, sizeof(path)))
			return -1;
		if (entity.type == MEDIA_ENT_T_DEVNODE_V4L) {
			snprintf(pipe_.video, sizeof(pipe_.video), "%s", path);
			return pipe_.subs ? 0 : -1;
		}
		if (pipe_.subs == MAX_CHAIN || next_link(fd, &entity, &link))
			return -1;
		snprintf(pipe_.sub[pipe_.subs].path, sizeof(path), "%s", path);
		pipe_.sub[pipe_.subs].sink = sink;
		pipe_.sub[pipe_.subs].source = link.source.index;
		pipe_.subs++;
		sink = link.sink.index;
		entity = (struct media_entity_desc){ .id = link.sink.entity };
		if (ioctl(fd, MEDIA_IOC_ENUM_ENTITIES, &entity))
			return -1;
	}
}

static int find_pipe(void)
{
	if (pipe_.found)
		return 0;
	for (int i = 0; i < 8 && !pipe_.found; i++) {
		struct media_device_info info;
		char path[32];
		int fd;

		snprintf(path, sizeof(path), "/dev/media%d", i);
		fd = open(path, O_RDWR | O_CLOEXEC);
		if (fd < 0)
			continue;
		if (!ioctl(fd, MEDIA_IOC_DEVICE_INFO, &info) && !strcmp(info.driver, CAPTURE_DRIVER) &&
		    !find_pipe_in(fd)) {
			snprintf(pipe_.bridge, sizeof(pipe_.bridge), "%s", pipe_.sub[0].path);
			pipe_.found = true;
		}
		close(fd);
	}
	return pipe_.found ? 0 : -1;
}

/* The source's mode, read at most every 200 ms. */
static void read_source(void)
{
	static int published_width = -1, published_height = -1, published_fps = -1;
	struct v4l2_dv_timings t = { 0 };
	const struct v4l2_bt_timings *bt = &t.bt;

	if (source.read_at.tv_sec && elapsed_ms(&source.read_at) < 200)
		return;
	clock_gettime(CLOCK_MONOTONIC, &source.read_at);
	source.width = source.height = source.fps = 0;
	if (source.fd < 0 && !find_pipe())
		source.fd = open(pipe_.bridge, O_RDWR | O_CLOEXEC);
	/* Fails without a signal and while the bridge is locking to one */
	if (source.fd >= 0 && !ioctl(source.fd, VIDIOC_SUBDEV_QUERY_DV_TIMINGS, &t) &&
	    t.type == V4L2_DV_BT_656_1120 && !bt->interlaced &&
	    bt->width >= MIN_SIZE && bt->height >= MIN_SIZE && bt->width <= MAX_WIDTH &&
	    bt->height <= MAX_HEIGHT && !(bt->width % 2) && !(bt->height % 2)) {
		uint64_t total = (uint64_t)V4L2_DV_BT_FRAME_WIDTH(bt) * V4L2_DV_BT_FRAME_HEIGHT(bt);

		source.width = bt->width;
		source.height = bt->height;
		source.fps = total ? (bt->pixelclock + total / 2) / total : 0;
		source.timings = t;
	}
	source_width = source.width;
	publish("/run/nanokvm/width", source.width, &published_width);
	publish("/run/nanokvm/height", source.height, &published_height);
	publish("/run/nanokvm/input_fps", source.fps, &published_fps);
}

static void stop_encoders(void);

static void stop_capture(void)
{
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
	struct v4l2_requestbuffers req = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
	};

	/* The encoders hold the capture's buffers */
	stop_encoders();
	if (cap.fd < 0)
		return;
	if (cap.streaming)
		ioctl(cap.fd, VIDIOC_STREAMOFF, &type);
	for (unsigned i = 0; i < cap.count; i++)
		close(cap.dma[i]);
	ioctl(cap.fd, VIDIOC_REQBUFS, &req);
	close(cap.fd);
	cap.fd = -1;
	cap.streaming = false;
	cap.count = 0;
	cap.width = cap.height = 0;
}

/* The bridge's timings, then the picture's format on every pad on the way */
static int setup_pipe(int width, int height)
{
	if (ioctl(source.fd, VIDIOC_SUBDEV_S_DV_TIMINGS, &source.timings))
		return -1;
	for (unsigned i = 0; i < pipe_.subs; i++) {
		int fd = i ? open(pipe_.sub[i].path, O_RDWR | O_CLOEXEC) : source.fd;
		int failed = fd < 0;

		/* The sink first: a subdevice copies it to its source */
		for (int end = i ? 0 : 1; end < 2 && !failed; end++) {
			struct v4l2_subdev_format f = {
				.which = V4L2_SUBDEV_FORMAT_ACTIVE,
				.pad = end ? pipe_.sub[i].source : pipe_.sub[i].sink,
				.format = {
					.width = width, .height = height,
					.code = MEDIA_BUS_FMT_UYVY8_1X16, .field = V4L2_FIELD_NONE,
				},
			};

			failed = ioctl(fd, VIDIOC_SUBDEV_S_FMT, &f) || (int)f.format.width != width ||
				 (int)f.format.height != height ||
				 f.format.code != MEDIA_BUS_FMT_UYVY8_1X16;
		}
		if (i && fd >= 0)
			close(fd);
		if (failed)
			return -1;
	}
	return 0;
}

static int queue_capture(unsigned index)
{
	struct v4l2_plane plane = { 0 };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.index = index, .m.planes = &plane, .length = 1,
	};

	return ioctl(cap.fd, VIDIOC_QBUF, &b);
}

static void requeue(unsigned index)
{
	queue_capture(index);
}

static int start_capture(int width, int height)
{
	struct v4l2_format fmt = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE };
	struct v4l2_pix_format_mplane *pix = &fmt.fmt.pix_mp;
	struct v4l2_requestbuffers req = {
		.count = NBUF, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
	};
	int type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;

	if (setup_pipe(width, height))
		return -1;
	cap.fd = open(pipe_.video, O_RDWR | O_NONBLOCK | O_CLOEXEC);
	if (cap.fd < 0)
		return -1;
	pix->width = width;
	pix->height = height;
	pix->pixelformat = V4L2_PIX_FMT_UYVY;
	pix->field = V4L2_FIELD_NONE;
	if (ioctl(cap.fd, VIDIOC_S_FMT, &fmt) || (int)pix->width != width ||
	    (int)pix->height != height || pix->pixelformat != V4L2_PIX_FMT_UYVY ||
	    pix->num_planes != 1 || pix->plane_fmt[0].bytesperline < (unsigned)width * 2)
		goto fail;
	cap.stride = pix->plane_fmt[0].bytesperline;
	cap.size = pix->plane_fmt[0].sizeimage;
	if (ioctl(cap.fd, VIDIOC_REQBUFS, &req) || req.count < 2)
		goto fail;
	for (cap.count = 0; cap.count < req.count && cap.count < NBUF; cap.count++) {
		struct v4l2_exportbuffer e = {
			.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .index = cap.count,
			.flags = O_CLOEXEC | O_RDWR,
		};

		if (ioctl(cap.fd, VIDIOC_EXPBUF, &e))
			goto fail;
		cap.dma[cap.count] = e.fd;
		if (queue_capture(cap.count)) {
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

static int64_t monotonic_us(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (int64_t)now.tv_sec * 1000000 + now.tv_nsec / 1000;
}

/* When the frame grab() returned was captured (CLOCK_MONOTONIC, us); 0 unknown. */
static int64_t grabbed_at;

/* The newest finished frame; older ones go back to the queue. */
static int grab(void)
{
	struct pollfd p = { .fd = cap.fd, .events = POLLIN };
	int newest = -1;

	if (poll(&p, 1, FRAME_TIMEOUT_MS) <= 0)
		return -1;
	for (;;) {
		struct v4l2_plane plane = { 0 };
		struct v4l2_buffer b = {
			.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
			.m.planes = &plane, .length = 1,
		};

		if (ioctl(cap.fd, VIDIOC_DQBUF, &b))
			break;
		if (newest >= 0)
			requeue(newest);
		newest = (b.flags & V4L2_BUF_FLAG_ERROR) || b.index >= cap.count ? -1 : (int)b.index;
		if (newest < 0 && b.index < cap.count)
			requeue(b.index);
		grabbed_at = (b.flags & V4L2_BUF_FLAG_TIMESTAMP_MASK) == V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC
			? (int64_t)b.timestamp.tv_sec * 1000000 + b.timestamp.tv_usec : 0;
	}
	return newest;
}

/*
 * The capture at the source's size. Results as kvm_vision.h: 0 with a frame
 * index in *index, -1 no picture, -4 the capture is being set up for a new
 * input size.
 */
static int frame(int *index)
{
	read_source();
	if (edid_paused || !enabled || !source.width) {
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

/*
 * One open file of the RGA2: the capture's picture in, one picture of
 * another size or format out, in a buffer of its own.
 */
struct scaler {
	int fd;
	int width, height;
	uint32_t format;
	unsigned stride, size;
	int dma;
	void *map;	/* for the CPU, when asked for */
	size_t map_len;
};

/* One open file of the encoder: a JPEG, an H.264 or an H.265 stream */
struct session {
	int fd;
	uint32_t format;	/* of the coded stream, a V4L2 one */
	unsigned fps, bitrate, quality;
	int width, height;	/* of its pictures */
	struct scaler scaler;	/* in use when they are not the capture's */
	void *out;
	size_t out_len;
	unsigned mark;		/* the watermark it was last given, by its number */
	unsigned regions;	/* a bit for each region that is on */
	int missing;		/* blocks of the watermark that are not */
};

#define NO_SCALER { .fd = -1, .dma = -1 }
#define NO_SESSION { .fd = -1, .scaler = NO_SCALER }
static struct session video = NO_SESSION, jpeg = NO_SESSION;
/* The screen reader's pictures */
static struct scaler reader = NO_SCALER;
/*
 * Set when the scaler did not start or did not answer: from then on the
 * streams have the input's size, as they had before there was a scaler.
 */
static bool scaler_failed;
static _Atomic bool force_key;

/*
 * The watermark: blocks for a picture ref_width wide, as kvmv_set_watermark
 * got them. Each change has a number of its own; a session starts with 0,
 * the number of no watermark.
 */
static struct {
	struct {
		uint32_t *argb;
		int width, height, x, y;
	} blocks[OSD_REGIONS];
	int count, ref_width, margin;
	unsigned number;
} mark;

static int set_region(int fd, int region, uint32_t *words, unsigned count)
{
	struct v4l2_ext_control c = {
		.id = OSD_CONTROL(region), .size = count * sizeof(*words), .p_u32 = words,
	};
	struct v4l2_ext_controls cs = { .which = V4L2_CTRL_WHICH_CUR_VAL, .count = 1, .controls = &c };

	return ioctl(fd, VIDIOC_S_EXT_CTRLS, &cs);
}

/* Block b of the watermark onto the pictures of a session: 0 when it is on */
static int mark_block(struct session *s, int b)
{
	const uint32_t *in = mark.blocks[b].argb;
	int in_width = mark.blocks[b].width, in_height = mark.blocks[b].height;
	/* The picture's part that regions can lie in */
	int pic_width = s->width / OSD_ALIGN * OSD_ALIGN, pic_height = s->height / OSD_ALIGN * OSD_ALIGN;
	/* The block at the scale of this picture, placed as on the other boards */
	int64_t num = s->width, den = mark.ref_width;
	int width = (in_width * num + den / 2) / den, height = (in_height * num + den / 2) / den;
	int margin = (mark.margin * num + den / 2) / den;
	int room_x, room_y, x, y, left, top, right, bottom, result;
	uint32_t *words, *out;

	width = (width < 2 ? 2 : width > s->width ? s->width : width) & ~1;
	height = (height < 2 ? 2 : height > s->height ? s->height : height) & ~1;
	room_x = s->width - width - 2 * margin;
	room_y = s->height - height - 2 * margin;
	x = margin + (int)((int64_t)(room_x < 0 ? 0 : room_x) * mark.blocks[b].x / 1000);
	y = margin + (int)((int64_t)(room_y < 0 ? 0 : room_y) * mark.blocks[b].y / 1000);
	x = x > s->width - width ? s->width - width : x;
	y = y > s->height - height ? s->height - height : y;
	x = x < 0 ? 0 : x;
	y = y < 0 ? 0 : y;
	/* The region around it. What is beyond the picture's part is cut off */
	left = x / OSD_ALIGN * OSD_ALIGN;
	top = y / OSD_ALIGN * OSD_ALIGN;
	right = (x + width + OSD_ALIGN - 1) / OSD_ALIGN * OSD_ALIGN;
	bottom = (y + height + OSD_ALIGN - 1) / OSD_ALIGN * OSD_ALIGN;
	right = right > pic_width ? pic_width : right;
	bottom = bottom > pic_height ? pic_height : bottom;
	if (left >= right || top >= bottom || (right - left) * (bottom - top) > OSD_MAX_PIXELS)
		return -1;
	words = calloc(OSD_HEADER + (size_t)(right - left) * (bottom - top), sizeof(*words));
	if (!words)
		return -1;
	words[0] = left;
	words[1] = top;
	words[2] = right - left;
	words[3] = bottom - top;
	out = words + OSD_HEADER;
	/*
	 * Each pixel from the four of the block around its centre, in 1/256.
	 * Colours are weighed by their alpha: a transparent pixel has none
	 */
	for (int row = top > y ? top : y; row < bottom && row < y + height; row++) {
		int fy = (int64_t)(2 * (row - y) + 1) * in_height * 128 / height - 128;
		int y0, y1, ty;

		fy = fy < 0 ? 0 : fy;
		y0 = fy >> 8 > in_height - 1 ? in_height - 1 : fy >> 8;
		y1 = y0 + 1 > in_height - 1 ? in_height - 1 : y0 + 1;
		ty = fy - (y0 << 8) > 256 ? 256 : fy - (y0 << 8);
		for (int col = left > x ? left : x; col < right && col < x + width; col++) {
			int fx = (int64_t)(2 * (col - x) + 1) * in_width * 128 / width - 128;
			int x0, x1, tx;
			uint32_t p[4], k[4];
			uint64_t a = 0, r = 0, g = 0, bl = 0;

			fx = fx < 0 ? 0 : fx;
			x0 = fx >> 8 > in_width - 1 ? in_width - 1 : fx >> 8;
			x1 = x0 + 1 > in_width - 1 ? in_width - 1 : x0 + 1;
			tx = fx - (x0 << 8) > 256 ? 256 : fx - (x0 << 8);
			p[0] = in[(size_t)y0 * in_width + x0];
			p[1] = in[(size_t)y0 * in_width + x1];
			p[2] = in[(size_t)y1 * in_width + x0];
			p[3] = in[(size_t)y1 * in_width + x1];
			k[0] = (256 - tx) * (256 - ty);
			k[1] = tx * (256 - ty);
			k[2] = (256 - tx) * ty;
			k[3] = tx * ty;
			for (int i = 0; i < 4; i++) {
				uint64_t weight = (uint64_t)k[i] * (p[i] >> 24);

				a += weight;
				r += weight * (p[i] >> 16 & 0xff);
				g += weight * (p[i] >> 8 & 0xff);
				bl += weight * (p[i] & 0xff);
			}
			if (!a)
				continue;
			out[(size_t)(row - top) * (right - left) + (col - left)] =
				(uint32_t)((a + 32768) >> 16) << 24 | (uint32_t)((r + a / 2) / a) << 16 |
				(uint32_t)((g + a / 2) / a) << 8 | (uint32_t)((bl + a / 2) / a);
		}
	}
	result = set_region(s->fd, b, words, OSD_HEADER + (right - left) * (bottom - top));
	free(words);
	return result;
}

/* The watermark as it is now onto the pictures of a session */
static void mark_session(struct session *s)
{
	if (s->mark == mark.number)
		return;
	s->mark = mark.number;
	s->missing = 0;
	for (int i = 0; i < OSD_REGIONS; i++) {
		uint32_t off = 0;

		if (i < mark.count && !mark_block(s, i)) {
			s->regions |= 1u << i;
			continue;
		}
		if (i < mark.count)
			s->missing++;
		/* A region that stays on shows the watermark before this one */
		if ((s->regions & 1u << i) && set_region(s->fd, i, &off, 1))
			continue;
		s->regions &= ~(1u << i);
	}
}

static void stop_scaler(struct scaler *z)
{
	if (z->map)
		munmap(z->map, z->map_len);
	if (z->dma >= 0)
		close(z->dma);
	/* Closing the file stops both queues and frees their buffers */
	if (z->fd >= 0)
		close(z->fd);
	*z = (struct scaler)NO_SCALER;
}

static void stop_session(struct session *s)
{
	if (s->fd >= 0) {
		if (s->out)
			munmap(s->out, s->out_len);
		/* As for the scaler. The encoder goes first: it holds the scaler's picture */
		close(s->fd);
	}
	stop_scaler(&s->scaler);
	*s = (struct session)NO_SESSION;
}

static void stop_encoders(void)
{
	stop_session(&video);
	stop_session(&jpeg);
	stop_scaler(&reader);
}

static int open_device(const char *driver)
{
	for (int i = 0; i < 16; i++) {
		struct v4l2_capability c;
		char path[32];
		int fd;

		snprintf(path, sizeof(path), "/dev/video%d", i);
		fd = open(path, O_RDWR | O_CLOEXEC);
		if (fd < 0)
			continue;
		if (!ioctl(fd, VIDIOC_QUERYCAP, &c) && !strcmp((char *)c.driver, driver))
			return fd;
		close(fd);
	}
	return -1;
}

/*
 * stream_size of the server: the input fitted into width x height, never
 * enlarged. A smaller picture has a width the scaler and the encoder lay
 * out alike (a multiple of 8) and is no smaller than either of them takes.
 */
static void output_size(int box_width, int box_height, int *width, int *height)
{
	int w = cap.width, h = cap.height;

	*width = w;
	*height = h;
	if (scaler_failed || box_width <= 0 || box_height <= 0 || (w <= box_width && h <= box_height))
		return;
	if ((long)box_width * h <= (long)box_height * w) {
		h = (int)((long)h * box_width / w);
		w = box_width;
	} else {
		w = (int)((long)w * box_height / h);
		h = box_height;
	}
	w &= ~7;
	h &= ~1;
	if (w < MIN_SIZE || h < MIN_SIZE || w * SCALE_FACTOR < cap.width || h * SCALE_FACTOR < cap.height)
		return;
	*width = w;
	*height = h;
}

/* The scaler from the capture's size and format to this one */
static int start_scaler(struct scaler *z, int width, int height, uint32_t format, bool map)
{
	struct v4l2_format in = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE };
	struct v4l2_format out = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE };
	struct v4l2_requestbuffers req = {
		.count = cap.count, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_DMABUF,
	};
	struct v4l2_exportbuffer e = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .flags = O_CLOEXEC | O_RDWR,
	};
	struct v4l2_plane plane = { 0 };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.m.planes = &plane, .length = 1,
	};
	int type;

	*z = (struct scaler)NO_SCALER;
	z->fd = open_device(SCALER_DRIVER);
	if (z->fd < 0)
		return -1;
	/*
	 * The capture's rows as they are. Full range BT.601, as a JPEG decoder
	 * reads the stream: the BGR pictures show what the viewers see.
	 */
	in.fmt.pix_mp.width = cap.width;
	in.fmt.pix_mp.height = cap.height;
	in.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_UYVY;
	in.fmt.pix_mp.field = V4L2_FIELD_NONE;
	in.fmt.pix_mp.num_planes = 1;
	in.fmt.pix_mp.colorspace = V4L2_COLORSPACE_JPEG;
	in.fmt.pix_mp.ycbcr_enc = V4L2_YCBCR_ENC_601;
	in.fmt.pix_mp.quantization = V4L2_QUANTIZATION_FULL_RANGE;
	if (ioctl(z->fd, VIDIOC_S_FMT, &in) || (int)in.fmt.pix_mp.width != cap.width ||
	    (int)in.fmt.pix_mp.height != cap.height ||
	    in.fmt.pix_mp.pixelformat != V4L2_PIX_FMT_UYVY ||
	    in.fmt.pix_mp.plane_fmt[0].bytesperline != cap.stride ||
	    in.fmt.pix_mp.plane_fmt[0].sizeimage > cap.size)
		goto fail;
	out.fmt.pix_mp.width = width;
	out.fmt.pix_mp.height = height;
	out.fmt.pix_mp.pixelformat = format;
	out.fmt.pix_mp.field = V4L2_FIELD_NONE;
	out.fmt.pix_mp.num_planes = 1;
	if (ioctl(z->fd, VIDIOC_S_FMT, &out) || (int)out.fmt.pix_mp.width != width ||
	    (int)out.fmt.pix_mp.height != height || out.fmt.pix_mp.pixelformat != format ||
	    out.fmt.pix_mp.num_planes != 1)
		goto fail;
	z->stride = out.fmt.pix_mp.plane_fmt[0].bytesperline;
	z->size = out.fmt.pix_mp.plane_fmt[0].sizeimage;
	/* A buffer for each of the capture's, which stays attached to it */
	if (ioctl(z->fd, VIDIOC_REQBUFS, &req) || req.count < cap.count)
		goto fail;
	req = (struct v4l2_requestbuffers){
		.count = 1, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
	};
	if (ioctl(z->fd, VIDIOC_REQBUFS, &req) || req.count < 1 || ioctl(z->fd, VIDIOC_EXPBUF, &e))
		goto fail;
	z->dma = e.fd;
	if (map) {
		if (ioctl(z->fd, VIDIOC_QUERYBUF, &b) || plane.length < z->size)
			goto fail;
		z->map = mmap(NULL, plane.length, PROT_READ, MAP_SHARED, z->fd, plane.m.mem_offset);
		if (z->map == MAP_FAILED) {
			z->map = NULL;
			goto fail;
		}
		z->map_len = plane.length;
	}
	type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
	if (ioctl(z->fd, VIDIOC_STREAMON, &type))
		goto fail;
	type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
	if (ioctl(z->fd, VIDIOC_STREAMON, &type))
		goto fail;
	z->width = width;
	z->height = height;
	z->format = format;
	return 0;
fail:
	stop_scaler(z);
	return -1;
}

/* The capture's frame into the scaler's picture */
static int scale(struct scaler *z, int index)
{
	struct v4l2_plane plane = { .m.fd = cap.dma[index], .bytesused = cap.size, .length = cap.size };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_DMABUF,
		.index = index, .m.planes = &plane, .length = 1, .field = V4L2_FIELD_NONE,
	};
	struct pollfd p = { .fd = z->fd, .events = POLLIN };

	if (ioctl(z->fd, VIDIOC_QBUF, &b))
		return -1;
	plane = (struct v4l2_plane){ 0 };
	b = (struct v4l2_buffer){
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.m.planes = &plane, .length = 1,
	};
	if (ioctl(z->fd, VIDIOC_QBUF, &b) || poll(&p, 1, SCALE_TIMEOUT_MS) <= 0)
		return -1;
	/* The capture's frame back, then the picture */
	plane = (struct v4l2_plane){ 0 };
	b = (struct v4l2_buffer){
		.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_DMABUF,
		.m.planes = &plane, .length = 1,
	};
	if (ioctl(z->fd, VIDIOC_DQBUF, &b))
		return -1;
	plane = (struct v4l2_plane){ 0 };
	b = (struct v4l2_buffer){
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.m.planes = &plane, .length = 1,
	};
	if (ioctl(z->fd, VIDIOC_DQBUF, &b) || (b.flags & V4L2_BUF_FLAG_ERROR))
		return -1;
	return 0;
}

static int set_control(int fd, unsigned id, int value)
{
	struct v4l2_control c = { .id = id, .value = value };

	return ioctl(fd, VIDIOC_S_CTRL, &c);
}

static int queue_coded(struct session *s)
{
	struct v4l2_plane plane = { 0 };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.m.planes = &plane, .length = 1,
	};

	return ioctl(s->fd, VIDIOC_QBUF, &b);
}

static int start_session(struct session *s, uint32_t coded_format, unsigned fps, unsigned bitrate,
			 int width, int height)
{
	bool video = coded_format != V4L2_PIX_FMT_JPEG;
	bool scaled = width != cap.width || height != cap.height;
	unsigned stride = cap.stride, size = cap.size;
	struct v4l2_format coded = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE };
	struct v4l2_format raw = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE };
	struct v4l2_requestbuffers req = { .count = 1 };
	struct v4l2_streamparm parm = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE };
	struct v4l2_plane plane = { 0 };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.m.planes = &plane, .length = 1,
	};
	uint32_t format;
	int type;

	*s = (struct session){
		.fd = open_device(ENCODER_DRIVER), .format = coded_format, .fps = fps,
		.bitrate = bitrate,
		.width = width, .height = height, .scaler = NO_SCALER,
	};
	if (s->fd < 0)
		return -1;
	if (scaled) {
		if (start_scaler(&s->scaler, width, height, V4L2_PIX_FMT_NV12, false)) {
			scaler_failed = true;
			goto fail;
		}
		stride = s->scaler.stride;
		size = s->scaler.size;
	}
	/* The coded format first: it limits the raw one */
	coded.fmt.pix_mp.pixelformat = coded_format;
	coded.fmt.pix_mp.num_planes = 1;
	if (ioctl(s->fd, VIDIOC_S_FMT, &coded) || coded.fmt.pix_mp.pixelformat != coded_format)
		goto fail;
	format = scaled ? V4L2_PIX_FMT_NV12 : V4L2_PIX_FMT_UYVY;
	raw.fmt.pix_mp.width = width;
	raw.fmt.pix_mp.height = height;
	raw.fmt.pix_mp.pixelformat = format;
	raw.fmt.pix_mp.field = V4L2_FIELD_NONE;
	raw.fmt.pix_mp.num_planes = 1;
	/* The source's rows as they are, or the encoder reads another picture */
	if (ioctl(s->fd, VIDIOC_S_FMT, &raw) || (int)raw.fmt.pix_mp.width != width ||
	    (int)raw.fmt.pix_mp.height != height || raw.fmt.pix_mp.pixelformat != format ||
	    raw.fmt.pix_mp.plane_fmt[0].bytesperline != stride ||
	    raw.fmt.pix_mp.plane_fmt[0].sizeimage > size)
		goto fail;
	if (video) {
		parm.parm.output.timeperframe.numerator = 1;
		parm.parm.output.timeperframe.denominator = fps;
		/* A key frame every two seconds, as on the other boards */
		if (ioctl(s->fd, VIDIOC_S_PARM, &parm) ||
		    set_control(s->fd, V4L2_CID_MPEG_VIDEO_BITRATE, bitrate) ||
		    set_control(s->fd, V4L2_CID_MPEG_VIDEO_GOP_SIZE, fps * 2))
			goto fail;
	}
	/*
	 * A raw buffer for each of the capture's, which stays attached to it,
	 * or one for the scaler's picture
	 */
	req.count = scaled ? 1 : cap.count;
	req.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
	req.memory = V4L2_MEMORY_DMABUF;
	if (ioctl(s->fd, VIDIOC_REQBUFS, &req) || req.count < (scaled ? 1 : cap.count))
		goto fail;
	req = (struct v4l2_requestbuffers){
		.count = 1, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
	};
	if (ioctl(s->fd, VIDIOC_REQBUFS, &req) || req.count < 1 || ioctl(s->fd, VIDIOC_QUERYBUF, &b))
		goto fail;
	s->out = mmap(NULL, plane.length, PROT_READ, MAP_SHARED, s->fd, plane.m.mem_offset);
	if (s->out == MAP_FAILED) {
		s->out = NULL;
		goto fail;
	}
	s->out_len = plane.length;
	if (queue_coded(s))
		goto fail;
	type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
	if (ioctl(s->fd, VIDIOC_STREAMON, &type))
		goto fail;
	type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
	if (ioctl(s->fd, VIDIOC_STREAMON, &type))
		goto fail;
	return 0;
fail:
	stop_session(s);
	return -1;
}

/*
 * The capture's frame, at this size, through the encoder to the sink.
 * Results as kvm_vision.h
 */
static int encode(struct session *s, int index, int width, int height, uint32_t coded_format,
		  unsigned fps, unsigned bitrate, unsigned quality, kvmv_video_sink sink,
		  uintptr_t context)
{
	bool video = coded_format != V4L2_PIX_FMT_JPEG;
	struct v4l2_plane plane = { .m.fd = cap.dma[index], .bytesused = cap.size, .length = cap.size };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_DMABUF,
		.index = index, .m.planes = &plane, .length = 1, .field = V4L2_FIELD_NONE,
	};
	struct pollfd p;
	int result;

	if (s->fd >= 0 && (s->format != coded_format || s->fps != fps || s->bitrate != bitrate ||
			   s->width != width || s->height != height))
		stop_session(s);
	if (s->fd < 0 && start_session(s, coded_format, fps, bitrate, width, height))
		return IMG_VENC_ERROR;
	mark_session(s);
	if (s->scaler.fd >= 0) {
		if (scale(&s->scaler, index)) {
			scaler_failed = true;
			goto fail;
		}
		plane = (struct v4l2_plane){
			.m.fd = s->scaler.dma, .bytesused = s->scaler.size, .length = s->scaler.size,
		};
		b.index = 0;
	}
	if (!video && s->quality != quality) {
		if (set_control(s->fd, V4L2_CID_JPEG_COMPRESSION_QUALITY, quality))
			goto fail;
		s->quality = quality;
	}
	if (video && __c11_atomic_exchange(&force_key, false, __ATOMIC_RELAXED) &&
	    set_control(s->fd, V4L2_CID_MPEG_VIDEO_FORCE_KEY_FRAME, 0))
		goto fail;
	if (ioctl(s->fd, VIDIOC_QBUF, &b))
		goto fail;
	p = (struct pollfd){ .fd = s->fd, .events = POLLIN };
	if (poll(&p, 1, ENCODE_TIMEOUT_MS) <= 0)
		goto fail;
	/* The raw frame back, then the coded one */
	plane = (struct v4l2_plane){ 0 };
	b = (struct v4l2_buffer){
		.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_DMABUF,
		.m.planes = &plane, .length = 1,
	};
	if (ioctl(s->fd, VIDIOC_DQBUF, &b))
		goto fail;
	plane = (struct v4l2_plane){ 0 };
	b = (struct v4l2_buffer){
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.m.planes = &plane, .length = 1,
	};
	if (ioctl(s->fd, VIDIOC_DQBUF, &b) || (b.flags & V4L2_BUF_FLAG_ERROR) ||
	    !plane.bytesused || plane.bytesused > s->out_len)
		goto fail;
	if (!video)
		result = IMG_MJPEG_TYPE;
	else
		result = b.flags & V4L2_BUF_FLAG_KEYFRAME ? IMG_H264_TYPE_IF : IMG_H264_TYPE_PF;
	if (sink(context, s->out, plane.bytesused, 0, plane.bytesused))
		result = IMG_BUFFER_FULL;
	if (queue_coded(s))
		goto fail;
	return result;
fail:
	/* The next frame starts a new stream */
	stop_session(s);
	return IMG_VENC_ERROR;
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
 * stream_* as the size viewers get (RustDesk, diagnostics).
 */
static int read_jpeg(uint16_t box_width, uint16_t box_height, uint16_t quality,
		     kvmv_video_sink sink, uintptr_t context, bool stream)
{
	static int published[2] = { -1, -1 };
	int index, result, width, height;

	pthread_mutex_lock(&lock);
	result = frame(&index);
	if (result == 0) {
		output_size(box_width, box_height, &width, &height);
		if (stream) {
			publish("/run/nanokvm/mjpeg_width", width, &published[0]);
			publish("/run/nanokvm/mjpeg_height", height, &published[1]);
			publish_stream_size(width, height);
		}
		if (quality < 1)
			quality = 1;
		if (quality > 100)
			quality = 100;
		result = encode(&jpeg, index, width, height, V4L2_PIX_FMT_JPEG, 0, 0, quality, sink,
				context);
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
	(void)key; (void)max_tiles;
	return read_jpeg(width, height, quality, sink, context, true);
}

/* Of the last video picture; only the thread that reads the video uses them. */
static int32_t video_capture_us = -1, video_encode_us = -1;

void kvmv_video_times(int32_t *capture_us, int32_t *encode_us)
{
	*capture_us = video_capture_us;
	*encode_us = video_encode_us;
}

/* H.264, in the High profile whichever was asked for, or H.265 */
int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile,
			    uint16_t bitrate, uint8_t fps, kvmv_video_sink sink, uintptr_t context)
{
	int index, result, out_width, out_height;

	(void)h264_profile;
	if (codec != 1 && codec != 2)
		return -6;
	if (!fps)
		fps = 30;
	if (fps > 60)
		fps = 60;
	if (!bitrate)
		bitrate = 4000;
	if (bitrate < 500)
		bitrate = 500;
	if (bitrate > 20000)
		bitrate = 20000;
	pthread_mutex_lock(&lock);
	result = frame(&index);
	if (!result) {
		int64_t start = monotonic_us(), age = start - grabbed_at;

		output_size(width, height, &out_width, &out_height);
		result = encode(&video, index, out_width, out_height,
				codec == 2 ? V4L2_PIX_FMT_HEVC : V4L2_PIX_FMT_H264, fps,
				bitrate * 1000u, 0, sink, context);
		requeue(index);
		if (result >= 0) {
			video_capture_us = grabbed_at && age >= 0 && age < 1000000 ? (int32_t)age : -1;
			video_encode_us = (int32_t)(monotonic_us() - start);
			publish_stream_size(out_width, out_height);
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

/*
 * Keep the shared ABI. The chroma follows the picture: 4:2:2 at the input's
 * size, as the capture delivers it, 4:2:0 from the scaler.
 */
int set_mjpeg_chroma(uint8_t enable_422) { return enable_422 ? -EOPNOTSUPP : 0; }
uint8_t get_mjpeg_chroma_status(void) { return 0; }

int kvmv_mjpeg_tiles_release(void) { return 0; }
void kvmv_request_keyframe(void) { force_key = true; }
void set_frame_detact(uint8_t on) { (void)on; }

/* Stop the capture before the bridge drops the link for a new EDID. */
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

/*
 * The encoder draws the blocks, each stream at its own size, from the next
 * picture of a stream on. Returns the blocks that are on now; a block that
 * could not be put onto a stream is counted by kvmv_watermark_missing.
 */
int kvmv_set_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
	const uint32_t *pixels = argb;
	int result;

	if (!argb || !geometry || count <= 0)
		count = 0;
	if (count > OSD_REGIONS || (count && (ref_width < 2 || margin < 0)))
		return -EINVAL;
	for (int i = 0; i < count; i++) {
		const int *g = geometry + 4 * i;

		if (g[0] < 2 || g[1] < 2 || g[0] > ref_width || g[0] > MAX_WIDTH * 2 ||
		    g[1] > MAX_HEIGHT * 2 || g[2] < 0 ||
		    g[2] > 1000 || g[3] < 0 || g[3] > 1000)
			return -EINVAL;
	}
	pthread_mutex_lock(&lock);
	for (int i = 0; i < OSD_REGIONS; i++) {
		free(mark.blocks[i].argb);
		mark.blocks[i].argb = NULL;
	}
	mark.count = 0;
	/* Never 0 again, and never the number a session has */
	mark.number += 2;
	mark.number |= 1;
	for (int i = 0; i < count; i++) {
		const int *g = geometry + 4 * i;
		size_t size = (size_t)g[0] * g[1] * sizeof(*pixels);

		mark.blocks[i].argb = malloc(size);
		if (!mark.blocks[i].argb)
			break;
		memcpy(mark.blocks[i].argb, pixels, size);
		pixels += (size_t)g[0] * g[1];
		mark.blocks[i].width = g[0];
		mark.blocks[i].height = g[1];
		mark.blocks[i].x = g[2];
		mark.blocks[i].y = g[3];
		mark.count = i + 1;
	}
	mark.ref_width = ref_width;
	mark.margin = margin;
	result = mark.count < count ? -ENOMEM : count;
	/* Open streams show it from their next picture on; tell now what is missing */
	if (video.fd >= 0)
		mark_session(&video);
	if (jpeg.fd >= 0)
		mark_session(&jpeg);
	if (result >= 0 && ((video.fd >= 0 && video.missing) || (jpeg.fd >= 0 && jpeg.missing)))
		result = -EIO;
	pthread_mutex_unlock(&lock);
	return result;
}

int kvmv_watermark_missing(void)
{
	int missing;

	pthread_mutex_lock(&lock);
	missing = (video.fd >= 0 ? video.missing : 0) + (jpeg.fd >= 0 ? jpeg.missing : 0);
	pthread_mutex_unlock(&lock);
	return missing;
}

int kvmv_set_camera_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width,
			      int margin)
{
	(void)argb; (void)geometry; (void)count; (void)ref_width; (void)margin;
	return 0;
}

int kvmv_camera_watermark_missing(void) { return 0; }

/* The TC358743 driver does not tell a cable without a signal from no cable. */
int8_t kvmv_hdmi_source_connected(void) { return -1; }
int kvmv_set_capture_parked(uint8_t parked) { (void)parked; return 0; }
int kvmv_capture_reclaim_pending(void) { return 0; }

/*
 * The picture as planar B, G, R. The RGA2 converts and scales into packed
 * BGR, and the planes are taken apart here. Results as kvm_vision.h.
 */
static int read_bgr(int width, int height, bool scaled, uint8_t *out, uint32_t size)
{
	size_t area = (size_t)width * height;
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
	if (scaled ? width > cap.width || height > cap.height :
		     width != cap.width || height != cap.height) {
		result = -13;
	} else if (width * SCALE_FACTOR < cap.width || height * SCALE_FACTOR < cap.height) {
		result = -EINVAL;
	} else {
		if (reader.fd >= 0 && (reader.width != width || reader.height != height))
			stop_scaler(&reader);
		if (reader.fd < 0 && start_scaler(&reader, width, height, V4L2_PIX_FMT_BGR24, true)) {
			result = -EIO;
		} else if (scale(&reader, index)) {
			stop_scaler(&reader);
			result = -3;
		} else {
			for (int y = 0; y < height; y++) {
				const uint8_t *row = (const uint8_t *)reader.map + (size_t)y * reader.stride;
				uint8_t *b = out + (size_t)y * width, *g = b + area, *r = g + area;

				for (int x = 0; x < width; x++) {
					b[x] = row[x * 3];
					g[x] = row[x * 3 + 1];
					r[x] = row[x * 3 + 2];
				}
			}
			result = 0;
		}
	}
	requeue(index);
out:
	pthread_mutex_unlock(&lock);
	return result;
}

int kvmv_read_bgr_planar(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	if (width < SCALE_MIN || height < SCALE_MIN || width % 2)
		return -EINVAL;
	return read_bgr(width, height, false, out, size);
}

/* As kvm_vision.h, but the RGA2 takes no picture under 34 pixels a side. */
int kvmv_read_bgr_scaled(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	if (width < SCALE_MIN || width > 1280 || width % 2 || height < SCALE_MIN || height % 2)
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
