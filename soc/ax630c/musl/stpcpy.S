#define __stpcpy_aarch64 __stpcpy
#include "arm/stpcpy.S"

/* musl calls the hidden name. */
	.hidden __stpcpy
	.weak stpcpy
	.set stpcpy, __stpcpy
