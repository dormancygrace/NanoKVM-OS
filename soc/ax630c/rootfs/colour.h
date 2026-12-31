// SPDX-License-Identifier: GPL-3.0-only
/*
 * The captured limited-range BT.709 as JFIF's full-range BT.601, which every
 * JPEG decoder assumes: black 16 becomes 0, white 235 becomes 255.
 *
 *	Y'  = 1.1644 (Y - 16) + 0.1156 (Cb - 128) + 0.2232 (Cr - 128)
 *	Cb' = 128 + 1.1268 (Cb - 128) - 0.1260 (Cr - 128)
 *	Cr' = 128 - 0.0825 (Cb - 128) + 1.1195 (Cr - 128)
 *
 * In fixed point, within about 1 of the exact values. The scalar code gives the
 * same bytes as the vectors.
 */
#pragma once
#include <arm_neon.h>
#include <stdint.h>

static inline uint8_t jpeg_clip(int v)
{
	return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v;
}

/* The chroma part of Y', for the pixels that share the pair. */
static inline int jpeg_shift(int cb, int cr)
{
	return (59 * (cb - 128) + 114 * (cr - 128) + 256) >> 9;
}

static inline uint8_t jpeg_luma(int y, int shift)
{
	return jpeg_clip((((y < 16 ? 0 : y - 16) * 149 + 64) >> 7) + shift);
}

static inline void jpeg_chroma(uint8_t *cb, uint8_t *cr)
{
	int u = *cb - 128, v = *cr - 128;

	*cb = jpeg_clip(((144 * u - 16 * v + 64) >> 7) + 128);
	*cr = jpeg_clip(((-11 * u + 143 * v + 64) >> 7) + 128);
}

static inline int16x8_t jpeg_shift8(int16x8_t u, int16x8_t v)
{
	return vrshrq_n_s16(vmlaq_n_s16(vmulq_n_s16(u, 59), v, 114), 9);
}

static inline uint8x8_t jpeg_luma8(uint8x8_t y, int16x8_t shift)
{
	uint16x8_t l = vmull_u8(vqsub_u8(y, vdup_n_u8(16)), vdup_n_u8(149));

	return vqmovun_s16(vaddq_s16(vreinterpretq_s16_u16(vrshrq_n_u16(l, 7)), shift));
}

static inline uint8x8_t jpeg_chroma8(int16x8_t a, int ka, int16x8_t b, int kb)
{
	int16x8_t c = vmlaq_n_s16(vmulq_n_s16(a, ka), b, kb);

	return vqmovun_s16(vaddq_s16(vrshrq_n_s16(c, 7), vdupq_n_s16(128)));
}

static inline int16x8_t jpeg_signed(uint8x8_t c)
{
	return vreinterpretq_s16_u16(vsubl_u8(c, vdup_n_u8(128)));
}

/* One row of YUYV. */
static inline void jpeg_yuyv(uint8_t *dst, const uint8_t *src, int width)
{
	int x = 0;

	for (; x + 16 <= width; x += 16, src += 32, dst += 32) {
		uint8x8x4_t p = vld4_u8(src);
		int16x8_t u = jpeg_signed(p.val[1]), v = jpeg_signed(p.val[3]), shift = jpeg_shift8(u, v);

		p.val[0] = jpeg_luma8(p.val[0], shift);
		p.val[2] = jpeg_luma8(p.val[2], shift);
		p.val[1] = jpeg_chroma8(u, 144, v, -16);
		p.val[3] = jpeg_chroma8(v, 143, u, -11);
		vst4_u8(dst, p);
	}
	for (; x < width; x += 2, src += 4, dst += 4) {
		uint8_t cb = src[1], cr = src[3];
		int shift = jpeg_shift(cb, cr);

		dst[0] = jpeg_luma(src[0], shift);
		dst[2] = jpeg_luma(src[2], shift);
		jpeg_chroma(&cb, &cr);
		dst[1] = cb;
		dst[3] = cr;
	}
}

/* Two rows of luma and the row of chroma they share, in place. The width is a multiple of 16. */
static inline void jpeg_nv12(uint8_t *y0, uint8_t *y1, uint8_t *c, int width)
{
	for (int x = 0; x < width; x += 16) {
		uint8x8x2_t p = vld2_u8(c + x), a = vld2_u8(y0 + x), b = vld2_u8(y1 + x);
		int16x8_t u = jpeg_signed(p.val[0]), v = jpeg_signed(p.val[1]), shift = jpeg_shift8(u, v);

		for (int i = 0; i < 2; i++) {
			a.val[i] = jpeg_luma8(a.val[i], shift);
			b.val[i] = jpeg_luma8(b.val[i], shift);
		}
		p.val[0] = jpeg_chroma8(u, 144, v, -16);
		p.val[1] = jpeg_chroma8(v, 143, u, -11);
		vst2_u8(y0 + x, a);
		vst2_u8(y1 + x, b);
		vst2_u8(c + x, p);
	}
}
