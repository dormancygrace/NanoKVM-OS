// SPDX-License-Identifier: GPL-3.0-only
/*
 * libkvm for the Luckfox PicoKVM Lite (RV1106): the HDMI picture from the
 * TC358743 through the CSI-2 receiver and the VICAP (rkcif), encoded by the
 * VEPU540C (rockchip-vepu540c) to JPEG or H.264. The encoder reads the
 * capture's UYVY buffers over DMA-BUF: no picture is copied or touched by
 * the CPU.
 *
 * The encoder does not scale and nothing else on the chip is used for it:
 * every stream has the size of the HDMI input, whatever size was asked for.
 * There is no watermark, no change map and no picture for the screen
 * reader.
 *
 * One mutex serializes the readers: they share the capture queue.
 */
#include "kvm_vision.h"

#include <dirent.h>
#include <errno.h>
#include <poll.h>
#include <stdbool.h>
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

/* One open file of the encoder: a JPEG or an H.264 stream */
struct session {
	int fd;
	bool h264;
	unsigned fps, bitrate, quality;
	void *out;
	size_t out_len;
};

static struct session video = { .fd = -1 }, jpeg = { .fd = -1 };
static _Atomic bool force_key;

static void stop_session(struct session *s)
{
	if (s->fd >= 0) {
		if (s->out)
			munmap(s->out, s->out_len);
		/* Closing the file stops both queues and frees their buffers */
		close(s->fd);
	}
	*s = (struct session){ .fd = -1 };
}

static void stop_encoders(void)
{
	stop_session(&video);
	stop_session(&jpeg);
}

static int open_encoder(void)
{
	for (int i = 0; i < 16; i++) {
		struct v4l2_capability c;
		char path[32];
		int fd;

		snprintf(path, sizeof(path), "/dev/video%d", i);
		fd = open(path, O_RDWR | O_CLOEXEC);
		if (fd < 0)
			continue;
		if (!ioctl(fd, VIDIOC_QUERYCAP, &c) && !strcmp((char *)c.driver, ENCODER_DRIVER))
			return fd;
		close(fd);
	}
	return -1;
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

static int start_session(struct session *s, bool h264, unsigned fps, unsigned bitrate)
{
	struct v4l2_format coded = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE };
	struct v4l2_format raw = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE };
	struct v4l2_requestbuffers req = { .count = 1 };
	struct v4l2_streamparm parm = { .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE };
	struct v4l2_plane plane = { 0 };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP,
		.m.planes = &plane, .length = 1,
	};
	int type;

	*s = (struct session){ .fd = open_encoder(), .h264 = h264, .fps = fps, .bitrate = bitrate };
	if (s->fd < 0)
		return -1;
	/* The coded format first: it limits the raw one */
	coded.fmt.pix_mp.pixelformat = h264 ? V4L2_PIX_FMT_H264 : V4L2_PIX_FMT_JPEG;
	coded.fmt.pix_mp.num_planes = 1;
	if (ioctl(s->fd, VIDIOC_S_FMT, &coded) ||
	    coded.fmt.pix_mp.pixelformat != (h264 ? V4L2_PIX_FMT_H264 : V4L2_PIX_FMT_JPEG))
		goto fail;
	raw.fmt.pix_mp.width = cap.width;
	raw.fmt.pix_mp.height = cap.height;
	raw.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_UYVY;
	raw.fmt.pix_mp.field = V4L2_FIELD_NONE;
	raw.fmt.pix_mp.num_planes = 1;
	/* The capture's rows as they are, or the encoder reads another picture */
	if (ioctl(s->fd, VIDIOC_S_FMT, &raw) || (int)raw.fmt.pix_mp.width != cap.width ||
	    (int)raw.fmt.pix_mp.height != cap.height ||
	    raw.fmt.pix_mp.pixelformat != V4L2_PIX_FMT_UYVY ||
	    raw.fmt.pix_mp.plane_fmt[0].bytesperline != cap.stride ||
	    raw.fmt.pix_mp.plane_fmt[0].sizeimage > cap.size)
		goto fail;
	if (h264) {
		parm.parm.output.timeperframe.numerator = 1;
		parm.parm.output.timeperframe.denominator = fps;
		/* A key frame every two seconds, as on the other boards */
		if (ioctl(s->fd, VIDIOC_S_PARM, &parm) ||
		    set_control(s->fd, V4L2_CID_MPEG_VIDEO_BITRATE, bitrate) ||
		    set_control(s->fd, V4L2_CID_MPEG_VIDEO_GOP_SIZE, fps * 2))
			goto fail;
	}
	/* A raw buffer for each of the capture's, which stays attached to it */
	req.count = cap.count;
	req.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
	req.memory = V4L2_MEMORY_DMABUF;
	if (ioctl(s->fd, VIDIOC_REQBUFS, &req) || req.count < cap.count)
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

/* The capture's frame through the encoder to the sink. Results as kvm_vision.h */
static int encode(struct session *s, int index, bool h264, unsigned fps, unsigned bitrate,
		  unsigned quality, kvmv_video_sink sink, uintptr_t context)
{
	struct v4l2_plane plane = { .m.fd = cap.dma[index], .bytesused = cap.size, .length = cap.size };
	struct v4l2_buffer b = {
		.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_DMABUF,
		.index = index, .m.planes = &plane, .length = 1, .field = V4L2_FIELD_NONE,
	};
	struct pollfd p;
	int result;

	if (s->fd >= 0 && (s->h264 != h264 || s->fps != fps || s->bitrate != bitrate))
		stop_session(s);
	if (s->fd < 0 && start_session(s, h264, fps, bitrate))
		return IMG_VENC_ERROR;
	if (!h264 && s->quality != quality) {
		if (set_control(s->fd, V4L2_CID_JPEG_COMPRESSION_QUALITY, quality))
			goto fail;
		s->quality = quality;
	}
	if (h264 && __c11_atomic_exchange(&force_key, false, __ATOMIC_RELAXED) &&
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
	if (!h264)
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

/*
 * A stream picture publishes its size: mjpeg_* as the MJPEG stream's,
 * stream_* as the size viewers get (RustDesk, diagnostics).
 */
static int read_jpeg(uint16_t quality, kvmv_video_sink sink, uintptr_t context, bool stream)
{
	static int published[4] = { -1, -1, -1, -1 };
	int index, result;

	pthread_mutex_lock(&lock);
	result = frame(&index);
	if (result == 0) {
		if (stream) {
			publish("/run/nanokvm/mjpeg_width", cap.width, &published[0]);
			publish("/run/nanokvm/mjpeg_height", cap.height, &published[1]);
			publish("/run/nanokvm/stream_width", cap.width, &published[2]);
			publish("/run/nanokvm/stream_height", cap.height, &published[3]);
		}
		if (quality < 1)
			quality = 1;
		if (quality > 100)
			quality = 100;
		result = encode(&jpeg, index, false, 0, 0, quality, sink, context);
		requeue(index);
	}
	pthread_mutex_unlock(&lock);
	return result;
}

int kvmv_read_mjpeg_sink(uint16_t width, uint16_t height, uint16_t quality,
			 kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height;
	return read_jpeg(quality, sink, context, true);
}

int kvmv_read_screenshot_sink(uint16_t width, uint16_t height, uint16_t quality,
			      kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height;
	return read_jpeg(quality, sink, context, false);
}

/* No change map: a bare JPEG of the whole picture, as kvm_vision.h allows. */
int kvmv_read_mjpeg_tiles_sink(uint16_t width, uint16_t height, uint16_t quality,
			       uint8_t key, uint16_t max_tiles, kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height; (void)key; (void)max_tiles;
	return read_jpeg(quality, sink, context, true);
}

/* H.264 only, and High profile whichever was asked for */
int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile,
			    uint16_t bitrate, uint8_t fps, kvmv_video_sink sink, uintptr_t context)
{
	static int published[2] = { -1, -1 };
	int index, result;

	(void)width; (void)height; (void)h264_profile;
	if (codec != 1)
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
		result = encode(&video, index, true, fps, bitrate * 1000u, 0, sink, context);
		requeue(index);
		if (result >= 0) {
			publish("/run/nanokvm/stream_width", cap.width, &published[0]);
			publish("/run/nanokvm/stream_height", cap.height, &published[1]);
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

/* Keep the shared ABI. The encoder emits only 4:2:0 JPEG. */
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

/* Nothing here can draw on a picture: no region is ever shown. */
int kvmv_set_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
	(void)argb; (void)geometry; (void)ref_width; (void)margin;
	return count ? -EOPNOTSUPP : 0;
}

int kvmv_watermark_missing(void) { return 0; }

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

/* No raw picture reaches the CPU. */
int kvmv_read_bgr_planar(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	(void)width; (void)height; (void)out; (void)size;
	return -EOPNOTSUPP;
}

int kvmv_read_bgr_scaled(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	(void)width; (void)height; (void)out; (void)size;
	return -EOPNOTSUPP;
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
