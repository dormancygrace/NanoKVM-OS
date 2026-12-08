// SPDX-License-Identifier: GPL-2.0-only
/* First object of an instrumented module: the start of its .gcov_info section (pgo/README.md, kmods). */
#include <linux/compiler.h>
extern const void *const nkgcov_begin[1];
const void *const nkgcov_begin[1] __used __section(".gcov_info") = { NULL };
