// SPDX-License-Identifier: GPL-2.0-only
// Read the kernel ring without consuming the system logger's copy. The
// process owns the panel only between nkos-state and nkos-display.
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "oled_font.h"

enum { cols = 51, rows = 16, width = 172, height = 320 };
static struct line {
	unsigned char text[cols];
	uint16_t ink;
} lines[rows];

static void append(const char *s, uint16_t ink)
{
	while (*s) {
		memmove(lines, lines + 1, sizeof(lines) - sizeof(lines[0]));
		struct line *last = &lines[rows - 1];
		memset(last->text, ' ', cols);
		last->ink = ink;
		for (int i = 0; i < cols && *s; i++, s++)
			last->text[i] = *s >= ' ' && *s <= '~' ? *s : '?';
	}
}

static void draw(uint16_t *fb)
{
	// The panel's long axis runs from framebuffer row 319 down to 0.
	for (int r = 0; r < rows; r++) {
		for (int c = 0; c < cols; c++) {
			int ch = lines[r].text[c];
			if (!ch)
				continue;
			for (int dx = 0; dx < 6; dx++) {
				unsigned bits = oled_asc2_0806[ch - ' '][dx];
				int x = 7 + c * 6 + dx;
				uint16_t *p = fb + (height - 1 - x) * width + 7 + r * 10;
				for (int dy = 0; dy < 8; dy++)
					p[dy] = (bits >> dy) & 1 ? lines[r].ink : 0;
			}
		}
	}
}

static volatile sig_atomic_t stopping;

static void stop(int sig)
{
	(void)sig;
	stopping = 1;
}

int main(void)
{
	int log = open("/dev/kmsg", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	if (log < 0 || fd < 0 || ioctl(fd, FBIOGET_VSCREENINFO, &v) ||
	    ioctl(fd, FBIOGET_FSCREENINFO, &f) || v.xres != width || v.yres != height ||
	    v.bits_per_pixel != 16 || f.line_length != width * 2 ||
	    f.smem_len < width * height * 2)
		return 1;
	uint16_t *fb = mmap(NULL, width * height * 2, PROT_WRITE | PROT_READ, MAP_SHARED, fd, 0);
	if (fb == MAP_FAILED)
		return 1;

	struct pollfd p = { .fd = log, .events = POLLIN };
	struct timespec start, now;
	clock_gettime(CLOCK_MONOTONIC, &start);
	signal(SIGTERM, stop);
	unsigned int frames = 0;
	while (!stopping) {
		clock_gettime(CLOCK_MONOTONIC, &now);
		if (now.tv_sec - start.tv_sec >= 60)
			break;
		if (poll(&p, 1, 125) < 0) {
			if (errno == EINTR)
				continue;
			return 1;
		}
		int changed = 0;
		for (int i = 0; i < 1024; i++) {
			char buf[8192];
			ssize_t n = read(log, buf, sizeof(buf) - 1);
			if (n < 0 && errno == EPIPE)
				continue; // overwritten while reading
			if (n < 0 && errno == EAGAIN)
				break;
			if (n <= 0)
				return 1;
			buf[n] = 0;
			char *s = strchr(buf, ';');
			unsigned long level = strtoul(buf, NULL, 10);
			if (!s || level > 6)
				continue; // kernel only, through KERN_INFO
			s++;
			s[strcspn(s, "\n")] = 0;
			append(s, level <= 3 ? 0xfa49 : level == 4 ? 0xfe83 : 0x9f37);
			changed = 1;
		}
		if (changed) {
			draw(fb);
			if (fsync(fd))
				return 1;
			frames++;
			usleep(125000);
		}
	}
	if (frames)
		printf("LCD boot log: %u frames\n", frames);
	return 0;
}
