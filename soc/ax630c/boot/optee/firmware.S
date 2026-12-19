/* SPDX-License-Identifier: BSD-2-Clause */
.section .rodata.eip130, "a"
.balign 4
.global eip130_fw
eip130_fw:
.incbin "core/arch/arm/plat-ax630c/eip_ax620e.bin"
.if (. - eip130_fw) != 78528
.error "unexpected AX620E firmware length"
.endif
