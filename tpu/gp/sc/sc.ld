/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The small-core program: one position-independent image, run from its load address; the shared block follows at SC_SHARED_OFF. */
OUTPUT_ARCH(riscv)
ENTRY(_start)
SECTIONS
{
	. = 0;
	.text : { *(.text.start) *(.text*) }
	.rodata : { *(.rodata*) *(.srodata*) }
	.data : { *(.data*) *(.sdata*) }
	.bss : { *(.bss*) *(.sbss*) *(COMMON) }
	. = ALIGN(16);
	. += 0x2000;
	__stack_top = .;
	ASSERT(__stack_top <= 0x10000, "program too large")
	/DISCARD/ : { *(.comment) *(.note*) *(.riscv.attributes) *(.eh_frame*) *(.rela*) *(.dynamic) *(.dynsym) *(.dynstr) *(.hash) *(.gnu.hash) *(.interp) *(.got*) }
}
