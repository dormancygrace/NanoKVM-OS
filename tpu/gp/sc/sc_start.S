/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Small-core entry: I-cache and branch prediction on, D-cache OFF (no coherence work: every load and store
 * goes to DDR), stack at the end of the program image, sc_main(base). Position independent, no data relocations. */
	.section .text.start, "ax"
	.globl _start
_start:
	li	t0, 0x30013		/* mcor: invalidate I/D caches, BHT, BTB */
	csrs	0x7c2, t0
	li	t0, 0x71		/* mhcr: I-cache, RAS, BPE, BTB; no D-cache */
	csrs	0x7c1, t0
	li	t0, 0x2000		/* mstatus.FS = initial: the FPU (render's frame parameters) */
	csrs	mstatus, t0
	csrw	fcsr, zero
	lla	a0, _start
	lla	sp, __stack_top
	call	sc_main
9:	wfi
	j	9b
