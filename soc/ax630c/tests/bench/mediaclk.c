// The clock muxes of the AX630C's media blocks: mediaclk [NAME 208|312|375|416|500|533]...
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
static const int vpu[] = { 208, 312, 375, 416, 500, 533 }, mm[] = { 24, 208, 312, 416, 500, 533 };
static const struct { const char *name; int mm, shift; } m[] = {
	{ "venc", 0, 6 }, { "vdec", 0, 3 }, { "jenc", 0, 0 }, { "vpp", 1, 27 }, { "tdp", 1, 24 }, { "mm_glb", 1, 21 }, { "ive", 1, 18 }, { "gdc", 1, 15 },
};
int main(int c, char **v)
{
	int fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	volatile uint32_t *r[2];
	r[0] = mmap(0, 4096, 3, MAP_SHARED, fd, 0x4030000);
	r[1] = mmap(0, 4096, 3, MAP_SHARED, fd, 0x4430000);
	if (r[0] == MAP_FAILED || r[1] == MAP_FAILED) { perror("/dev/mem"); return 1; }
	for (int a = 1; a + 1 < c; a += 2)
		for (int i = 0; i < 8; i++)
			for (int k = 0; k < 6; k++)
				if (!strcmp(v[a], m[i].name) && (m[i].mm ? mm : vpu)[k] == atoi(v[a + 1]))
					*r[m[i].mm] = (*r[m[i].mm] & ~(7u << m[i].shift)) | (uint32_t)k << m[i].shift;
	for (int i = 0; i < 8; i++) {
		unsigned k = *r[m[i].mm] >> m[i].shift & 7;
		printf("%s %d  ", m[i].name, k < 6 ? (m[i].mm ? mm : vpu)[k] : -1);
	}
	printf("\n");
	return 0;
}
