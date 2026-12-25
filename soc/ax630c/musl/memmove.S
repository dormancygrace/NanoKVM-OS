/* Arm's memcpy, which takes overlapping buffers. memcpy itself stays musl's. */
	.hidden __memmove_aarch64
	.hidden __memmove_aarch64_sc
	.hidden __memcpy_aarch64_sc
#define __memcpy_aarch64 memmove
#include "arm/memcpy.S"
