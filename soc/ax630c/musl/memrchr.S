#define __memrchr_aarch64 __memrchr
#include "arm/memrchr.S"

/* musl calls the hidden name. */
	.hidden __memrchr
	.weak memrchr
	.set memrchr, __memrchr
