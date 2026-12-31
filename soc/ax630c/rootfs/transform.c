// SPDX-License-Identifier: GPL-3.0-only
/* VIN -> VPP (optional) -> TDP (optional) -> encoder or vision client. */
#include "transform.h"
#include "ax630c-transform.h"
#include "colour.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/dma-buf.h>
#include <linux/dma-heap.h>
#include <stddef.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

struct vpp_job {
	int32_t source, target;
	uint16_t width, height, out_width, out_height;
};
#define VPP_SCALE _IOW('V', 0xe0, struct vpp_job)

struct buffer {
	int fd;
	size_t size;
	void *map;
};

static struct buffer scaled = { .fd = -1 }, composed = { .fd = -1 }, layer = { .fd = -1 };
static int vpp = -1, tdp = -1;
static int layer_w, layer_h;
static unsigned layer_generation;

static void release(struct buffer *b)
{
	if (b->map)
		munmap(b->map, b->size);
	if (b->fd >= 0)
		close(b->fd);
	*b = (struct buffer){ .fd = -1 };
}

void image_release(void)
{
	release(&scaled);
	release(&composed);
	release(&layer);
	if (vpp >= 0)
		close(vpp);
	if (tdp >= 0)
		close(tdp);
	vpp = tdp = -1;
	layer_w = layer_h = 0;
}

static int reserve(struct buffer *b, size_t size, bool map)
{
	if (b->size < size) {
		struct dma_heap_allocation_data alloc = { .len = size, .fd_flags = O_RDWR | O_CLOEXEC };
		int heap = open("/dev/dma_heap/default_cma_region", O_RDWR | O_CLOEXEC);
		if (heap < 0)
			return -1;
		release(b);
		int rc = ioctl(heap, DMA_HEAP_IOCTL_ALLOC, &alloc);
		close(heap);
		if (rc)
			return -1;
		b->fd = alloc.fd;
		b->size = size;
	}
	if (map && !b->map) {
		b->map = mmap(NULL, b->size, PROT_READ | PROT_WRITE, MAP_SHARED, b->fd, 0);
		if (b->map == MAP_FAILED) {
			b->map = NULL;
			return -1;
		}
	}
	return 0;
}

static int sync_cpu(struct buffer *b, unsigned flags)
{
	struct dma_buf_sync sync = { .flags = flags };
	int rc;

	do {
		rc = ioctl(b->fd, DMA_BUF_IOCTL_SYNC, &sync);
	} while (rc && errno == EINTR);
	return rc;
}

static int prepare_layer(const struct overlay *osd, int w, int h)
{
	if (layer_w == w && layer_h == h && layer_generation == osd->generation)
		return 0;
	int stride = (osd->width + 3) & ~3;
	layer_w = 0;
	if (reserve(&layer, (size_t)stride * osd->height * 4, true) ||
	    sync_cpu(&layer, DMA_BUF_SYNC_START | DMA_BUF_SYNC_WRITE))
		return -1;
	osd->draw(layer.map, stride, osd->x, osd->y, osd->height);
	if (sync_cpu(&layer, DMA_BUF_SYNC_END | DMA_BUF_SYNC_WRITE))
		return -1;
	layer_w = w;
	layer_h = h;
	layer_generation = osd->generation;
	return 0;
}

bool image_supported(int sw, int sh, int w, int h, bool compose)
{
	if (sw > 4096 || sh > 4096 || sw * sh > 4096 * 2304 || w < 96 || h < 32 || w > sw || h > sh ||
	    ((sw | w) & 15) || ((sh | h) & 1) || sw > 20 * w || sh > 20 * h)
		return false;
	if (sw > 2560 && ((sw | w) & 31))
		return false;
	return !compose || (w <= 2560 && h <= 1440);
}

int image_transform(int source, int sw, int sh, int w, int h, const struct overlay *osd, uint8_t *bgr)
{
	size_t area = (size_t)w * h, nv12 = (size_t)w * ((h + 15) & ~15) * 3 / 2;
	struct ax_tdp job = { .source = source, .width = w, .height = h, .overlay = -1 };

	if (source < 0)
		return -1;
	if (sw != w || sh != h) {
		if (vpp < 0)
			vpp = open("/dev/ax-vpp", O_RDWR | O_CLOEXEC);
		if (vpp < 0 || reserve(&scaled, nv12, false))
			return -1;
		struct vpp_job scale = { source, scaled.fd, sw, sh, w, h };
		if (ioctl(vpp, VPP_SCALE, &scale))
			return -1;
		job.source = scaled.fd;
		job.flags = AX_TDP_FROM_NV12;
	}
	if (!osd && !bgr)
		return job.source;
	if (tdp < 0)
		tdp = open("/dev/ax-tdp", O_RDWR | O_CLOEXEC);
	if (tdp < 0 || reserve(&composed, bgr ? area * 3 : nv12, bgr != NULL))
		return -1;
	job.target = composed.fd;
	if (bgr)
		job.flags |= AX_TDP_TO_BGR;
	if (osd) {
		if (prepare_layer(osd, w, h))
			return -1;
		job.overlay = layer.fd;
		job.x = osd->x;
		job.y = osd->y;
		job.osd_width = osd->width;
		job.osd_height = osd->height;
	}
	if (ioctl(tdp, AX_TDP_RUN, &job))
		return -1;
	if (!bgr)
		return composed.fd;
	/* TDP produces packed BGR. The vision ABI supplies three CPU planes. */
	if (sync_cpu(&composed, DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ))
		return -1;
	for (size_t i = 0; i < area; i += 16) {
		uint8x16x3_t p = vld3q_u8((uint8_t *)composed.map + 3 * i);
		uint8x8_t b[2] = { vget_low_u8(p.val[0]), vget_high_u8(p.val[0]) };
		uint8x8_t g[2] = { vget_low_u8(p.val[1]), vget_high_u8(p.val[1]) };
		uint8x8_t r[2] = { vget_low_u8(p.val[2]), vget_high_u8(p.val[2]) };

		bgr_from_jfif(&b[0], &g[0], &r[0]);
		bgr_from_jfif(&b[1], &g[1], &r[1]);
		vst1q_u8(bgr + i, vcombine_u8(b[0], b[1]));
		vst1q_u8(bgr + area + i, vcombine_u8(g[0], g[1]));
		vst1q_u8(bgr + 2 * area + i, vcombine_u8(r[0], r[1]));
	}
	return sync_cpu(&composed, DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ);
}

int image_to_jpeg(int fd, int w, int h, uint8_t *dst)
{
	struct buffer *b = fd == composed.fd ? &composed : &scaled;
	size_t luma = (size_t)w * ((h + 15) & ~15);

	if (fd < 0 || fd != b->fd || b->size < luma * 3 / 2 || reserve(b, b->size, true) ||
	    sync_cpu(b, DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ))
		return -1;
	const uint8_t *y = b->map, *c = y + luma;
	uint8_t *chroma = dst + luma;
	for (int i = 0; i < h; i += 2, y += 2 * w, c += w, dst += 2 * w, chroma += w)
		jpeg_nv12(dst, dst + w, chroma, y, y + w, c, w);
	return sync_cpu(b, DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ);
}
