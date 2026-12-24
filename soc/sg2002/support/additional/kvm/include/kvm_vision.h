

#ifndef KVM_VISION_H_
#define KVM_VISION_H_


#ifdef __cplusplus
extern "C" {
#endif
#include <fcntl.h> /* low-level i/o */
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

#define IMG_MJPEG_INPUT_BLOCKED		-8
#define IMG_BUFFER_FULL			-3
#define IMG_VENC_ERROR			-2
#define IMG_NOT_EXIST			-1
#define IMG_MJPEG_TYPE			0
#define IMG_H264_TYPE_SPS		1
#define IMG_H264_TYPE_PPS		2
#define IMG_H264_TYPE_IF		3
#define IMG_H264_TYPE_PF		4
#define IMG_VIDEO_TYPE_KEY		IMG_H264_TYPE_IF
#define IMG_VIDEO_TYPE_DELTA		IMG_H264_TYPE_PF

#define NORMAL_RES                      0
#define NEW_RES                         1
#define UNSUPPORT_RES                   2
#define UNKNOWN_RES                     3
#define ERROR_RES                       4

// Synchronous borrowed-pack callback. The callback must copy before returning;
// neither side retains the other's memory. Nonzero callback result aborts the frame.
typedef int (*kvmv_video_sink)(uintptr_t context, const uint8_t *data,
    uint32_t size, uint32_t offset, uint32_t total);
/*
 * Capture one frame and pass it to sink, which may be called several times
 * for one frame (offset/total). Return values of both readers:
 *     -8: MJPEG refused: the HDMI input is larger than 2560 on its long side
 *         (3840x2160); no JPEG channel is created or submitted to
 *     -7: HDMI input resolution error
 *     -6: unsupported resolution, change it in the host settings
 *     -5: retrieving the image, please wait
 *     -4: changing the image resolution, please wait
 *     -3: the sink refused the frame
 *     -2: encoder error
 *     -1: no image was acquired
 *      0: MJPEG image
 *      3: H.264/H.265 key frame (parameter sets and random-access frame)
 *      4: H.264/H.265 delta frame
 *      5: image not changed
 *      6: tiled MJPEG message (kvmv_read_mjpeg_tiles_sink)
 *
 * Video: one CBR Annex-B H.264/H.265 access unit. codec: 1 H.264, 2 H.265;
 * h264_profile: 0 Main, 1 Constrained Baseline, 2 High (a change starts a new
 * stream with a key frame); bitrate: 500..20000 Kbit/s.
 */
// v3 adds the H.264 profile; a distinct symbol rejects the old calling convention.
int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile,
    uint16_t bitrate, uint8_t fps, kvmv_video_sink sink, uintptr_t context);
// What the picture of the last successful kvmv_read_video_sink_v3 took, in
// microseconds: from its capture to the encoder, and in the encoder until its
// stream was taken; -1 when unknown. For the thread that reads the video.
void kvmv_video_times(int32_t *capture_us, int32_t *encode_us);

#ifdef __cplusplus
void kvmv_init(uint8_t _debug_info_en = 0);
#else
void kvmv_init(uint8_t _debug_info_en);
#endif
// Runtime JPEG chroma intent (0 NV21/4:2:0, 1 NV16/4:2:2), serialized with capture.
int set_mjpeg_chroma(uint8_t enable_422);
#define MJPEG_CHROMA_ACTIVE_422 1
#define MJPEG_CHROMA_SHARED_VIDEO 2
#define MJPEG_CHROMA_FRAME_DETECT 4
// 8 is retired (was a diagnostic copy switch).
#define MJPEG_CHROMA_FALLBACK_ERROR 16
#define MJPEG_CHROMA_LIMIT_WIDTH 32
// An active video session selects 4:2:0 MJPEG sampling.
#define MJPEG_CHROMA_CAPTURE_420 64
uint8_t get_mjpeg_chroma_status(void);
// JPEG callback runs before ReleaseStream/VI release; it must copy synchronously.
int kvmv_read_mjpeg_sink(uint16_t width, uint16_t height, uint16_t quality,
    kvmv_video_sink sink, uintptr_t context);
// A full JPEG even when stream frame detection is suppressing unchanged frames.
int kvmv_read_screenshot_sink(uint16_t width, uint16_t height, uint16_t quality,
    kvmv_video_sink sink, uintptr_t context);
/*
 * Tiled MJPEG: the parts of the picture that changed since the previous read
 * of this reader (IVE change map), as one message to sink, result 6. A read
 * sends the whole picture instead when key is set, on its first read, after
 * a failure, or when more than max_tiles tiles changed. 5 when nothing
 * changed. 0 (a bare JPEG of the whole picture, no message) where there is
 * no change map: a copied frame, a layout the map does not handle (wider or
 * taller than 1920, a width not a multiple of 16) or no IVE driver that
 * waits long enough; the caller compares those with the last one. Message,
 * little-endian:
 *     u8 version (1), u8 flags (1: the whole picture), u16 count,
 *     u16 picture width, u16 picture height,
 *     count x {u16 x, u16 y, u16 w, u16 h, u32 bytes}, then the JPEGs in order.
 * Tiles are 128x128; the last column and row move inward and overlap.
 */
#define IMG_MJPEG_TILES			6
#define KVMV_TILE_SIZE			128
#define KVMV_TILE_FLAG_WHOLE		1
int kvmv_read_mjpeg_tiles_sink(uint16_t width, uint16_t height, uint16_t quality,
    uint8_t key, uint16_t max_tiles, kvmv_video_sink sink, uintptr_t context);
// Frees what tiled reads keep (the IVE map and its kept frame, the region
// JPEG channels) once nobody reads tiles; the next read sends a whole picture.
int kvmv_mjpeg_tiles_release(void);
void kvmv_request_keyframe(void);
void set_frame_detact(uint8_t _frame_detact);
void kvmv_deinit();
// Disable drains encoders and releases VI/VPSS/MMF; enable rebuilds capture.
// Incomplete driver cleanup is retried while disabled. Nonzero reports failure.
int kvmv_hdmi_control(uint8_t _en);
// Paired receiver-only maintenance with frame readers paused by the caller.
// Preserves capture intent and MMF lifetime; nonzero reports admission/restore failure.
int kvmv_edid_maintenance(uint8_t pause);
/* Stream rate the server will request; VPSS drops surplus input frames. */
int kvmv_set_capture_fps(uint8_t fps);
/* Capture mode of the first capture start (1: 4:2:0), which has no encoder
   to follow. Called by the server before kvmv_init. */
int kvmv_set_first_capture_yuv420(uint8_t want);
void kvmv_set_video_session_active(int active);
/* The watermark of every stream of the HDMI capture (mmf_watermark_set);
 * count 0 removes it. Returns the regions shown, or a negative errno. */
int kvmv_set_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin);
/* Watermark blocks missing on enabled outputs (mmf_watermark_missing). */
int kvmv_watermark_missing(void);
/* The same for the camera chain (kvmv_camera_*), which has a watermark of its
 * own (mmf_camera_watermark_set): set while the chain is open, its reads give
 * KVMV_CAMERA_NO_WATERMARK until it is opened again. */
int kvmv_set_camera_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin);
int kvmv_camera_watermark_missing(void);
uint8_t kvmv_hdmi_signal_active(void);
/* Without a signal: 1 if a source is connected to the HDMI input (also a
   switched-off one), 0 if not, -1 unknown (a signal, capture off, not read
   yet, or not an LT6911D on a Cube or Lite). */
int8_t kvmv_hdmi_source_connected(void);
/* Parks (1) or resumes (0) the VPSS outputs while nobody reads frames. A
   read resumes them by itself. */
int kvmv_set_capture_parked(uint8_t parked);
// Whether disabled VPSS outputs still own pools awaiting reclamation.
int kvmv_capture_reclaim_pending(void);

/* One picture at the even input size, up to 1920 wide, in the TPU models'
   planar 8-bit BGR layout. Widths above 1280 combine two successive frames.
   Returns 0 on success, -10 without an HDMI cable, -11 while a new
   input size is being detected and -3 when VPSS gave no picture in time
   (both worth another try); -12 when the input's resolution cannot be
   captured; -13 when the input is no longer width x height (read its size
   again); -14 when the input is larger than Full HD; other values < 0 on
   other failures. */
int kvmv_read_bgr_planar(uint16_t width, uint16_t height, uint8_t *out, uint32_t size);

/* The whole screen scaled down by VPSS to width x height (even, 32..1280
   wide, no larger than the input). Same layout and results for any input
   the capture runs. Here -13 means that the picture asked for is
   larger than the input, and -14 is not returned. It carries the watermark
   when one is set; -5 when that could not be put on. The picture comes from a
   VPSS channel of its own, set up for the call: the outputs the video and
   the JPEG stream read, and their encoders, are not touched. */
int kvmv_read_bgr_scaled(uint16_t width, uint16_t height, uint8_t *out, uint32_t size);

/* A USB camera's MJPEG pictures to H.264 through the hardware: decoded,
   scaled to width x height and watermarked (the watermark of
   kvmv_set_camera_watermark), encoded at kbps and fps. The first
   picture sets the input size; pictures must be baseline 4:2:0 JPEG at most
   2560x1440. open: 0, -EINVAL for a picture or parameters the chain does not
   take, -EBUSY, -EIO. push: 0, -EINVAL (another size or sampling), -EAGAIN
   (the decoder is full), -EIO. read passes one access unit to sink like the
   video readers: 3 key frame, 4 delta frame, -1 none within timeout_ms, -2
   encoder error, -3 the sink refused it, KVMV_CAMERA_NO_WATERMARK when the
   watermark is not on it (open the chain again). push and read run on two
   threads between open and close; stop them before close. */
#define KVMV_CAMERA_NO_WATERMARK -9
int kvmv_camera_open(const uint8_t *jpeg, uint32_t size, uint16_t width, uint16_t height,
    uint16_t kbps, uint8_t fps);
int kvmv_camera_push(const uint8_t *jpeg, uint32_t size, uint64_t pts_us);
int kvmv_camera_read(kvmv_video_sink sink, uintptr_t context, uint16_t timeout_ms, uint64_t *pts_us);
int kvmv_camera_idr(void);
/* One JPEG of the chain's picture, as the H.264 stream shows it (watermark
   included), at quality 20..99, passed to sink like a read: 0, -1 none within
   timeout_ms, -2 encoder error, -3 the sink refused it,
   KVMV_CAMERA_NO_WATERMARK. On the read thread, between reads. */
int kvmv_camera_snapshot(kvmv_video_sink sink, uintptr_t context, uint8_t quality, uint16_t timeout_ms);
int kvmv_camera_close(void);

#ifdef __cplusplus
}
#endif

#endif // KVM_VISION_H_
