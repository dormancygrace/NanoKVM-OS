/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
#ifndef AX630C_TRANSFORM_H
#define AX630C_TRANSFORM_H

#include <linux/ioctl.h>
#include <linux/types.h>

/* Synchronous, exclusive DMA-BUF ownership until return. NV12 chroma
 * starts after height rounded up to 16 rows on the encoder path. */
struct ax_tdp {
	__s32 source, target, overlay;
	__u16 width, height;
	__u16 x, y, osd_width, osd_height;
	__u32 flags;
};
#define AX_TDP_FROM_NV12 1U
#define AX_TDP_TO_BGR 2U
#define AX_TDP_RUN _IOW('T', 0xe0, struct ax_tdp)

/* Tightly packed NV12. The 33 x 33 relative displacement field is in
 * signed Q10 pixels, in row order, with a horizontal/vertical pair per
 * vertex. Cell dimensions are ceil(frame dimension / 32) rounded up to
 * 16 pixels. Positive offsets sample to the right and down. */
#define AX_GRID 33
struct ax_offset {
	__s32 dx, dy;
};
struct ax_gdc {
	__s32 source, target;
	__u16 width, height;
	__u32 reserved;
	__aligned_u64 offsets;
};
#define AX_GDC_WARP _IOW('G', 0xe0, struct ax_gdc)

#endif
