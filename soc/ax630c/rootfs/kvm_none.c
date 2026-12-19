// SPDX-License-Identifier: GPL-3.0-only
/*
 * libkvm for a board without the capture chain: the NanoKVM Pro while its
 * HDMI receiver and media blocks have no driver. Every capture call reports
 * no picture, so the server runs and shows no signal.
 */
#include "kvm_vision.h"

#include <errno.h>
#include <time.h>

/* The readers are called in loops: do not let a loop spin. */
static int none(void)
{
	struct timespec ts = { 0, 100 * 1000 * 1000 };

	nanosleep(&ts, NULL);
	return IMG_NOT_EXIST;
}

int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile,
			    uint16_t bitrate, uint8_t fps, kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height; (void)codec; (void)h264_profile;
	(void)bitrate; (void)fps; (void)sink; (void)context;
	return none();
}

void kvmv_init(uint8_t debug) { (void)debug; }
int set_mjpeg_chroma(uint8_t enable_422) { (void)enable_422; return -1; }
uint8_t get_mjpeg_chroma_status(void) { return 0; }

int kvmv_read_mjpeg_sink(uint16_t width, uint16_t height, uint16_t quality,
			 kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height; (void)quality; (void)sink; (void)context;
	return none();
}

int kvmv_read_screenshot_sink(uint16_t width, uint16_t height, uint16_t quality,
			      kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height; (void)quality; (void)sink; (void)context;
	return none();
}

int kvmv_read_mjpeg_tiles_sink(uint16_t width, uint16_t height, uint16_t quality,
			       uint8_t key, uint16_t max_tiles, kvmv_video_sink sink, uintptr_t context)
{
	(void)width; (void)height; (void)quality; (void)key;
	(void)max_tiles; (void)sink; (void)context;
	return none();
}

int kvmv_mjpeg_tiles_release(void) { return 0; }
void kvmv_request_keyframe(void) {}
void set_frame_detact(uint8_t on) { (void)on; }
void kvmv_deinit(void) {}
int kvmv_hdmi_control(uint8_t en) { (void)en; return -1; }
int kvmv_edid_maintenance(uint8_t pause) { (void)pause; return -1; }
int kvmv_set_capture_fps(uint8_t fps) { (void)fps; return -1; }
int kvmv_set_first_capture_yuv420(uint8_t want) { (void)want; return -1; }
void kvmv_set_video_session_active(int active) { (void)active; }

int kvmv_set_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
	(void)argb; (void)geometry; (void)count; (void)ref_width; (void)margin;
	return -1;
}

int kvmv_watermark_missing(void) { return 0; }

int kvmv_set_camera_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width,
			      int margin)
{
	(void)argb; (void)geometry; (void)count; (void)ref_width; (void)margin;
	return -1;
}

int kvmv_camera_watermark_missing(void) { return 0; }
uint8_t kvmv_hdmi_signal_active(void) { return 0; }
int8_t kvmv_hdmi_source_connected(void) { return -1; }
int kvmv_set_capture_parked(uint8_t parked) { (void)parked; return 0; }
int kvmv_capture_reclaim_pending(void) { return 0; }

int kvmv_read_bgr_planar(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	(void)width; (void)height; (void)out; (void)size;
	return -10;
}

int kvmv_read_bgr_scaled(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
	(void)width; (void)height; (void)out; (void)size;
	return -10;
}

int kvmv_camera_open(const uint8_t *jpeg, uint32_t size, uint16_t width, uint16_t height,
		     uint16_t kbps, uint8_t fps)
{
	(void)jpeg; (void)size; (void)width; (void)height; (void)kbps; (void)fps;
	return -EIO;
}

int kvmv_camera_push(const uint8_t *jpeg, uint32_t size, uint64_t pts_us)
{
	(void)jpeg; (void)size; (void)pts_us;
	return -EIO;
}

int kvmv_camera_read(kvmv_video_sink sink, uintptr_t context, uint16_t timeout_ms, uint64_t *pts_us)
{
	(void)sink; (void)context; (void)timeout_ms; (void)pts_us;
	return -2;
}

int kvmv_camera_idr(void) { return -1; }

int kvmv_camera_snapshot(kvmv_video_sink sink, uintptr_t context, uint8_t quality, uint16_t timeout_ms)
{
	(void)sink; (void)context; (void)quality; (void)timeout_ms;
	return -2;
}

int kvmv_camera_close(void) { return 0; }
