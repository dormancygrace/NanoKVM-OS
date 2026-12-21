// SPDX-License-Identifier: GPL-3.0-or-later
// Screen text helper. The server passes the three BGR planes over stdin.
#include "ocr-script.hpp"
extern "C" {
#include "ocr.h"
}
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

extern "C" {
int ocr_widths(struct ocr *, const void *, size_t, const void *, size_t, const uint16_t *, size_t);
float ocr_slope(const struct ocr *, int);
void ocr_retry(struct ocr *, const void *, size_t);
int ocr_reread(const struct ocr *);
}

static void quote(const char *s)
{
	putchar('"');
	for (; *s; s++) {
		unsigned char c = *s;
		if (c < 32)
			printf("\\u%04x", c);
		else {
			if (c == '"' || c == '\\')
				putchar('\\');
			putchar(c);
		}
	}
	putchar('"');
}

int main(int argc, char **argv)
{
	static struct ocr_line lines[512];
	void *data[7];
	size_t size[7];
	char err[256] = {0};
	int w, h;
	if ((argc != 5 && argc != 6 && argc != 8) || scanf("P %4d %4d", &w, &h) != 2 || getchar() != '\n' ||
	    w < 1 || h < 1 || w > 4096 || h > 4096 || w * h > 4096 * 2160)
		return 1;
	size_t bytes = (size_t)w * h * 3;
	auto *picture = static_cast<unsigned char *>(malloc(bytes));
	if (!picture || fread(picture, 1, bytes, stdin) != bytes)
		return 1;
	for (int i = 0; i < argc - 1; i++) {
		struct stat st;
		int fd = open(argv[i + 1], O_RDONLY);
		if (fd < 0 || fstat(fd, &st) || st.st_size <= 0)
			return 1;
		size[i] = st.st_size;
		data[i] = mmap(NULL, size[i], PROT_READ, MAP_PRIVATE, fd, 0);
		close(fd);
		if (data[i] == MAP_FAILED)
			return 1;
	}
	struct ocr *ocr = ocr_load(data[0], size[0], data[1], size[1], static_cast<const char *>(data[2]), size[2], err, sizeof(err));
	if (!ocr) {
		fprintf(stderr, "OCR load: %s\n", err);
		return 1;
	}
	if (argc >= 6 && ocr_widths(ocr, data[3], size[3], data[4], size[4],
	                            argc == 8 ? static_cast<const uint16_t *>(data[5]) : nullptr, argc == 8 ? size[5] : 0))
		return 1;
	if (argc == 5 || argc == 8)
		ocr_retry(ocr, data[argc - 2], size[argc - 2]);
	int n = ocr_read(ocr, picture, w, h, lines, 512);
	int reread = ocr_reread(ocr);

	if (n < 0) {
		fprintf(stderr, "OCR inference: %d\n", n);
		return 1;
	}
	int words = 0;
	for (int i = 0; i < n; i++) {
		const struct ocr_line *l = &lines[i];
		if (!l->text[0] || !isfinite(l->confidence) || l->confidence < 0.5f)
			continue;
		printf("{\"text\":");
		quote(ocr_script::one_script(l->text).c_str());
		printf(",\"score\":%.3f,\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"slope\":%.4f}\n",
		       l->confidence, l->x0, l->y0, l->x1 - l->x0 + 1, l->y1 - l->y0 + 1, ocr_slope(ocr, i));
		words++;
	}
	ocr_free(ocr);
	free(picture);
	for (int i = 0; i < argc - 1; i++)
		munmap(data[i], size[i]);
	printf("{\"done\":true,\"words\":%d,\"reread\":%d}\n", words, reread);
	return 0;
}
