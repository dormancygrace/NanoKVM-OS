// Cycles of the loops in neon-cost.S, against a loop of dependent adds; pinned to one CPU at a fixed frequency.
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "neon-cost.h"
static _Alignas(4096) unsigned char buf[8192];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e9 + t.tv_nsec; }
static double run(int i, long n)
{
	double best = 1e18;
	for (int k = 0; k < 7; k++) {
		*(void **)(buf + 4096) = buf + 4096;
		double t = now();
		loops[i].run(n, buf, buf + 4096, 3, 0, buf + 24, buf + 56);
		asm volatile("" ::: "v8", "v9", "v10", "v11", "v12", "v13", "v14", "v15", "cc", "memory");	// the loops use them
		t = now() - t;
		if (t < best) best = t;
	}
	return best;
}
int main(void)
{
	cpu_set_t s;
	CPU_ZERO(&s); CPU_SET(1, &s); sched_setaffinity(0, sizeof(s), &s);
	run(0, 200000);
	double unit = run(0, 4000) / 4000 / 64.0;	// one cycle, in ns
	printf("cycle %.4f ns\n", unit);
	for (unsigned i = 0; i < sizeof(loops) / sizeof(*loops); i++) {
		memset(buf, 0, sizeof(buf));
		double c = (run(i, 1000) / 1000 / unit - 1) / loops[i].count;	// less the loop's own subs and branch
		printf("%-6s %6.2f  %s\n", loops[i].kind, c, loops[i].name);
	}
	printf("cycle %.4f ns\n", run(0, 4000) / 4000 / 64.0);
	return 0;
}
