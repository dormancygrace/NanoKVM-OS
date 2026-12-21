// SPDX-License-Identifier: GPL-3.0-or-later
// Screen Watch. The input and verdict match nanokvm-screen on the SG2002.
#include "axnpu.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>

enum { WIDTH = 224, HEIGHT = 128, CLASSES = 5 };
static const char *const names[CLASSES] = {"normal", "bsod", "console", "blank", "firmware"};

static long millis(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

int main(int argc, char **argv)
{
	static uint8_t planes[WIDTH * HEIGHT * 3];
	long start = millis();
	int w, h;
	if (argc != 2 || scanf("P %4d %4d", &w, &h) != 2 || getchar() != '\n' ||
	    w != WIDTH || h != HEIGHT || fread(planes, 1, sizeof(planes), stdin) != sizeof(planes))
		return 1;
	struct stat st;
	FILE *file = fopen(argv[1], "rb");
	if (!file || fstat(fileno(file), &st) || st.st_size <= 0)
		return 1;
	void *data = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fileno(file), 0);
	fclose(file);
	if (data == MAP_FAILED)
		return 1;
	char err[256] = {0};
	struct axnpu_model *model = axnpu_load(data, st.st_size, err, sizeof(err));
	if (!model) {
		fprintf(stderr, "screen model: %s\n", err);
		return 1;
	}
	struct axnpu_tensor *in = axnpu_input(model, 0), *out = axnpu_output(model, 0);
	if (axnpu_num_inputs(model) != 1 || axnpu_num_outputs(model) != 1 ||
	    in->dtype != AXNPU_FLOAT || in->ndims != 4 || in->dims[0] != 1 || in->dims[1] != 3 ||
	    in->dims[2] != HEIGHT || in->dims[3] != WIDTH || in->size != sizeof(planes) * sizeof(float) ||
	    out->dtype != AXNPU_FLOAT || out->size != CLASSES * sizeof(float))
		return 1;
	// Normalization is part of the graph. Capture already supplies planar BGR.
	float *input = in->data;
	for (size_t i = 0; i < sizeof(planes); i++)
		input[i] = planes[i];
	if (axnpu_run(model, 5000))
		return 1;
	const float *logits = out->data;
	float scores[CLASSES], sum = 0;
	int best = 0;
	for (int i = 0; i < CLASSES; i++) {
		if (!isfinite(logits[i]))
			return 1;
		if (logits[i] > logits[best])
			best = i;
	}
	for (int i = 0; i < CLASSES; i++)
		sum += scores[i] = expf(logits[i] - logits[best]);
	axnpu_free(model);
	munmap(data, st.st_size);
	printf("{\"class\":\"%s\",\"score\":%.4f,\"scores\":{", names[best], scores[best] / sum);
	for (int i = 0; i < CLASSES; i++)
		printf("%s\"%s\":%.4f", i ? "," : "", names[i], scores[i] / sum);
	printf("},\"ms\":%ld}\n", millis() - start);
	return 0;
}
