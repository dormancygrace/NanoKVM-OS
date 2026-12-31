// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The capture lock protects the shared DMA buffers. A returned fd remains
 * ours and its contents are valid until the next call. */
struct overlay {
	int x, y, width, height;
	unsigned generation;
	void (*draw)(uint32_t *pixels, int stride, int x, int y, int height);
};

bool image_supported(int sw, int sh, int w, int h, bool compose);
int image_transform(int source, int sw, int sh, int w, int h, const struct overlay *osd, uint8_t *bgr);
/* Copies the NV12 picture of the last image_transform() to dst in JFIF's colours. */
int image_to_jpeg(int fd, int w, int h, uint8_t *dst);
void image_release(void);
