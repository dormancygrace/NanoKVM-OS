#define __strchrnul_aarch64 __strchrnul
#include "arm/strchrnul.S"

/* musl calls the hidden name. */
	.hidden __strchrnul
	.weak strchrnul
	.set strchrnul, __strchrnul
