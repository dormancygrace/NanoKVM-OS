/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Forced into the object that holds a module's module_init and module_exit (pgo/build-kmods.sh generate): the
 * module's counters are published under /proc/nkgcov-MODULE/ from its initialisation until it is unloaded.
 */
#include <linux/module.h>
#include <linux/init.h>

int nkgcov_register(const char *name);
void nkgcov_unregister(void);

#undef module_init
#define module_init(initfn)							\
	static int __init nkgcov_init_wrap(void)				\
	{									\
		int r = nkgcov_register(KBUILD_MODNAME);			\
		if (r)								\
			return r;						\
		r = initfn();							\
		if (r)								\
			nkgcov_unregister();					\
		return r;							\
	}									\
	static inline initcall_t __maybe_unused __inittest(void)		\
	{ return initfn; }							\
	int init_module(void) __copy(nkgcov_init_wrap)				\
		__attribute__((alias("nkgcov_init_wrap")));			\
	___ADDRESSABLE(init_module, __initdata);

#undef module_exit
#define module_exit(exitfn)							\
	static void __exit nkgcov_exit_wrap(void)				\
	{									\
		exitfn();							\
		nkgcov_unregister();						\
	}									\
	static inline exitcall_t __maybe_unused __exittest(void)		\
	{ return exitfn; }							\
	void cleanup_module(void) __copy(nkgcov_exit_wrap)			\
		__attribute__((alias("nkgcov_exit_wrap")));			\
	___ADDRESSABLE(cleanup_module, __exitdata);
