// SPDX-License-Identifier: GPL-3.0-only
/* The caller serializes both sessions with the VIN capture lock. */
#pragma once
#include "kvm_vision.h"
#include <stdbool.h>

struct encoder;
enum encoder_path { INPUT_RENDER, INPUT_VIN, INPUT_VPP };
struct encoder *encoder_open(unsigned codec, unsigned width, unsigned height,
			     unsigned profile, unsigned fps, unsigned bitrate, enum encoder_path path);
int encoder_scale(struct encoder *enc, int source, unsigned width, unsigned height);
uint8_t *encoder_input(struct encoder *enc);
void encoder_close(struct encoder *enc);
int encoder_frame(struct encoder *enc, int dmafd, unsigned quality, bool key,
		  kvmv_video_sink sink, uintptr_t context);
