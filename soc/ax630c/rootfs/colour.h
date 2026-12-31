// SPDX-License-Identifier: GPL-3.0-only
/*
 * The captured limited-range BT.709 as JFIF's full-range BT.601, which every
 * JPEG decoder assumes: black 16 becomes 0, white 235 becomes 255.
 *
 *	Y'  = 1.1644 (Y - 16) + 0.1156 (Cb - 128) + 0.2232 (Cr - 128)
 *	Cb' = 128 + 1.1268 (Cb - 128) - 0.1260 (Cr - 128)
 *	Cr' = 128 - 0.0825 (Cb - 128) + 1.1195 (Cr - 128)
 *
 * In fixed point, within 2 of the exact values. The scalar code gives the same
 * bytes as the vectors, which work on signed bytes (the value - 128): a sum
 * then fits 16 bits and one narrowing shift rounds and saturates it.
 */
#pragma once
#include <arm_neon.h>
#include <stdint.h>

/* The chroma part of Y' for the pixels that share the pair, with the offsets of Y (16) and Y' (128), times 128. */
static inline int jpeg_base(int cb, int cr)
{
	return ((59 * (cb - 128) + 114 * (cr - 128) + 2) >> 2) - 16 * 149 - 128 * 128;
}

static inline int16x8_t jpeg_base8(int8x8_t u, int8x8_t v)
{
	int16x8_t c = vmlal_s8(vmull_s8(u, vdup_n_s8(59)), v, vdup_n_s8(114));

	return vrsraq_n_s16(vdupq_n_s16(-16 * 149 - 128 * 128), c, 2);
}

static inline uint8_t jpeg_narrow(int v, int shift)
{
	v = (v + (1 << (shift - 1))) >> shift;
	return (uint8_t)((v < -128 ? -128 : v > 127 ? 127 : v) + 128);
}

static inline uint8x8_t jpeg_luma8(uint8x8_t y, int16x8_t base)
{
	int16x8_t l = vreinterpretq_s16_u16(vmlal_u8(vreinterpretq_u16_s16(base), y, vdup_n_u8(149)));

	return veor_u8(vreinterpret_u8_s8(vqrshrn_n_s16(l, 7)), vdup_n_u8(128));
}

static inline uint8x8_t jpeg_chroma8(int8x8_t a, int8_t ka, int8x8_t b, int8_t kb)
{
	int16x8_t c = vmlal_s8(vmull_s8(a, vdup_n_s8(ka)), b, vdup_n_s8(kb));

	return veor_u8(vreinterpret_u8_s8(vqrshrn_n_s16(c, 6)), vdup_n_u8(128));
}

static inline int8x8_t jpeg_signed(uint8x8_t c)
{
	return vreinterpret_s8_u8(veor_u8(c, vdup_n_u8(128)));
}

/* Two rows of YUYV as two rows of luma and the NV12 chroma row they share. */
static inline void jpeg_rows(uint8_t *y0, uint8_t *y1, uint8_t *c, const uint8_t *s0, const uint8_t *s1, int width)
{
	int x = 0;

	for (; x + 16 <= width; x += 16) {
		__builtin_prefetch(s0 + 2 * x + 256);
		__builtin_prefetch(s1 + 2 * x + 256);
		uint8x8x4_t a = vld4_u8(s0 + 2 * x), b = vld4_u8(s1 + 2 * x);
		int8x8_t u = jpeg_signed(vrhadd_u8(a.val[1], b.val[1]));
		int8x8_t v = jpeg_signed(vrhadd_u8(a.val[3], b.val[3]));
		int16x8_t base = jpeg_base8(u, v);
		uint8x8x2_t l0 = { { jpeg_luma8(a.val[0], base), jpeg_luma8(a.val[2], base) } };
		uint8x8x2_t l1 = { { jpeg_luma8(b.val[0], base), jpeg_luma8(b.val[2], base) } };
		uint8x8x2_t uv = { { jpeg_chroma8(u, 72, v, -8), jpeg_chroma8(v, 72, u, -5) } };

		vst2_u8(y0 + x, l0);
		vst2_u8(y1 + x, l1);
		vst2_u8(c + x, uv);
	}
	for (; x < width; x += 2) {
		const uint8_t *a = s0 + 2 * x, *b = s1 + 2 * x;
		int cb = (a[1] + b[1] + 1) >> 1, cr = (a[3] + b[3] + 1) >> 1, base = jpeg_base(cb, cr);

		y0[x] = jpeg_narrow(a[0] * 149 + base, 7);
		y0[x + 1] = jpeg_narrow(a[2] * 149 + base, 7);
		y1[x] = jpeg_narrow(b[0] * 149 + base, 7);
		y1[x + 1] = jpeg_narrow(b[2] * 149 + base, 7);
		c[x] = jpeg_narrow(72 * (cb - 128) - 8 * (cr - 128), 6);
		c[x + 1] = jpeg_narrow(72 * (cr - 128) - 5 * (cb - 128), 6);
	}
}

/* The same from NV12. The width is a multiple of 16. */
static inline void jpeg_nv12(uint8_t *y0, uint8_t *y1, uint8_t *c, const uint8_t *s0, const uint8_t *s1,
			     const uint8_t *sc, int width)
{
	for (int x = 0; x < width; x += 16) {
		uint8x8x2_t a = vld2_u8(s0 + x), b = vld2_u8(s1 + x), p = vld2_u8(sc + x);
		int8x8_t u = jpeg_signed(p.val[0]), v = jpeg_signed(p.val[1]);
		int16x8_t base = jpeg_base8(u, v);

		for (int i = 0; i < 2; i++) {
			a.val[i] = jpeg_luma8(a.val[i], base);
			b.val[i] = jpeg_luma8(b.val[i], base);
		}
		p.val[0] = jpeg_chroma8(u, 72, v, -8);
		p.val[1] = jpeg_chroma8(v, 72, u, -5);
		vst2_u8(y0 + x, a);
		vst2_u8(y1 + x, b);
		vst2_u8(c + x, p);
	}
}

/*
 * TDP reads the capture with JFIF's matrix. This turns its B, G and R into the
 * true ones: back to Y and the colour differences, then BT.709 limited range.
 * In 12.4 fixed point.
 */
static inline void bgr_from_jfif(uint8x8_t *b, uint8x8_t *g, uint8x8_t *r)
{
	uint8x8_t l = vrshrn_n_u16(vmlal_u8(vmlal_u8(vmull_u8(*r, vdup_n_u8(77)), *g, vdup_n_u8(150)),
					    *b, vdup_n_u8(29)), 8);
	int16x8_t dr = vshlq_n_s16(vreinterpretq_s16_u16(vsubl_u8(*r, l)), 4);
	int16x8_t db = vshlq_n_s16(vreinterpretq_s16_u16(vsubl_u8(*b, l)), 4);
	int16x8_t y = vshlq_n_s16(vreinterpretq_s16_u16(vsubl_u8(l, vdup_n_u8(16))), 4);

	y = vaddq_s16(y, vqrdmulhq_n_s16(y, 5387));				/* 1.1644 */
	*r = vqrshrun_n_s16(vaddq_s16(vaddq_s16(y, dr), vqrdmulhq_n_s16(dr, 9133)), 4);	/* 1.7927 / 1.402 */
	*b = vqrshrun_n_s16(vaddq_s16(vaddq_s16(y, db), vqrdmulhq_n_s16(db, 6295)), 4);	/* 2.1124 / 1.772 */
	*g = vqrshrun_n_s16(vsubq_s16(vsubq_s16(y, vqrdmulhq_n_s16(db, 3943)),		/* 0.2132 / 1.772 */
				      vqrdmulhq_n_s16(dr, 12455)), 4);			/* 0.5329 / 1.402 */
}
