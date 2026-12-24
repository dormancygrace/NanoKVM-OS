	.section	.text.neon_poly,"ax",@progbits
	.globl	neon_poly
	.p2align	2
	.prefalign	4, .Lfunc_end0, nop
	.type	neon_poly,@function
neon_poly:
	str	d14, [sp, #-80]!
	stp	d13, d12, [sp, #8]
	stp	d11, d10, [sp, #24]
	stp	d9, d8, [sp, #40]
	str	x21, [sp, #56]
	stp	x20, x19, [sp, #64]
	ldp	x16, x9, [x0]
	mov	w18, #10
	ands	x2, x2, #0x7fffffffffffffc0
	ldp	x12, x10, [x0, #16]
	ldr	x11, [x0, #32]
	mul	x13, x16, x16
	mul	x14, x9, x9
	lsl	x5, x16, #1
	add	x0, x10, x10, lsl #2
	mul	x17, x10, x10
	lsl	x0, x0, #1
	mul	x7, x5, x9
	mul	x3, x9, x11
	madd	x13, x0, x12, x13
	mul	x6, x12, x11
	madd	x13, x3, x18, x13
	mul	x15, x12, x9
	add	x17, x17, x6, lsl #1
	madd	x14, x5, x12, x14
	mul	x4, x11, x11
	add	x3, x7, x13, lsr #26
	add	x17, x17, x17, lsl #2
	madd	x15, x10, x16, x15
	madd	x14, x0, x11, x14
	add	x17, x3, x17
	mul	x0, x10, x9
	add	x3, x4, x4, lsl #2
	add	x14, x14, x17, lsr #26
	add	x15, x3, x15, lsl #1
	mul	x4, x12, x12
	and	x5, x13, #0x3ffffff
	madd	x0, x11, x16, x0
	add	x3, x15, x14, lsr #26
	and	x15, x14, #0x3ffffff
	and	x14, x3, #0x3ffffff
	add	x13, x4, x3, lsr #26
	and	x17, x17, #0x3ffffff
	add	x13, x13, x0, lsl #1
	lsr	x0, x13, #26
	and	x13, x13, #0x3ffffff
	add	x0, x0, x0, lsl #2
	add	x3, x0, x5
	umull	x4, w13, w15
	and	x0, x3, #0x3ffffff
	add	x5, x14, x14, lsl #2
	add	x17, x17, x3, lsr #26
	lsl	x4, x4, #1
	umull	x3, w0, w0
	lsl	x5, x5, #1
	umaddl	x4, w14, w14, x4
	umull	x7, w13, w17
	umaddl	x3, w5, w15, x3
	umull	x19, w17, w17
	add	x4, x4, x4, lsl #2
	madd	x18, x7, x18, x3
	lsl	x3, x0, #1
	umull	x7, w17, w15
	umaddl	x19, w3, w15, x19
	umaddl	x4, w3, w17, x4
	add	x3, x13, x13, lsl #2
	umull	x6, w0, w13
	umaddl	x7, w14, w0, x7
	add	x4, x4, x18, lsr #26
	umaddl	x5, w5, w13, x19
	and	x18, x18, #0x3ffffff
	umaddl	x6, w14, w17, x6
	lsl	x7, x7, #1
	umaddl	x7, w3, w13, x7
	add	x5, x5, x4, lsr #26
	lsl	x6, x6, #1
	and	w4, w4, #0x3ffffff
	umaddl	x6, w15, w15, x6
	add	x7, x7, x5, lsr #26
	and	w5, w5, #0x3ffffff
	add	x19, x6, x7, lsr #26
	and	w7, w7, #0x3ffffff
	lsr	x6, x19, #26
	and	w19, w19, #0x3ffffff
	add	x6, x6, x6, lsl #2
	add	x6, x6, x18
	and	w18, w6, #0x3ffffff
	add	x6, x4, x6, lsr #26
	b.eq	.LBB0_5
	add	w20, w19, w19, lsl #2
	mov	w21, #67108863
	fmov	s0, w19
	add	w19, w5, w5, lsl #2
	fmov	s1, w7
	add	w7, w7, w7, lsl #2
	fmov	s18, w20
	add	w20, w6, w6, lsl #2
	movi	v6.2d, #0000000000000000
	mov	x4, xzr
	movi	v17.4s, #1, lsl #24
	dup	v19.2d, x21
	movi	v16.2d, #0000000000000000
	movi	v7.2d, #0000000000000000
	movi	v5.2d, #0000000000000000
	movi	v4.2d, #0000000000000000
	fmov	s20, w7
	fmov	s2, w5
	fmov	s21, w19
	fmov	s3, w6
	fmov	s22, w20
	fmov	s23, w18
	b	.LBB0_3
	.p2align	4, , 8
.LBB0_2:
	add	x5, x1, x4, lsl #6
	add	x4, x4, #1
	subs	x2, x2, #64
	ld4	{ v24.4s, v25.4s, v26.4s, v27.4s }, [x5]
	ushr	v28.4s, v24.4s, #26
	bic	v24.4s, #252, lsl #24
	ushr	v29.4s, v25.4s, #20
	ushr	v30.4s, v26.4s, #14
	usra	v6.4s, v27.4s, #8
	sli	v28.4s, v25.4s, #6
	add	v4.4s, v24.4s, v4.4s
	sli	v29.4s, v26.4s, #12
	sli	v30.4s, v27.4s, #18
	add	v6.4s, v6.4s, v17.4s
	bic	v28.4s, #252, lsl #24
	bic	v29.4s, #252, lsl #24
	bic	v30.4s, #252, lsl #24
	add	v5.4s, v28.4s, v5.4s
	add	v7.4s, v29.4s, v7.4s
	add	v16.4s, v30.4s, v16.4s
	b.eq	.LBB0_6
.LBB0_3:
	cbz	x4, .LBB0_2
	umull	v30.2d, v16.2s, v21.s[0]
	umull	v29.2d, v16.2s, v20.s[0]
	umull2	v31.2d, v16.4s, v21.s[0]
	umull2	v8.2d, v16.4s, v20.s[0]
	umull	v24.2d, v16.2s, v23.s[0]
	umull2	v25.2d, v16.4s, v23.s[0]
	umlal	v30.2d, v6.2s, v22.s[0]
	umlal	v29.2d, v6.2s, v21.s[0]
	umull	v26.2d, v16.2s, v3.s[0]
	umull	v27.2d, v16.2s, v18.s[0]
	umlal2	v31.2d, v6.4s, v22.s[0]
	umull2	v28.2d, v16.4s, v3.s[0]
	umlal2	v8.2d, v6.4s, v21.s[0]
	umull2	v16.2d, v16.4s, v18.s[0]
	umlal	v30.2d, v7.2s, v20.s[0]
	umlal	v29.2d, v7.2s, v18.s[0]
	umlal	v27.2d, v6.2s, v20.s[0]
	umlal2	v31.2d, v7.4s, v20.s[0]
	umlal2	v8.2d, v7.4s, v18.s[0]
	umlal2	v16.2d, v6.4s, v20.s[0]
	umlal	v30.2d, v5.2s, v18.s[0]
	umlal	v29.2d, v5.2s, v23.s[0]
	umlal	v27.2d, v7.2s, v23.s[0]
	umlal2	v31.2d, v5.4s, v18.s[0]
	umlal	v24.2d, v6.2s, v18.s[0]
	umlal2	v8.2d, v5.4s, v23.s[0]
	umlal2	v16.2d, v7.4s, v23.s[0]
	umlal2	v25.2d, v6.4s, v18.s[0]
	umlal	v30.2d, v4.2s, v23.s[0]
	umlal	v29.2d, v4.2s, v3.s[0]
	umlal	v27.2d, v5.2s, v3.s[0]
	umlal2	v31.2d, v4.4s, v23.s[0]
	umlal	v24.2d, v7.2s, v3.s[0]
	umlal	v26.2d, v6.2s, v23.s[0]
	umlal2	v8.2d, v4.4s, v3.s[0]
	umlal2	v16.2d, v5.4s, v3.s[0]
	umlal2	v25.2d, v7.4s, v3.s[0]
	umlal2	v28.2d, v6.4s, v23.s[0]
	usra	v29.2d, v30.2d, #26
	umlal	v27.2d, v4.2s, v2.s[0]
	umlal	v24.2d, v5.2s, v2.s[0]
	umlal	v26.2d, v7.2s, v2.s[0]
	usra	v8.2d, v31.2d, #26
	umlal2	v16.2d, v4.4s, v2.s[0]
	umlal2	v25.2d, v5.4s, v2.s[0]
	umlal2	v28.2d, v7.4s, v2.s[0]
	usra	v27.2d, v29.2d, #26
	umlal	v24.2d, v4.2s, v1.s[0]
	umlal	v26.2d, v5.2s, v1.s[0]
	usra	v16.2d, v8.2d, #26
	umlal2	v25.2d, v4.4s, v1.s[0]
	umlal2	v28.2d, v5.4s, v1.s[0]
	and	v6.16b, v30.16b, v19.16b
	usra	v24.2d, v27.2d, #26
	umlal	v26.2d, v4.2s, v0.s[0]
	and	v7.16b, v31.16b, v19.16b
	usra	v25.2d, v16.2d, #26
	umlal2	v28.2d, v4.4s, v0.s[0]
	and	v29.16b, v29.16b, v19.16b
	and	v30.16b, v8.16b, v19.16b
	usra	v26.2d, v24.2d, #26
	bic	v27.4s, #252, lsl #24
	bic	v16.4s, #252, lsl #24
	usra	v28.2d, v25.2d, #26
	bic	v24.4s, #252, lsl #24
	bic	v25.4s, #252, lsl #24
	ushr	v4.2d, v26.2d, #26
	ushr	v5.2d, v28.2d, #26
	shl	v4.2d, v4.2d, #2
	shl	v5.2d, v5.2d, #2
	usra	v4.2d, v26.2d, #26
	bic	v26.4s, #252, lsl #24
	usra	v5.2d, v28.2d, #26
	bic	v28.4s, #252, lsl #24
	add	v4.2d, v4.2d, v6.2d
	add	v5.2d, v5.2d, v7.2d
	uzp1	v7.4s, v27.4s, v16.4s
	uzp1	v16.4s, v24.4s, v25.4s
	usra	v29.2d, v4.2d, #26
	bic	v4.4s, #252, lsl #24
	uzp1	v6.4s, v26.4s, v28.4s
	usra	v30.2d, v5.2d, #26
	bic	v5.4s, #252, lsl #24
	uzp1	v4.4s, v4.4s, v5.4s
	uzp1	v5.4s, v29.4s, v30.4s
	b	.LBB0_2
.LBB0_5:
	movi	v6.2d, #0000000000000000
	movi	v16.2d, #0000000000000000
	movi	v7.2d, #0000000000000000
	movi	v5.2d, #0000000000000000
	movi	v4.2d, #0000000000000000
	fmov	s3, w6
	fmov	s2, w5
	fmov	s1, w7
	fmov	s0, w19
.LBB0_6:
	mul	x5, x13, x9
	fmov	s17, w0
	mul	x7, x13, x12
	fmov	s21, w18
	madd	x5, x15, x10, x5
	movi	v30.4s, #5
	madd	x7, x15, x11, x7
	mov	d20, v6.d[1]
	madd	x5, x17, x11, x5
	mov	d18, v16.d[1]
	mul	x2, x3, x11
	mov	d26, v5.d[1]
	madd	x5, x14, x12, x5
	mov	v17.s[1], w16
	mul	x6, x0, x9
	mov	d27, v7.d[1]
	madd	x7, x14, x10, x7
	mov	d23, v4.d[1]
	mul	x3, x15, x16
	add	x5, x5, x5, lsl #2
	mul	x4, x13, x10
	ldr	x21, [sp, #56]
	mul	x1, x13, x16
	add	x7, x7, x7, lsl #2
	madd	x6, x17, x16, x6
	umull	v20.2d, v20.2s, v17.2s
	madd	x2, x15, x9, x2
	umull	v18.2d, v18.2s, v17.2s
	madd	x4, x14, x11, x4
	add	x6, x6, x7
	madd	x5, x0, x16, x5
	madd	x3, x0, x12, x3
	madd	x2, x0, x10, x2
	add	x4, x4, x4, lsl #2
	madd	x7, x15, x12, x1
	add	x1, x6, x5, lsr #26
	madd	x3, x17, x9, x3
	and	w18, w1, #0x3ffffff
	madd	x2, x17, x12, x2
	madd	x6, x0, x11, x7
	add	x3, x3, x4
	madd	x2, x14, x16, x2
	add	x3, x3, x1, lsr #26
	madd	x4, x17, x10, x6
	and	x0, x5, #0x3ffffff
	add	x2, x2, x3, lsr #26
	and	w3, w3, #0x3ffffff
	madd	x4, x14, x9, x4
	and	w16, w2, #0x3ffffff
	ldp	x20, x19, [sp, #64]
	add	x4, x4, x2, lsr #26
	mov	v2.s[1], w3
	lsr	x6, x4, #26
	mov	v1.s[1], w16
	add	x6, x6, x6, lsl #2
	and	w2, w4, #0x3ffffff
	add	x0, x6, x0
	and	w5, w0, #0x3ffffff
	add	x16, x18, x0, lsr #26
	mov	v0.s[1], w2
	mov	v22.16b, v2.16b
	mov	v25.16b, v1.16b
	mov	v3.s[1], w16
	mov	v21.s[1], w5
	mov	v24.16b, v0.16b
	mov	v22.s[2], w15
	mov	v25.s[2], w14
	mov	v29.16b, v3.16b
	umull	v19.2d, v16.2s, v3.2s
	umull	v28.2d, v16.2s, v21.2s
	mov	v24.s[2], w13
	mov	v22.s[3], w12
	mov	v25.s[3], w10
	mov	v29.s[2], w17
	umlal	v19.2d, v6.2s, v21.2s
	mov	v24.s[3], w11
	mul	v13.4s, v22.4s, v30.4s
	mul	v12.4s, v25.4s, v30.4s
	mov	v29.s[3], w9
	mov	w9, #67108863
	umlal	v19.2d, v7.2s, v2.2s
	mul	v11.4s, v24.4s, v30.4s
	umull	v8.2d, v16.2s, v13.2s
	umull2	v9.2d, v16.4s, v13.4s
	mul	v14.4s, v29.4s, v30.4s
	umull	v30.2d, v16.2s, v12.2s
	umull2	v31.2d, v16.4s, v12.4s
	umlal2	v20.2d, v16.4s, v29.4s
	umull	v10.2d, v16.2s, v11.2s
	umull2	v16.2d, v16.4s, v11.4s
	umlal	v8.2d, v6.2s, v14.2s
	umlal2	v9.2d, v6.4s, v14.4s
	umlal	v30.2d, v6.2s, v13.2s
	umlal2	v31.2d, v6.4s, v13.4s
	umlal	v10.2d, v6.2s, v12.2s
	umlal2	v16.2d, v6.4s, v12.4s
	umlal	v8.2d, v7.2s, v12.2s
	umlal2	v9.2d, v7.4s, v12.4s
	umlal	v30.2d, v7.2s, v11.2s
	umlal2	v31.2d, v7.4s, v11.4s
	umlal	v28.2d, v6.2s, v11.2s
	umlal2	v18.2d, v6.4s, v11.4s
	umlal	v10.2d, v7.2s, v21.2s
	umlal	v16.2d, v27.2s, v17.2s
	umlal	v8.2d, v5.2s, v11.2s
	umlal2	v9.2d, v5.4s, v11.4s
	umlal	v30.2d, v5.2s, v21.2s
	umlal	v31.2d, v26.2s, v17.2s
	umlal	v28.2d, v7.2s, v3.2s
	umlal2	v18.2d, v7.4s, v29.4s
	umlal	v10.2d, v5.2s, v3.2s
	umlal2	v16.2d, v5.4s, v29.4s
	umlal	v8.2d, v4.2s, v21.2s
	umlal	v9.2d, v23.2s, v17.2s
	umlal	v30.2d, v4.2s, v3.2s
	umlal2	v31.2d, v4.4s, v29.4s
	umlal2	v20.2d, v7.4s, v22.4s
	umlal	v28.2d, v5.2s, v2.2s
	umlal2	v18.2d, v5.4s, v22.4s
	umlal	v10.2d, v4.2s, v2.2s
	umlal2	v16.2d, v4.4s, v22.4s
	usra	v30.2d, v8.2d, #26
	usra	v31.2d, v9.2d, #26
	umlal	v19.2d, v5.2s, v1.2s
	umlal2	v20.2d, v5.4s, v25.4s
	umlal	v28.2d, v4.2s, v1.2s
	umlal2	v18.2d, v4.4s, v25.4s
	usra	v10.2d, v30.2d, #26
	usra	v16.2d, v31.2d, #26
	umlal	v19.2d, v4.2s, v0.2s
	umlal2	v20.2d, v4.4s, v24.4s
	dup	v2.2d, x9
	ldp	d13, d12, [sp, #8]
	usra	v28.2d, v10.2d, #26
	usra	v18.2d, v16.2d, #26
	bic	v10.4s, #252, lsl #24
	bic	v16.4s, #252, lsl #24
	and	v3.16b, v8.16b, v2.16b
	and	v4.16b, v9.16b, v2.16b
	usra	v19.2d, v28.2d, #26
	usra	v20.2d, v18.2d, #26
	and	v5.16b, v30.16b, v2.16b
	and	v2.16b, v31.16b, v2.16b
	bic	v28.4s, #252, lsl #24
	bic	v18.4s, #252, lsl #24
	ushr	v0.2d, v19.2d, #26
	ushr	v1.2d, v20.2d, #26
	ldp	d9, d8, [sp, #40]
	shl	v0.2d, v0.2d, #2
	shl	v1.2d, v1.2d, #2
	usra	v0.2d, v19.2d, #26
	usra	v1.2d, v20.2d, #26
	bic	v19.4s, #252, lsl #24
	bic	v20.4s, #252, lsl #24
	add	v0.2d, v0.2d, v3.2d
	add	v1.2d, v1.2d, v4.2d
	uzp1	v3.4s, v28.4s, v18.4s
	uzp1	v4.4s, v19.4s, v20.4s
	usra	v5.2d, v0.2d, #26
	usra	v2.2d, v1.2d, #26
	bic	v0.4s, #252, lsl #24
	bic	v1.4s, #252, lsl #24
	uaddlv	d3, v3.4s
	uzp1	v0.4s, v0.4s, v1.4s
	uzp1	v1.4s, v5.4s, v2.4s
	uzp1	v2.4s, v10.4s, v16.4s
	fmov	x12, d3
	ldp	d11, d10, [sp, #24]
	uaddlv	d0, v0.4s
	uaddlv	d1, v1.4s
	uaddlv	d2, v2.4s
	fmov	x9, d0
	uaddlv	d0, v4.4s
	fmov	x10, d1
	fmov	x11, d2
	fmov	x13, d0
	add	x10, x10, x9, lsr #26
	and	x9, x9, #0x3ffffff
	add	x11, x11, x10, lsr #26
	and	x10, x10, #0x3ffffff
	add	x12, x12, x11, lsr #26
	and	x11, x11, #0x3ffffff
	add	x13, x13, x12, lsr #26
	and	x12, x12, #0x3ffffff
	lsr	x14, x13, #26
	add	x14, x14, x14, lsl #2
	add	x9, x14, x9
	stp	x11, x12, [x8, #16]
	and	x14, x9, #0x3ffffff
	add	x9, x10, x9, lsr #26
	and	x10, x13, #0x3ffffff
	stp	x14, x9, [x8]
	str	x10, [x8, #32]
	ldr	d14, [sp], #80
	ret
.Lfunc_end0:
	.size	neon_poly, .Lfunc_end0-neon_poly

	.section	.rodata.cst16,"aM",@progbits,16
	.p2align	4, 0x0
.LCPI1_0:
	.word	2
	.word	3
	.zero	4
	.zero	4
	.section	.text.neon_salsa,"ax",@progbits
	.globl	neon_salsa
	.p2align	2
	.prefalign	4, .Lfunc_end1, nop
	.type	neon_salsa,@function
neon_salsa:
	mov	x8, #-3689348814741910324
	movk	x8, #52429
	umulh	x8, x2, x8
	lsr	x8, x8, #8
	add	x8, x8, x8, lsl #2
	lsl	x8, x8, #6
	cbz	x8, .LBB1_6
	stp	d15, d14, [sp, #-160]!
	stp	d13, d12, [sp, #16]
	stp	d11, d10, [sp, #32]
	stp	d9, d8, [sp, #48]
	str	x30, [sp, #64]
	stp	x28, x27, [sp, #80]
	stp	x26, x25, [sp, #96]
	stp	x24, x23, [sp, #112]
	stp	x22, x21, [sp, #128]
	stp	x20, x19, [sp, #144]
	sub	sp, sp, #352
	ldp	q1, q4, [x0]
	add	x8, x1, x8
	mov	w17, #1
	ldur	q16, [x0, #4]
	ldur	q2, [x0, #8]
	str	x8, [sp, #424]
	fmov	w8, s1
	ldur	q3, [x0, #12]
	dup	v5.4s, v1.s[0]
	ldur	q27, [x0, #20]
	dup	v22.4s, v16.s[0]
	dup	v0.4s, v2.s[0]
	ldur	q28, [x0, #24]
	ldr	q7, [x0, #48]
	dup	v17.4s, v4.s[0]
	ldur	q29, [x0, #36]
	dup	v24.4s, v3.s[0]
	str	w8, [sp, #140]
	fmov	w8, s16
	zip1	v6.4s, v4.4s, v27.4s
	ldur	q30, [x0, #40]
	mov	w9, v7.s[1]
	ldur	q31, [x0, #44]
	stp	q0, q5, [sp, #320]
	zip1	v5.4s, v1.4s, v16.4s
	ldur	q0, [x0, #28]
	dup	v23.4s, v27.s[0]
	dup	v21.4s, v28.s[0]
	str	w8, [sp, #108]
	fmov	w8, s2
	mov	v6.s[2], v28.s[0]
	dup	v25.4s, v0.s[0]
	mov	v5.s[2], v2.s[0]
	dup	v20.4s, v29.s[0]
	dup	v14.4s, v30.s[0]
	stp	q21, q7, [sp, #160]
	str	w8, [sp, #104]
	fmov	w8, s3
	dup	v18.4s, v31.s[0]
	dup	v19.4s, v7.s[0]
	str	q25, [sp, #144]
	dup	v1.4s, v7.s[1]
	mov	v5.s[3], v3.s[0]
	stp	q20, q17, [sp, #208]
	dup	v2.4s, v7.s[2]
	str	w8, [sp, #100]
	fmov	w8, s4
	dup	v10.4s, v7.s[3]
	stp	q18, q14, [sp, #288]
	mov	w10, v7.s[2]
	str	q19, [sp, #272]
	mov	v6.s[3], v0.s[0]
	str	q1, [sp, #112]
	mov	w12, v7.s[3]
	str	q5, [sp, #240]
	fmov	w0, s29
	str	q2, [sp, #80]
	str	w8, [sp, #76]
	fmov	w8, s27
	fmov	w14, s30
	str	q10, [sp, #48]
	fmov	w15, s31
	fmov	w16, s7
	str	q6, [sp, #192]
	str	w8, [sp, #44]
	fmov	w8, s28
	stp	w8, w9, [sp, #36]
	adrp	x8, .LCPI1_0
	fmov	w9, s0
	ldr	d0, [x8, :lo12:.LCPI1_0]
	stp	w9, w10, [sp, #28]
	str	d0, [sp, #16]
	.p2align	4, , 8
.LBB1_2:
	dup	v27.4s, w17
	ldr	d0, [sp, #16]
	add	w10, w17, #1
	mov	v4.16b, v17.16b
	mov	v28.16b, v19.16b
	mov	v11.16b, v20.16b
	ldr	w3, [sp, #140]
	mov	v13.16b, v23.16b
	ldr	w5, [sp, #76]
	mov	v12.16b, v22.16b
	ldr	w4, [sp, #100]
	add	v0.2s, v27.2s, v0.2s
	ldr	w25, [sp, #28]
	mov	v27.s[1], w10
	add	w18, w17, #4
	mov	v29.16b, v1.16b
	mov	w8, #10
	mov	v31.16b, v2.16b
	ldp	q2, q15, [sp, #320]
	mov	v8.16b, v21.16b
	mov	w21, w16
	mov	v3.16b, v24.16b
	add	w26, w17, #4
	mov	v30.16b, v18.16b
	mov	w13, w0
	mov	v27.d[1], v0.d[0]
	mov	w23, w14
	mov	v16.16b, v25.16b
	mov	w24, w12
	ldp	w28, w30, [sp, #40]
	mov	w19, w15
	ldp	w27, w22, [sp, #104]
	mov	v9.16b, v27.16b
	ldp	w10, w20, [sp, #32]
	.p2align	4, , 8
.LBB1_3:
	add	v0.4s, v28.4s, v15.4s
	add	w6, w21, w3
	add	v1.4s, v12.4s, v13.4s
	add	w9, w22, w30
	add	v18.4s, v8.4s, v14.4s
	add	w7, w20, w23
	add	v19.4s, v30.4s, v10.4s
	add	w2, w19, w24
	eor	w5, w5, w6, ror #25
	eor	w9, w13, w9, ror #25
	eor	w10, w10, w7, ror #25
	eor	w13, w4, w2, ror #25
	shl	v5.4s, v0.4s, #7
	add	w2, w5, w3
	shl	v6.4s, v1.4s, #7
	add	w4, w9, w30
	shl	v7.4s, v18.4s, #7
	add	w6, w10, w23
	shl	v26.4s, v19.4s, #7
	add	w7, w13, w24
	eor	w2, w26, w2, ror #23
	eor	w4, w28, w4, ror #23
	eor	w6, w27, w6, ror #23
	eor	w7, w25, w7, ror #23
	usra	v5.4s, v0.4s, #25
	add	w25, w2, w5
	usra	v6.4s, v1.4s, #25
	add	w26, w4, w9
	usra	v7.4s, v18.4s, #25
	add	w27, w6, w10
	usra	v26.4s, v19.4s, #25
	add	w28, w7, w13
	eor	w21, w21, w25, ror #19
	eor	w22, w22, w26, ror #19
	eor	w20, w20, w27, ror #19
	eor	w19, w19, w28, ror #19
	eor	v4.16b, v5.16b, v4.16b
	add	w25, w21, w2
	eor	v11.16b, v6.16b, v11.16b
	add	w26, w22, w4
	eor	v31.16b, v7.16b, v31.16b
	add	w27, w20, w6
	eor	v3.16b, v26.16b, v3.16b
	add	w28, w19, w7
	eor	w3, w3, w25, ror #14
	eor	w30, w30, w26, ror #14
	eor	w23, w23, w27, ror #14
	eor	w24, w24, w28, ror #14
	add	v0.4s, v4.4s, v15.4s
	add	w25, w13, w3
	add	v1.4s, v11.4s, v13.4s
	add	w26, w30, w5
	add	v5.4s, v31.4s, v14.4s
	add	w27, w23, w9
	add	v6.4s, v3.4s, v10.4s
	add	w28, w24, w10
	eor	w22, w22, w25, ror #25
	eor	w20, w20, w26, ror #25
	eor	w19, w19, w27, ror #25
	eor	w21, w21, w28, ror #25
	shl	v7.4s, v0.4s, #9
	add	w25, w22, w3
	shl	v18.4s, v1.4s, #9
	add	w26, w20, w30
	shl	v19.4s, v5.4s, #9
	add	w28, w19, w23
	shl	v26.4s, v6.4s, #9
	add	w11, w21, w24
	eor	w27, w6, w25, ror #23
	eor	w25, w7, w26, ror #23
	eor	w26, w2, w28, ror #23
	eor	w28, w4, w11, ror #23
	usra	v7.4s, v0.4s, #23
	add	w11, w27, w22
	usra	v18.4s, v1.4s, #23
	add	w2, w25, w20
	usra	v19.4s, v5.4s, #23
	add	w6, w26, w19
	usra	v26.4s, v6.4s, #23
	add	w7, w28, w21
	eor	w4, w13, w11, ror #19
	eor	w5, w5, w2, ror #19
	eor	w13, w9, w6, ror #19
	eor	w10, w10, w7, ror #19
	eor	v9.16b, v7.16b, v9.16b
	add	w9, w4, w27
	eor	v29.16b, v18.16b, v29.16b
	add	w11, w5, w25
	eor	v2.16b, v19.16b, v2.16b
	add	w2, w13, w26
	eor	v16.16b, v26.16b, v16.16b
	add	w6, w10, w28
	eor	w3, w3, w9, ror #14
	eor	w30, w30, w11, ror #14
	eor	w23, w23, w2, ror #14
	eor	w24, w24, w6, ror #14
	add	v0.4s, v9.4s, v4.4s
	subs	w8, w8, #1
	add	v1.4s, v29.4s, v11.4s
	add	v5.4s, v2.4s, v31.4s
	add	v6.4s, v16.4s, v3.4s
	shl	v7.4s, v0.4s, #13
	shl	v18.4s, v1.4s, #13
	shl	v19.4s, v5.4s, #13
	shl	v26.4s, v6.4s, #13
	usra	v7.4s, v0.4s, #19
	usra	v18.4s, v1.4s, #19
	usra	v19.4s, v5.4s, #19
	usra	v26.4s, v6.4s, #19
	eor	v28.16b, v7.16b, v28.16b
	eor	v12.16b, v18.16b, v12.16b
	eor	v8.16b, v19.16b, v8.16b
	eor	v30.16b, v26.16b, v30.16b
	add	v0.4s, v28.4s, v9.4s
	add	v1.4s, v12.4s, v29.4s
	add	v5.4s, v8.4s, v2.4s
	add	v6.4s, v30.4s, v16.4s
	shl	v7.4s, v0.4s, #18
	shl	v18.4s, v1.4s, #18
	shl	v19.4s, v5.4s, #18
	shl	v26.4s, v6.4s, #18
	usra	v7.4s, v0.4s, #14
	usra	v18.4s, v1.4s, #14
	usra	v19.4s, v5.4s, #14
	usra	v26.4s, v6.4s, #14
	eor	v15.16b, v7.16b, v15.16b
	eor	v13.16b, v18.16b, v13.16b
	eor	v14.16b, v19.16b, v14.16b
	eor	v10.16b, v26.16b, v10.16b
	add	v0.4s, v3.4s, v15.4s
	add	v1.4s, v13.4s, v4.4s
	add	v5.4s, v14.4s, v11.4s
	add	v6.4s, v10.4s, v31.4s
	shl	v7.4s, v0.4s, #7
	shl	v18.4s, v1.4s, #7
	shl	v19.4s, v5.4s, #7
	shl	v26.4s, v6.4s, #7
	usra	v7.4s, v0.4s, #25
	usra	v18.4s, v1.4s, #25
	usra	v19.4s, v5.4s, #25
	usra	v26.4s, v6.4s, #25
	eor	v12.16b, v7.16b, v12.16b
	eor	v8.16b, v8.16b, v18.16b
	eor	v30.16b, v30.16b, v19.16b
	eor	v28.16b, v26.16b, v28.16b
	add	v0.4s, v12.4s, v15.4s
	add	v1.4s, v8.4s, v13.4s
	add	v5.4s, v30.4s, v14.4s
	add	v6.4s, v28.4s, v10.4s
	shl	v7.4s, v0.4s, #9
	shl	v18.4s, v1.4s, #9
	shl	v19.4s, v5.4s, #9
	shl	v26.4s, v6.4s, #9
	usra	v7.4s, v0.4s, #23
	usra	v18.4s, v1.4s, #23
	usra	v19.4s, v5.4s, #23
	usra	v26.4s, v6.4s, #23
	eor	v2.16b, v7.16b, v2.16b
	eor	v16.16b, v16.16b, v18.16b
	eor	v9.16b, v19.16b, v9.16b
	eor	v29.16b, v26.16b, v29.16b
	add	v0.4s, v2.4s, v12.4s
	add	v1.4s, v16.4s, v8.4s
	add	v5.4s, v9.4s, v30.4s
	add	v6.4s, v29.4s, v28.4s
	shl	v7.4s, v0.4s, #13
	shl	v18.4s, v1.4s, #13
	shl	v19.4s, v5.4s, #13
	shl	v26.4s, v6.4s, #13
	usra	v7.4s, v0.4s, #19
	usra	v18.4s, v1.4s, #19
	usra	v19.4s, v5.4s, #19
	usra	v26.4s, v6.4s, #19
	eor	v3.16b, v7.16b, v3.16b
	eor	v4.16b, v18.16b, v4.16b
	eor	v11.16b, v19.16b, v11.16b
	eor	v31.16b, v26.16b, v31.16b
	add	v5.4s, v3.4s, v2.4s
	add	v6.4s, v4.4s, v16.4s
	add	v7.4s, v11.4s, v9.4s
	add	v18.4s, v31.4s, v29.4s
	shl	v19.4s, v5.4s, #18
	shl	v26.4s, v6.4s, #18
	shl	v0.4s, v7.4s, #18
	shl	v1.4s, v18.4s, #18
	usra	v19.4s, v5.4s, #14
	usra	v26.4s, v6.4s, #14
	usra	v0.4s, v7.4s, #14
	usra	v1.4s, v18.4s, #14
	eor	v15.16b, v19.16b, v15.16b
	eor	v13.16b, v26.16b, v13.16b
	eor	v14.16b, v0.16b, v14.16b
	eor	v10.16b, v1.16b, v10.16b
	b.ne	.LBB1_3
	ldp	q5, q0, [sp, #320]
	add	v1.4s, v12.4s, v22.4s
	add	w8, w26, w18
	add	v3.4s, v3.4s, v24.4s
	ldr	x9, [sp, #424]
	add	v7.4s, v16.4s, v25.4s
	add	w17, w17, #5
	add	v0.4s, v15.4s, v0.4s
	add	v2.4s, v2.4s, v5.4s
	add	v6.4s, v8.4s, v21.4s
	trn1	v5.4s, v0.4s, v1.4s
	trn2	v0.4s, v0.4s, v1.4s
	trn1	v1.4s, v2.4s, v3.4s
	trn2	v2.4s, v2.4s, v3.4s
	add	v3.4s, v4.4s, v17.4s
	add	v4.4s, v13.4s, v23.4s
	mov	v16.16b, v5.16b
	mov	v18.16b, v0.16b
	zip2	v5.2d, v5.2d, v1.2d
	zip2	v19.2d, v0.2d, v2.2d
	trn1	v13.4s, v6.4s, v7.4s
	trn1	v8.4s, v3.4s, v4.4s
	mov	v16.d[1], v1.d[0]
	ldp	q1, q0, [x1, #128]
	mov	v18.d[1], v2.d[0]
	trn2	v15.4s, v3.4s, v4.4s
	ldp	q4, q2, [sp, #288]
	trn2	v6.4s, v6.4s, v7.4s
	eor	v1.16b, v1.16b, v5.16b
	ldp	q12, q5, [x1, #64]
	zip2	v7.2d, v8.2d, v13.2d
	mov	v8.d[1], v13.d[0]
	eor	v3.16b, v12.16b, v18.16b
	str	q1, [sp, #256]
	add	v18.4s, v9.4s, v27.4s
	ldp	q26, q1, [x1]
	add	v27.4s, v14.4s, v2.4s
	zip2	v12.2d, v15.2d, v6.2d
	eor	v21.16b, v0.16b, v7.16b
	eor	v2.16b, v26.16b, v16.16b
	ldp	q16, q9, [x1, #192]
	add	v30.4s, v30.4s, v4.4s
	add	v26.4s, v11.4s, v20.4s
	eor	v4.16b, v16.16b, v19.16b
	ldr	q16, [sp, #272]
	mov	v19.16b, v15.16b
	trn1	v11.4s, v27.4s, v30.4s
	add	v14.4s, v28.4s, v16.4s
	ldr	q28, [sp, #112]
	mov	v19.d[1], v6.d[0]
	add	v15.4s, v29.4s, v28.4s
	ldr	q29, [sp, #80]
	trn1	v6.4s, v18.4s, v26.4s
	trn2	v18.4s, v18.4s, v26.4s
	trn2	v26.4s, v27.4s, v30.4s
	add	v17.4s, v31.4s, v29.4s
	ldr	q31, [sp, #48]
	eor	v30.16b, v1.16b, v8.16b
	trn1	v1.4s, v14.4s, v15.4s
	zip2	v16.2d, v6.2d, v11.2d
	add	v10.4s, v10.4s, v31.4s
	mov	v6.d[1], v11.d[0]
	eor	v19.16b, v5.16b, v19.16b
	ldp	q5, q13, [x1, #32]
	mov	v11.16b, v1.16b
	eor	v8.16b, v9.16b, v12.16b
	stp	q2, q30, [x1]
	trn1	v20.4s, v17.4s, v10.4s
	ldr	q2, [sp, #256]
	fmov	s12, w3
	stp	q3, q19, [x1, #64]
	fmov	s3, w8
	trn2	v17.4s, v17.4s, v10.4s
	add	w8, w13, w0
	zip2	v27.2d, v18.2d, v26.2d
	stp	q2, q21, [x1, #128]
	mov	v18.d[1], v26.d[0]
	stp	q4, q8, [x1, #192]
	zip2	v0.2d, v1.2d, v20.2d
	trn2	v1.4s, v14.4s, v15.4s
	eor	v14.16b, v5.16b, v6.16b
	fmov	s15, w5
	fmov	s5, w21
	mov	v12.s[1], w22
	mov	v11.d[1], v20.d[0]
	mov	v6.16b, v1.16b
	mov	v3.s[1], w8
	add	w8, w23, w14
	mov	v15.s[1], w30
	mov	v5.s[1], w28
	mov	v12.s[2], w27
	ldp	q7, q9, [x1, #96]
	mov	v6.d[1], v17.d[0]
	eor	v4.16b, v13.16b, v11.16b
	mov	v15.s[2], w20
	mov	v5.s[2], w10
	eor	v10.16b, v7.16b, v18.16b
	ldp	q2, q7, [x1, #160]
	mov	v12.s[3], w4
	mov	v3.s[2], w8
	stp	q14, q4, [x1, #32]
	mov	v15.s[3], w25
	add	w8, w19, w15
	mov	v5.s[3], w24
	zip2	v1.2d, v1.2d, v17.2d
	eor	v4.16b, v9.16b, v6.16b
	ldr	q6, [sp, #240]
	ldp	q20, q17, [sp, #176]
	eor	v2.16b, v2.16b, v16.16b
	eor	v0.16b, v7.16b, v0.16b
	ldp	q7, q16, [x1, #224]
	add	v6.4s, v12.4s, v6.4s
	add	v17.4s, v15.4s, v17.4s
	stp	q10, q4, [x1, #96]
	mov	v3.s[3], w8
	add	x8, x1, #320
	add	v5.4s, v5.4s, v20.4s
	cmp	x8, x9
	ldp	q18, q19, [x1, #256]
	eor	v1.16b, v16.16b, v1.16b
	ldp	q20, q16, [x1, #288]
	eor	v7.16b, v7.16b, v27.16b
	eor	v6.16b, v18.16b, v6.16b
	stp	q2, q0, [x1, #160]
	eor	v4.16b, v19.16b, v17.16b
	ldr	q19, [sp, #272]
	eor	v3.16b, v20.16b, v3.16b
	eor	v0.16b, v16.16b, v5.16b
	mov	v10.16b, v31.16b
	mov	v2.16b, v29.16b
	stp	q7, q1, [x1, #224]
	mov	v1.16b, v28.16b
	ldp	q18, q14, [sp, #288]
	ldp	q25, q21, [sp, #144]
	ldp	q20, q17, [sp, #208]
	stp	q6, q4, [x1, #256]
	stp	q3, q0, [x1, #288]
	mov	x1, x8
	b.ne	.LBB1_2
	add	sp, sp, #352
	ldp	x20, x19, [sp, #144]
	ldp	x22, x21, [sp, #128]
	ldp	x24, x23, [sp, #112]
	ldp	x26, x25, [sp, #96]
	ldp	x28, x27, [sp, #80]
	ldr	x30, [sp, #64]
	ldp	d9, d8, [sp, #48]
	ldp	d11, d10, [sp, #32]
	ldp	d13, d12, [sp, #16]
	ldp	d15, d14, [sp], #160
.LBB1_6:
	ret
.Lfunc_end1:
	.size	neon_salsa, .Lfunc_end1-neon_salsa

	.section	.text.plain_tag,"ax",@progbits
	.globl	plain_tag
	.p2align	2
	.prefalign	4, .Lfunc_end2, nop
	.type	plain_tag,@function
plain_tag:
	sub	sp, sp, #128
	stp	x29, x30, [sp, #32]
	stp	x28, x27, [sp, #48]
	stp	x26, x25, [sp, #64]
	stp	x24, x23, [sp, #80]
	stp	x22, x21, [sp, #96]
	stp	x20, x19, [sp, #112]
	add	x29, sp, #32
	mov	x4, x8
	mov	x19, x1
	ldp	x9, x8, [x0]
	mov	x21, x0
	and	x22, x2, #0xf
	ands	x20, x2, #0x7ffffffffffffff0
	and	x25, x8, #0xffffffc0ffffffc
	and	x8, x9, #0xfffffffffffffff
	and	x23, x8, #0xfffffffc0fffffff
	add	x24, x25, x25, lsr #2
	b.eq	.LBB2_5
	sub	x8, x2, #16
	mov	x26, xzr
	mov	x27, xzr
	mov	x28, xzr
	lsr	x9, x8, #4
	cbz	x9, .LBB2_9
	add	x9, x9, #1
	mov	w10, #1
	and	x9, x9, #0x1ffffffffffffffe
	mov	x11, x19
	.p2align	4, , 8
.LBB2_3:
	ldp	x12, x13, [x11]
	adds	x12, x12, x26
	adcs	x13, x13, x27
	mul	x15, x12, x23
	adc	x0, x28, x10
	mul	x18, x13, x24
	umulh	x14, x12, x23
	umulh	x16, x12, x25
	adds	x15, x18, x15
	mul	x12, x12, x25
	umulh	x17, x13, x24
	umulh	x1, x13, x23
	mul	x13, x13, x23
	adc	x14, x17, x14
	mul	x17, x0, x24
	adds	x12, x13, x12
	mul	x18, x0, x23
	adc	x13, x1, x16
	adds	x12, x12, x14
	cinc	x13, x13, hs
	adds	x12, x12, x17
	adc	x13, x18, x13
	and	x16, x13, #0xfffffffffffffffc
	add	x16, x16, x13, lsr #2
	and	x13, x13, #0x3
	adds	x15, x15, x16
	ldp	x14, x16, [x11, #16]
	adcs	x12, x12, xzr
	cset	w17, hs
	adds	x14, x14, x15
	adcs	x12, x12, x16
	mul	x18, x14, x23
	adc	x13, x13, x17
	mul	x0, x12, x24
	add	x13, x13, #1
	umulh	x15, x14, x23
	umulh	x16, x14, x25
	adds	x18, x0, x18
	mul	x14, x14, x25
	umulh	x17, x12, x24
	mul	x0, x12, x23
	umulh	x12, x12, x23
	adc	x15, x17, x15
	adds	x14, x0, x14
	mul	x17, x13, x24
	adc	x12, x12, x16
	adds	x14, x14, x15
	mul	x13, x13, x23
	cinc	x12, x12, hs
	adds	x14, x14, x17
	adc	x13, x13, x12
	add	x12, x11, #32
	and	x15, x13, #0xfffffffffffffffc
	add	x11, x15, x13, lsr #2
	adds	x26, x18, x11
	and	x11, x13, #0x3
	adcs	x27, x14, xzr
	cinc	x28, x11, hs
	mov	x11, x12
	subs	x9, x9, #2
	b.ne	.LBB2_3
	tbnz	w8, #4, .LBB2_6
	b	.LBB2_10
.LBB2_5:
	mov	x28, xzr
	mov	x27, xzr
	mov	x26, xzr
.LBB2_6:
	cbz	x22, .LBB2_8
.LBB2_7:
	mov	w8, #16
	mov	w1, wzr
	sub	x2, x8, x22
	add	x8, sp, #16
	add	x0, x8, x22
	str	x4, [sp, #8]
	bl	memset
	add	x0, sp, #16
	add	x1, x19, x20
	mov	x2, x22
	bl	memcpy
	mov	w8, #1
	add	x9, sp, #16
	strb	w8, [x9, x22]
	ldp	x4, x8, [sp, #8]
	ldr	x9, [sp, #24]
	adds	x8, x8, x26
	adcs	x9, x9, x27
	mul	x11, x8, x23
	umulh	x10, x8, x23
	cinc	x15, x28, hs
	mul	x14, x9, x24
	umulh	x12, x8, x25
	mul	x8, x8, x25
	adds	x11, x14, x11
	umulh	x13, x9, x24
	mul	x16, x9, x23
	umulh	x9, x9, x23
	adc	x10, x13, x10
	adds	x8, x16, x8
	mul	x13, x15, x24
	adc	x9, x9, x12
	adds	x8, x8, x10
	mul	x10, x15, x23
	cinc	x9, x9, hs
	adds	x8, x8, x13
	adc	x9, x10, x9
	and	x10, x9, #0xfffffffffffffffc
	add	x10, x10, x9, lsr #2
	adds	x26, x11, x10
	adcs	x27, x8, xzr
	and	x8, x9, #0x3
	cinc	x28, x8, hs
.LBB2_8:
	adds	x8, x26, #5
	adcs	x9, x27, xzr
	cinc	x10, x28, hs
	ldp	x11, x12, [x21, #16]
	lsr	x10, x10, #2
	neg	x13, x10
	sub	x10, x10, #1
	and	x8, x13, x8
	and	x14, x10, x26
	and	x10, x10, x27
	orr	x8, x14, x8
	and	x9, x13, x9
	orr	x9, x10, x9
	adds	x8, x8, x11
	adc	x9, x9, x12
	stp	x8, x9, [x4]
	ldp	x20, x19, [sp, #112]
	ldp	x22, x21, [sp, #96]
	ldp	x24, x23, [sp, #80]
	ldp	x26, x25, [sp, #64]
	ldp	x28, x27, [sp, #48]
	ldp	x29, x30, [sp, #32]
	add	sp, sp, #128
	ret
.LBB2_9:
	mov	x12, x19
.LBB2_10:
	ldp	x8, x9, [x12]
	mov	w14, #1
	adds	x8, x8, x26
	adcs	x9, x9, x27
	mul	x11, x8, x23
	adc	x14, x28, x14
	mul	x15, x9, x24
	umulh	x10, x8, x23
	umulh	x12, x8, x25
	adds	x11, x15, x11
	mul	x8, x8, x25
	umulh	x13, x9, x24
	mul	x16, x9, x23
	umulh	x9, x9, x23
	adc	x10, x13, x10
	adds	x8, x16, x8
	mul	x13, x14, x24
	adc	x9, x9, x12
	adds	x8, x8, x10
	mul	x10, x14, x23
	cinc	x9, x9, hs
	adds	x8, x8, x13
	adc	x9, x10, x9
	and	x10, x9, #0xfffffffffffffffc
	add	x10, x10, x9, lsr #2
	adds	x26, x11, x10
	adcs	x27, x8, xzr
	and	x8, x9, #0x3
	cinc	x28, x8, hs
	cbnz	x22, .LBB2_7
	b	.LBB2_8
.Lfunc_end2:
	.size	plain_tag, .Lfunc_end2-plain_tag

	.section	.text.plain_xor,"ax",@progbits
	.globl	plain_xor
	.p2align	2
	.prefalign	4, .Lfunc_end3, nop
	.type	plain_xor,@function
plain_xor:
	subs	x13, x3, #32
	mov	w8, #32
	csel	x8, x3, x8, lo
	cbz	x3, .LBB3_38
	sub	sp, sp, #256
	str	x30, [sp, #160]
	stp	x28, x27, [sp, #176]
	stp	x26, x25, [sp, #192]
	stp	x24, x23, [sp, #208]
	stp	x22, x21, [sp, #224]
	stp	x20, x19, [sp, #240]
	cmp	x3, #4
	b.hs	.LBB3_3
	mov	x9, xzr
	b	.LBB3_12
.LBB3_3:
	cmp	x3, #16
	b.hs	.LBB3_5
	mov	x9, xzr
	b	.LBB3_9
.LBB3_5:
	ldr	q0, [x1, #32]
	and	x9, x8, #0x30
	ldr	q1, [x2]
	cmp	x9, #16
	eor	v0.16b, v1.16b, v0.16b
	str	q0, [x2]
	b.eq	.LBB3_7
	ldr	q0, [x1, #48]
	ldr	q1, [x2, #16]
	eor	v0.16b, v1.16b, v0.16b
	str	q0, [x2, #16]
.LBB3_7:
	cmp	x8, x9
	b.eq	.LBB3_14
	and	x10, x8, #0xc
	cbz	x10, .LBB3_12
.LBB3_9:
	mov	x12, x9
	and	x9, x8, #0x3c
	add	x11, x12, x1
	sub	x10, x12, x9
	add	x11, x11, #32
	add	x12, x2, x12
	.p2align	4, , 8
.LBB3_10:
	ldr	s0, [x11], #4
	ldr	s1, [x12]
	adds	x10, x10, #4
	zip1	v0.8b, v0.8b, v0.8b
	zip1	v1.8b, v1.8b, v1.8b
	eor	v0.8b, v1.8b, v0.8b
	uzp1	v0.8b, v0.8b, v0.8b
	st1	{ v0.s }[0], [x12], #4
	b.ne	.LBB3_10
	cmp	x8, x9
	b.eq	.LBB3_14
.LBB3_12:
	add	x10, x9, x1
	add	x11, x2, x9
	add	x10, x10, #32
	sub	x8, x8, x9
	.p2align	4, , 8
.LBB3_13:
	ldrb	w9, [x10], #1
	ldrb	w12, [x11]
	subs	x8, x8, #1
	eor	w9, w12, w9
	strb	w9, [x11], #1
	b.ne	.LBB3_13
.LBB3_14:
	cmp	x3, #33
	b.lo	.LBB3_37
	and	x9, x13, #0x3f
	ands	x8, x13, #0xffffffffffffffc0
	stp	x3, x2, [sp, #24]
	b.eq	.LBB3_21
	ldp	w10, w4, [x0, #8]
	add	x20, x2, #32
	ldp	w9, w3, [x0, #16]
	add	x8, x20, x8
	fmov	s0, w10
	stp	x0, x13, [sp, #8]
	ldp	w17, w1, [x0]
	ldp	w24, w26, [x0, #24]
	ldp	w18, w30, [x0, #36]
	mov	v0.s[1], w9
	ldp	w28, w27, [x0, #44]
	ldp	w6, w7, [x0, #52]
	ldr	w25, [x0, #60]
	ldr	w13, [x0, #32]
	stp	w24, w10, [sp, #84]
	str	w9, [sp, #168]
	str	x8, [sp, #40]
	stp	w18, w26, [sp, #76]
	stp	w28, w30, [sp, #68]
	stp	w6, w27, [sp, #60]
	stp	w25, w7, [sp, #52]
	.p2align	4, , 8
.LBB3_17:
	add	w13, w13, #1
	ldr	w15, [sp, #88]
	ldr	w8, [sp, #168]
	mov	w23, #10
	mov	w2, w17
	mov	w10, w17
	mov	w9, w1
	mov	w11, w1
	mov	w19, w4
	mov	w14, w4
	mov	w5, w3
	mov	w12, w3
	mov	w21, w13
	.p2align	4, , 8
.LBB3_18:
	add	w22, w12, w11
	add	w16, w27, w10
	add	w0, w30, w24
	add	w17, w25, w28
	eor	w22, w18, w22, ror #25
	eor	w16, w8, w16, ror #25
	add	w8, w22, w12
	eor	w18, w7, w0, ror #25
	eor	w17, w14, w17, ror #25
	add	w0, w18, w30
	eor	w14, w6, w8, ror #23
	add	w7, w16, w10
	add	w6, w14, w22
	add	w8, w17, w25
	eor	w15, w15, w0, ror #23
	eor	w0, w21, w7, ror #23
	eor	w6, w11, w6, ror #19
	eor	w7, w26, w8, ror #23
	add	w8, w0, w16
	add	w11, w6, w14
	add	w21, w15, w18
	add	w26, w7, w17
	eor	w27, w27, w8, ror #19
	eor	w12, w12, w11, ror #14
	eor	w8, w24, w21, ror #19
	add	w11, w12, w16
	add	w24, w27, w0
	eor	w21, w28, w26, ror #19
	add	w26, w8, w15
	eor	w8, w8, w11, ror #25
	eor	w10, w10, w24, ror #14
	add	w11, w8, w12
	add	w28, w10, w17
	add	w24, w21, w7
	eor	w11, w7, w11, ror #23
	eor	w26, w30, w26, ror #14
	eor	w6, w6, w28, ror #25
	add	w7, w11, w8
	eor	w28, w25, w24, ror #14
	add	w24, w6, w10
	add	w25, w26, w22
	eor	w16, w16, w7, ror #19
	eor	w15, w15, w24, ror #23
	add	w7, w16, w11
	add	w3, w15, w6
	add	w30, w28, w18
	eor	w21, w21, w25, ror #25
	eor	w24, w12, w7, ror #14
	eor	w17, w17, w3, ror #19
	add	w12, w21, w26
	add	w3, w17, w15
	eor	w27, w27, w30, ror #25
	eor	w0, w0, w12, ror #23
	add	w12, w27, w28
	eor	w25, w10, w3, ror #14
	add	w10, w0, w21
	eor	w12, w14, w12, ror #23
	add	w14, w24, w6
	eor	w10, w22, w10, ror #19
	add	w3, w12, w27
	add	w7, w10, w0
	eor	w10, w10, w14, ror #25
	add	w14, w10, w24
	eor	w18, w18, w3, ror #19
	add	w3, w18, w12
	eor	w26, w26, w7, ror #14
	eor	w12, w12, w14, ror #23
	add	w14, w27, w25
	add	w7, w12, w10
	add	w22, w26, w8
	eor	w14, w16, w14, ror #25
	eor	w3, w28, w3, ror #14
	eor	w16, w6, w7, ror #19
	add	w6, w14, w25
	eor	w7, w18, w22, ror #25
	add	w22, w3, w21
	eor	w18, w0, w6, ror #23
	add	w28, w7, w26
	add	w0, w18, w14
	eor	w6, w17, w22, ror #25
	add	w17, w6, w3
	eor	w15, w15, w28, ror #23
	eor	w0, w27, w0, ror #19
	add	w22, w15, w7
	add	w27, w16, w12
	eor	w17, w11, w17, ror #23
	add	w11, w0, w18
	add	w28, w17, w6
	eor	w8, w8, w22, ror #19
	eor	w22, w24, w27, ror #14
	eor	w25, w25, w11, ror #14
	add	w11, w22, w14
	add	w27, w25, w6
	eor	w21, w21, w28, ror #19
	add	w28, w8, w15
	add	w30, w21, w17
	eor	w24, w8, w11, ror #25
	eor	w11, w16, w27, ror #25
	add	w8, w24, w22
	add	w16, w11, w25
	eor	w1, w26, w28, ror #14
	eor	w3, w3, w30, ror #14
	eor	w26, w17, w8, ror #23
	eor	w15, w15, w16, ror #23
	add	w8, w1, w10
	add	w16, w3, w7
	add	w17, w26, w24
	add	w30, w15, w11
	eor	w28, w21, w8, ror #25
	eor	w27, w0, w16, ror #25
	add	w16, w28, w1
	add	w0, w27, w3
	eor	w8, w14, w17, ror #19
	eor	w14, w6, w30, ror #19
	eor	w21, w18, w16, ror #23
	eor	w6, w12, w0, ror #23
	add	w12, w21, w28
	add	w16, w6, w27
	add	w17, w8, w26
	add	w0, w14, w15
	eor	w18, w10, w12, ror #19
	eor	w7, w7, w16, ror #19
	add	w16, w18, w21
	add	w4, w7, w6
	eor	w12, w22, w17, ror #14
	eor	w10, w25, w0, ror #14
	eor	w30, w1, w16, ror #14
	eor	w25, w3, w4, ror #14
	subs	w23, w23, #2
	b.ne	.LBB3_18
	fmov	s1, w15
	mov	w1, w9
	add	w11, w11, w9
	ldr	w9, [sp, #80]
	add	w10, w10, w2
	add	w12, w12, w5
	orr	x10, x10, x11, lsl #32
	add	w15, w21, w13
	mov	w4, w19
	mov	w3, w5
	add	w11, w26, w9
	mov	w26, w9
	mov	v1.s[1], w8
	add	w8, w14, w19
	ldr	w9, [sp, #76]
	mov	w17, w2
	fmov	s2, w8
	ldr	x8, [x20]
	add	v1.2s, v1.2s, v0.2s
	eor	x8, x8, x10
	mov	v2.s[1], w12
	add	w12, w18, w9
	mov	w18, w9
	ldr	w9, [sp, #84]
	str	x8, [x20]
	orr	x12, x15, x12, lsl #32
	ldp	x10, x8, [x20, #24]
	ushll	v1.2d, v1.2s, #0
	add	w14, w24, w9
	mov	w24, w9
	ldr	w9, [sp, #68]
	orr	x11, x14, x11, lsl #32
	eor	x10, x10, x11
	eor	x8, x8, x12
	shll	v2.2d, v2.2s, #32
	add	w11, w28, w9
	mov	w28, w9
	ldr	w9, [sp, #72]
	stp	x10, x8, [x20, #24]
	orr	v1.16b, v2.16b, v1.16b
	ldur	q2, [x20, #8]
	add	w14, w30, w9
	mov	w30, w9
	ldr	w9, [sp, #60]
	orr	x11, x14, x11, lsl #32
	ldp	x12, x14, [x20, #40]
	add	w15, w6, w9
	mov	w6, w9
	ldr	w9, [sp, #64]
	eor	x11, x12, x11
	eor	v1.16b, v2.16b, v1.16b
	add	w12, w27, w9
	mov	w27, w9
	ldr	w9, [sp, #52]
	orr	x12, x12, x15, lsl #32
	eor	x12, x14, x12
	ldr	x15, [x20, #56]
	stur	q1, [x20, #8]
	add	w14, w25, w9
	mov	w25, w9
	ldr	w9, [sp, #56]
	stp	x11, x12, [x20, #40]
	add	w16, w7, w9
	mov	w7, w9
	orr	x14, x16, x14, lsl #32
	eor	x8, x15, x14
	str	x8, [x20, #56]
	add	x20, x20, #64
	ldr	x8, [sp, #40]
	cmp	x20, x8
	b.ne	.LBB3_17
	ldr	x0, [sp, #8]
	str	w13, [x0, #32]
	ldr	x13, [sp, #16]
	and	x9, x13, #0x3f
.LBB3_21:
	cbz	x9, .LBB3_37
	and	x8, x13, #0x3f
	and	x9, x13, #0x7fffffffffffffc0
	ldp	w15, w7, [x0, #16]
	mov	w21, #10
	str	x8, [sp, #168]
	ldp	w8, w13, [x0, #32]
	mov	w27, w7
	ldp	w19, w20, [x0, #24]
	ldp	w1, w4, [x0, #48]
	add	w11, w8, #1
	ldp	w5, w6, [x0, #56]
	mov	w22, w19
	mov	w8, w20
	ldp	w12, w2, [x0]
	mov	w28, w11
	mov	w26, w4
	ldp	w23, w16, [x0, #8]
	mov	w30, w5
	mov	w3, w6
	ldp	w24, w25, [x0, #40]
	str	x9, [sp, #88]
	stp	w2, w12, [sp, #76]
	stp	w15, w23, [sp, #68]
	stp	w24, w16, [sp, #60]
	str	w13, [sp, #84]
	stp	w1, w25, [sp, #52]
	str	w11, [x0, #32]
	.p2align	4, , 8
.LBB3_23:
	add	w9, w1, w12
	add	w14, w27, w2
	add	w10, w24, w22
	add	w17, w3, w25
	eor	w15, w15, w9, ror #25
	eor	w13, w13, w14, ror #25
	add	w9, w15, w12
	add	w14, w13, w27
	eor	w30, w30, w10, ror #25
	eor	w16, w16, w17, ror #25
	eor	w28, w28, w9, ror #23
	eor	w26, w26, w14, ror #23
	add	w9, w28, w15
	add	w10, w26, w13
	add	w14, w30, w24
	add	w17, w16, w3
	eor	w0, w1, w9, ror #19
	eor	w9, w2, w10, ror #19
	add	w10, w0, w28
	add	w2, w9, w26
	eor	w14, w23, w14, ror #23
	eor	w8, w8, w17, ror #23
	add	w17, w14, w30
	add	w23, w8, w16
	eor	w12, w12, w10, ror #14
	eor	w27, w27, w2, ror #14
	eor	w10, w22, w17, ror #19
	add	w2, w12, w16
	add	w22, w27, w15
	eor	w17, w25, w23, ror #19
	add	w23, w10, w14
	add	w25, w17, w8
	eor	w2, w9, w2, ror #25
	eor	w22, w10, w22, ror #25
	add	w9, w2, w12
	add	w10, w22, w27
	eor	w24, w24, w23, ror #14
	eor	w3, w3, w25, ror #14
	eor	w23, w14, w9, ror #23
	eor	w8, w8, w10, ror #23
	add	w9, w24, w13
	add	w10, w3, w30
	add	w14, w23, w2
	add	w18, w8, w22
	eor	w25, w17, w9, ror #25
	eor	w1, w0, w10, ror #25
	add	w9, w25, w24
	add	w10, w1, w3
	eor	w16, w16, w14, ror #19
	eor	w15, w15, w18, ror #19
	eor	w28, w28, w9, ror #23
	eor	w26, w26, w10, ror #23
	add	w9, w28, w25
	add	w10, w26, w1
	add	w14, w16, w23
	add	w17, w15, w8
	eor	w13, w13, w9, ror #19
	eor	w30, w30, w10, ror #19
	add	w9, w13, w28
	add	w10, w30, w26
	eor	w12, w12, w14, ror #14
	eor	w27, w27, w17, ror #14
	eor	w24, w24, w9, ror #14
	eor	w3, w3, w10, ror #14
	subs	w21, w21, #1
	b.ne	.LBB3_23
	ldp	w10, w9, [sp, #76]
	add	w8, w8, w20
	ldr	w14, [sp, #64]
	add	w9, w12, w9
	add	w10, w2, w10
	add	w14, w16, w14
	stp	w9, w10, [sp, #96]
	add	w10, w27, w7
	ldp	w9, w12, [sp, #68]
	add	w12, w23, w12
	add	w9, w15, w9
	stp	w12, w14, [sp, #104]
	add	w12, w22, w19
	ldr	x15, [sp, #168]
	stp	w9, w10, [sp, #112]
	add	w9, w28, w11
	ldr	w10, [sp, #84]
	stp	w12, w8, [sp, #120]
	cmp	x15, #4
	ldp	w8, w11, [sp, #56]
	add	w10, w13, w10
	add	w11, w24, w11
	add	w8, w25, w8
	stp	w9, w10, [sp, #128]
	add	w10, w26, w4
	ldr	w9, [sp, #52]
	stp	w11, w8, [sp, #136]
	add	w11, w30, w5
	add	w8, w3, w6
	add	w9, w1, w9
	stp	w11, w8, [sp, #152]
	stp	w9, w10, [sp, #144]
	b.hs	.LBB3_26
	ldr	x13, [sp, #32]
	mov	x8, xzr
	ldr	x16, [sp, #88]
	b	.LBB3_35
.LBB3_26:
	ldr	x13, [sp, #32]
	cmp	x15, #16
	ldr	x16, [sp, #88]
	b.hs	.LBB3_28
	ldr	x14, [sp, #24]
	mov	x8, xzr
	b	.LBB3_32
.LBB3_28:
	ldr	x14, [sp, #24]
	add	x10, sp, #96
	add	x11, x16, x13
	add	x10, x10, #8
	add	x11, x11, #40
	and	x9, x14, #0xf
	sub	x8, x15, x9
	sub	x12, x15, x9
	.p2align	4, , 8
.LBB3_29:
	ldp	d0, d1, [x10, #-8]
	add	x10, x10, #16
	subs	x12, x12, #16
	ldp	d2, d3, [x11, #-8]
	eor	v0.8b, v2.8b, v0.8b
	eor	v1.8b, v3.8b, v1.8b
	stp	d0, d1, [x11, #-8]
	add	x11, x11, #16
	b.ne	.LBB3_29
	cbz	x9, .LBB3_37
	cmp	x9, #4
	b.lo	.LBB3_35
.LBB3_32:
	and	x9, x14, #0x3
	add	x12, x8, x16
	add	x10, sp, #96
	add	x11, x8, x9
	add	x12, x12, x13
	add	x10, x10, x8
	sub	x8, x15, x9
	sub	x11, x11, x15
	add	x12, x12, #32
	.p2align	4, , 8
.LBB3_33:
	ldr	s0, [x10], #4
	ldr	s1, [x12]
	adds	x11, x11, #4
	zip1	v0.8b, v0.8b, v0.8b
	zip1	v1.8b, v1.8b, v1.8b
	eor	v0.8b, v1.8b, v0.8b
	uzp1	v0.8b, v0.8b, v0.8b
	st1	{ v0.s }[0], [x12], #4
	b.ne	.LBB3_33
	cbz	x9, .LBB3_37
.LBB3_35:
	add	x10, x8, x16
	add	x9, sp, #96
	add	x10, x10, x13
	add	x9, x9, x8
	add	x10, x10, #32
	sub	x8, x15, x8
	.p2align	4, , 8
.LBB3_36:
	ldrb	w11, [x9], #1
	ldrb	w12, [x10]
	subs	x8, x8, #1
	eor	w11, w12, w11
	strb	w11, [x10], #1
	b.ne	.LBB3_36
.LBB3_37:
	ldp	x20, x19, [sp, #240]
	ldp	x22, x21, [sp, #224]
	ldp	x24, x23, [sp, #208]
	ldp	x26, x25, [sp, #192]
	ldp	x28, x27, [sp, #176]
	ldr	x30, [sp, #160]
	add	sp, sp, #256
.LBB3_38:
	ret
.Lfunc_end3:
	.size	plain_xor, .Lfunc_end3-plain_xor

	.section	".note.GNU-stack","",@progbits
