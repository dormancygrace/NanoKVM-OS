// SPDX-License-Identifier: GPL-3.0-only
/* AX630C direct V4L2 mem2mem encode. VIN owns the raw buffers until DQBUF. */
#include "hantro.h"
#include <errno.h>
#include <linux/videodev2.h>
#include <linux/media.h>
#include <linux/dma-heap.h>
#include <dirent.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

/* Per-picture controls from the kernel's stateless encode patch. */
struct avc_params {
	uint8_t nal_ref_idc, slice_type, pps, plane;
	uint16_t frame_num, idr_pic_id, poc;
	uint8_t reserved0[2];
	int32_t deltas[3];
	uint8_t refs[2], cabac;
	int8_t qp_delta;
	uint8_t deblock;
	int8_t alpha, beta;
	uint8_t reserved1[6];
	uint32_t flags;
};
struct hevc_params {
	uint8_t slice_type, pps;
	uint16_t poc;
	uint8_t reserved[4];
	uint64_t flags;
};
_Static_assert(sizeof(struct avc_params) == 44 && sizeof(struct hevc_params) == 16, "encode ABI");

struct encoder {
	int fd, request, scaler, scaled;
	unsigned visible_height;
	unsigned codec, width, height, frames;
	void *coded, *input;
	size_t input_size;
	unsigned target, fps;
	int qp;
	int64_t debt;
	size_t capacity;
	bool streaming;
};

enum { RAW = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, CODED = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE };

static int call(int fd, unsigned long op, void *arg)
{
	int ret;
	do {
		ret = ioctl(fd, op, arg);
	} while (ret < 0 && errno == EINTR);
	if (ret < 0)
		fprintf(stderr, "hantro ioctl %lx: %s\n", op, strerror(errno));
	return ret;
}

static int alloc_request(int video)
{
	char path[80];
	snprintf(path, sizeof(path), "/sys/class/video4linux/video%d/device", video);
	DIR *dir = opendir(path);
	if (!dir)
		return -1;
	struct dirent *d;
	int request = -1;
	while ((d = readdir(dir))) {
		unsigned n;
		char extra;
		if (sscanf(d->d_name, "media%u%c", &n, &extra) != 1)
			continue;
		snprintf(path, sizeof(path), "/dev/media%u", n);
		int fd = open(path, O_RDWR | O_CLOEXEC);
		if (fd >= 0) {
			if (call(fd, MEDIA_IOC_REQUEST_ALLOC, &request))
				request = -1;
			close(fd);
			break;
		}
	}
	closedir(dir);
	return request;
}

static int find_encoder(unsigned format, int *request)
{
	for (int i = 0; i < 16; i++) {
		char path[32];
		snprintf(path, sizeof(path), "/dev/video%d", i);
		int fd = open(path, O_RDWR | O_CLOEXEC | O_NONBLOCK);
		if (fd < 0)
			continue;
		struct v4l2_capability cap = {0};
		struct v4l2_fmtdesc f = { .type = CODED };
		if (!ioctl(fd, VIDIOC_QUERYCAP, &cap) && (cap.device_caps & V4L2_CAP_VIDEO_M2M_MPLANE))
			for (; !ioctl(fd, VIDIOC_ENUM_FMT, &f); f.index++)
				if (f.pixelformat == format && (format == V4L2_PIX_FMT_JPEG || (*request = alloc_request(i)) >= 0))
					return fd;
		close(fd);
	}
	errno = ENODEV;
	return -1;
}

static int control(int fd, unsigned id, int value)
{
	struct v4l2_control c = { .id = id, .value = value };
	return call(fd, VIDIOC_S_CTRL, &c);
}

static int params(int fd, int request, unsigned id, void *data, unsigned size)
{
	struct v4l2_ext_control c = { .id = id, .size = size, .ptr = data };
	struct v4l2_ext_controls controls = { .count = 1, .controls = &c };
	if (request >= 0) {
		controls.which = V4L2_CTRL_WHICH_REQUEST_VAL;
		controls.request_fd = request;
	}
	return call(fd, VIDIOC_S_EXT_CTRLS, &controls);
}

static int setup_avc(int fd, unsigned profile, unsigned bitrate)
{
	struct v4l2_ctrl_h264_sps sps = {
		.profile_idc = profile == 1 ? 66 : profile == 2 ? 100 : 77,
		.constraint_set_flags = profile == 1 ? V4L2_H264_SPS_CONSTRAINT_SET1_FLAG : 0,
		.level_idc = 51, .chroma_format_idc = 1, .max_num_ref_frames = 1,
		.log2_max_frame_num_minus4 = 12, .log2_max_pic_order_cnt_lsb_minus4 = 12,
		.flags = V4L2_H264_SPS_FLAG_FRAME_MBS_ONLY | V4L2_H264_SPS_FLAG_DIRECT_8X8_INFERENCE,
	};
	struct v4l2_ctrl_h264_pps pps = {
		.flags = V4L2_H264_PPS_FLAG_DEBLOCKING_FILTER_CONTROL_PRESENT |
			 (profile == 1 ? 0 : V4L2_H264_PPS_FLAG_ENTROPY_CODING_MODE),
	};
	return params(fd, -1, V4L2_CID_STATELESS_H264_SPS, &sps, sizeof(sps)) ||
	       params(fd, -1, V4L2_CID_STATELESS_H264_PPS, &pps, sizeof(pps)) ||
	       control(fd, V4L2_CID_MPEG_VIDEO_PREPEND_SPSPPS_TO_IDR, 1) ||
	       control(fd, V4L2_CID_MPEG_VIDEO_BITRATE, bitrate * 1000) ||
	       control(fd, V4L2_CID_MPEG_VIDEO_BITRATE_MODE, V4L2_MPEG_VIDEO_BITRATE_MODE_CBR) ||
	       control(fd, V4L2_CID_MPEG_VIDEO_H264_MAX_QP, 42) ||
	       control(fd, V4L2_CID_MPEG_VIDEO_FRAME_RC_ENABLE, 1);
}

static int format(int fd, unsigned type, unsigned fourcc, unsigned w, unsigned h)
{
	struct v4l2_format f = { .type = type };
	struct v4l2_pix_format_mplane *p = &f.fmt.pix_mp;
	p->width = w;
	p->height = h;
	p->pixelformat = fourcc;
	p->field = V4L2_FIELD_NONE;
	p->num_planes = 1;
	p->colorspace = V4L2_COLORSPACE_JPEG;
	p->quantization = V4L2_QUANTIZATION_FULL_RANGE;
	p->ycbcr_enc = V4L2_YCBCR_ENC_601;
	p->xfer_func = V4L2_XFER_FUNC_SRGB;
	if (call(fd, VIDIOC_S_FMT, &f))
		return -1;
	if (p->pixelformat != fourcc || p->width != w || p->height != h ||
	    p->num_planes != 1 || (type == RAW && p->plane_fmt[0].bytesperline != (fourcc == V4L2_PIX_FMT_NV12 ? w : w * 2))) {
		fprintf(stderr, "hantro format %u: %ux%u %08x stride %u\n", type, p->width,
			p->height, p->pixelformat, p->plane_fmt[0].bytesperline);
		return -1;
	}
	return 0;
}

void encoder_close(struct encoder *e)
{
	if (!e)
		return;
	if (e->streaming) {
		int raw = RAW, coded = CODED;
		ioctl(e->fd, VIDIOC_STREAMOFF, &raw);
		ioctl(e->fd, VIDIOC_STREAMOFF, &coded);
	}
	if (e->input && e->input != MAP_FAILED)
		munmap(e->input, e->input_size);
	if (e->coded && e->coded != MAP_FAILED)
		munmap(e->coded, e->capacity);
	if (e->request >= 0)
		close(e->request);
	if (e->scaled >= 0)
		close(e->scaled);
	if (e->scaler >= 0)
		close(e->scaler);
	close(e->fd);
	free(e);
}

/* /dev/ax-vpp takes a dequeued VIN buffer and writes a single-plane NV12
 * frame into the encoder input. The UV plane follows the padded luma rows. */
struct vpp_job {
	int32_t source, target;
	uint16_t width, height, out_width, out_height;
};
#define VPP_SCALE _IOW('V', 0xe0, struct vpp_job)

int encoder_scale(struct encoder *e, int source, unsigned width, unsigned height)
{
	struct vpp_job job = { source, e->scaled, width, height, e->width, e->visible_height };

	return call(e->scaler, VPP_SCALE, &job);
}

static int allocate_scaled(struct encoder *e)
{
	struct dma_heap_allocation_data alloc = {
		.len = e->width * e->height * 3 / 2, .fd_flags = O_CLOEXEC | O_RDWR,
	};
	int fd = open("/dev/dma_heap/default_cma_region", O_RDWR | O_CLOEXEC);
	if (fd < 0)
		return -1;
	int ret = call(fd, DMA_HEAP_IOCTL_ALLOC, &alloc);
	close(fd);
	if (ret)
		return -1;
	e->scaled = alloc.fd;
	e->scaler = open("/dev/ax-vpp", O_RDWR | O_CLOEXEC);
	return e->scaler < 0 ? -1 : 0;
}

struct encoder *encoder_open(unsigned codec, unsigned w, unsigned h, unsigned profile,
			     unsigned fps, unsigned bitrate, enum encoder_path path)
{
	const unsigned formats[] = { V4L2_PIX_FMT_JPEG, V4L2_PIX_FMT_H264_SLICE, V4L2_PIX_FMT_HEVC_SLICE };
	if (codec > 2 || !w || !h || w % 4 || (path != INPUT_RENDER && (w & 15)))
		return NULL;
	struct encoder *e = calloc(1, sizeof(*e));
	if (!e)
		return NULL;
	e->request = e->scaler = e->scaled = -1;
	e->visible_height = h;
	e->fd = find_encoder(formats[codec], &e->request);
	e->width = (w + 15) & ~15u;
	e->height = (h + 15) & ~15u;
	e->fps = fps ? fps : 60;
	e->target = bitrate * 125 / e->fps;
	e->qp = 28;
	e->codec = codec;
	struct v4l2_requestbuffers raw = { .count = 1, .type = RAW, .memory = V4L2_MEMORY_DMABUF };
	if (path == INPUT_RENDER)
		raw.memory = V4L2_MEMORY_MMAP;
	struct v4l2_selection crop = {
		.type = V4L2_BUF_TYPE_VIDEO_OUTPUT, .target = V4L2_SEL_TGT_CROP,
		.r = { .width = w, .height = h },
	};
	struct v4l2_requestbuffers coded = { .count = 1, .type = CODED, .memory = V4L2_MEMORY_MMAP };
	struct v4l2_plane plane = {0};
	struct v4l2_buffer buf = { .type = CODED, .memory = V4L2_MEMORY_MMAP, .length = 1, .m.planes = &plane };
	struct v4l2_streamparm rate = { .type = RAW };
	rate.parm.output.timeperframe = (struct v4l2_fract){ 1, fps ? fps : 60 };
	if (e->fd < 0 || format(e->fd, CODED, formats[codec], e->width, e->height) ||
	    format(e->fd, RAW, path == INPUT_VPP ? V4L2_PIX_FMT_NV12 : V4L2_PIX_FMT_YUYV,
		   e->width, e->height) ||
	    ((e->width != w || e->height != h) &&
	     (call(e->fd, VIDIOC_S_SELECTION, &crop) || crop.r.width != w || crop.r.height != h)) ||
	    (codec && call(e->fd, VIDIOC_S_PARM, &rate)) ||
	    (codec == 1 && setup_avc(e->fd, profile, bitrate)) ||
	    call(e->fd, VIDIOC_REQBUFS, &raw) || !raw.count ||
	    call(e->fd, VIDIOC_REQBUFS, &coded) || !coded.count ||
	    call(e->fd, VIDIOC_QUERYBUF, &buf))
		goto fail;
	e->capacity = plane.length;
	e->coded = mmap(NULL, plane.length, PROT_READ | PROT_WRITE, MAP_SHARED, e->fd, plane.m.mem_offset);
	if (e->coded == MAP_FAILED)
		goto fail;
	if (path == INPUT_RENDER) {
		struct v4l2_plane input = {0};
		struct v4l2_buffer b = { .type = RAW, .memory = V4L2_MEMORY_MMAP,
					 .length = 1, .m.planes = &input };
		if (call(e->fd, VIDIOC_QUERYBUF, &b) || input.length < e->width * e->height * 2)
			goto fail;
		e->input_size = input.length;
		e->input = mmap(NULL, input.length, PROT_READ | PROT_WRITE, MAP_SHARED,
				e->fd, input.m.mem_offset);
		if (e->input == MAP_FAILED)
			goto fail;
		memset(e->input, 0, input.length);
	}
	if (path == INPUT_VPP && allocate_scaled(e))
		goto fail;
	return e;
fail:
	encoder_close(e);
	return NULL;
}

uint8_t *encoder_input(struct encoder *e)
{
	return e->input;
}

static int picture(struct encoder *e, unsigned quality, bool key)
{
	if (!e->codec)
		return control(e->fd, V4L2_CID_JPEG_COMPRESSION_QUALITY, quality);
	if (key)
		e->frames = 0;
	if (e->codec == 1) {
		struct avc_params avc = {
			.nal_ref_idc = key ? 3 : 2,
			.slice_type = key ? V4L2_H264_SLICE_TYPE_I : V4L2_H264_SLICE_TYPE_P,
			.flags = key, .frame_num = e->frames, .poc = 2 * e->frames,
		};
		return params(e->fd, e->request, V4L2_CID_CODEC_STATELESS_BASE + 8, &avc, sizeof(avc));
	}
	if (control(e->fd, key ? V4L2_CID_MPEG_VIDEO_HEVC_I_FRAME_QP :
		    V4L2_CID_MPEG_VIDEO_HEVC_P_FRAME_QP, e->qp))
		return -1;
	struct hevc_params hevc = {
		.slice_type = key ? V4L2_HEVC_SLICE_TYPE_I : V4L2_HEVC_SLICE_TYPE_P,
		.flags = key, .poc = e->frames,
	};
	return params(e->fd, e->request, V4L2_CID_CODEC_STATELESS_BASE + 410, &hevc, sizeof(hevc));
}

int encoder_frame(struct encoder *e, int dmafd, unsigned quality, bool key,
		  kvmv_video_sink sink, uintptr_t context)
{
	int raw = RAW, coded = CODED;
	struct v4l2_plane src = { .m.fd = dmafd, .bytesused = e->width * e->height * 2 };
	struct v4l2_plane dst = {0};
	struct v4l2_buffer in = { .type = RAW, .memory = V4L2_MEMORY_DMABUF, .length = 1, .m.planes = &src };
	struct v4l2_buffer out = { .type = CODED, .memory = V4L2_MEMORY_MMAP, .length = 1, .m.planes = &dst };
	struct pollfd p = { .fd = e->fd, .events = POLLIN };
	if (e->scaled >= 0) {
		src.m.fd = e->scaled;
		src.bytesused = e->width * e->height * 3 / 2;
	}
	src.length = src.bytesused;
	if (e->input) {
		in.memory = V4L2_MEMORY_MMAP;
		src.m.mem_offset = 0;
	}
	if (e->request >= 0) {
		if (e->frames && call(e->request, MEDIA_REQUEST_IOC_REINIT, NULL))
			return -2;
		in.flags = V4L2_BUF_FLAG_REQUEST_FD;
		in.request_fd = e->request;
	}
	key |= !e->frames;
	if (picture(e, quality, key) || call(e->fd, VIDIOC_QBUF, &out) || call(e->fd, VIDIOC_QBUF, &in))
		return -2;
	if (!e->streaming) {
		if (call(e->fd, VIDIOC_STREAMON, &coded) || call(e->fd, VIDIOC_STREAMON, &raw))
			return -2;
		e->streaming = true;
	}
	if (e->request >= 0 && call(e->request, MEDIA_REQUEST_IOC_QUEUE, NULL))
		return -2;
	if (poll(&p, 1, 750) <= 0 || call(e->fd, VIDIOC_DQBUF, &out) || call(e->fd, VIDIOC_DQBUF, &in) ||
	    ((out.flags | in.flags) & V4L2_BUF_FLAG_ERROR) || dst.bytesused > e->capacity ||
	    dst.bytesused <= dst.data_offset)
		return -2;
	unsigned len = dst.bytesused - dst.data_offset;
	/* HEVC exposes per-picture QP. Spread an IDR's cost across the GOP. */
	if (e->codec == 2 && e->target) {
		int64_t target = e->target;
		e->debt += (int64_t)len - target;
		if (e->debt > 4 * target && e->qp < 48) {
			e->qp++;
			e->debt /= 2;
		} else if (e->debt < -4 * target && e->qp > 16) {
			e->qp--;
			e->debt /= 2;
		}
		if (e->debt > 12 * target)
			e->debt = 12 * target;
		if (e->debt < -12 * target)
			e->debt = -12 * target;
	}
	e->frames++;
	if (sink(context, (const uint8_t *)e->coded + dst.data_offset, len, 0, len))
		return -3;
	return e->codec ? (key ? IMG_VIDEO_TYPE_KEY : IMG_VIDEO_TYPE_DELTA) : IMG_MJPEG_TYPE;
}
