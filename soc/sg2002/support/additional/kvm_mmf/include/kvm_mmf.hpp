#ifndef __KVM_MMF_HPP__
#define __KVM_MMF_HPP__

#include "stdint.h"

typedef struct {
    uint8_t *data[8];
    int data_size[8];
    int count;
} mmf_stream_t;

typedef struct {
    uint8_t type;           // 0, jpg; 1, h265; 2, h264
    int w;
	int h;
	int fmt;
	uint8_t jpg_quality;	// jpeg
	int intput_fps;			// h264/h265
	int output_fps;			// h264/h265
	int bitrate;			// h264/h265
	uint8_t h264_profile;	// h264: 0 Main, 1 Constrained Baseline, 2 High
} mmf_venc_cfg_t;

// init sys
int mmf_init(void);
int mmf_try_deinit(bool force);

// manage vi channels(vi->vpssgroup->vpss->frame)
int mmf_get_vi_unused_channel(void);
int mmf_vi_init(void);
int mmf_del_vi_channel(int ch);
int mmf_reset_vi_channel(int ch, int width, int height, int format);
bool mmf_vi_chn_is_open(int ch);
void mmf_set_vi_hmirror(int ch, bool en);
void mmf_set_vi_vflip(int ch, bool en);

// CPU view of the actual NV21 plane layout; data remains a VI lease.
typedef struct {
    uint8_t *data;
    uint32_t length;
    uint32_t width, height;
    uint32_t y_stride, vu_stride, vu_offset;
} mmf_nv21_view_t;
int mmf_vi_frame_pop_nv21(int ch, mmf_nv21_view_t *view);

// Lease a VI frame without mapping it into CPU address space. The frame can be
// submitted to an H.264 encoder with mmf_venc_push_vi().
int mmf_vi_frame_pop_native(int ch, int *len, int *width, int *height, int *format);
// As mmf_vi_frame_pop_native(), but waits at most timeout_ms for a frame.
int mmf_vi_frame_try_pop_native(int ch, int timeout_ms, int *len, int *width, int *height, int *format);
// For a JPEG reader: in 4:2:0 capture with H.264 straight from capture, its
// own lease of the VI frame (released by mmf_vi_frame_release); otherwise as
// mmf_vi_frame_pop_native().
int mmf_vi_frame_pop_jpeg(int ch, int *len, int *width, int *height, int *format);
// Held by a JPEG reader that encodes outside the capture lock, from the
// JPEG submit to the release of its input frame; teardowns of the JPEG
// encoder and of VI outputs wait for it. Recursive.
// MJPEG's own output, read outside the capture lock under mmf_jpg_hold: its
// frame only, without the direct-path recheck of the other pops.
int mmf_vi_frame_pop_own(int ch, int *len, int *width, int *height, int *format);
// Whether a popped frame is still leased (an output torn down meanwhile
// released it).
// Same thread as pop_own: true only while that exact frame lease survives.
int mmf_vi_frame_leased(int ch);
// Microseconds since the leased frame was captured (its capture timestamp),
// or -1 when that is unknown.
int mmf_vi_frame_age_us(int ch);
void mmf_jpg_hold(void);
void mmf_jpg_unhold(void);
void mmf_vi_frame_free(int ch);
// Release the current VI frame immediately. mmf_vi_frame_free() defers
// release so the frame can be sent directly to VENC without a second copy.
void mmf_vi_frame_release(int ch);

// venc
#ifdef __cplusplus
extern "C" {
#endif
// Explicit VB count/depth for independently consumed VPSS outputs.
// mmf_vi_drop_pending returns 0 when the output holds no queued frame or one
// was dropped, and MMF_VI_OUTPUT_LEASED (nothing dropped) while a frame of the
// output is leased to an encoder, e.g. the next video frame that was
// pre-submitted between two reads. Any other value is an error.
#define MMF_VI_OUTPUT_LEASED 1
int mmf_vi_drop_pending(int ch);
// Disables an output and reclaims its private pool after leases end;
// enabling restores a reclaimed pool before restarting the VPSS channel.
int mmf_vi_chn_set_enabled(int ch, int enable);
// Read under the capture lock; true while a disabled output still owns a pool.
int mmf_vi_has_pending_pool(void);
int mmf_add_vi_channel_configured(int ch, int width, int height, int format, int buffers, int queue_depth);
int mmf_add_jpeg_channel_configured(int ch, int width, int height, int format, int buffers, int queue_depth);
#ifdef __cplusplus
}
#endif
int mmf_enc_jpg_deinit(int ch);
int mmf_enc_jpg_push_with_quality(int ch, uint8_t *data, int w, int h, int format, int quality);
int mmf_enc_jpg_push_vi_with_quality(int ch, int vi_ch, int quality);
int mmf_enc_jpg_pop(int ch, uint8_t **data, int *size);
int mmf_enc_jpg_free(int ch);
// JPEG of a region of VI frame vi_ch on region channel ch (2 or 3): no copy,
// the region points into the frame. x and w multiples of 16, y and h even.
// *recreated is 1 when the channel was created for a new region size.
// Release with mmf_enc_jpg_region_free before the next region on ch.
int mmf_enc_jpg_region(int ch, int vi_ch, int x, int y, int w, int h, int quality,
                       uint8_t **data, int *size, int *recreated);
int mmf_enc_jpg_region_free(int ch);
int mmf_enc_jpg_region_close(void);
// Whether the frame leased on vi_ch suits the change map and region JPEGs:
// planar NV21/NV16, a width multiple of 16, 128..1920 on each side.
bool mmf_tile_frame_supported(int vi_ch);
// Change map of VI frame vi_ch against the kept previous frame (IVE, 16x16
// blocks, one byte per block, 1 = changed; cols x rows, the last row covers
// the bottom rows that do not fill a block). 0 with a map, 1 without a kept
// frame (none yet, or after a reset), -1 for a frame layout it does not
// handle (the kept frame is forgotten).
int mmf_tile_map(int vi_ch, uint8_t *map, int map_size, int *cols, int *rows, int *changed);
// Copy a region of VI frame vi_ch (x, w multiples of 16) into the kept
// frame: the regions that were sent, or the whole frame, which starts one.
int mmf_tile_map_keep(int vi_ch, int x, int y, int w, int h);
void mmf_tile_map_reset(void);
int mmf_tile_map_close(void);
// v3 adds the H.264 profile to mmf_venc_cfg_t; old libraries must not bind.
extern "C" int mmf_add_venc_channel_v3(int ch, mmf_venc_cfg_t *cfg);
int mmf_del_venc_channel(int ch);
int mmf_venc_push(int ch, uint8_t *data, int w, int h, int format);
int mmf_venc_push_vi(int ch, int vi_ch);
// The CBR target of a running H.264/H.265 channel in kbit/s, from its next frame, without recreating the channel
// (no IDR). 0, or the CVI error.
int mmf_venc_set_bitrate(int ch, int kbps);
// Capture owner must serialize calls; busy encoder storage is retained.
int mmf_trim_idle_copy_buffers(void);
int mmf_venc_pop(int ch, mmf_stream_t *stream);
int mmf_venc_free(int ch);
// Input rate measured by VI, in frames per second; 0 when unknown.
int mmf_vi_input_fps(void);
// Let VPSS process dst_fps of every src_fps input frames and drop the rest
// before any scaling. dst_fps <= 0, or within 5% (at least 2 fps) of
// src_fps, processes every frame.
int mmf_vpss_set_rate(int src_fps, int dst_fps);
// Where the H.264/H.265 encoder takes its frames, for the status page:
// 0 no video encoder, 1 straight from capture (VI-direct); through VPSS
// because 2 the setting is off, 3 the stream rate is below the input rate,
// 4 the stream size differs from the input, 5 a JPEG reader shares the
// output, 6 the drivers lack the direct path, 7 changing (or other), 8 a
// watermark is set (mmf_watermark_set). The
// first that applies is given: a scaled stream reports 4 even when its rate
// is lower as well.
enum {
	MMF_VIDEO_PATH_NONE, MMF_VIDEO_PATH_DIRECT, MMF_VIDEO_PATH_SETTING, MMF_VIDEO_PATH_RATE,
	MMF_VIDEO_PATH_SIZE, MMF_VIDEO_PATH_SHARED, MMF_VIDEO_PATH_UNSUPPORTED, MMF_VIDEO_PATH_OTHER,
	MMF_VIDEO_PATH_WATERMARK,
};
int mmf_video_path(void);
/* The capture's watermark, drawn by the VPSS into every output of the HDMI
 * capture (the camera chain has its own, mmf_camera_watermark_set): count blocks (at most
 * MMF_WATERMARK_BLOCKS), their ARGB8888 pixels one after another in argb and
 * four ints each in geometry: width and height for a picture ref_width wide
 * (scaled to each output), and the place as a fraction in thousandths of the
 * free room inside margin reference pixels (0 left or top, 1000 right or
 * bottom). count 0 removes it. Returns the regions shown, or a negative errno
 * (-EIO: a block could not be put on an enabled output; it is tried again).
 * Needs cv181x_rgn; the caller serializes it with the capture lifecycle. */
#define MMF_WATERMARK_BLOCKS 8
int mmf_watermark_set(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin);
/* Watermark blocks missing on enabled outputs after the last attempt. */
int mmf_watermark_missing(void);
/* The camera chain's watermark, as mmf_watermark_set, on the chain's output
 * only: set by itself, it does not change the capture's path. Set while the
 * chain is open, the chain's stream is refused (-EPERM) until it is opened
 * again. Returns the regions shown on the open chain (0 while it is closed). */
int mmf_camera_watermark_set(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin);
/* Blocks of it missing on the open chain's output after the last attempt. */
int mmf_camera_watermark_missing(void);
// One screen picture (even dimensions, 32..1920 wide, 16..1920 high) as
// 8-bit B, G and R planes (width*height each), the TPU models' input layout,
// from VPSS channel 2. Wider than 1280 it is the input's own size, read in
// pieces (a watermarked one is at most 1280 wide). 0, -2 without a running
// capture, -3 when no picture came within timeout_ms, or -1.
int mmf_read_bgr_planar(int width, int height, uint8_t *out, size_t size, int timeout_ms, bool watermark);
// At most max_fps on one VPSS output (0: no own limit), such as MJPEG's own
// output next to a video stream; applied with the rate of the others.
int mmf_vpss_set_chn_max_rate(int ch, int max_fps);
int mmf_vi_chn_set_jfif(int ch, int jfif);
// VI writes NV21 for video or 4:2:0 JPEG, packed UYVY for 4:2:2 JPEG.
// A changed request takes effect when libkvm restarts the capture.
int mmf_vi_yuv420_active(void);
void mmf_vi_yuv420_request(int want);
void mmf_vi_yuv420_want_first(int want);
// Whether a VI output is read straight from capture (its VPSS channel off).
int mmf_vi_chn_direct(int ch);
int mmf_vi_yuv420_pending(void);
// VI channel whose frame VENC channel ch is encoding, or -1.
int mmf_venc_pending_vi(int ch);
int mmf_venc_request_idr(int ch);

/* The camera chain: JPEG pictures (baseline, 4:2:0, at most 2560x1440) of a
 * USB camera decoded by the JPEG unit, scaled to out_w x out_h and watermarked
 * (mmf_camera_watermark_set) by VPSS, encoded to H.264 CBR at
 * kbps and fps; one chain at a time. It holds the media system while open,
 * so the HDMI capture may start and stop meanwhile.
 * open: 0; -EINVAL for a picture or parameters the chain does not take,
 * -EBUSY when open, -EIO when a stage failed (also a watermark block that
 * could not be put on). Serialized by the caller with the capture lifecycle.
 * push/pop/request_idr run between open and close only, push on one thread
 * and pop/free on one other; the caller stops both before close.
 * push: 0; -EINVAL for a picture of another size or sampling, -EAGAIN when
 * the decoder's input is full after timeout_ms, -EIO.
 * pop: one access unit in stream until mmf_camera_free (pts_us of its
 * picture); -EAGAIN when none came within timeout_ms, -EPERM when the
 * watermark is not on it (a block is missing, or the watermark changed since
 * open: open the chain again), -EIO. */
int mmf_camera_open(const uint8_t *jpeg, uint32_t size, int out_w, int out_h, int kbps, int fps);
int mmf_camera_push(const uint8_t *jpeg, uint32_t size, uint64_t pts_us, int timeout_ms);
int mmf_camera_pop(mmf_stream_t *stream, uint64_t *pts_us, int timeout_ms);
void mmf_camera_free(void);
int mmf_camera_request_idr(void);
/* One JPEG of the chain's output (its size, watermarked as the H.264
 * stream) at quality 20..99, in stream until mmf_camera_jpeg_free; on
 * the pop thread, between pops. 0; -EAGAIN when no picture came within
 * timeout_ms, -EPERM when the watermark is not on it, -EBUSY, -EIO. */
int mmf_camera_jpeg(mmf_stream_t *stream, int quality, int timeout_ms);
void mmf_camera_jpeg_free(void);
int mmf_camera_close(void);

#endif // __KVM_MMF_HPP__
