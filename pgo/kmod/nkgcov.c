// SPDX-License-Identifier: GPL-2.0-only
/*
 * nkgcov: GCC's edge counters of one kernel module (built with -fprofile-arcs -fprofile-info-section), without
 * CONFIG_GCOV_KERNEL: the module's objects put a pointer to their gcov_info in .gcov_info, between nkgcov_begin
 * (first object) and nkgcov_end (last object). /proc/nkgcov-MODULE/NAME.gcda reads one object's counters as a
 * .gcda file (the layout of GCC 16's libgcov: header, object summary, functions with their arc counters);
 * writing anything to /proc/nkgcov-MODULE/reset zeroes them. The layout follows kernel/gcov/gcc_4_7.c.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/string.h>
#include "nkgcov.h"

#if __GNUC__ < 15
#error "nkgcov: the gcov_info layout of GCC 15 and later (10 counter kinds)"
#endif
#define GCOV_COUNTERS 10
#define GCOV_DATA_MAGIC 0x67636461u
#define GCOV_TAG_FUNCTION 0x01000000u
#define GCOV_TAG_FUNCTION_LENGTH 12u
#define GCOV_TAG_COUNTER_BASE 0x01a10000u
#define GCOV_TAG_OBJECT_SUMMARY 0xa1000000u
#define GCOV_TAG_OBJECT_SUMMARY_LENGTH 8u

typedef s64 gcov_type;

struct gcov_ctr_info {
	unsigned int num;
	gcov_type *values;
};

struct gcov_fn_info {
	const struct gcov_info *key;
	unsigned int ident;
	unsigned int lineno_checksum;
	unsigned int cfg_checksum;
	struct gcov_ctr_info ctrs[];
};

struct gcov_info {
	unsigned int version;
	struct gcov_info *next;
	unsigned int stamp;
	unsigned int checksum;
	const char *filename;
	void (*merge[GCOV_COUNTERS])(gcov_type *, unsigned int);
	unsigned int n_functions;
	struct gcov_fn_info **functions;
};

/* The merge function the counters name (only libgcov's dump calls it). */
void __gcov_merge_add(gcov_type *counters, unsigned int n);
void __gcov_merge_add(gcov_type *counters, unsigned int n)
{
}

extern const void *const nkgcov_begin[1];
extern const void *const nkgcov_end[1];

static struct proc_dir_entry *dir;

#define each_info(p) \
	for (p = (const struct gcov_info *const *)nkgcov_begin; (const void *)p <= (const void *)nkgcov_end; p++) \
		if (*p)

static void put32(struct seq_file *m, u32 v)
{
	seq_write(m, &v, 4);
}

static void put64(struct seq_file *m, u64 v)
{
	put32(m, (u32)v);
	put32(m, (u32)(v >> 32));
}

static u64 run_max;

/* One object as a .gcda file. */
static void gcda(struct seq_file *m, const struct gcov_info *gi)
{
	unsigned int f, t, i;

	put32(m, GCOV_DATA_MAGIC);
	put32(m, gi->version);
	put32(m, gi->stamp);
	put32(m, gi->checksum);
	put32(m, GCOV_TAG_OBJECT_SUMMARY);
	put32(m, GCOV_TAG_OBJECT_SUMMARY_LENGTH);
	put32(m, 1);
	put32(m, (u32)min_t(u64, run_max, U32_MAX));
	for (f = 0; f < gi->n_functions; f++) {
		const struct gcov_fn_info *fn = gi->functions[f];
		const struct gcov_ctr_info *ci;

		put32(m, GCOV_TAG_FUNCTION);
		if (!fn || fn->key != gi) {
			put32(m, 0);
			continue;
		}
		put32(m, GCOV_TAG_FUNCTION_LENGTH);
		put32(m, fn->ident);
		put32(m, fn->lineno_checksum);
		put32(m, fn->cfg_checksum);
		ci = fn->ctrs;
		for (t = 0; t < GCOV_COUNTERS; t++) {
			if (!gi->merge[t])
				continue;
			put32(m, GCOV_TAG_COUNTER_BASE + (t << 17));
			put32(m, ci->num * 8);
			for (i = 0; i < ci->num; i++)
				put64(m, READ_ONCE(ci->values[i]));
			ci++;
		}
	}
}

/* The largest arc counter of the module: libgcov's run_max, the object summary's sum_max. */
static void find_run_max(void)
{
	const struct gcov_info *const *p;
	unsigned int f, i;

	run_max = 0;
	each_info(p) {
		const struct gcov_info *gi = *p;

		if (!gi->merge[0])
			continue;
		for (f = 0; f < gi->n_functions; f++) {
			const struct gcov_fn_info *fn = gi->functions[f];

			if (!fn || fn->key != gi)
				continue;
			for (i = 0; i < fn->ctrs[0].num; i++)
				run_max = max_t(u64, run_max, fn->ctrs[0].values[i]);
		}
	}
}

static int gcda_show(struct seq_file *m, void *v)
{
	find_run_max();
	gcda(m, m->private);
	return 0;
}

static int gcda_open(struct inode *inode, struct file *file)
{
	return single_open(file, gcda_show, pde_data(inode));
}

static const struct proc_ops gcda_ops = {
	.proc_open = gcda_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

static ssize_t reset_write(struct file *file, const char __user *ubuf, size_t len, loff_t *ppos)
{
	const struct gcov_info *const *p;
	unsigned int f, t, i;

	each_info(p) {
		const struct gcov_info *gi = *p;

		for (f = 0; f < gi->n_functions; f++) {
			const struct gcov_fn_info *fn = gi->functions[f];
			const struct gcov_ctr_info *ci;

			if (!fn || fn->key != gi)
				continue;
			ci = fn->ctrs;
			for (t = 0; t < GCOV_COUNTERS; t++) {
				if (!gi->merge[t])
					continue;
				for (i = 0; i < ci->num; i++)
					WRITE_ONCE(ci->values[i], 0);
				ci++;
			}
		}
	}
	return len;
}

static const struct proc_ops reset_ops = {
	.proc_write = reset_write,
};

int nkgcov_register(const char *name)
{
	const struct gcov_info *const *p;
	char path[64];

	snprintf(path, sizeof(path), "nkgcov-%s", name);
	dir = proc_mkdir(path, NULL);
	if (!dir)
		return -ENOMEM;
	each_info(p) {
		const char *base = strrchr((*p)->filename, '/');

		proc_create_data(base ? base + 1 : (*p)->filename, 0400, dir, &gcda_ops, (void *)*p);
	}
	proc_create("reset", 0200, dir, &reset_ops);
	return 0;
}

void nkgcov_unregister(void)
{
	proc_remove(dir);
	dir = NULL;
}
