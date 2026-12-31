// SPDX-License-Identifier: GPL-3.0-only
/* The caller serializes both sessions with the VIN capture lock. */
#pragma once
#include "kvm_vision.h"
#include <stdbool.h>

struct encoder;
enum encoder_path { INPUT_RENDER, INPUT_VIN, INPUT_NV12 };
struct encoder *encoder_open(unsigned codec, unsigned width, unsigned height,
			     unsigned profile, unsigned fps, unsigned bitrate, enum encoder_path path);
/* INPUT_RENDER: the buffer the next picture goes into. JPEG has two, so it can be filled while the other is encoded. */
uint8_t *encoder_input(struct encoder *enc);
void encoder_close(struct encoder *enc);
/* A picture: start, then finish, which waits for it and hands it to sink. The descriptor reads as ready once it is done. */
int encoder_start(struct encoder *enc, int dmafd, unsigned quality, bool key);
int encoder_descriptor(const struct encoder *enc);
int encoder_finish(struct encoder *enc, kvmv_video_sink sink, uintptr_t context);
