#include "internal/capture_rate.hpp"
#include "nanokvm_vi_buffering.h"
#include <algorithm>
#include <atomic>
#include <initializer_list>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/time.h>
#include <sys/param.h>
#include "math.h"
#include <inttypes.h>
#include <pthread.h>
#include <mutex>
#include <vector>
#include <time.h>

#include <fcntl.h>		/* low-level i/o */
#include "cvi_buffer.h"
#include "cvi_ae_comm.h"
#include "cvi_awb_comm.h"
#include "cvi_comm_isp.h"
#include "cvi_comm_sns.h"
#include "cvi_ae.h"
#include "cvi_awb.h"
#include "cvi_isp.h"
#include "cvi_sns_ctrl.h"
#include "cvi_sys.h"
#include <linux/vpss_uapi.h>
#include "cvi_ive.h"
#include "cvi_region.h"
#include "cvi_vdec.h"
#include "sample_comm.h"
#include "kvm_mmf.hpp"
#include "internal/frame_buffer.hpp"
#include "internal/h264_crop.hpp"

#define MMF_VI_MAX_CHN            2       // Qualified VPSS outputs; VI still has one source.
#define MMF_VENC_MAX_CHN		4

#define MMF_VB_VI_ID			0

#if VPSS_MAX_PHY_CHN_NUM < MMF_VI_MAX_CHN
#error "VPSS_MAX_PHY_CHN_NUM < MMF_VI_MAX_CHN"
#endif

typedef struct {
	uint8_t type;	// 0, jpg; 1, h265; 2, h264
	uint8_t is_inited;
	uint8_t is_used;
	uint8_t is_running;
	VIDEO_FRAME_INFO_S *capture_frame;
	VENC_STREAM_S capture_stream;
	mmf_venc_cfg_t cfg;
	uint32_t coded_w, coded_h;	// what the encoder reads and codes (nanokvm::media::coded_size); cfg.w x cfg.h is shown
	uint32_t pool_id;
} venc_info_t;

typedef struct {
	int mmf_used_cnt;
	bool vi_is_inited;
	bool vi_chn_is_inited[MMF_VI_MAX_CHN];
	bool vi_chn_stopping[MMF_VI_MAX_CHN];
	bool vi_chn_disabled[MMF_VI_MAX_CHN];
	bool vi_source_bound;  // the one VI source is bound to VPSS group 0
	bool vpss_chn_enabled[MMF_VI_MAX_CHN]; // successful vendor enable/disable state
	int vi_chn_pool_id[MMF_VI_MAX_CHN];
	bool vi_pool_detached[MMF_VI_MAX_CHN], vi_pool_reclaimed[MMF_VI_MAX_CHN];
    int vi_buffers[MMF_VI_MAX_CHN], vi_queue_depth[MMF_VI_MAX_CHN];
	SIZE_S vi_size;
	VIDEO_FRAME_INFO_S vi_frame[MMF_VI_MAX_CHN];

	int enc_jpg_is_init;
	VENC_STREAM_S enc_jpeg_frame;
	int enc_jpg_frame_w;
	int enc_jpg_frame_h;
	int enc_jpg_frame_fmt;
	int enc_jpg_running;
	int enc_jpg_quality;
	VIDEO_FRAME_INFO_S *enc_jpg_frame;
	int enc_jpg_input_pool_id;
	// The JPEG channel whose CVI_VENC_DestroyChn failed, retried in teardown.
	bool enc_jpg_destroy_failed;
	int enc_jpg_destroy_ch;

	venc_info_t venc[MMF_VENC_MAX_CHN];

	bool vb_pool_used[VB_MAX_COMM_POOLS];  // created by _create_vb_pool
	uint32_t vb_pool_bytes[VB_MAX_COMM_POOLS];  // their block size
	uint32_t vi_block_bytes;  // block size of the VI's pool

	// Zero-copy state: VI frame leases and the VENC streams and inputs.
	bool vi_frame_valid[MMF_VI_MAX_CHN];
	bool vi_frame_mapped[MMF_VI_MAX_CHN];
	bool vi_frame_deferred[MMF_VI_MAX_CHN];
	bool venc_stream_acquired[MMF_VENC_MAX_CHN];
	int venc_input_vi_ch[MMF_VENC_MAX_CHN];
} priv_t;

typedef struct {
	bool vi_hmirror[MMF_VI_MAX_CHN];
	bool vi_vflip[MMF_VI_MAX_CHN];
} g_priv_t;

static priv_t priv;
static g_priv_t g_priv;
static VENC_PACK_S *venc_pack_storage[MMF_VENC_MAX_CHN];
static CVI_U32 venc_pack_capacity[MMF_VENC_MAX_CHN];
static nanokvm::media::BlockMappings capture_blocks;  // for the columns _mmf_venc_send_vi fills
static nanokvm::media::h264::Bytes venc_sps_pack[MMF_VENC_MAX_CHN];  // the pack with the rewritten SPS

/*
 * H.26x encoder tuning, fixed values.
 *
 * Every viewer asks for an IDR when it needs one (a new subscriber, WebRTC
 * PLI, Direct and RustDesk recovery), so periodic IDRs only cost bits and
 * delay: at 2560x1440 an IDR is a few hundred KB in one frame period. One
 * every idr_seconds is kept as a safety net; a requested IDR restarts the
 * count (the driver resets its GOP counter).
 *
 * QP floor 20: with a lower floor CBR keeps refining a static picture on
 * every frame (static 1440p desktop: 0.51 Mbit/s at 20, 0.77 at 14/12, 9.7 at
 * 2/0), and 20 looks no worse than 16/14 or 14/12.
 *
 * The GOP is NormalP, with no further encoder features. SmartP (GOP 30,
 * 60 fps) made a virtual I frame every 0.5 s, a ~250 KB background IDR every
 * 2.5 s at 1440p, and kept an extra reference frame in ION. VBR does not lower
 * the static bitrate; AVBR needs a VI motion level that frames sent with
 * SendFrame do not carry; super-frame re-encoding doubles the encode work; SAO
 * and the H.265 fast preset need a driver parameter, and 1440p60 leaves no
 * hardware headroom (about 15 of 16.7 ms per frame); the driver keeps intra
 * refresh off.
 */
struct venc_tuning_t {
	int idr_seconds = 10;
	int min_qp = 20;      // quality ceiling of P frames on static content
	int min_iqp = 20;
	int max_qp = 51;
	int max_iqp = 51;
	int max_iprop = 10;   // I-frame bits at most this many average frames
	int ip_qp_delta = 2;
	int row_qp_delta = -1; // -1: driver default
	int thrd_lv = -1;
	int buf_kb = 0;       // stream buffer; 0: sized from the picture (venc_stream_buffer)
	int jpeg_buf_kb = 0;  // JPEG bitstream buffer; 0: sized from the picture (jpeg_stream_buffer)
};

static const venc_tuning_t venc_tuning;
static constexpr uint64_t venc_pending_limit_ms = 3000;

/*
 * Video memory shortage. The pools are sized to the measured peak, so their
 * use is near 100 % in normal operation and says nothing about a fault. A
 * shortage shows as failed allocations instead: a VPSS pool that cannot be
 * created or an encoder without its buffers (CVI_ERR_VENC_NOBUF from
 * SendFrame, see soc/sg2002/modules/osdrv/0004). It is logged once; a gap of
 * 2 s without failures, or one encoded frame, ends it. The capture owner
 * serializes all callers.
 */
static uint64_t video_memory_short_last_ms; // 0: no shortage

static void note_video_memory(bool short_now)
{
	if (!short_now) {
		video_memory_short_last_ms = 0;
		return;
	}
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	const uint64_t now = (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
	if (!video_memory_short_last_ms || now - video_memory_short_last_ms > 2000) {
		fprintf(stderr, "[kvm_mmf] video memory exhausted: a buffer of the video pipeline cannot be allocated\n");
		fflush(stderr);
	}
	video_memory_short_last_ms = now;
}

static uint64_t venc_now_us(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

// Video can lease the native-size VI frame directly. JPEG needs the
// full-range BT.601 conversion and uses a separately owned VPSS output.
static bool vi_jpeg_output[MMF_VI_MAX_CHN];
static bool vi_direct[MMF_VI_MAX_CHN];        // channel acquires from the VI
static bool vi_frame_from_vi[MMF_VI_MAX_CHN]; // current lease is a VI frame
static int vi_direct_venc = -1;               // the encoder that set it

// The CSI bridge writes either packed UYVY or NV21 (osdrv patch 0013).
// A change to nk_yuv420 takes effect when VI starts. libkvm selects the
// format from the active readers before acquiring their next frame.
static const char vi_yuv420_param[] = "/sys/module/cv181x_vi/parameters/nk_yuv420";
static bool vi_yuv420_wanted;  // mode for the next capture start
static bool vi_yuv420_running; // mode of the running capture
static bool vi_yuv420_broken;  // the driver did not take the parameter: no restarts for it
static bool vi_yuv420_refused; // a VI frame had another layout: VPSS until the next start

/*
 * A JPEG reader's own lease of a 4:2:0 VI frame. On an output that H.264
 * reads straight from capture, the JPEG encoder takes the same NV21 frame the
 * VI wrote, in a lease of its own: it never waits for the frame the video
 * encoder holds, and the VPSS stays off. The lease lasts one JPEG encode
 * (pop, push, release in one kvmv_read_img call under vi_mutex).
 */
/*
 * MJPEG on its own output encodes outside the capture lock (kvm_vision
 * frame_to_jpeg) and holds this from the JPEG submit to the release of its
 * input frame. Every teardown of the JPEG encoder or of a VI output, which
 * runs under the capture lock, waits for it; the JPEG reader never takes the
 * capture lock while it holds this.
 */
static std::recursive_mutex jpg_hold_mutex;
#define MMF_JPG_TEARDOWN std::lock_guard<std::recursive_mutex> jpg_teardown_guard(jpg_hold_mutex)
void mmf_jpg_hold(void) { jpg_hold_mutex.lock(); }
void mmf_jpg_unhold(void) { jpg_hold_mutex.unlock(); }

static VIDEO_FRAME_INFO_S vi_jpeg_frame;
static int vi_jpeg_ch = -1; // the output whose JPEG lease is vi_jpeg_frame
// A channel number may be recycled during the JPEG hold -> vi_mutex handoff.
// Generations belong to their frame slots and never reset on capture restart.
static uint64_t vi_frame_generation[MMF_VI_MAX_CHN];
static thread_local uint64_t own_jpeg_generation;
static thread_local int own_jpeg_channel = -1;

// Whether a region JPEG channel (tiled MJPEG) still holds a frame of vi_ch
// after trying once more to destroy it.
static bool _mmf_jpg_region_holds(int vi_ch);

static int _mmf_release_jpeg_lease(void)
{
	if (vi_jpeg_ch < 0) return CVI_SUCCESS;
	if (_mmf_jpg_region_holds(vi_jpeg_ch)) return CVI_ERR_VENC_BUSY;
	const int released = CVI_VI_ReleaseChnFrame(0, 0, &vi_jpeg_frame);
	if (released != CVI_SUCCESS) return released;
	memset(&vi_jpeg_frame, 0, sizeof(vi_jpeg_frame));
	vi_jpeg_ch = -1;
	return CVI_SUCCESS;
}
// A lower rate for one output only (0: none), such as MJPEG's own output
// next to a video stream. It never counts as thinning the video stream.
static int vpss_chn_max_fps[MMF_VI_MAX_CHN];

/*
 * Watermark: up to MMF_WATERMARK_BLOCKS ARGB8888 pictures that the VPSS draws
 * into every enabled output (one RGN overlay region per block and output).
 * There are two of them: the capture's (wm_set[WM_CAPTURE], on every output
 * of the HDMI capture and its single pictures) and the camera chain's
 * (wm_set[WM_CAMERA], on the chain's output); each is set, on and off by
 * itself. The region engine works on VPSS outputs only, so while the capture's
 * watermark is set no output takes frames straight from capture
 * (_vi_direct_setting_on); the camera's does not change the capture's path. Each
 * block is given for a reference picture width and scaled to each output, so
 * it covers the same share of every stream. Its place is a fraction of the
 * free room inside the margin (0 left or top, 1000 right or bottom), which
 * keeps a layout on any aspect ratio. Regions of one layer must not overlap;
 * a block that overlaps one on layer 0 goes to layer 1.
 */
struct wm_block {
	std::vector<uint32_t> argb;
	int w, h, x_permille, y_permille;
};
/*
 * The camera chain (mmf_camera_*): VDEC JPEG -> VPSS group MMF_CAM_GRP on the
 * second VPSS device -> VENC MMF_CAM_VENC_CHN, bound in the driver. IDs clear
 * of the capture's (VPSS group 0, VENC 0..MMF_VENC_MAX_CHN-1). Its output
 * carries the camera's watermark in slot MMF_CAM_WM_SLOT of wm_out.
 */
#define MMF_CAM_GRP 8
#define MMF_CAM_VPSS_DEV 0
#define MMF_CAM_VDEC_CHN 0
#define MMF_CAM_VENC_CHN 8
#define MMF_CAM_JPG_CHN 9
#define MMF_CAM_WM_SLOT (MMF_VI_MAX_CHN + 1)
static bool cam_open;
static int cam_pch;  // VPSS output channel
// Blocks of the camera's set watermark all on the camera's output.
static std::atomic<bool> cam_wm_ok;
// The camera's watermark changed, or a block of it was missing, while the camera was
// open: its stream is refused until it is opened again (pictures without the
// regions may wait in the chain).
static std::atomic<bool> cam_wm_stale;

static std::mutex wm_lock;
enum { WM_CAPTURE, WM_CAMERA, WM_SETS };
static struct {
	std::atomic<bool> on;
	std::vector<wm_block> blocks;
	int ref_w, margin;
} wm_set[WM_SETS];
// The capture's and the camera's watermark is set.
static std::atomic<bool> &wm_on = wm_set[WM_CAPTURE].on, &cam_wm_on = wm_set[WM_CAMERA].on;
// Per output: its size when the blocks went on, which are on, and how many
// times the missing ones were tried for this size (a failed block is tried
// again on the next syncs, up to wm_attempts).
static struct {
	uint32_t chn_w, chn_h;
	bool attached[MMF_WATERMARK_BLOCKS];
	int attempts;
} wm_out[MMF_VI_MAX_CHN + 2]; // then the channel of single pictures and the camera
static const int wm_attempts = 3;
// Blocks missing on the capture's enabled outputs, and on the open camera
// chain's, after the last sync.
static std::atomic<int> wm_missing, cam_wm_missing;

// The watermark a slot of wm_out carries.
static int _wm_of(int slot)
{
	return slot == MMF_CAM_WM_SLOT ? WM_CAMERA : WM_CAPTURE;
}

static RGN_HANDLE _wm_handle(int ch, int block)
{
	return 16 + ch * MMF_WATERMARK_BLOCKS + block;
}

// The VPSS output of a slot of wm_out.
static MMF_CHN_S _wm_chn(int slot)
{
	if (slot == MMF_CAM_WM_SLOT) return { CVI_ID_VPSS, MMF_CAM_GRP, cam_pch };
	return { CVI_ID_VPSS, 0, slot };
}

// A block scaled to sw x sh: bilinear on premultiplied colour, so transparent
// pixels do not darken the edges.
static std::vector<uint32_t> _wm_scale(const wm_block &b, int sw, int sh)
{
	std::vector<uint32_t> out((size_t)sw * sh);
	for (int y = 0; y < sh; ++y) {
		const float fy = std::max(0.0f, (y + 0.5f) * b.h / sh - 0.5f);
		const int y0 = std::min((int)fy, b.h - 1), y1 = std::min(y0 + 1, b.h - 1);
		const float ty = fy - y0;
		for (int x = 0; x < sw; ++x) {
			const float fx = std::max(0.0f, (x + 0.5f) * b.w / sw - 0.5f);
			const int x0 = std::min((int)fx, b.w - 1), x1 = std::min(x0 + 1, b.w - 1);
			const float tx = fx - x0;
			const uint32_t p[4] = { b.argb[(size_t)y0 * b.w + x0], b.argb[(size_t)y0 * b.w + x1],
				b.argb[(size_t)y1 * b.w + x0], b.argb[(size_t)y1 * b.w + x1] };
			const float k[4] = { (1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty };
			float a = 0, r = 0, g = 0, bl = 0;
			for (int i = 0; i < 4; ++i) {
				const float pa = (p[i] >> 24) / 255.0f;
				a += k[i] * pa;
				r += k[i] * pa * (p[i] >> 16 & 0xff);
				g += k[i] * pa * (p[i] >> 8 & 0xff);
				bl += k[i] * pa * (p[i] & 0xff);
			}
			const uint32_t A = (uint32_t)(a * 255 + 0.5f);
			out[(size_t)y * sw + x] = a > 0 ? A << 24 | (uint32_t)(r / a + 0.5f) << 16
				| (uint32_t)(g / a + 0.5f) << 8 | (uint32_t)(bl / a + 0.5f) : 0;
		}
	}
	return out;
}

static void _wm_detach_locked(int ch)
{
	MMF_CHN_S chn = _wm_chn(ch);
	for (int i = 0; i < MMF_WATERMARK_BLOCKS; ++i) {
		if (!wm_out[ch].attached[i]) continue;
		CVI_RGN_DetachFromChn(_wm_handle(ch, i), &chn);
		CVI_RGN_Destroy(_wm_handle(ch, i));
		wm_out[ch].attached[i] = false;
	}
	wm_out[ch].attempts = 0;
}

// One block on an output of cw x ch_h, scaled and placed for that size.
static int _wm_attach_block_locked(int ch, int i, uint32_t cw, uint32_t ch_h)
{
	const auto &wm = wm_set[_wm_of(ch)];
	const wm_block &b = wm.blocks[i];
	const float s = (float)cw / wm.ref_w;
	const int sw = std::min<int>(cw, std::max(2, (int)(b.w * s + 0.5f))) & ~1;
	const int sh = std::min<int>(ch_h, std::max(2, (int)(b.h * s + 0.5f))) & ~1;
	const int m = (int)(wm.margin * s + 0.5f);
	const int room_x = std::max(0, (int)cw - sw - 2 * m), room_y = std::max(0, (int)ch_h - sh - 2 * m);
	int x = m + (int)((int64_t)room_x * b.x_permille / 1000);
	int y = m + (int)((int64_t)room_y * b.y_permille / 1000);
	x = std::max(0, std::min(x, (int)cw - sw)) & ~1;
	y = std::max(0, std::min(y, (int)ch_h - sh)) & ~1;
	RGN_ATTR_S region = {};
	region.enType = OVERLAY_RGN;
	region.unAttr.stOverlay.enPixelFormat = PIXEL_FORMAT_ARGB_8888;
	region.unAttr.stOverlay.stSize.u32Width = sw;
	region.unAttr.stOverlay.stSize.u32Height = sh;
	region.unAttr.stOverlay.u32CanvasNum = 1;
	region.unAttr.stOverlay.stCompressInfo.enOSDCompressMode = OSD_COMPRESS_MODE_NONE;
	const RGN_HANDLE handle = _wm_handle(ch, i);
	int result = CVI_RGN_Create(handle, &region);
	if (result != CVI_SUCCESS) return result;
	MMF_CHN_S chn = _wm_chn(ch);
	RGN_CHN_ATTR_S at = {};
	at.bShow = CVI_TRUE;
	at.enType = OVERLAY_RGN;
	at.unChnAttr.stOverlayChn.stPoint.s32X = x;
	at.unChnAttr.stOverlayChn.stPoint.s32Y = y;
	for (CVI_U32 layer = 0; layer < 2; ++layer) {
		at.unChnAttr.stOverlayChn.u32Layer = layer;
		result = CVI_RGN_AttachToChn(handle, &chn, &at);
		if (result == CVI_SUCCESS) break;
	}
	if (result == CVI_SUCCESS) {
		std::vector<uint32_t> pixels = _wm_scale(b, sw, sh);
		BITMAP_S bitmap = { PIXEL_FORMAT_ARGB_8888, (CVI_U32)sw, (CVI_U32)sh, pixels.data() };
		result = CVI_RGN_SetBitMap(handle, &bitmap);
		if (result != CVI_SUCCESS) CVI_RGN_DetachFromChn(handle, &chn);
	}
	if (result != CVI_SUCCESS) {
		CVI_RGN_Destroy(handle);
		return result;
	}
	wm_out[ch].attached[i] = true;
	return CVI_SUCCESS;
}

// Every output as its watermark and the outputs' state say: the blocks on
// each enabled output at its current size, nowhere else. Called with the
// capture lifecycle serialized (vi_mutex in libkvm). The regions shown on the
// outputs of one watermark (the capture's; the camera's when camera), or
// -EIO when a block is missing on an enabled one of them; a missing block is
// tried again on the next syncs (once a second), wm_attempts times.
static int _wm_sync(bool camera = false)
{
	std::lock_guard<std::mutex> guard(wm_lock);
	int shown = 0, missing = 0, cam_shown = 0, cam_missing = 0;
	for (int ch = 0; ch <= MMF_CAM_WM_SLOT; ++ch) {
		if (ch == MMF_VI_MAX_CHN) continue;  // single pictures: _wm_attach_picture
		const bool is_cam = ch == MMF_CAM_WM_SLOT;
		const auto &wm = wm_set[_wm_of(ch)];
		const int count = (int)wm.blocks.size();
		VPSS_CHN_ATTR_S attr;
		const bool enabled = wm.on && (is_cam ? cam_open : priv.vpss_chn_enabled[ch]);
		const bool want = enabled
			&& CVI_VPSS_GetChnAttr(is_cam ? MMF_CAM_GRP : 0, is_cam ? cam_pch : ch, &attr) == CVI_SUCCESS;
		// The camera's output is on but its size cannot be read: its blocks
		// cannot be checked, so all of them count as missing. Those on it stay.
		if (is_cam && enabled && !want) {
			cam_missing += count;
			continue;
		}
		if (wm_out[ch].attempts && (!want || wm_out[ch].chn_w != attr.u32Width || wm_out[ch].chn_h != attr.u32Height))
			_wm_detach_locked(ch);
		if (!want) continue;
		int absent = 0;
		for (int i = 0; i < count; ++i) absent += !wm_out[ch].attached[i];
		if (absent && wm_out[ch].attempts < wm_attempts) {
			++wm_out[ch].attempts;
			wm_out[ch].chn_w = attr.u32Width;
			wm_out[ch].chn_h = attr.u32Height;
			for (int i = 0; i < count; ++i) {
				if (wm_out[ch].attached[i]) continue;
				const int result = _wm_attach_block_locked(ch, i, attr.u32Width, attr.u32Height);
				if (result != CVI_SUCCESS) {
					fprintf(stderr, "[kvm_mmf] watermark block %d on output %d failed (try %d): %#x\n",
						i, ch, wm_out[ch].attempts, result);
					fflush(stderr);
				}
			}
		}
		for (int i = 0; i < count; ++i) {
			(is_cam ? cam_shown : shown) += wm_out[ch].attached[i];
			(is_cam ? cam_missing : missing) += !wm_out[ch].attached[i];
		}
	}
	wm_missing = missing;
	cam_wm_missing = cam_missing;
	cam_wm_ok = !cam_missing;
	// Pictures the open chain made while a block was missing are in its
	// stages unmarked: they go with the chain (mmf_camera_pop refuses them).
	if (cam_missing && cam_open) cam_wm_stale = true;
	if (camera) return cam_missing ? -EIO : cam_shown;
	return missing ? -EIO : shown;
}

// The capture's blocks on the channel of a single picture of width x height,
// for the one picture: false when one of them could not be put on. Without a
// watermark there is nothing to put on.
static bool _wm_attach_picture(int ch, int width, int height)
{
	std::lock_guard<std::mutex> guard(wm_lock);
	if (!wm_on) return true;
	for (int i = 0; i < (int)wm_set[WM_CAPTURE].blocks.size(); ++i) {
		const int result = _wm_attach_block_locked(ch, i, width, height);
		if (result == CVI_SUCCESS) continue;
		printf("[mmf] watermark block %d on a picture: %#x\n", i, result);
		_wm_detach_locked(ch);
		return false;
	}
	return true;
}

int mmf_watermark_missing(void)
{
	return wm_missing;
}

int mmf_camera_watermark_missing(void)
{
	return cam_wm_missing;
}

static void _wm_detach(int ch)
{
	std::lock_guard<std::mutex> guard(wm_lock);
	_wm_detach_locked(ch);
}

// Sets watermark which (WM_CAPTURE, WM_CAMERA) and takes its blocks off its
// outputs: the next sync puts the new ones on.
static int _wm_set(int which, const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
	std::lock_guard<std::mutex> guard(wm_lock);
	auto &wm = wm_set[which];
	if (!argb || count <= 0) {
		wm.on = false;
		wm.blocks.clear();
	} else {
		if (count > MMF_WATERMARK_BLOCKS || ref_width < 2 || margin < 0) return -EINVAL;
		std::vector<wm_block> blocks;
		for (int i = 0; i < count; ++i) {
			const int *g = geometry + 4 * i;
			if (g[0] < 2 || g[1] < 2 || g[0] > ref_width || g[2] < 0 || g[2] > 1000 || g[3] < 0 || g[3] > 1000)
				return -EINVAL;
			blocks.push_back({ std::vector<uint32_t>(argb, argb + (size_t)g[0] * g[1]), g[0], g[1], g[2], g[3] });
			argb += (size_t)g[0] * g[1];
		}
		wm.blocks = std::move(blocks);
		wm.ref_w = ref_width;
		wm.margin = margin;
		wm.on = true;
	}
	// New blocks go to every output again.
	if (which == WM_CAPTURE) {
		for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) _wm_detach_locked(ch);
	} else if (cam_open) {
		cam_wm_stale = true;
		_wm_detach_locked(MMF_CAM_WM_SLOT);
	}
	return 0;
}

int mmf_watermark_set(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
	const int result = _wm_set(WM_CAPTURE, argb, geometry, count, ref_width, margin);
	return result < 0 ? result : _wm_sync();
}

int mmf_camera_watermark_set(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
	const int result = _wm_set(WM_CAMERA, argb, geometry, count, ref_width, margin);
	return result < 0 ? result : _wm_sync(true);
}

// The setting: absent or anything but "0" is on. A watermark needs the VPSS.
static bool _vi_direct_setting_on(void)
{
	if (wm_on) return false;
	FILE *setting = fopen("/etc/nkos/hevc_vi_direct", "r");
	if (!setting) return true;
	const bool off = fgetc(setting) == '0';
	fclose(setting);
	return !off;
}

static bool _mmf_vi_yuv420_supported(void)
{
	FILE *f = fopen(vi_yuv420_param, "r");
	if (!f) return false;
	fclose(f);
	return true;
}

// Both video encoders accept NV21. Only HEVC accepts the packed VI layout.
static bool _mmf_vi_direct_codec(int type)
{
    return type == 1 || (type == 2 && vi_yuv420_running);
}

static bool _vi_direct_supported(void)
{
	if (!_vi_direct_setting_on()) return false;
	if (vi_yuv420_running) return !vi_yuv420_refused;
	FILE *f = fopen("/sys/module/cvi_vc_driver/parameters/nk_packed_src", "r");
	if (!f) return false;
	int value = 0;
	const bool ok = fscanf(f, "%d", &value) == 1 && value == 1;
	fclose(f);
	return ok;
}

void mmf_vi_yuv420_request(int want)
{
	vi_yuv420_wanted = want != 0;
}

// Keep the existing entry point for older native clients.
void mmf_vi_yuv420_want_first(int want) { mmf_vi_yuv420_request(want); }

// At every capture start, before the VI starts streaming: write the wanted
// mode to the driver and read back what the VI will do.
static void _mmf_vi_yuv420_start(SIZE_S size)
{
	vi_yuv420_running = false;
	vi_yuv420_refused = false;
	if (!_mmf_vi_yuv420_supported()) {
		vi_yuv420_broken = true;
		return;
	}
	const bool on = vi_yuv420_wanted && !vi_yuv420_broken;
	FILE *f = fopen(vi_yuv420_param, "w");
	bool written = f && fputs(on ? "Y" : "N", f) >= 0;
	if (f && fclose(f) != 0) written = false;
	int value = EOF;
	f = fopen(vi_yuv420_param, "r");
	if (f) {
		value = fgetc(f);
		fclose(f);
	}
	vi_yuv420_running = value == 'Y';
	if (!written || vi_yuv420_running != on) {
		fprintf(stderr, "[kvm_mmf] VI 4:2:0 parameter not applied (wanted %s, reads %c): "
			"capture mode stays as the driver has it\n", on ? "Y" : "N", value == EOF ? '?' : value);
		vi_yuv420_broken = true;
	}
	vi_yuv420_wanted = vi_yuv420_running;
	fprintf(stderr, "[kvm_mmf] VI capture %s (%ux%u)\n",
		vi_yuv420_running ? "4:2:0 (NV21)" : "4:2:2 (packed UYVY)", size.u32Width, size.u32Height);
	fflush(stderr);
}

/*
 * The 4:2:0 frame as the VI reports it: base_get_frame_info lays out its NV21
 * channel with DEFAULT_ALIGN (64): the Y plane at a pitch of the width rounded
 * up to 64, the VU plane at the same pitch right after the Y plane's length.
 * VI patch 0013 makes the writer use that pitch too (1088 for a 1080 wide
 * portrait). Anything else is refused (_mmf_vi_yuv420_refuse).
 */
static bool _mmf_vi_nv21_layout_ok(const VIDEO_FRAME_S *v)
{
	return v->enPixelFormat == PIXEL_FORMAT_NV21 && v->u64PhyAddr[0]
		&& v->u32Width && v->u32Height && v->u32Width % 2 == 0 && v->u32Height % 2 == 0
		&& v->u32Stride[0] == (v->u32Width + DEFAULT_ALIGN - 1) / DEFAULT_ALIGN * DEFAULT_ALIGN
		&& v->u32Stride[1] == v->u32Stride[0]
		&& (uint64_t)v->u32Stride[0] * v->u32Height <= v->u32Length[0]
		&& (uint64_t)v->u32Stride[1] * (v->u32Height / 2) <= v->u32Length[1]
		&& v->u64PhyAddr[1] == v->u64PhyAddr[0] + v->u32Length[0]
		&& (uint64_t)v->u32Length[0] + v->u32Length[1] <= INT32_MAX;
}

int mmf_vi_yuv420_active(void)
{
	return vi_yuv420_running;
}

int mmf_vi_yuv420_pending(void)
{
	return !vi_yuv420_broken && vi_yuv420_wanted != vi_yuv420_running;
}

/*
 * Keep the former zero-copy hook's frame lifetime in the MMF implementation.
 * A frame released by the image path stays leased until VENC has consumed it.
 */
static int _mmf_reclaim_disabled_pool(int ch);
static int _mmf_restore_vpss_pool(int ch);

static int _mmf_release_vi_frame(int ch)
{
 if (ch < 0 || ch >= MMF_VI_MAX_CHN) return CVI_FAILURE;
 if (!priv.vi_frame_valid[ch]) return CVI_SUCCESS;
 // A region JPEG channel still holding this frame keeps it until the channel
 // is destroyed, as a video encoder does below. The ownership indicator is
 // atomic: a video release also observes the separate JPEG output,
 // whose encoder runs outside vi_mutex under jpg_hold_mutex.
 if (_mmf_jpg_region_holds(ch)) return CVI_ERR_VENC_BUSY;
 // JPEG releases its dedicated output under jpg_hold_mutex, outside the
 // capture lock. Only video outputs can be owned by a video encoder.
 if (!vi_jpeg_output[ch]) {
  for (int encoder = 0; encoder < MMF_VENC_MAX_CHN; ++encoder) {
   if (priv.venc[encoder].is_running && priv.venc_input_vi_ch[encoder] == ch)
    return CVI_ERR_VENC_BUSY;
  }
 }
 VIDEO_FRAME_INFO_S *frame = &priv.vi_frame[ch];
 if (priv.vi_frame_mapped[ch] && frame->stVFrame.pu8VirAddr[0]) {
  uint32_t image_size = frame->stVFrame.u32Length[0]
   + frame->stVFrame.u32Length[1] + frame->stVFrame.u32Length[2];
  const int unmapped = CVI_SYS_Munmap(frame->stVFrame.pu8VirAddr[0], image_size);
  if (unmapped != CVI_SUCCESS) return unmapped;
  frame->stVFrame.pu8VirAddr[0] = NULL;
  priv.vi_frame_mapped[ch] = false;
 }
 const int released = vi_frame_from_vi[ch] ? CVI_VI_ReleaseChnFrame(0, 0, frame)
  : CVI_VPSS_ReleaseChnFrame(0, ch, frame);
 if (released != CVI_SUCCESS) {
  SAMPLE_PRT("%s failed for ch %d: %#x\n", vi_frame_from_vi[ch]
   ? "CVI_VI_ReleaseChnFrame" : "CVI_VPSS_ReleaseChnFrame", ch, released);
  return released;
 }
 memset(frame, 0, sizeof(*frame));
 vi_frame_from_vi[ch] = false;
 priv.vi_frame_valid[ch] = false;
 priv.vi_frame_mapped[ch] = false;
 priv.vi_frame_deferred[ch] = false;
 // The dedicated JPEG output releases under jpg_hold_mutex. Pool changes use vi_mutex.
 if (!vi_jpeg_output[ch]) _mmf_reclaim_disabled_pool(ch);
 return CVI_SUCCESS;
}

// Binding is shared by every VPSS output, including MJPEG and CPU readers.
// A disabled output still receives a VI reference while bound; the VPSS worker
// returns it asynchronously even with no work, delaying the VI buffer refill.
static int _mmf_vi_bind_vpss(bool bind)
{
	if (priv.vi_source_bound == bind) return CVI_SUCCESS;
	const int result = bind ? SAMPLE_COMM_VI_Bind_VPSS(0, 0, 0)
		: SAMPLE_COMM_VI_UnBind_VPSS(0, 0, 0);
	if (result == CVI_SUCCESS) priv.vi_source_bound = bind;
	else SAMPLE_PRT("VI %s VPSS failed: %#x\n", bind ? "bind" : "unbind", result);
	return result;
}

static int _mmf_vpss_set_chn_enabled(int ch, bool enable)
{
	if (enable && priv.vi_chn_is_inited[ch] && !priv.vi_chn_stopping[ch]) {
		const int restored = _mmf_restore_vpss_pool(ch);
		if (restored != CVI_SUCCESS) return restored;
	}
	bool another_enabled = false;
	for (int i = 0; i < MMF_VI_MAX_CHN; ++i)
		if (i != ch) another_enabled |= priv.vpss_chn_enabled[i];
	const bool was_bound = priv.vi_source_bound;
	// Stop feeding the last output before disabling it. Restore the input
	// before enabling a consumer; a failed bind leaves its previous path usable.
	int result = _mmf_vi_bind_vpss(enable || another_enabled);
	if (result != CVI_SUCCESS) return result;
	if (priv.vpss_chn_enabled[ch] == enable) {
		if (!enable) _mmf_reclaim_disabled_pool(ch);
		return CVI_SUCCESS;
	}
	if (!enable) _wm_detach(ch);
	result = enable ? CVI_VPSS_EnableChn(0, ch) : CVI_VPSS_DisableChn(0, ch);
	if (result != CVI_SUCCESS) {
		// A failed rollback keeps the actual binding state for the next retry.
		_mmf_vi_bind_vpss(was_bound);
		return result;
	}
	priv.vpss_chn_enabled[ch] = enable;
	if (!enable) _mmf_reclaim_disabled_pool(ch);
	else _wm_sync();
	return CVI_SUCCESS;
}

// Turn VI-direct capture on or off for one VPSS output. On: the output must be
// NV21 at the VI size without mirror or flip (VPSS would have applied them);
// its VPSS channel is disabled so a full queue there cannot stall the group.
// The VI channel attributes stay untouched: CVI_VI_SetChnAttr on a running VI
// bound to VPSS stops its frames for good. The startup
// policy keeps at most one latest frame; UHD still uses next-frame snap jobs.
static int _mmf_vi_direct_set(int ch, bool on)
{
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || vi_direct[ch] == on) return CVI_SUCCESS;
	VI_CHN_ATTR_S vi = {};
	if (on) {
		if (CVI_VI_GetChnAttr(0, 0, &vi) != CVI_SUCCESS) return CVI_FAILURE;
		VPSS_CHN_ATTR_S attr;
		// A VPSS frame leased now stays tagged as such and goes back to VPSS.
		if (!priv.vi_chn_is_inited[ch] || priv.vi_chn_stopping[ch] || priv.vi_chn_disabled[ch]
			|| CVI_VPSS_GetChnAttr(0, ch, &attr) != CVI_SUCCESS
			|| attr.enPixelFormat != PIXEL_FORMAT_NV21 || attr.bMirror || attr.bFlip
			|| attr.u32Width != vi.stSize.u32Width || attr.u32Height != vi.stSize.u32Height)
			return CVI_FAILURE;
		const int result = _mmf_vpss_set_chn_enabled(ch, false);
		if (result != CVI_SUCCESS) return result;
	} else {
		// A VI lease still held by an encoder is released by its source tag.
		if (priv.vi_chn_is_inited[ch] && !priv.vi_chn_stopping[ch] && !priv.vi_chn_disabled[ch]) {
			const int result = _mmf_vpss_set_chn_enabled(ch, true);
			if (result != CVI_SUCCESS) return result;
		}
	}
	vi_direct[ch] = on;
	fprintf(stderr, "[kvm_mmf] %s VI-direct capture %s on output %d (%ux%u)\n",
		vi_yuv420_running ? "NV21" : "UYVY", on ? "enabled" : "disabled", ch,
		vi.stSize.u32Width, vi.stSize.u32Height);
	fflush(stderr);
	return CVI_SUCCESS;
}

// A CPU reader using the video output needs VPSS. Allow two quiet seconds
// before switching that output back to VI.
static uint64_t vi_shared_reader_us[MMF_VI_MAX_CHN];

static int _mmf_vi_direct_yield(int ch)
{
	vi_shared_reader_us[ch] = venc_now_us();
	if (vi_direct[ch]) {
		const int result = _mmf_vi_direct_set(ch, false);
		if (result != CVI_SUCCESS) return result;
		vi_direct_venc = -1;
	}
	return CVI_SUCCESS;
}

// Whether a JPEG reader yields a VI-direct output to VPSS: only in packed
// capture. In 4:2:0 capture every frame is NV21, from the VI (the JPEG
// reader's own lease, mmf_vi_frame_pop_jpeg) or from the VPSS while the
// output is not direct (a video encoder being recreated). A yield then would
// hold the output off the direct path for as long as MJPEG runs.
static bool _mmf_jpeg_reader_yields(void)
{
	return !vi_yuv420_running || vi_yuv420_refused;
}

static void _mmf_vi_direct_for_venc(int venc, const mmf_venc_cfg_t *cfg)
{
	if (!_mmf_vi_direct_codec(cfg->type) || !_vi_direct_supported()) return;
	const uint64_t now = venc_now_us();
	for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) {
		if (!priv.vi_chn_is_inited[ch] || vi_jpeg_output[ch]) continue;
		if (vi_shared_reader_us[ch] && now - vi_shared_reader_us[ch] < 2000000) continue;
		VPSS_CHN_ATTR_S attr;
		if (CVI_VPSS_GetChnAttr(0, ch, &attr) != CVI_SUCCESS
			|| (int)attr.u32Width != cfg->w || (int)attr.u32Height != cfg->h) continue;
		if (_mmf_vi_direct_set(ch, true) == CVI_SUCCESS && vi_direct[ch]) {
			vi_direct_venc = venc;
			return;
		}
	}
}

static void _mmf_vi_direct_off_all(void)
{
	bool active = false;
	for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) {
		_mmf_vi_direct_set(ch, false);
		active |= vi_direct[ch];
	}
	if (!active) vi_direct_venc = -1;
}

// Follow a changed setting at most once a second. An encoder keeps the input
// format of its first frame, so its next frame fails and the caller creates
// a new encoder, which starts with the other path (one key frame).
static void _mmf_vi_direct_recheck(uint64_t now = venc_now_us())
{
	static uint64_t last_us;
	if (now - last_us < 1000000) return;
	last_us = now;
	_wm_sync();	// outputs resized meanwhile
	// A late VPSS job may have kept a disabled pool busy on its first reclaim.
	for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) _mmf_reclaim_disabled_pool(ch);
	bool want = _vi_direct_supported();
	if (!want && vi_direct_venc >= 0) {
		_mmf_vi_direct_off_all();
		return;
	}
	if (!want || vi_direct_venc >= 0) return;
	for (int ch = 0; ch < MMF_VENC_MAX_CHN; ++ch) {
		if (priv.venc[ch].is_inited && _mmf_vi_direct_codec(priv.venc[ch].type)) {
			_mmf_vi_direct_for_venc(ch, &priv.venc[ch].cfg);
			return;
		}
	}
}

// The state the decisions above left, without SDK calls: read by the capture
// thread once a second for the status page.
int mmf_video_path(void)
{
	const mmf_venc_cfg_t *cfg = nullptr;
	for (int ch = 0; ch < MMF_VENC_MAX_CHN && !cfg; ++ch)
		if (priv.venc[ch].is_inited && (priv.venc[ch].type == 1 || priv.venc[ch].type == 2)) cfg = &priv.venc[ch].cfg;
	if (!cfg) return MMF_VIDEO_PATH_NONE;
	if (vi_direct_venc >= 0) return MMF_VIDEO_PATH_DIRECT;
	if (wm_on) return MMF_VIDEO_PATH_WATERMARK;
	if (!_vi_direct_setting_on()) return MMF_VIDEO_PATH_SETTING;
	if ((int)priv.vi_size.u32Width != cfg->w || (int)priv.vi_size.u32Height != cfg->h) return MMF_VIDEO_PATH_SIZE;
	// H.264 needs the 4:2:0 capture, which starts with the next capture start.
	if (!_mmf_vi_direct_codec(cfg->type)) return cfg->type == 2 && !_mmf_vi_yuv420_supported()
		? MMF_VIDEO_PATH_UNSUPPORTED : MMF_VIDEO_PATH_OTHER;
	if (!_vi_direct_supported()) return MMF_VIDEO_PATH_UNSUPPORTED;
	const uint64_t now = venc_now_us();
	for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch)
		if (vi_shared_reader_us[ch] && now - vi_shared_reader_us[ch] < 2000000) return MMF_VIDEO_PATH_SHARED;
	return MMF_VIDEO_PATH_OTHER;
}

// A 4:2:0 frame with another layout than expected: log it once per capture
// start, give the frame back and keep the output on the VPSS (which reads the
// same NV21) until the capture restarts.
static void _mmf_vi_yuv420_refuse(int ch, const VIDEO_FRAME_S *v)
{
	if (!vi_yuv420_refused) {
		fprintf(stderr, "[kvm_mmf] VI 4:2:0 frame layout not usable (format %d, %ux%u, pitch %u/%u, "
			"planes %#llx/%#llx, lengths %u/%u): H.264 reads the VPSS output\n",
			v->enPixelFormat, v->u32Width, v->u32Height, v->u32Stride[0], v->u32Stride[1],
			(unsigned long long)v->u64PhyAddr[0], (unsigned long long)v->u64PhyAddr[1],
			v->u32Length[0], v->u32Length[1]);
		fflush(stderr);
	}
	vi_yuv420_refused = true;
	_mmf_release_vi_frame(ch);
	if (_mmf_vi_direct_set(ch, false) == CVI_SUCCESS) vi_direct_venc = -1;
}

static int _mmf_release_all_vi_frames(void)
{
 MMF_JPG_TEARDOWN;
 const int jpeg = _mmf_release_jpeg_lease();
 if (jpeg != CVI_SUCCESS) return jpeg;
 for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) {
  const int result = _mmf_release_vi_frame(ch);
  if (result != CVI_SUCCESS) return result;
 }
 return CVI_SUCCESS;
}

static int _mmf_find_deferred_vi_frame(int width, int height, int format,
	const uint8_t *data, VIDEO_FRAME_INFO_S **frame_out)
{
	for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) {
		if (!priv.vi_frame_valid[ch] || !priv.vi_frame_deferred[ch]) {
			continue;
		}
		VIDEO_FRAME_INFO_S *frame = &priv.vi_frame[ch];
		if ((int)frame->stVFrame.u32Width == width
			&& (int)frame->stVFrame.u32Height == height
			&& (int)frame->stVFrame.enPixelFormat == format && frame->stVFrame.pu8VirAddr[0] == data) {
			*frame_out = frame;
			return ch;
		}
	}
	return -1;
}

static int _mmf_acquire_vi_frame(int ch, int *len, int *width, int *height,
	int *format, int timeout_ms = 1000, bool recheck = true)
{
	VIDEO_FRAME_INFO_S *frame = &priv.vi_frame[ch];
	_mmf_release_vi_frame(ch);
	if (priv.vi_frame_valid[ch]) return CVI_ERR_VENC_BUSY;
	if (recheck) _mmf_vi_direct_recheck();
	memset(frame, 0, sizeof(*frame));
	if (vi_direct[ch] && vi_yuv420_running) {
		if (CVI_VI_GetChnFrame(0, 0, frame, timeout_ms) != CVI_SUCCESS) return -1;
		// 4:2:0 capture: genuine NV21, passed on as the VI describes it.
		VIDEO_FRAME_S *v = &frame->stVFrame;
		priv.vi_frame_valid[ch] = true;
		++vi_frame_generation[ch];
		priv.vi_frame_mapped[ch] = false;
		priv.vi_frame_deferred[ch] = false;
		vi_frame_from_vi[ch] = true;
		if (_mmf_vi_nv21_layout_ok(v)) {
			*len = (int)(v->u32Length[0] + v->u32Length[1]);
			*width = v->u32Width;
			*height = v->u32Height;
			*format = PIXEL_FORMAT_NV21;
			return 0;
		}
		_mmf_vi_yuv420_refuse(ch, v);
		// Keep a failed release owned, so the next read retries it; the same
		// for a VPSS channel that could not be enabled again.
		if (priv.vi_frame_valid[ch] || vi_direct[ch]) return -1;
		memset(frame, 0, sizeof(*frame));
	}
	if (vi_direct[ch]) {
		if (CVI_VI_GetChnFrame(0, 0, frame, timeout_ms) != CVI_SUCCESS) return -1;
		// The yuv-bypass buffer holds packed UYVY but is labelled NV21.
		VIDEO_FRAME_S *v = &frame->stVFrame;
		v->enPixelFormat = PIXEL_FORMAT_UYVY;
		// The vendor metadata (pitch/length too) describes NV21, not the
		// packed DMA payload. Match ispblk_dma_yuv_bypass_config's
		// DEFAULT_ALIGN pitch rather than treating each row as width*2.
		priv.vi_frame_valid[ch] = true;
		++vi_frame_generation[ch];
		vi_frame_from_vi[ch] = true;
		const uint64_t stride = ((uint64_t)v->u32Width * 2 + DEFAULT_ALIGN - 1)
			/ DEFAULT_ALIGN * DEFAULT_ALIGN;
		const uint64_t bytes = stride * v->u32Height;
		if (!v->u64PhyAddr[0] || !v->u32Width || !v->u32Height || bytes > INT32_MAX) {
			// Keep a failed release owned, so the next read retries it.
			_mmf_release_vi_frame(ch);
			return -1;
		}
		v->u32Stride[0] = (CVI_U32)stride;
		v->u32Stride[1] = v->u32Stride[2] = 0;
		v->u64PhyAddr[1] = v->u64PhyAddr[2] = 0;
		v->u32Length[0] = v->u32Stride[0] * v->u32Height;
		v->u32Length[1] = v->u32Length[2] = 0;
		priv.vi_frame_valid[ch] = true;
		++vi_frame_generation[ch];
		priv.vi_frame_mapped[ch] = false;
		priv.vi_frame_deferred[ch] = false;
		vi_frame_from_vi[ch] = true;
		*len = (int)v->u32Length[0];
		*width = v->u32Width;
		*height = v->u32Height;
		*format = PIXEL_FORMAT_NV21; // what the channel delivers to its callers
		return 0;
	}
	if (CVI_VPSS_GetChnFrame(0, ch, frame, timeout_ms) != CVI_SUCCESS) {
		return -1;
	}

	const uint64_t image_bytes = (uint64_t)frame->stVFrame.u32Length[0]
		+ frame->stVFrame.u32Length[1] + frame->stVFrame.u32Length[2];
	if (frame->stVFrame.u64PhyAddr[0] == 0 || image_bytes == 0 || image_bytes > INT32_MAX) {
		SAMPLE_PRT("invalid VI frame address or size\n");
		CVI_VPSS_ReleaseChnFrame(0, ch, frame);
		memset(frame, 0, sizeof(*frame));
		return -1;
	}

	priv.vi_frame_valid[ch] = true;
	++vi_frame_generation[ch];
	priv.vi_frame_mapped[ch] = false;
	priv.vi_frame_deferred[ch] = false;
	*len = (int)image_bytes;
	*width = frame->stVFrame.u32Width;
	*height = frame->stVFrame.u32Height;
	*format = frame->stVFrame.enPixelFormat;
	return 0;
}

static void *_mmf_map_vi_frame(int ch)
{
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_frame_valid[ch]) {
		return NULL;
	}

	// A VI-direct frame is packed UYVY, or NV21 that the VI owns; CPU paths
	// read the VPSS output (they yield VI-direct first).
	if (vi_frame_from_vi[ch]) return NULL;
	VIDEO_FRAME_INFO_S *frame = &priv.vi_frame[ch];
	if (priv.vi_frame_mapped[ch]) {
		return frame->stVFrame.pu8VirAddr[0];
	}

	int image_size = frame->stVFrame.u32Length[0]
		+ frame->stVFrame.u32Length[1]
		+ frame->stVFrame.u32Length[2];
	CVI_VOID *vir_addr = CVI_SYS_MmapCache(frame->stVFrame.u64PhyAddr[0], image_size);
	if (vir_addr == NULL) {
		SAMPLE_PRT("CVI_SYS_MmapCache failed for VI frame\n");
		return NULL;
	}
	// CVI_SYS_MmapCache already invalidates this newly mapped range.
	frame->stVFrame.pu8VirAddr[0] = (CVI_U8 *)vir_addr;
	priv.vi_frame_mapped[ch] = true;
	return vir_addr;
}

// The block of a capture picture, with room for the rows a video encoder reads after it.
static uint32_t _picture_block_bytes(uint32_t width, uint32_t height, PIXEL_FORMAT_E format)
{
	return COMMON_GetPicBufferSize(width, nanokvm::media::coded_size(true, height), format,
		DATA_BITWIDTH_8, COMPRESS_MODE_NONE, DEFAULT_ALIGN);
}

static int _create_vb_pool(uint32_t size, uint32_t max_num)
{
	uint32_t pool_id = -1;
	VB_POOL_CONFIG_S stVbPoolCfg;
	stVbPoolCfg.u32BlkCnt = max_num;
	stVbPoolCfg.u32BlkSize = size;
	stVbPoolCfg.enRemapMode = VB_REMAP_MODE_CACHED;

	if (max_num == 0 || size == 0) {
		return -1;
	}

	pool_id = CVI_VB_CreatePool(&stVbPoolCfg);
	if (pool_id == VB_INVALID_POOLID || pool_id >= VB_MAX_COMM_POOLS) {
		return -2;
	}

	priv.vb_pool_used[pool_id] = true;
	priv.vb_pool_bytes[pool_id] = size;
	return pool_id;
}

static int _destroy_vb_pool(uint32_t pool_id)
{
	if (pool_id == VB_INVALID_POOLID) return CVI_SUCCESS;
	if (pool_id >= VB_MAX_COMM_POOLS) return CVI_FAILURE;
	if (priv.vb_pool_used[pool_id]) {
		capture_blocks.forget();
		if (CVI_VB_DestroyPool(pool_id) != CVI_SUCCESS) {
			printf("CVI_VB_DestroyPool : %d fail!\n", pool_id);
			return -1;
		}
		priv.vb_pool_used[pool_id] = false;
	}

	return 0;
}

// VPSS channel 2 serves one picture of the screen (mmf_read_bgr_planar).
#define MMF_PICTURE_CHN 2
// The picture's pool until it is destroyed. A late VPSS job can keep it busy
// after the channel is disabled: it is then kept and destroyed by the next
// read, which waits for that (as _mmf_reclaim_disabled_pool does for outputs).
static int picture_pool = -1;
static bool picture_pool_attached = false;
// A picture VPSS did not take back: it holds a block of the pool, so it is
// returned first, by the next read, before the pool goes.
static VIDEO_FRAME_INFO_S picture_frame;
static bool picture_frame_held = false;

static int _mmf_release_picture_pool(void)
{
	if (picture_frame_held) {
		if (CVI_VPSS_ReleaseChnFrame(0, MMF_PICTURE_CHN, &picture_frame) != CVI_SUCCESS) return CVI_FAILURE;
		picture_frame_held = false;
	}
	if (picture_pool < 0) return CVI_SUCCESS;
	if (picture_pool_attached) {
		if (CVI_VPSS_DetachVbPool(0, MMF_PICTURE_CHN) != CVI_SUCCESS) return CVI_FAILURE;
		picture_pool_attached = false;
	}
	if (_destroy_vb_pool(picture_pool) != CVI_SUCCESS) return CVI_FAILURE;
	picture_pool = -1;
	return CVI_SUCCESS;
}

// A disabled output has no VPSS producer. Return its private pool after the
// last old VPSS lease, without touching the common pool used by VI/VENC.
// Called under the capture lock. Dedicated JPEG releases do not enter.
static int _mmf_reclaim_disabled_pool(int ch)
{
    if (!priv.vi_chn_is_inited[ch] || priv.vi_chn_stopping[ch]
        || priv.vpss_chn_enabled[ch] || priv.vi_pool_reclaimed[ch]
        || (priv.vi_frame_valid[ch] && !vi_frame_from_vi[ch])) return CVI_SUCCESS;
    const int pool = priv.vi_chn_pool_id[ch];
    if (pool == (int)VB_INVALID_POOLID) return CVI_SUCCESS;
    if (!priv.vi_pool_detached[ch]) {
        const int result = CVI_VPSS_DetachVbPool(0, ch);
        if (result != CVI_SUCCESS) return result;
        priv.vi_pool_detached[ch] = true;
    }
    const int result = _destroy_vb_pool(pool);
    if (result != CVI_SUCCESS) return result; // retain ownership for retry
    priv.vi_chn_pool_id[ch] = VB_INVALID_POOLID;
    priv.vi_pool_detached[ch] = false;
    priv.vi_pool_reclaimed[ch] = true;
    return CVI_SUCCESS;
}

int mmf_vi_has_pending_pool(void)
{
    for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) {
        if (priv.vi_chn_is_inited[ch] && !priv.vi_chn_stopping[ch]
            && !priv.vpss_chn_enabled[ch] && !priv.vi_pool_reclaimed[ch]
            && priv.vi_chn_pool_id[ch] != (int)VB_INVALID_POOLID) return 1;
    }
    return 0;
}

static int _mmf_restore_vpss_pool(int ch)
{
    if (!priv.vi_pool_reclaimed[ch] && !priv.vi_pool_detached[ch]) return CVI_SUCCESS;
    if (priv.vi_chn_pool_id[ch] == (int)VB_INVALID_POOLID) {
        VPSS_CHN_ATTR_S attr;
        const int result = CVI_VPSS_GetChnAttr(0, ch, &attr);
        if (result != CVI_SUCCESS) return result;
        const uint32_t size = _picture_block_bytes(attr.u32Width, attr.u32Height, attr.enPixelFormat);
        int pool = _create_vb_pool(size, priv.vi_buffers[ch]);
        if (pool < 0 && priv.vi_buffers[ch] > 3) pool = _create_vb_pool(size, 3);
        if (pool < 0 && priv.vi_buffers[ch] > 2) pool = _create_vb_pool(size, 2);
        if (pool < 0) return CVI_FAILURE;
        priv.vi_chn_pool_id[ch] = pool;
        priv.vi_pool_reclaimed[ch] = false;
        priv.vi_pool_detached[ch] = true;
    }
    const int result = CVI_VPSS_AttachVbPool(0, ch, priv.vi_chn_pool_id[ch]);
    if (result != CVI_SUCCESS) return result; // the channel still owns this pool
    priv.vi_pool_detached[ch] = false;
    priv.vi_pool_reclaimed[ch] = false;
    return CVI_SUCCESS;
}

static SAMPLE_VI_CONFIG_S g_stViConfig;
static int mmf_vi_deinit(void);
static int mmf_del_vi_channel_all(void);
static int mmf_del_venc_channel_all(void);

static inline CVI_VOID VENC_GetPicBufferConfig2(CVI_U32 u32Width, CVI_U32 u32Height,
	PIXEL_FORMAT_E enPixelFormat, DATA_BITWIDTH_E enBitWidth, COMPRESS_MODE_E enCmpMode,
	VB_CAL_CONFIG_S *pstVbCfg)
{
	CVI_U32 u32AlignWidth = ALIGN(u32Width, VENC_ALIGN_W);
	CVI_U32 u32AlignHeight = u32Height;
	CVI_U32 u32Align = VENC_ALIGN_W;

	COMMON_GetPicBufferConfig(u32AlignWidth, u32AlignHeight, enPixelFormat,
		enBitWidth, enCmpMode, u32Align, pstVbCfg);
}

// rows: the height the planes are laid out for, when the encoder reads more than size.u32Height.
static VIDEO_FRAME_INFO_S *_mmf_alloc_frame(int id, SIZE_S size, PIXEL_FORMAT_E format, uint32_t rows = 0)
{
    if (!size.u32Width || !size.u32Height || size.u32Width > UINT16_MAX || size.u32Height > UINT16_MAX)
        return NULL;
    VB_CAL_CONFIG_S layout{};
    VENC_GetPicBufferConfig2(size.u32Width, std::max<uint32_t>(rows, size.u32Height), format,
        DATA_BITWIDTH_8, COMPRESS_MODE_NONE, &layout);
    return nanokvm::media::allocate(id, size, format, layout);
}

static CVI_S32 _mmf_free_frame(VIDEO_FRAME_INFO_S *frame)
{
    return nanokvm::media::release(frame);
}

/*
 * SYS and VB serve two users: the HDMI capture (VI, its VPSS group and
 * encoders) and the camera chain (mmf_camera_*). The VB configuration is
 * always the capture's (one common pool sized for the VI), whoever starts
 * first, so a capture that starts while the camera holds SYS finds its pool.
 * SYS exits when neither uses it.
 */
static bool sys_up;

/*
 * One process at a time owns the media system. The drivers keep SYS, VB, VI
 * and VPSS state for the whole board, and _mmf_sys_up starts by clearing what
 * a process that ended left behind: with a live owner that reset frees the
 * VB blocks its VI and VPSS still queue, and the kernel faults on the next
 * frame (vb_dqbuf in the VI event thread). So the owner holds a lock on this
 * file from before that reset until SYS is down again; the kernel drops the
 * lock when the process ends, however it ends. A second process is refused.
 */
static int sys_owner_fd = -1;

static bool _mmf_sys_own(void)
{
	static const char path[] = "/run/nanokvm-mmf.lock";
	if (sys_owner_fd >= 0) return true;
	const int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	if (fd < 0) {
		fprintf(stderr, "[kvm_mmf] cannot open %s: %s\n", path, strerror(errno));
		fflush(stderr);
		return false;
	}
	char pid[16] = "";
	if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
		const ssize_t n = pread(fd, pid, sizeof pid - 1, 0);
		fprintf(stderr, "[kvm_mmf] the media system is in use by another process%s%.*s\n",
			n > 0 ? ", pid " : "", n > 0 ? (int)strcspn(pid, "\n") : 0, pid);
		fflush(stderr);
		close(fd);
		return false;
	}
	// The pid is for the message above only: the lock says who owns the system.
	const int n = snprintf(pid, sizeof pid, "%d\n", (int)getpid());
	if (ftruncate(fd, 0) != 0 || pwrite(fd, pid, n, 0) != n) fprintf(stderr, "[kvm_mmf] %s: no pid written\n", path);
	sys_owner_fd = fd;
	return true;
}

static void _mmf_sys_disown(void)
{
	if (sys_owner_fd < 0) return;
	close(sys_owner_fd);
	sys_owner_fd = -1;
}

static void _mmf_vi_exit(void)
{
	if (g_stViConfig.s32WorkingViNum != 0) {
		SAMPLE_COMM_VI_DestroyIsp(&g_stViConfig);
		SAMPLE_COMM_VI_DestroyVi(&g_stViConfig);
		g_stViConfig.s32WorkingViNum = 0;
	}
}

static bool _cam_release_left(void);

static void _mmf_sys_down(void)
{
	if (cam_open) return;
	// Refused as a second process: the system is the owner's, leave it.
	if (sys_owner_fd < 0) return;
	// A camera group VPSS still works for keeps SYS and VB up.
	if (!_cam_release_left()) return;
	nanokvm_vi_reset_buffering();
	capture_blocks.forget();
	SAMPLE_COMM_SYS_Exit();
	sys_up = false;
	_mmf_sys_disown();
}

static void _mmf_sys_exit(void)
{
	_mmf_vi_exit();
	_mmf_sys_down();
}

static CVI_S32 _mmf_sys_init(SIZE_S stSize)
{
	VB_CONFIG_S	   stVbConf;
	CVI_U32        u32BlkSize, u32BlkRotSize;
	CVI_S32 s32Ret = CVI_SUCCESS;

	memset(&stVbConf, 0, sizeof(VB_CONFIG_S));

	// vi
	u32BlkSize = _picture_block_bytes(stSize.u32Width, stSize.u32Height, PIXEL_FORMAT_UYVY);
	u32BlkRotSize = _picture_block_bytes(stSize.u32Height, stSize.u32Width, PIXEL_FORMAT_UYVY);
	u32BlkSize = MAX(u32BlkSize, u32BlkRotSize);
	priv.vi_block_bytes = u32BlkSize;
	stVbConf.astCommPool[MMF_VB_VI_ID].u32BlkSize	= u32BlkSize;
    // Snapshot geometry and CMA once; the VI startup consumes this same decision.
    const auto buffering = nanokvm_vi_configure_buffering(stSize.u32Width, stSize.u32Height);
    stVbConf.astCommPool[MMF_VB_VI_ID].u32BlkCnt = buffering.source_buffers;
	stVbConf.astCommPool[MMF_VB_VI_ID].enRemapMode	= VB_REMAP_MODE_CACHED;
	stVbConf.u32MaxPoolCnt = 1;

	s32Ret = SAMPLE_COMM_SYS_Init(&stVbConf);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("system init failed with %#x\n", s32Ret);
		goto error;
	}
	{
		// Two VPSS devices, both fed from memory: the capture's groups run on
		// device 1 (three scalers), the camera chain on device 0 (one scaler,
		// up to 1920 wide). On one device the camera group stops being
		// scheduled next to a 1440p60 capture and never recovers.
		VPSS_MODE_S mode = {};
		mode.enMode = VPSS_MODE_DUAL;
		mode.aenInput[0] = VPSS_INPUT_MEM;
		mode.aenInput[1] = VPSS_INPUT_MEM;
		s32Ret = CVI_SYS_SetVPSSModeEx(&mode);
		if (s32Ret != CVI_SUCCESS) {
			SAMPLE_PRT("VPSS dual mode failed with %#x\n", s32Ret);
			goto error;
		}
	}

	return s32Ret;
error:
	_mmf_sys_exit();
	return s32Ret;
}

static CVI_S32 _mmf_vpss_deinit_new(VPSS_GRP VpssGrp)
{
	CVI_S32 s32Ret = CVI_SUCCESS;

	for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) _wm_detach(ch);

	s32Ret = CVI_VPSS_StopGrp(VpssGrp);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("Vpss Stop Grp %d failed! Please check param\n", VpssGrp);
		return CVI_FAILURE;
	}

	s32Ret = CVI_VPSS_DestroyGrp(VpssGrp);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("Vpss Destroy Grp %d failed! Please check\n", VpssGrp);
		return CVI_FAILURE;
	}

	return s32Ret;
}

// The capture's input size from the board's sensor configuration: the size
// the VB pool of the VI is made for.
static CVI_S32 _mmf_ini_size(SAMPLE_INI_CFG_S *ini, SIZE_S *size)
{
	PIC_SIZE_E pic;
	CVI_S32 s32Ret = SAMPLE_COMM_VI_ParseIni(ini);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("SAMPLE_COMM_VI_ParseIni failed with %#x\n", s32Ret);
		return s32Ret;
	}
	s32Ret = SAMPLE_COMM_VI_GetSizeBySensor(ini->enSnsType[0], &pic);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("SAMPLE_COMM_VI_GetSizeBySensor failed with %#x "
			"(parsed sensor=%d, expected LT6911=%d)\n", s32Ret,
			(int)ini->enSnsType[0], (int)LONTIUM_LT6911_2M_60FPS_8BIT);
		return s32Ret;
	}
	s32Ret = SAMPLE_COMM_SYS_GetPicSize(pic, size);
	if (s32Ret != CVI_SUCCESS)
		SAMPLE_PRT("SAMPLE_COMM_SYS_GetPicSize failed with %#x\n", s32Ret);
	return s32Ret;
}

static void _mmf_vb_reset_stale(void);

/*
 * VPSS groups left by a process that ended without deinit (killed, aborted).
 * The driver keeps them over the close: created, started, their channels
 * enabled and the channels' output queues holding VB blocks. Destroying and
 * recreating the group (_mmf_vpss_init_new) leaves those queues, and once
 * the dead process's VB reference is released (_mmf_vb_reset_stale) their
 * blocks are freed memory: the first SetChnAttr then faults in the kernel
 * (_release_vpss_doneq). So, while that process's VB pools still exist,
 * disable its channels, which returns the queued blocks, then stop and
 * destroy its groups. VB inited in a process that has not inited it is the
 * sign of such an end; after an orderly exit nothing is asked of the driver.
 *
 * The driver refuses while a job of the group still runs: its scaler may be
 * writing to those pools. The group then stays, and so must the pools; the
 * caller fails and a later start tries again.
 */
static CVI_S32 _mmf_vpss_release_stale(void)
{
	if (CVI_VB_IsInited() == CVI_FALSE) return CVI_SUCCESS;
	// The capture's group with its two outputs and the picture channel, and
	// the camera's group with its one output.
	const struct { VPSS_GRP grp; int channels; } left[] = {{0, MMF_PICTURE_CHN + 1}, {MMF_CAM_GRP, 1}};
	for (const auto &g : left) {
		VPSS_GRP_ATTR_S attr;
		if (CVI_VPSS_GetGrpAttr(g.grp, &attr) != CVI_SUCCESS) continue; // not left behind
		CVI_S32 result = CVI_SUCCESS;
		for (int ch = 0; ch < g.channels && result == CVI_SUCCESS; ++ch) result = CVI_VPSS_DisableChn(g.grp, ch);
		if (result == CVI_SUCCESS) result = CVI_VPSS_StopGrp(g.grp);
		if (result == CVI_SUCCESS) result = CVI_VPSS_DestroyGrp(g.grp);
		if (result != CVI_SUCCESS) {
			fprintf(stderr, "[kvm_mmf] VPSS group %d left by a process that ended is not released: %#x\n",
				(int)g.grp, (unsigned)result);
			fflush(stderr);
			return result;
		}
		fprintf(stderr, "[kvm_mmf] released VPSS group %d left by a process that ended\n", (int)g.grp);
		fflush(stderr);
	}
	return CVI_SUCCESS;
}

// SYS and VB for the first of their users; nothing when they are up.
static CVI_S32 _mmf_sys_up(SIZE_S size)
{
	if (sys_up) return CVI_SUCCESS;
	if (!_mmf_sys_own()) return CVI_ERR_SYS_BUSY;
	/*
	 * SYS/VB state left by a previous process. SAMPLE_COMM_SYS_Init repeats
	 * these two exits; the explicit call is kept as the documented reset.
	 * VENC needs no sweep here: a new process has no VENC device open, so
	 * the vendor calls would not reach the driver. VPSS does, and before
	 * the VB reset: its queues hold blocks of the pools that reset frees.
	 */
	if (_mmf_vpss_release_stale() != CVI_SUCCESS) {
		// Not the owner any more: _mmf_sys_down must not exit SYS either.
		_mmf_sys_disown();
		return CVI_ERR_SYS_BUSY;
	}
	SAMPLE_COMM_SYS_Exit();
	_mmf_vb_reset_stale();
	// Use the SYS/VB lifecycle APIs; debug dumps do not prove buffer ownership.
	const CVI_S32 s32Ret = _mmf_sys_init(size);
	sys_up = s32Ret == CVI_SUCCESS;
	return s32Ret;
}

static CVI_S32 _mmf_init(void)
{
	MMF_VERSION_S stVersion;
	SAMPLE_INI_CFG_S	   stIniCfg;
	SAMPLE_VI_CONFIG_S stViConfig;
	SIZE_S stSize;
	CVI_S32 s32Ret = CVI_SUCCESS;

	// Kernel modules are managed by board startup, not by a media client.
	CVI_SYS_GetVersion(&stVersion);
	SAMPLE_PRT("maix multi-media version:%s\n", stVersion.version);

	s32Ret = _mmf_ini_size(&stIniCfg, &stSize);
	if (s32Ret != CVI_SUCCESS)
		return s32Ret;

	//Set sensor number
	CVI_VI_SetDevNum(stIniCfg.devNum);

	s32Ret = SAMPLE_COMM_VI_IniToViCfg(&stIniCfg, &stViConfig);
	if (s32Ret != CVI_SUCCESS)
		return s32Ret;

	/************************************************
	 * step3:  Init modules
	 ************************************************/
	s32Ret = _mmf_sys_up(stSize);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("sys init failed. s32Ret: 0x%x !\n", s32Ret);
		goto _need_exit_sys_and_deinit_vi;
	}

	// Only tear down VI if we reached VI startup. Another process may own SYS.
	memcpy(&g_stViConfig, &stViConfig, sizeof(SAMPLE_VI_CONFIG_S));

	// The VI reads its capture mode when it starts streaming.
	_mmf_vi_yuv420_start(stSize);
	s32Ret = SAMPLE_PLAT_VI_INIT(&stViConfig);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("vi init failed. s32Ret: 0x%x !\n", s32Ret);
		SAMPLE_PRT("Please try to check if the camera is working.\n");
		goto _need_exit_sys_and_deinit_vi;
	}

	priv.vi_size.u32Width = stSize.u32Width;
	priv.vi_size.u32Height = stSize.u32Height;

	return s32Ret;

_need_exit_sys_and_deinit_vi:
	_mmf_sys_exit();

	return s32Ret;
}

static int _mmf_deinit(void)
{
	/*
	 * Encoders can still own input frames from VI. Tear them down before VI so
	 * those frames are returned while their producer is still alive. JPEG also
	 * owns a separate MMF reference; forced process teardown has already reset
	 * the reference count, so its public deinit can safely release its pools
	 * here without recursively entering this function.
	 */
	const int video_stopped = mmf_del_venc_channel_all();
	if (video_stopped != CVI_SUCCESS) return video_stopped;
	mmf_enc_jpg_deinit(0);
	mmf_enc_jpg_region_close();
	mmf_tile_map_close();
	const int vi_stopped = mmf_del_vi_channel_all();
	if (vi_stopped != CVI_SUCCESS) return vi_stopped;
	// A region channel whose destroy failed keeps its frame: try again now.
	const int regions_closed = mmf_enc_jpg_region_close();
	if (regions_closed != CVI_SUCCESS) return regions_closed;
	if (priv.enc_jpg_destroy_failed) {
		// A JPEG channel whose CVI_VENC_DestroyChn failed: its state was
		// cleared (mmf_enc_jpg_deinit), retry once the encoders are gone.
		const int ch = priv.enc_jpg_destroy_ch;
		CVI_VENC_StopRecvFrame(ch);
		CVI_VENC_ResetChn(ch);
		if (CVI_VENC_DestroyChn(ch) == CVI_SUCCESS) priv.enc_jpg_destroy_failed = false;
	}
	// A picture VPSS will not take back keeps the group, its pool and the
	// media system: fail, so the caller keeps its reference and tries again.
	const int vi_deinit = mmf_vi_deinit();
	if (vi_deinit != CVI_SUCCESS) return vi_deinit;
	_mmf_sys_exit();
	return CVI_SUCCESS;
}

static void _mmf_jpg_destroy(int ch)
{
	const CVI_S32 result = CVI_VENC_DestroyChn(ch);
	if (result == CVI_SUCCESS) return;
	printf("CVI_VENC_DestroyChn [%d] failed with %#x\n", ch, result);
	priv.enc_jpg_destroy_failed = true;
	priv.enc_jpg_destroy_ch = ch;
}

static int _vi_get_unused_ch() {
	for (int i = 0; i < MMF_VI_MAX_CHN; i++) {
		if (priv.vi_chn_is_inited[i] == false) {
			return i;
		}
	}
	return -1;
}

/*
 * The VB driver counts inits and frees its pools only when the count returns
 * to zero, but CVI_VB_Exit acts only in the process that initialised it. A
 * process that ended without exiting (stopped or crashed mid-capture) leaves
 * the count up: every later process then gets that process's pools, its own
 * configuration is ignored ("vb has already inited, set_config cmd has no
 * effect"), and a larger capture finds no pool for its frames (2560x1440
 * after a 1920x1080 start: "No valid pool for size(5529600)") until a
 * reboot. As the only media process, bring the count to zero before init.
 */
extern "C" int get_base_fd(void);
extern "C" int vb_ioctl_exit(int fd);
static void _mmf_vb_reset_stale(void)
{
	const int fd = get_base_fd();
	int exits = 0;
	while (fd >= 0 && exits < 16 && CVI_VB_IsInited() != CVI_FALSE && vb_ioctl_exit(fd) == 0) ++exits;
	if (exits) {
		fprintf(stderr, "[kvm_mmf] released %d stale VB reference%s\n", exits, exits == 1 ? "" : "s");
		fflush(stderr);
	}
}

int mmf_init(void)
{
    if (priv.mmf_used_cnt) {
		priv.mmf_used_cnt ++;
        return 0;
    }

    if (_mmf_init() != CVI_SUCCESS) {
        printf("maix multi-media init failed\n");
        return -1;
    } else {
		printf("maix multi-media init ok\n");
	}

	priv.mmf_used_cnt = 1;
    return 0;
}

int mmf_try_deinit(bool force) {
	MMF_JPG_TEARDOWN;
	if (!priv.mmf_used_cnt) {
		return 0;
	}
	const int previous_count = priv.mmf_used_cnt;
	if (!force && --priv.mmf_used_cnt) return 0;
	// JPEG teardown can drop its extra reference recursively. Keep the count
	// zero during teardown, but restore ownership if video could not drain.
	priv.mmf_used_cnt = 0;
	const int result = _mmf_deinit();
	if (result != CVI_SUCCESS) {
		priv.mmf_used_cnt = previous_count;
		return result;
	}
	printf("maix multi-media driver destroyed.\n");
	return CVI_SUCCESS;
}

int mmf_get_vi_unused_channel(void) {
	return _vi_get_unused_ch();
}

/*
 * Colour. The HDMI receivers send limited-range BT.709 YCbCr. VPSS converts
 * its input to RGB with the group matrix and every YUV channel back with the
 * channel's: by default full-range BT.601 both ways, so YUV passed through
 * unchanged, but JPEG, which decoders read as full-range BT.601 (JFIF), came
 * out pale: black at 16, white at 235. With the receiver's matrix at the
 * input the group works in true RGB; the video channels convert back to
 * limited-range BT.709 (VIDEO_FORMAT_LINEAR_BT709, osdrv patch 0010) and
 * NV16, which only JPEG takes, to JFIF. A kernel without that patch keeps
 * the default matrices.
 */
extern "C" CVI_S32 vpss_set_grp_csc(CVI_S32 fd, const struct vpss_grp_csc_cfg *cfg);
static bool _mmf_vpss_true_rgb = true;

static CVI_S32 _mmf_vpss_set_source_colour(VPSS_GRP grp, bool bt709)
{
	// 10-bit fractions, bit 13 the sign. BT.709 limited: 1.1644 (Y - 16)
	// + 1.7927 (Cr - 128); - 0.2132 (Cb - 128) - 0.5329 (Cr - 128);
	// + 2.1124 (Cb - 128). The default, full-range BT.601, is the matrix
	// the kernel sets when it creates the group.
	const uint16_t neg = 1 << 13;
	const uint16_t limited709[3][3] = {{1192, 0, 1836}, {1192, (uint16_t)(neg | 218), (uint16_t)(neg | 546)}, {1192, 2163, 0}};
	const uint16_t full601[3][3] = {{1024, 0, 1436}, {1024, (uint16_t)(neg | 352), (uint16_t)(neg | 731)}, {1024, 1815, 0}};
	struct vpss_grp_csc_cfg cfg = {};
	cfg.VpssGrp = grp;
	for (int i = 0; i < PROC_AMP_MAX; ++i) cfg.proc_amp[i] = 50; // neutral
	memcpy(cfg.coef, bt709 ? limited709 : full601, sizeof(cfg.coef));
	cfg.sub[0] = bt709 ? 16 : 0;
	cfg.sub[1] = cfg.sub[2] = 128;
	const CVI_S32 fd = CVI_VPSS_GetChnFd(grp, 0);
	const CVI_S32 result = fd < 0 ? fd : vpss_set_grp_csc(fd, &cfg);
	if (result != CVI_SUCCESS)
		SAMPLE_PRT("VPSS group %d input colour matrix not set\n", grp);
	return result;
}

// Whether the kernel knows VIDEO_FORMAT_LINEAR_BT709: its /proc/cvitek/vpss
// names a channel in it "BT709" (an older one says "UNKNOWN"). Asked once,
// after a channel has been set to it.
static bool _mmf_vpss_bt709_supported(void)
{
	static int supported = -1;
	if (supported < 0) {
		supported = 0;
		FILE *proc = fopen("/proc/cvitek/vpss", "r");
		char line[256];
		while (proc && fgets(line, sizeof(line), proc))
			if (strstr(line, "BT709")) { supported = 1; break; }
		if (proc) fclose(proc);
		if (!supported) {
			SAMPLE_PRT("kernel without BT.709 VPSS output: default colour matrices\n");
			_mmf_vpss_true_rgb = false;
		}
	}
	return supported;
}

// Keeps the aspect ratio and crops the group input to the output's ratio.
static CVI_S32 _mmf_vpss_chn_init(VPSS_GRP VpssGrp, VPSS_CHN VpssChn, int width, int height, PIXEL_FORMAT_E format, int fps, int depth, bool mirror, bool flip)
{
	_wm_detach(VpssChn);	// the output's size may change
	VPSS_GRP_ATTR_S stGrpAttr;
	VPSS_CROP_INFO_S   stChnCropInfo;
	VPSS_CHN_ATTR_S chn_attr = {};
	CVI_S32 s32Ret = CVI_SUCCESS;

	s32Ret = CVI_VPSS_GetGrpAttr(VpssGrp, &stGrpAttr);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("CVI_VPSS_GetGrpAttr failed. s32Ret: 0x%x !\n", s32Ret);
		return s32Ret;
	}
	CVI_FLOAT corp_scale_w = (CVI_FLOAT)stGrpAttr.u32MaxW / width;
	CVI_FLOAT corp_scale_h = (CVI_FLOAT)stGrpAttr.u32MaxH / height;
	chn_attr.u32Width                    = width;
	chn_attr.u32Height                   = height;
	// JPEG decoders expect full-range BT.601 for either sampling format.
	chn_attr.enVideoFormat               = vi_jpeg_output[VpssChn] || format == PIXEL_FORMAT_NV16 || !_mmf_vpss_true_rgb
		? VIDEO_FORMAT_LINEAR : VIDEO_FORMAT_LINEAR_BT709;
	chn_attr.enPixelFormat               = format;
	chn_attr.stFrameRate.s32SrcFrameRate = fps;
	chn_attr.stFrameRate.s32DstFrameRate = fps;
	chn_attr.u32Depth                    = depth;
	chn_attr.bMirror                     = mirror;
	chn_attr.bFlip                       = flip;
	chn_attr.stAspectRatio.enMode        = ASPECT_RATIO_AUTO;
	chn_attr.stAspectRatio.bEnableBgColor = CVI_TRUE;
	chn_attr.stAspectRatio.u32BgColor    = COLOR_RGB_BLACK;
	chn_attr.stNormalize.bEnable         = CVI_FALSE;

	CVI_U32 crop_w = corp_scale_w < corp_scale_h ? width * corp_scale_w: width * corp_scale_h;
	CVI_U32 crop_h = corp_scale_w < corp_scale_h ? height * corp_scale_w: height * corp_scale_h;
	if (corp_scale_h < 0 || corp_scale_w < 0) {
		SAMPLE_PRT("crop scale error. corp_scale_w: %f, corp_scale_h: %f\n", corp_scale_w, corp_scale_h);
		return -1;
	}

	stChnCropInfo.bEnable = true;
	stChnCropInfo.stCropRect.s32X = (stGrpAttr.u32MaxW - crop_w) / 2;
	stChnCropInfo.stCropRect.s32Y = (stGrpAttr.u32MaxH - crop_h) / 2;
	stChnCropInfo.stCropRect.u32Width = crop_w;
	stChnCropInfo.stCropRect.u32Height = crop_h;

	if (crop_w != 0 && crop_h != 0) {
		s32Ret = CVI_VPSS_SetChnCrop(VpssGrp, VpssChn, &stChnCropInfo);
		if (s32Ret != CVI_SUCCESS) {
			SAMPLE_PRT("set vpss group crop failed. s32Ret: 0x%x !\n", s32Ret);
			return -1;
		}
	}

	s32Ret = CVI_VPSS_SetChnAttr(VpssGrp, VpssChn, &chn_attr);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("CVI_VPSS_SetChnAttr failed with %#x\n", s32Ret);
		return CVI_FAILURE;
	}
	if (chn_attr.enVideoFormat == VIDEO_FORMAT_LINEAR_BT709 && !_mmf_vpss_bt709_supported()) {
		// A kernel without the BT.709 channel output: back to the default
		// matrices, so the video keeps its colours.
		s32Ret = _mmf_vpss_set_source_colour(VpssGrp, false);
		if (s32Ret != CVI_SUCCESS)
			return s32Ret;
		chn_attr.enVideoFormat = VIDEO_FORMAT_LINEAR;
		s32Ret = CVI_VPSS_SetChnAttr(VpssGrp, VpssChn, &chn_attr);
		if (s32Ret != CVI_SUCCESS) {
			SAMPLE_PRT("CVI_VPSS_SetChnAttr failed with %#x\n", s32Ret);
			return s32Ret;
		}
	}

	s32Ret = CVI_VPSS_EnableChn(VpssGrp, VpssChn);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("CVI_VPSS_EnableChn failed with %#x\n", s32Ret);
		return CVI_FAILURE;
	}

	priv.vpss_chn_enabled[VpssChn] = true;
	_wm_sync();
	return s32Ret;
}

static CVI_S32 _mmf_vpss_chn_deinit(VPSS_GRP VpssGrp, VPSS_CHN VpssChn)
{
	const int result = CVI_VPSS_DisableChn(VpssGrp, VpssChn);
	if (result == CVI_SUCCESS) priv.vpss_chn_enabled[VpssChn] = false;
	return result;
}

static CVI_S32 _mmf_vpss_init_new(VPSS_GRP VpssGrp, CVI_U32 width, CVI_U32 height, PIXEL_FORMAT_E format)
{
	VPSS_GRP_ATTR_S    stVpssGrpAttr;
	CVI_S32 s32Ret = CVI_SUCCESS;

	memset(&stVpssGrpAttr, 0, sizeof(VPSS_GRP_ATTR_S));
	stVpssGrpAttr.stFrameRate.s32SrcFrameRate    = -1;
	stVpssGrpAttr.stFrameRate.s32DstFrameRate    = -1;
	stVpssGrpAttr.enPixelFormat                  = format;
	stVpssGrpAttr.u32MaxW                        = width;
	stVpssGrpAttr.u32MaxH                        = height;
	stVpssGrpAttr.u8VpssDev                      = 1;

	s32Ret = CVI_VPSS_CreateGrp(VpssGrp, &stVpssGrpAttr);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("CVI_VPSS_CreateGrp(grp:%d) retry(%#x)!\n", VpssGrp, s32Ret);
		CVI_VPSS_DestroyGrp(VpssGrp);

		s32Ret = CVI_VPSS_CreateGrp(VpssGrp, &stVpssGrpAttr);
		if (s32Ret != CVI_SUCCESS) {
			SAMPLE_PRT("CVI_VPSS_CreateGrp(grp:%d) failed with %#x!\n", VpssGrp, s32Ret);
			return CVI_FAILURE;
		}
	}

	s32Ret = CVI_VPSS_ResetGrp(VpssGrp);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("CVI_VPSS_ResetGrp(grp:%d) failed with %#x!%d\n", VpssGrp, s32Ret, CVI_ERR_VPSS_ILLEGAL_PARAM);
		CVI_VPSS_DestroyGrp(VpssGrp);
		return CVI_FAILURE;
	}
	s32Ret = _mmf_vpss_set_source_colour(VpssGrp, _mmf_vpss_true_rgb);
	if (s32Ret != CVI_SUCCESS) {
		CVI_VPSS_DestroyGrp(VpssGrp);
		return s32Ret;
	}

	s32Ret = CVI_VPSS_StartGrp(VpssGrp);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("CVI_VPSS_StartGrp failed with %#x\n", s32Ret);
		// The caller leaves vi_is_inited false, so teardown would not see it.
		CVI_VPSS_DestroyGrp(VpssGrp);
		return CVI_FAILURE;
	}
	return s32Ret;
}

int mmf_vi_init(void)
{
	if (priv.vi_is_inited) {
		return 0;
	}

	CVI_S32 s32Ret = CVI_SUCCESS;
	// The group reads what the VI writes: packed UYVY, or NV21 in 4:2:0 capture.
	s32Ret = _mmf_vpss_init_new(0, priv.vi_size.u32Width, priv.vi_size.u32Height,
		vi_yuv420_running ? PIXEL_FORMAT_NV21 : PIXEL_FORMAT_UYVY);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("_mmf_vpss_init_new failed. s32Ret: 0x%x !\n", s32Ret);
		priv.vi_is_inited = false;
		return s32Ret;
	}

	priv.vi_is_inited = true;

	return s32Ret;
}

static int mmf_vi_deinit(void)
{
	if (!priv.vi_is_inited) {
		return 0;
	}

	const int released = _mmf_release_all_vi_frames();
	if (released != CVI_SUCCESS) return released;
	// A picture VPSS did not take back stays the reader's when the group goes
	// (and its pool cannot be destroyed): return it first, as the VI frames.
	if (picture_frame_held) {
		if (CVI_VPSS_ReleaseChnFrame(0, MMF_PICTURE_CHN, &picture_frame) != CVI_SUCCESS) return CVI_FAILURE;
		picture_frame_held = false;
	}
	CVI_S32 s32Ret = CVI_SUCCESS;
	s32Ret = _mmf_vpss_deinit_new(0);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("_mmf_vpss_deinit_new failed with %#x!\n", s32Ret);
		return CVI_FAILURE;
	}
	// The group and its channels are gone, and with them the picture
	// pool's attachment; the pool itself is destroyed now.
	picture_pool_attached = false;
	_mmf_release_picture_pool();

	priv.vi_is_inited = false;

	return s32Ret;
}

static int _mmf_add_vi_channel(int ch, int width, int height, int format, int buffers = 4, int queue_depth = 2) {
 if (buffers < 2 || buffers > 4 || queue_depth < 1 || queue_depth >= buffers) return CVI_FAILURE;
 if (ch < 0 || ch >= MMF_VI_MAX_CHN) return CVI_FAILURE;
 // Do not add a producer while a previous channel still owns cleanup stages.
 for (int i = 0; i < MMF_VI_MAX_CHN; ++i)
  if (priv.vi_chn_stopping[i]) return CVI_ERR_VENC_BUSY;
	uint32_t pool_size_out = 0;
	int pool_id = -1;

	if (!priv.mmf_used_cnt) {
		printf("%s: maix multi-media or vi not inited\n", __func__);
		return -1;
	}

	if (!priv.vi_is_inited) {
		if (0 != mmf_vi_init()) {
			printf("mmf_vi_init failed!\r\n");
			return -1;
		}
	}

	if (width <= 0 || height <= 0) {
		printf("invalid width or height\n");
		return -1;
	}

	if (format != PIXEL_FORMAT_NV21 && format != PIXEL_FORMAT_NV16) {
		printf("invalid format\n");
		return -1;
	}

	if (priv.vi_chn_is_inited[ch]) {
		printf("vi ch %d already open\n", ch);
		return -1;
	}

	CVI_S32 s32Ret = CVI_SUCCESS;
	// Keep active geometry exact; VB allocation and VIDEO_FRAME strides own padding.
	const int width_out = width;
	const int height_out = height;
	const int fps = nanokvm::capture_rate_limit(width_out, height_out);
	int depth = queue_depth;
	PIXEL_FORMAT_E format_out = (PIXEL_FORMAT_E)format;
	bool mirror = !g_priv.vi_hmirror[ch];
	bool flip = !g_priv.vi_vflip[ch];
	s32Ret = _mmf_vpss_chn_deinit(0, ch);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("_mmf_vpss_chn_deinit failed with %#x!\n", s32Ret);
		return CVI_FAILURE;
	}

	s32Ret = _mmf_vpss_chn_init(0, ch, width_out, height_out, format_out, fps, depth, mirror, flip);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("_mmf_vpss_chn_init failed with %#x!\n", s32Ret);
		return CVI_FAILURE;
	}

 // Channel initialization succeeded: retain ownership even if binding,
 // pool creation or attachment later fails. The delete path owns rollback.
 priv.vi_chn_is_inited[ch] = true;
 priv.vi_chn_stopping[ch] = true;
 priv.vi_chn_disabled[ch] = false;
 priv.vi_chn_pool_id[ch] = VB_INVALID_POOLID;
 priv.vi_pool_detached[ch] = priv.vi_pool_reclaimed[ch] = false;
 // An existing direct output may have disconnected the shared input.
 s32Ret = _mmf_vi_bind_vpss(true);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("vi bind vpss failed. s32Ret: 0x%x !\n", s32Ret);
		goto _need_deinit_vpss_chn;
	}

	pool_size_out = _picture_block_bytes(width_out, height_out, (PIXEL_FORMAT_E)format_out);
	// Four surfaces cover two queued outputs, the encoder lease and the producer.
	pool_id = _create_vb_pool(pool_size_out, buffers);
	if (pool_id < 0 && buffers > 3) {
		pool_id = _create_vb_pool(pool_size_out, 3);
	}
	if (pool_id < 0 && buffers > 2) {
		// Keep capture usable on profiles with a smaller reserved video heap.
		pool_id = _create_vb_pool(pool_size_out, 2);
	}
	if (pool_id < 0) {
		printf("[%s][%d]_create_vb_pool failed, id %d\n", __func__, __LINE__, pool_id);
		note_video_memory(true);
		goto _need_deinit_vpss_chn;
	}

	priv.vi_chn_pool_id[ch] = pool_id;
	s32Ret = CVI_VPSS_AttachVbPool(0, ch, pool_id);
	if (s32Ret != CVI_SUCCESS) {
		SAMPLE_PRT("CVI_VPSS_AttachVbPool failed. s32Ret: 0x%x !\n", s32Ret);
		goto _need_deinit_vpss_chn;
	}

 priv.vi_chn_stopping[ch] = false;
 return CVI_SUCCESS;
_need_deinit_vpss_chn:
 // Failed rollback remains visible through the channel owner and is retried
 // by full cleanup. Never make that slot reusable before all stages succeed.
 mmf_del_vi_channel(ch);
 return CVI_FAILURE;
}

static int add_capture_output(int ch, int width, int height, int format, int buffers, int queue_depth, bool jpeg) {
    if (ch < 0 || ch >= MMF_VI_MAX_CHN || priv.vi_chn_is_inited[ch]) return CVI_FAILURE;
    vi_jpeg_output[ch] = jpeg;
    const int result = _mmf_add_vi_channel(ch, width, height, format, buffers, queue_depth);
    if (!result) { priv.vi_buffers[ch] = buffers; priv.vi_queue_depth[ch] = queue_depth; }
    return result;
}

int mmf_add_vi_channel_configured(int ch, int width, int height, int format, int buffers, int depth) {
    // Existing clients use this entry point for their dedicated NV16 JPEG output.
    return add_capture_output(ch, width, height, format, buffers, depth, format == PIXEL_FORMAT_NV16);
}

int mmf_add_jpeg_channel_configured(int ch, int width, int height, int format, int buffers, int depth) {
    return add_capture_output(ch, width, height, format, buffers, depth, true);
}

int mmf_del_vi_channel(int ch) {
 MMF_JPG_TEARDOWN;
 if (ch < 0 || ch >= MMF_VI_MAX_CHN) return CVI_FAILURE;
 if (!priv.vi_chn_is_inited[ch]) return CVI_SUCCESS;
 priv.vi_chn_stopping[ch] = true;
 int result = _mmf_release_vi_frame(ch);
 if (result != CVI_SUCCESS) return result;
 if (!priv.vi_chn_disabled[ch]) {
  result = _mmf_vpss_set_chn_enabled(ch, false);
  if (result != CVI_SUCCESS) return result;
  priv.vi_chn_disabled[ch] = true;
 }
 if (vi_direct[ch]) {
  vi_direct[ch] = false;
  vi_direct_venc = -1;
 }
 vpss_chn_max_fps[ch] = 0; // a reopened channel may feed video
 result = _destroy_vb_pool(priv.vi_chn_pool_id[ch]);
 if (result != CVI_SUCCESS) return result;
 // The disabled channel forgets the destroyed pool. A reopen enables the
 // channel before it attaches the new pool; with the old binding the driver
 // would ask a dead pool for blocks, or another channel's pool that reused
 // its id. Unbound, the channel starts as on its first open after boot.
 // Detaching only changes the binding; it fails only without the group,
 // which then holds no binding either.
 (void)CVI_VPSS_DetachVbPool(0, ch);
 priv.vi_chn_pool_id[ch] = VB_INVALID_POOLID;
 priv.vi_pool_detached[ch] = priv.vi_pool_reclaimed[ch] = false;
 priv.vi_chn_is_inited[ch] = false;
 priv.vi_chn_stopping[ch] = false;
 priv.vi_chn_disabled[ch] = false;
 return CVI_SUCCESS;
}

static int mmf_del_vi_channel_all(void) {
	for (int i = 0; i < MMF_VI_MAX_CHN; i++) {
		if (priv.vi_chn_is_inited[i] == true) {
			const int result = mmf_del_vi_channel(i);
			if (result != CVI_SUCCESS) return result;
		}
	}
	return 0;
}

bool mmf_vi_chn_is_open(int ch) {
	if (ch < 0 || ch >= MMF_VI_MAX_CHN) {
		return false;
	}

	return priv.vi_chn_is_inited[ch] && !priv.vi_chn_stopping[ch];
}

int mmf_reset_vi_channel(int ch, int width, int height, int format)
{
	MMF_JPG_TEARDOWN;
	if (ch < 0 || ch >= MMF_VI_MAX_CHN) return CVI_FAILURE;
    const int buffers = priv.vi_buffers[ch], depth = priv.vi_queue_depth[ch];
	const int result = mmf_del_vi_channel(ch);
	if (result != CVI_SUCCESS) return result;
	return add_capture_output(ch, width, height, format, buffers, depth, vi_jpeg_output[ch]);
}

int mmf_vi_frame_pop_nv21(int ch, mmf_nv21_view_t *view)
{
    if (!view || ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_chn_is_inited[ch] || priv.vi_chn_stopping[ch]) return -1;
    if (!vi_jpeg_output[ch] && _mmf_vi_direct_yield(ch) != CVI_SUCCESS) return -1; // CPU readers need NV21
    int len = 0, width = 0, height = 0, format = 0;
    if (_mmf_acquire_vi_frame(ch, &len, &width, &height, &format) != 0) return -1;
    const VIDEO_FRAME_S *frame = &priv.vi_frame[ch].stVFrame;
    // _mmf_map_vi_frame maps contiguous VB storage. Check that contract before
    // exposing its chroma plane, and retain the actual strides/plane offset.
    const bool valid = format == PIXEL_FORMAT_NV21 && width > 0 && height > 0
        && width % 2 == 0 && height % 2 == 0
        && frame->u32Stride[0] >= (CVI_U32)width && frame->u32Stride[1] >= (CVI_U32)width
        && (CVI_U64)frame->u32Stride[0] * height <= frame->u32Length[0]
        && (CVI_U64)frame->u32Stride[1] * (height / 2) <= frame->u32Length[1]
        && frame->u64PhyAddr[0] <= UINT64_MAX - frame->u32Length[0]
        && frame->u64PhyAddr[1] == frame->u64PhyAddr[0] + frame->u32Length[0]
        && frame->u32Length[2] == 0;
    if (!valid) {
        _mmf_release_vi_frame(ch);
        return -1;
    }
    uint8_t *data = (uint8_t *)_mmf_map_vi_frame(ch);
    if (!data) {
        _mmf_release_vi_frame(ch);
        return -1;
    }
    *view = {data, (uint32_t)len, (uint32_t)width, (uint32_t)height,
             frame->u32Stride[0], frame->u32Stride[1], frame->u32Length[0]};
    return 0;
}

int mmf_vi_chn_set_enabled(int ch, int enable) {
    if (!mmf_vi_chn_is_open(ch)) return CVI_FAILURE;
    // Direct readers have no VPSS demand, even when their capture is enabled.
    return _mmf_vpss_set_chn_enabled(ch, enable && !vi_direct[ch]);
}

int mmf_vi_drop_pending(int ch) {
    // A JPEG reader can own a frame slot outside vi_mutex. Do not inspect or
    // drain that slot concurrently, and do not stall video waiting for JPEG.
    std::unique_lock<std::recursive_mutex> jpeg(jpg_hold_mutex, std::try_to_lock);
    if (!jpeg.owns_lock()) return MMF_VI_OUTPUT_LEASED;
    if (ch < 0 || ch >= MMF_VI_MAX_CHN || !mmf_vi_chn_is_open(ch)) return CVI_FAILURE;
    // Never replace a DMA lease still referenced by an encoder. That is not a
    // failure: the leasing consumer is mid-frame and releases it itself.
    if (priv.vi_frame_valid[ch]) return MMF_VI_OUTPUT_LEASED;
    VIDEO_FRAME_INFO_S *frame = &priv.vi_frame[ch];
    // A direct output owns the video reader's latest/next VI frame. Draining
    // it here would discard that frame once per MJPEG read.
    if (vi_direct[ch]) return CVI_SUCCESS;
    const int result = CVI_VPSS_GetChnFrame(0, ch, frame, 0);
    if (result == CVI_ERR_VPSS_BUF_EMPTY) return CVI_SUCCESS;
    if (result != CVI_SUCCESS) return result;
    priv.vi_frame_valid[ch] = true;
    ++vi_frame_generation[ch];
    priv.vi_frame_mapped[ch] = false;
    priv.vi_frame_deferred[ch] = false;
    return _mmf_release_vi_frame(ch);
}

int mmf_vi_frame_age_us(int ch)
{
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_frame_valid[ch]) return -1;
	// The driver stamps a frame with the monotonic clock when it is complete.
	const uint64_t pts = priv.vi_frame[ch].stVFrame.u64PTS;
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	const uint64_t now = (uint64_t)time.tv_sec * 1000000 + time.tv_nsec / 1000;
	// Anything else than a recent moment is not that clock.
	return pts != 0 && pts <= now && now - pts < 1000000 ? (int)(now - pts) : -1;
}

int mmf_vi_frame_pop_native(int ch, int *len, int *width, int *height, int *format) {
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_chn_is_inited[ch] || priv.vi_chn_stopping[ch]) {
		return -1;
	}
	if (len == NULL || width == NULL || height == NULL || format == NULL) {
		printf("invalid param\n");
		return -1;
	}
	if (_mmf_acquire_vi_frame(ch, len, width, height, format) != 0) {
		return -1;
	}
	priv.vi_frame_deferred[ch] = true;
	return 0;
}

int mmf_vi_chn_direct(int ch) {
	return ch >= 0 && ch < MMF_VI_MAX_CHN && vi_direct[ch];
}

int mmf_vi_frame_pop_jpeg(int ch, int *len, int *width, int *height, int *format) {
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_chn_is_inited[ch] || priv.vi_chn_stopping[ch]
		|| len == NULL || width == NULL || height == NULL || format == NULL) {
		return -1;
	}
	_mmf_vi_direct_recheck();
	if (!vi_direct[ch] || !vi_yuv420_running || vi_yuv420_refused)
		return mmf_vi_frame_pop_native(ch, len, width, height, format);
	if (_mmf_release_jpeg_lease() != CVI_SUCCESS) return -1;
	if (CVI_VI_GetChnFrame(0, 0, &vi_jpeg_frame, 1000) != CVI_SUCCESS) {
		memset(&vi_jpeg_frame, 0, sizeof(vi_jpeg_frame));
		return -1;
	}
	vi_jpeg_ch = ch;
	const VIDEO_FRAME_S *v = &vi_jpeg_frame.stVFrame;
	if (!_mmf_vi_nv21_layout_ok(v)) {
		_mmf_release_jpeg_lease();
		return -1;
	}
	*len = (int)(v->u32Length[0] + v->u32Length[1]);
	*width = v->u32Width;
	*height = v->u32Height;
	*format = PIXEL_FORMAT_NV21;
	return 0;
}

int mmf_vi_frame_pop_own(int ch, int *len, int *width, int *height, int *format) {
	// Outside the capture lock: only this output's frame slot, no shared
	// direct-path state (the recheck runs on the capture lock's reads).
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_chn_is_inited[ch] || priv.vi_chn_stopping[ch]
		|| vi_direct[ch] || len == NULL || width == NULL || height == NULL || format == NULL) {
		return -1;
	}
	if (_mmf_acquire_vi_frame(ch, len, width, height, format, 1000, false) != 0) return -1;
	priv.vi_frame_deferred[ch] = true;
	own_jpeg_channel = ch;
	own_jpeg_generation = vi_frame_generation[ch];
	return 0;
}

int mmf_vi_frame_leased(int ch) {
	return ch >= 0 && ch < MMF_VI_MAX_CHN && ch == own_jpeg_channel
		&& vi_frame_generation[ch] == own_jpeg_generation
		&& priv.vi_frame_valid[ch] && priv.vi_frame_deferred[ch];
}

int mmf_vi_frame_try_pop_native(int ch, int timeout_ms, int *len, int *width, int *height, int *format) {
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_chn_is_inited[ch] || priv.vi_chn_stopping[ch]
		|| len == NULL || width == NULL || height == NULL || format == NULL) {
		return -1;
	}
	if (_mmf_acquire_vi_frame(ch, len, width, height, format, timeout_ms) != 0) {
		return -1;
	}
	priv.vi_frame_deferred[ch] = true;
	return 0;
}

void mmf_vi_frame_free(int ch) {
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_frame_valid[ch]) {
		return;
	}
	priv.vi_frame_deferred[ch] = true;
}

void mmf_vi_frame_release(int ch) {
	if (ch < 0 || ch >= MMF_VI_MAX_CHN) {
		return;
	}
	if (vi_jpeg_ch == ch) {
		_mmf_release_jpeg_lease();
		return;
	}
	_mmf_release_vi_frame(ch);
}

/*
 * The JPEG bitstream buffer. Without a size the driver allocates 9 MiB of
 * the video heap for any picture (LARGE_STREAM_BUF_SIZE, 4096x2304), while
 * a 2560x1440 frame of a desktop is well under 1 MiB. Half a byte per pixel
 * (1.76 MiB at 2560x1440, 1 MiB at 1920x1080) holds every frame seen; a
 * larger one is not lost: on INT_JPU_BIT_BUF_FULL the driver saves the
 * filled part and continues (cviJpgEncBufFullSaveStream).
 */
static CVI_U32 jpeg_stream_buffer(int w, int h)
{
	const venc_tuning_t &t = venc_tuning;
	CVI_U32 bytes = t.jpeg_buf_kb > 0 ? (CVI_U32)t.jpeg_buf_kb << 10 : (CVI_U32)w * (CVI_U32)h / 2;
	if (t.jpeg_buf_kb <= 0) bytes = MAX(bytes, 512u << 10);
	return (bytes + 0x3ff) & ~0x3ffu; // the driver needs a multiple of 1 KiB
}

// The encoder takes Qfactor 50 as the mark of a custom quantization table
// and refuses it (Q_TABLE_CUSTOM in cvi_venc.c): a failed frame, which the
// MJPEG reader took for a broken 4:2:2 path and fell back to 4:2:0 until a
// restart. The adaptive MJPEG quality passes 50 on its way down; 51 looks
// the same.
static int _mmf_jpg_qfactor(int quality)
{
	return quality == 50 ? 51 : quality;
}

static int mmf_enc_jpg_init(int ch, int w, int h, int format, int quality)
{
	if (priv.enc_jpg_is_init)
		return 0;

    if (ch < 0 || ch >= MMF_VENC_MAX_CHN || w <= 0 || h <= 0
        || w > UINT16_MAX || h > UINT16_MAX || quality < 20 || quality > 99
        || (format != PIXEL_FORMAT_NV21 && format != PIXEL_FORMAT_NV16) || w % 2 || h % 2) {
        printf("Invalid JPEG channel, size, format or quality\n");
		return -1;
	}

	if (mmf_init()) {
		return -1;
	}

	CVI_S32 s32Ret = CVI_SUCCESS;

	VENC_CHN_ATTR_S stVencChnAttr;
	memset(&stVencChnAttr, 0, sizeof(VENC_CHN_ATTR_S));
	stVencChnAttr.stVencAttr.enType = PT_JPEG;
	stVencChnAttr.stVencAttr.u32BufSize = jpeg_stream_buffer(w, h);
	stVencChnAttr.stVencAttr.u32MaxPicWidth = w;
	stVencChnAttr.stVencAttr.u32MaxPicHeight = h;
	stVencChnAttr.stVencAttr.u32PicWidth = w;
	stVencChnAttr.stVencAttr.u32PicHeight = h;
	stVencChnAttr.stVencAttr.bEsBufQueueEn = CVI_FALSE;
	stVencChnAttr.stVencAttr.bIsoSendFrmEn = CVI_FALSE;
	stVencChnAttr.stVencAttr.bByFrame = 1;
	stVencChnAttr.stRcAttr.enRcMode = VENC_RC_MODE_MJPEGFIXQP;

	s32Ret = CVI_VENC_CreateChn(ch, &stVencChnAttr);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_CreateChn [%d] failed with %#x\n", ch, s32Ret);
		return s32Ret;
	}

	VENC_JPEG_PARAM_S stJpegParam;
	memset(&stJpegParam, 0, sizeof(VENC_JPEG_PARAM_S));
	s32Ret = CVI_VENC_GetJpegParam(ch, &stJpegParam);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_GetJpegParam failed with %#x\n", s32Ret);
		_mmf_jpg_destroy(ch);
		return s32Ret;
	}
	stJpegParam.u32Qfactor = _mmf_jpg_qfactor(quality);
	s32Ret = CVI_VENC_SetJpegParam(ch, &stJpegParam);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_SetJpegParam failed with %#x\n", s32Ret);
		_mmf_jpg_destroy(ch);
		return s32Ret;
	}

	// Native semi-planar frames already own their VPSS buffer; a copy
	// buffer is allocated only by the copied fallback (_mmf_jpg_push_copy).
	priv.enc_jpg_input_pool_id = VB_INVALID_POOLID;

	VENC_RECV_PIC_PARAM_S stRecvParam;
	stRecvParam.s32RecvPicNum = -1;
	s32Ret = CVI_VENC_StartRecvFrame(ch, &stRecvParam);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_StartRecvPic failed with %#x\n", s32Ret);
		// Not yet owned by enc_jpg_is_init: destroy it here, so that no
		// vendor channel outlives its bookkeeping.
		_mmf_jpg_destroy(ch);
		return CVI_FAILURE;
	}

	if (priv.enc_jpg_frame) {
		_mmf_free_frame(priv.enc_jpg_frame);
		priv.enc_jpg_frame = NULL;
	}

	priv.enc_jpg_frame_w = w;
	priv.enc_jpg_frame_h = h;
	priv.enc_jpg_frame_fmt = format;
	priv.enc_jpg_quality = _mmf_jpg_qfactor(quality);
	priv.enc_jpg_is_init = 1;
	priv.enc_jpg_running = 0;

	return s32Ret;
}

int mmf_enc_jpg_deinit(int ch)
{
	MMF_JPG_TEARDOWN;
	if (!priv.enc_jpg_is_init)
		return 0;

	CVI_S32 s32Ret = CVI_SUCCESS;

	if (!mmf_enc_jpg_pop(ch, NULL, NULL)) {
		mmf_enc_jpg_free(ch);
	}

	s32Ret = CVI_VENC_StopRecvFrame(ch);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_StopRecvPic failed with %d\n", s32Ret);
	}

	s32Ret = CVI_VENC_ResetChn(ch);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_ResetChn vechn[%d] failed with %#x!\n",
				ch, s32Ret);
	}

	s32Ret = CVI_VENC_DestroyChn(ch);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_DestroyChn [%d] failed with %d\n", ch, s32Ret);
		priv.enc_jpg_destroy_failed = true;
		priv.enc_jpg_destroy_ch = ch;
	}

	if (priv.enc_jpg_frame) {
		_mmf_free_frame(priv.enc_jpg_frame);
		priv.enc_jpg_frame = NULL;
	}

	_destroy_vb_pool(priv.enc_jpg_input_pool_id);
	priv.enc_jpg_input_pool_id = VB_INVALID_POOLID;

	if (mmf_try_deinit(false)) {
		return -1;
	}

	priv.enc_jpg_frame_w = 0;
	priv.enc_jpg_frame_h = 0;
	priv.enc_jpg_frame_fmt = 0;
	priv.enc_jpg_quality = -1;
	priv.enc_jpg_is_init = 0;
	priv.enc_jpg_running = 0;

	return s32Ret;
}

static int _mmf_jpg_update_quality(int ch, int quality)
{
    if (!priv.enc_jpg_is_init || priv.enc_jpg_running || ch < 0 || ch >= MMF_VENC_MAX_CHN
        || quality < 20 || quality > 99) return CVI_FAILURE;
    quality = _mmf_jpg_qfactor(quality);
    if (priv.enc_jpg_quality == quality) return CVI_SUCCESS;
    VENC_JPEG_PARAM_S params{};
    int ret = CVI_VENC_GetJpegParam(ch, &params);
    if (ret != CVI_SUCCESS) return ret;
    params.u32Qfactor = quality;
    ret = CVI_VENC_SetJpegParam(ch, &params);
    // Keep the previous value after failure, so the next frame retries.
    if (ret == CVI_SUCCESS) priv.enc_jpg_quality = quality;
    return ret;
}

static int _mmf_jpg_push_copy(int ch, uint8_t *data, int w, int h, int format, int quality,
                              const VIDEO_FRAME_INFO_S *source)
{
    if (ch < 0 || ch >= MMF_VENC_MAX_CHN || !data || w <= 0 || h <= 0 || format != PIXEL_FORMAT_NV21)
        return CVI_FAILURE;
    if (priv.enc_jpg_running) return CVI_FAILURE;
    if (!priv.enc_jpg_is_init || priv.enc_jpg_frame_w != w || priv.enc_jpg_frame_h != h
        || priv.enc_jpg_frame_fmt != format) {
        const int stopped = mmf_enc_jpg_deinit(ch);
        if (stopped != CVI_SUCCESS) return stopped;
        const int started = mmf_enc_jpg_init(ch, w, h, format, quality);
        if (started != CVI_SUCCESS) return started;
    }
    const int updated = _mmf_jpg_update_quality(ch, quality);
    if (updated != CVI_SUCCESS) return updated;
    if (!priv.enc_jpg_frame) {
        bool created = false;
        if (priv.enc_jpg_input_pool_id == (int)VB_INVALID_POOLID) {
            const uint32_t size = COMMON_GetPicBufferSize(w, h, (PIXEL_FORMAT_E)format,
                DATA_BITWIDTH_8, COMPRESS_MODE_NONE, DEFAULT_ALIGN);
            const int pool = _create_vb_pool(size, 1);
            if (pool < 0) return CVI_FAILURE;
            priv.enc_jpg_input_pool_id = pool;
            created = true;
        }
        priv.enc_jpg_frame = _mmf_alloc_frame(priv.enc_jpg_input_pool_id, {(CVI_U32)w, (CVI_U32)h},
                                             (PIXEL_FORMAT_E)format);
        if (!priv.enc_jpg_frame) {
            if (created) {
                _destroy_vb_pool(priv.enc_jpg_input_pool_id);
                priv.enc_jpg_input_pool_id = VB_INVALID_POOLID;
            }
            return CVI_FAILURE;
        }
    }
    const int copied = source
        ? nanokvm::media::copy_mapped_nv21_and_flush(priv.enc_jpg_frame, source, data)
        : nanokvm::media::copy_packed_and_flush(priv.enc_jpg_frame, data, w, h, (PIXEL_FORMAT_E)format);
    if (copied != CVI_SUCCESS) return copied;
    const int sent = CVI_VENC_SendFrame(ch, priv.enc_jpg_frame, 1000);
    if (sent == CVI_SUCCESS) priv.enc_jpg_running = 1;
    return sent;
}

int mmf_enc_jpg_push_with_quality(int ch, uint8_t *data, int w, int h, int format, int quality)
{
    return _mmf_jpg_push_copy(ch, data, w, h, format, quality, NULL);
}

/*
 * The copied-frame fallbacks (_mmf_venc_push_copy, _mmf_jpg_push_copy) take a
 * whole picture of the video pool: 5.3 MiB at 2560x1440, 11.9 MiB at
 * 3840x2160. The pools are sized for the native path, so a copy buffer is
 * released as soon as the native path sends a frame again; one that stayed
 * would leave no room for MJPEG next to the video encoder. Both helpers run
 * only while the encoder does not hold the copied frame: the JPEG one is
 * called when the encoder is idle or has just taken a native frame.
 */
static int _mmf_release_venc_copy(int ch) {
    venc_info_t *info = &priv.venc[ch];
    if (!info->is_inited || info->is_running || priv.venc_stream_acquired[ch]) return CVI_SUCCESS;
    if (info->capture_frame) {
        const int released = _mmf_free_frame(info->capture_frame);
        info->capture_frame = NULL;
        if (released != CVI_SUCCESS) return released;
    }
    if (info->pool_id != VB_INVALID_POOLID) {
        const int released = _destroy_vb_pool(info->pool_id);
        if (released != CVI_SUCCESS) return released;
        info->pool_id = VB_INVALID_POOLID;
    }
    return CVI_SUCCESS;
}

static int _mmf_release_jpg_copy(void) {
    if (!priv.enc_jpg_is_init || priv.enc_jpg_frame_fmt != PIXEL_FORMAT_NV21) return CVI_SUCCESS;
    if (priv.enc_jpg_frame) {
        const int released = _mmf_free_frame(priv.enc_jpg_frame);
        priv.enc_jpg_frame = NULL;
        if (released != CVI_SUCCESS) return released;
    }
    if (priv.enc_jpg_input_pool_id != (int)VB_INVALID_POOLID) {
        const int released = _destroy_vb_pool(priv.enc_jpg_input_pool_id);
        if (released != CVI_SUCCESS) return released;
        priv.enc_jpg_input_pool_id = VB_INVALID_POOLID;
    }
    return CVI_SUCCESS;
}

int mmf_enc_jpg_push_vi_with_quality(int ch, int vi_ch, int quality)
{
	const bool jpeg_lease = vi_ch >= 0 && vi_jpeg_ch == vi_ch;
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || vi_ch < 0 || vi_ch >= MMF_VI_MAX_CHN
		|| (!jpeg_lease && (!priv.vi_frame_valid[vi_ch] || !priv.vi_frame_deferred[vi_ch]))) {
		printf("Invalid native JPEG frame. venc:%d vi:%d\r\n", ch, vi_ch);
		return -1;
	}
    if (priv.enc_jpg_running) return CVI_FAILURE;
	// A JPEG reader on a packed VI-direct output: hand it back to VPSS. A
	// packed frame fails below; the next one is a VPSS frame again.
	if (!jpeg_lease && !vi_jpeg_output[vi_ch] && _mmf_jpeg_reader_yields() && _mmf_vi_direct_yield(vi_ch) != CVI_SUCCESS)
		return -1;

	VIDEO_FRAME_INFO_S *frame = jpeg_lease ? &vi_jpeg_frame : &priv.vi_frame[vi_ch];
	int width = frame->stVFrame.u32Width;
	int height = frame->stVFrame.u32Height;
	int format = frame->stVFrame.enPixelFormat;
	if (format != PIXEL_FORMAT_NV21 && format != PIXEL_FORMAT_NV16) {
		printf("Unsupported native JPEG format:%d\r\n", format);
		return -1;
	}

	if (!priv.enc_jpg_is_init || priv.enc_jpg_frame_w != width
		|| priv.enc_jpg_frame_h != height || priv.enc_jpg_frame_fmt != format) {
        const int stopped = mmf_enc_jpg_deinit(ch);
        if (stopped != CVI_SUCCESS) return stopped;
		int ret = mmf_enc_jpg_init(ch, width, height, format, quality);
		if (ret != CVI_SUCCESS) {
			return ret;
		}
	}

    const int updated = _mmf_jpg_update_quality(ch, quality);
    if (updated != CVI_SUCCESS) return updated;
	CVI_S32 s32Ret = CVI_VENC_SendFrame(ch, frame, 1000);
	if (s32Ret != CVI_SUCCESS) {
        // The stride-aware copied fallback accepts NV21 only. Never treat
        // full-height NV16 chroma as subsampled VU; the caller reverts to NV21.
        if (format == PIXEL_FORMAT_NV16 || jpeg_lease) return s32Ret;
		printf("CVI_VENC_SendFrame native JPEG failed with %#x, fallback to copy\n", s32Ret);
		uint8_t *data = (uint8_t *)_mmf_map_vi_frame(vi_ch);
		if (data == NULL) {
			return s32Ret;
		}
		return _mmf_jpg_push_copy(ch, data, width, height, format, quality, frame);
	}

	priv.enc_jpg_running = 1;
	// The native frame is with the encoder: a copy buffer left from a
	// fallback is idle now (see _mmf_release_jpg_copy).
	if (priv.enc_jpg_frame) _mmf_release_jpg_copy();
	return s32Ret;
}

// Keep JPEG-specific storage beside the JPEG stream path. Besides making the
// ownership clearer, this avoids colliding with unrelated global VENC storage.
static VENC_PACK_S jpeg_pack_storage;

int mmf_enc_jpg_pop(int ch, uint8_t **data, int *size)
{
	CVI_S32 s32Ret = CVI_SUCCESS;
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN) {
		printf("Invalid JPEG channel:%d\r\n", ch);
		return -1;
	}
	if (!priv.enc_jpg_running) {
		return s32Ret;
	}

	memset(&jpeg_pack_storage, 0, sizeof(jpeg_pack_storage));
	priv.enc_jpeg_frame.pstPack = &jpeg_pack_storage;
	// JPEG produces one pack per frame. Go straight to the blocking call:
	// QueryStatus can still report zero immediately after SendFrame and turn
	// normal encoder latency into a spurious failure.
	s32Ret = CVI_VENC_GetStream(ch, &priv.enc_jpeg_frame, 1000);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_GetStream failed with %#x\n", s32Ret);
		priv.enc_jpeg_frame.pstPack = NULL;
		return s32Ret;
	}

	VENC_PACK_S *pack = priv.enc_jpeg_frame.pstPack;
	if (priv.enc_jpeg_frame.u32PackCount != 1 || pack->pu8Addr == NULL
		|| pack->u32Offset > pack->u32Len) {
		printf("Invalid JPEG stream pack\r\n");
		CVI_VENC_ReleaseStream(ch, &priv.enc_jpeg_frame);
		priv.enc_jpeg_frame.pstPack = NULL;
		priv.enc_jpg_running = 0;
		return -1;
	}

	if (data)
		*data = pack->pu8Addr + pack->u32Offset;
	if (size)
		*size = pack->u32Len - pack->u32Offset;

	return s32Ret;
}

int mmf_enc_jpg_free(int ch)
{
	CVI_S32 s32Ret = CVI_SUCCESS;
	if (!priv.enc_jpg_running) {
		return s32Ret;
	}

	s32Ret = CVI_VENC_ReleaseStream(ch, &priv.enc_jpeg_frame);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_ReleaseStream failed with %#x\n", s32Ret);
		return s32Ret;
	}

	if (priv.enc_jpeg_frame.pstPack) {
		priv.enc_jpeg_frame.pstPack = NULL;
	}

	priv.enc_jpg_running = 0;
	return s32Ret;
}

/*
 * JPEG of one region of a VI frame (tiled MJPEG). The region is handed to the
 * encoder as a frame of its own that points into the source picture: the
 * plane addresses move to the region's origin and the row strides stay, so
 * nothing is copied. Channels 2 and 3 serve regions (tiles and whole
 * pictures); each has a fixed picture size and is created again only when
 * its region size changes. Caller holds the frame (vi_mutex or the JPEG
 * lease) and mmf_jpg_hold.
 *
 * A submitted region whose stream never came is retired by destroying the
 * channel. Until a destroy succeeds the channel keeps its slot and the VI
 * frame it was given: releasing that frame (_mmf_release_vi_frame,
 * _mmf_release_jpeg_lease) is refused, as for a wedged video encoder, and
 * every later region or close tries the destroy again.
 */
#define MMF_JPG_REGION_FIRST_CHN 2
static struct jpg_region_t {
	bool init;
	bool retiring; // created but not reusable until destruction succeeds
	int w, h, format, quality;
	bool running; // a stream is held
	// VI channel + 1 of a frame the encoder may still read, or 0. Other
	// capture outputs inspect this while NV16 JPEG runs outside vi_mutex.
	std::atomic<int> held_vi{0};
	VENC_STREAM_S stream;
	VENC_PACK_S pack;
} jpg_regions[MMF_VENC_MAX_CHN - MMF_JPG_REGION_FIRST_CHN];

static jpg_region_t *_mmf_jpg_region(int ch)
{
	if (ch < MMF_JPG_REGION_FIRST_CHN || ch >= MMF_VENC_MAX_CHN) return NULL;
	return &jpg_regions[ch - MMF_JPG_REGION_FIRST_CHN];
}

static int _mmf_jpg_region_destroy(int ch);

static bool _mmf_jpg_region_holds(int vi_ch)
{
	bool holds = false;
	for (int ch = MMF_JPG_REGION_FIRST_CHN; ch < MMF_VENC_MAX_CHN; ++ch) {
		const jpg_region_t &region = *_mmf_jpg_region(ch);
		const int held_vi = region.held_vi.load();
		if (held_vi && held_vi - 1 == vi_ch && _mmf_jpg_region_destroy(ch) != CVI_SUCCESS)
			holds = true;
	}
	return holds;
}

static int _mmf_jpg_region_destroy(int ch)
{
	jpg_region_t *region = _mmf_jpg_region(ch);
	if (!region || !region->init) return CVI_SUCCESS;
	region->retiring = true;
	if (region->running) {
		const int released = CVI_VENC_ReleaseStream(ch, &region->stream);
		if (released != CVI_SUCCESS) printf("CVI_VENC_ReleaseStream region [%d] failed with %#x\n", ch, released);
		region->running = false;
	}
	CVI_VENC_StopRecvFrame(ch);
	CVI_VENC_ResetChn(ch);
	const int destroyed = CVI_VENC_DestroyChn(ch);
	if (destroyed != CVI_SUCCESS) {
		// The channel and any frame it holds stay; the next call retries.
		printf("CVI_VENC_DestroyChn region [%d] failed with %#x\n", ch, destroyed);
		return destroyed;
	}
	region->init = region->retiring = region->running = false;
	region->w = region->h = region->format = region->quality = 0;
	region->stream = {};
	region->pack = {};
	region->held_vi.store(0);
	return CVI_SUCCESS;
}

static int _mmf_jpg_region_init(int ch, int w, int h, int format, int quality)
{
	VENC_CHN_ATTR_S attr = {};
	attr.stVencAttr.enType = PT_JPEG;
	attr.stVencAttr.u32BufSize = jpeg_stream_buffer(w, h);
	attr.stVencAttr.u32MaxPicWidth = w;
	attr.stVencAttr.u32MaxPicHeight = h;
	attr.stVencAttr.u32PicWidth = w;
	attr.stVencAttr.u32PicHeight = h;
	attr.stVencAttr.bByFrame = 1;
	attr.stRcAttr.enRcMode = VENC_RC_MODE_MJPEGFIXQP;
	int ret = CVI_VENC_CreateChn(ch, &attr);
	if (ret != CVI_SUCCESS) return ret;
	// Own the channel as soon as it exists, including partial initialization.
	jpg_region_t *region = _mmf_jpg_region(ch);
	region->init = region->retiring = true;
	VENC_JPEG_PARAM_S param = {};
	if ((ret = CVI_VENC_GetJpegParam(ch, &param)) == CVI_SUCCESS) {
		param.u32Qfactor = _mmf_jpg_qfactor(quality);
		ret = CVI_VENC_SetJpegParam(ch, &param);
	}
	VENC_RECV_PIC_PARAM_S recv = {};
	recv.s32RecvPicNum = -1;
	if (ret == CVI_SUCCESS) ret = CVI_VENC_StartRecvFrame(ch, &recv);
	if (ret != CVI_SUCCESS) {
		_mmf_jpg_region_destroy(ch);
		return ret;
	}
	region->retiring = false;
	region->w = w;
	region->h = h;
	region->format = format;
	region->quality = _mmf_jpg_qfactor(quality);
	return CVI_SUCCESS;
}

int mmf_enc_jpg_region(int ch, int vi_ch, int x, int y, int w, int h, int quality,
                       uint8_t **data, int *size, int *recreated)
{
	if (recreated) *recreated = 0;
	jpg_region_t *slot = _mmf_jpg_region(ch);
	// Failed setup, stream release or destruction must finish before reuse.
	if (slot && (slot->retiring || slot->held_vi.load())) {
		const int destroyed = _mmf_jpg_region_destroy(ch);
		if (destroyed != CVI_SUCCESS) return destroyed;
	}
	const bool jpeg_lease = vi_ch >= 0 && vi_jpeg_ch == vi_ch;
	// x a multiple of 16 keeps the plane addresses 16-byte aligned; y even
	// keeps 4:2:0 chroma rows whole.
	if (!slot || vi_ch < 0 || vi_ch >= MMF_VI_MAX_CHN || !data || !size
		|| (!jpeg_lease && !priv.vi_frame_valid[vi_ch]) || slot->running || slot->held_vi
		|| quality < 20 || quality > 99 || x < 0 || y < 0 || w < 16 || h < 16 || x % 16 || y % 2
		|| w % 16 || h % 2)
		return -1;
	const VIDEO_FRAME_INFO_S *source = jpeg_lease ? &vi_jpeg_frame : &priv.vi_frame[vi_ch];
	const VIDEO_FRAME_S &v = source->stVFrame;
	const int format = v.enPixelFormat;
	if ((format != PIXEL_FORMAT_NV21 && format != PIXEL_FORMAT_NV16)
		|| x + w > (int)v.u32Width || y + h > (int)v.u32Height)
		return -1;
	if (slot->init && (slot->w != w || slot->h != h || slot->format != format)) {
		const int destroyed = _mmf_jpg_region_destroy(ch);
		if (destroyed != CVI_SUCCESS) return destroyed;
	}
	if (!slot->init) {
		const int ret = _mmf_jpg_region_init(ch, w, h, format, quality);
		if (ret != CVI_SUCCESS) return ret;
		if (recreated) *recreated = 1;
	}
	if (slot->quality != _mmf_jpg_qfactor(quality)) {
		VENC_JPEG_PARAM_S param = {};
		if (CVI_VENC_GetJpegParam(ch, &param) == CVI_SUCCESS) {
			param.u32Qfactor = _mmf_jpg_qfactor(quality);
			if (CVI_VENC_SetJpegParam(ch, &param) == CVI_SUCCESS) slot->quality = param.u32Qfactor;
		}
	}
	// The region as a frame of its own: plane origins move, strides stay.
	VIDEO_FRAME_INFO_S region = *source;
	VIDEO_FRAME_S &r = region.stVFrame;
	r.u32Width = w;
	r.u32Height = h;
	const CVI_U64 luma = (CVI_U64)y * v.u32Stride[0] + x;
	const CVI_U64 chroma = (CVI_U64)(format == PIXEL_FORMAT_NV21 ? y / 2 : y) * v.u32Stride[1] + x;
	r.u64PhyAddr[0] = v.u64PhyAddr[0] + luma;
	r.u64PhyAddr[1] = v.u64PhyAddr[1] + chroma;
	if (v.pu8VirAddr[0]) r.pu8VirAddr[0] = v.pu8VirAddr[0] + luma;
	if (v.pu8VirAddr[1]) r.pu8VirAddr[1] = v.pu8VirAddr[1] + chroma;
	r.s16OffsetTop = r.s16OffsetBottom = r.s16OffsetLeft = r.s16OffsetRight = 0;
	int ret = CVI_VENC_SendFrame(ch, &region, 1000);
	if (ret != CVI_SUCCESS) return ret;
	// From here the encoder may read the frame until its stream comes.
	slot->held_vi = vi_ch + 1;
	memset(&slot->pack, 0, sizeof(slot->pack));
	slot->stream = {};
	slot->stream.pstPack = &slot->pack;
	ret = CVI_VENC_GetStream(ch, &slot->stream, 1000);
	if (ret != CVI_SUCCESS) {
		// No stream: retire the submission with the channel.
		_mmf_jpg_region_destroy(ch);
		return ret;
	}
	slot->held_vi = 0;
	slot->running = true;
	if (slot->stream.u32PackCount != 1 || !slot->pack.pu8Addr || slot->pack.u32Offset > slot->pack.u32Len) {
		mmf_enc_jpg_region_free(ch);
		return -1;
	}
	*data = slot->pack.pu8Addr + slot->pack.u32Offset;
	*size = slot->pack.u32Len - slot->pack.u32Offset;
	return CVI_SUCCESS;
}

int mmf_enc_jpg_region_free(int ch)
{
	jpg_region_t *slot = _mmf_jpg_region(ch);
	if (!slot) return 0;
	if (slot->retiring) return _mmf_jpg_region_destroy(ch);
	if (!slot->running) return 0;
	const int ret = CVI_VENC_ReleaseStream(ch, &slot->stream);
	slot->running = false;
	if (ret != CVI_SUCCESS) _mmf_jpg_region_destroy(ch);
	return ret;
}

int mmf_enc_jpg_region_close(void)
{
	int result = CVI_SUCCESS;
	for (int ch = MMF_JPG_REGION_FIRST_CHN; ch < MMF_VENC_MAX_CHN; ++ch) {
		const int destroyed = _mmf_jpg_region_destroy(ch);
		if (result == CVI_SUCCESS) result = destroyed;
	}
	return result;
}

/*
 * Change map of the frames a tiled MJPEG reader sends. IVE compares a VI
 * frame with its kept copy in 16x16 blocks (SAD) and the CPU only reads one
 * byte per block. HDMI pictures carry no noise, so any difference counts, and
 * an unchanged block equals its copy: the caller copies (DMA) only the
 * regions it sends into the kept frame, the whole frame when it sends a whole
 * picture.
 * Each read compares every other row of both planes, even rows on one read
 * and odd rows on the next (the row stride doubled): luma for brightness and
 * chroma for a colour change with equal luma. A change one row high is found
 * at most one read later; anything taller is found at once. Both planes cost
 * about what every luma row alone did. Rows below the last whole block row
 * of a view are compared in a strip of their own that ends at its bottom.
 * The interleaved VU bytes of a chroma row line up with the pixel columns.
 * The images follow the frame layout. Callers serialize (the JPEG reader
 * lock) and hold the frame.
 */
// bInstant FALSE: the IVE driver sleeps until the engine's interrupt
// instead of polling with udelay; the result is in memory either way.
#define IVE_SLEEP CVI_FALSE

static struct {
	IVE_HANDLE ive;
	bool have_prev;
	int width, height, stride, chroma_stride, format;
	int chroma_rows; // the height, or half of it for NV21
	int parity;      // the chroma rows compared next: even (0) or odd (1)
	IVE_IMAGE_S prev, sad, thr, strip_sad, strip_thr;
	IVE_IMAGE_S prev_uv, uv_sad, uv_thr, uv_strip_sad, uv_strip_thr;
} tile_map;

static void _mmf_tile_map_free_images(void)
{
	for (IVE_IMAGE_S *image : {&tile_map.prev, &tile_map.sad, &tile_map.thr, &tile_map.strip_sad, &tile_map.strip_thr,
			&tile_map.prev_uv, &tile_map.uv_sad, &tile_map.uv_thr, &tile_map.uv_strip_sad, &tile_map.uv_strip_thr}) {
		if (image->u64PhyAddr[0]) CVI_SYS_FreeI(tile_map.ive, image);
		*image = {};
	}
	tile_map.have_prev = false;
	tile_map.width = tile_map.height = tile_map.stride = tile_map.chroma_stride = 0;
	tile_map.format = tile_map.chroma_rows = tile_map.parity = 0;
}

int mmf_tile_map_close(void)
{
	if (!tile_map.ive) return 0;
	_mmf_tile_map_free_images();
	CVI_IVE_DestroyHandle(tile_map.ive);
	tile_map = {};
	return 0;
}

void mmf_tile_map_reset(void)
{
	tile_map.have_prev = false;
}

// A driver without osdrv patch 0020 gives up on an operation after one tick
// (4 ms) and resets the engine in the middle of a full HD SAD (7 ms): wrong
// maps, and the SoC hung. Such a driver has no timeout_ms parameter.
static bool _mmf_ive_waits_long(void)
{
	FILE *file = fopen("/sys/module/cv181x_ive/parameters/timeout_ms", "r");
	unsigned timeout = 0;
	if (file) {
		if (fscanf(file, "%u", &timeout) != 1) timeout = 0;
		fclose(file);
	}
	return timeout >= 20;
}

static int _mmf_tile_map_images(const VIDEO_FRAME_S &v)
{
	const int width = v.u32Width, height = v.u32Height, stride = v.u32Stride[0];
	const int chroma_stride = v.u32Stride[1], format = v.enPixelFormat;
	if (tile_map.ive && tile_map.width == width && tile_map.height == height && tile_map.stride == stride
		&& tile_map.chroma_stride == chroma_stride && tile_map.format == format)
		return 0;
	if (!tile_map.ive && (!_mmf_ive_waits_long() || !(tile_map.ive = CVI_IVE_CreateHandle()))) return -1;
	_mmf_tile_map_free_images();
	const int columns = width / 16, rows = (height + 1) / 2 / 16; // whole block rows of the larger parity
	const int chroma_rows = format == PIXEL_FORMAT_NV21 ? height / 2 : height;
	const int uv_rows = (chroma_rows + 1) / 2 / 16; // whole block rows of the larger parity
	// The kept planes keep the frame's row strides, so SAD and the copy see
	// images of one layout. SAD by 16x16 blocks writes one value per block:
	// its outputs have a block's size.
	// The marks are read by the CPU, byte by byte, after every SAD: they are
	// cached (CVI_IVE_CreateImage maps uncached memory, where each byte read
	// went to DRAM). The engine writes them and the CPU only reads them, after
	// CVI_IVE_BufRequest invalidates them; the flush below writes back the
	// zeroing done at creation so no dirty line can later overwrite a map.
	if (CVI_IVE_CreateImage(tile_map.ive, &tile_map.prev, IVE_IMAGE_TYPE_U8C1, stride, height)
		|| CVI_IVE_CreateImage(tile_map.ive, &tile_map.sad, IVE_IMAGE_TYPE_U16C1, columns, rows)
		|| CVI_IVE_CreateImage_Cached(tile_map.ive, &tile_map.thr, IVE_IMAGE_TYPE_U8C1, columns, rows)
		|| CVI_IVE_CreateImage(tile_map.ive, &tile_map.strip_sad, IVE_IMAGE_TYPE_U16C1, columns, 1)
		|| CVI_IVE_CreateImage_Cached(tile_map.ive, &tile_map.strip_thr, IVE_IMAGE_TYPE_U8C1, columns, 1)
		|| CVI_IVE_CreateImage(tile_map.ive, &tile_map.prev_uv, IVE_IMAGE_TYPE_U8C1, chroma_stride, chroma_rows)
		|| CVI_IVE_CreateImage(tile_map.ive, &tile_map.uv_sad, IVE_IMAGE_TYPE_U16C1, columns, uv_rows)
		|| CVI_IVE_CreateImage_Cached(tile_map.ive, &tile_map.uv_thr, IVE_IMAGE_TYPE_U8C1, columns, uv_rows)
		|| CVI_IVE_CreateImage(tile_map.ive, &tile_map.uv_strip_sad, IVE_IMAGE_TYPE_U16C1, columns, 1)
		|| CVI_IVE_CreateImage_Cached(tile_map.ive, &tile_map.uv_strip_thr, IVE_IMAGE_TYPE_U8C1, columns, 1)
		|| CVI_IVE_BufFlush(tile_map.ive, &tile_map.thr) || CVI_IVE_BufFlush(tile_map.ive, &tile_map.strip_thr)
		|| CVI_IVE_BufFlush(tile_map.ive, &tile_map.uv_thr) || CVI_IVE_BufFlush(tile_map.ive, &tile_map.uv_strip_thr)) {
		_mmf_tile_map_free_images();
		return -1;
	}
	tile_map.width = width;
	tile_map.height = height;
	tile_map.stride = stride;
	tile_map.chroma_stride = chroma_stride;
	tile_map.format = format;
	tile_map.chroma_rows = chroma_rows;
	return 0;
}

// A plane view: rows of an image from row `first`, every `step`-th row.
static IVE_IMAGE_S _mmf_tile_view(CVI_U64 address, int stride, int width, int first, int step, int rows)
{
	IVE_IMAGE_S view = {};
	view.enType = IVE_IMAGE_TYPE_U8C1;
	view.u64PhyAddr[0] = address + (CVI_U64)first * stride;
	view.u32Stride[0] = stride * step;
	view.u32Width = width;
	view.u32Height = rows;
	return view;
}

// SAD of a view of the frame against the same view of the kept plane. Block
// row r of the view covers pixel rows [pixel_row + r * pixels, + pixels):
// a changed block marks the map rows over them (the last map row covers the
// bottom 16 rows).
static void _mmf_tile_map_sad(const IVE_IMAGE_S &previous, const IVE_IMAGE_S &frame, IVE_IMAGE_S *sad,
                              IVE_IMAGE_S *thr, uint8_t *map, int columns, int lines, int pixel_row, int pixels,
                              int *changed)
{
	IVE_IMAGE_S a = previous, b = frame;
	IVE_SAD_CTRL_S ctrl = {};
	ctrl.enMode = IVE_SAD_MODE_MB_16X16;
	ctrl.enOutCtrl = IVE_SAD_OUT_CTRL_16BIT_BOTH;
	ctrl.u16Thr = 1;
	ctrl.u8MinVal = 0;
	ctrl.u8MaxVal = 1;
	CVI_IVE_SAD(tile_map.ive, &a, &b, sad, thr, &ctrl, IVE_SLEEP);
	CVI_IVE_BufRequest(tile_map.ive, thr);
	// One byte per block at (y / 16) * stride + x / 16.
	const uint8_t *marks = (const uint8_t *)(uintptr_t)thr->u64VirAddr[0];
	for (int row = 0; row < (int)frame.u32Height / 16; ++row) {
		const int top = pixel_row + row * pixels;
		const int bottom = std::min(top + pixels, tile_map.height);
		if (top >= bottom) continue;
		for (int column = 0; column < columns; ++column) {
			if (!marks[row * thr->u32Stride[0] + column]) continue;
			for (int line = top / 16; line <= std::min((bottom - 1) / 16, lines - 1); ++line) {
				uint8_t &cell = map[line * columns + column];
				if (!cell) { cell = 1; ++*changed; }
			}
		}
	}
}

// The frame leased on vi_ch, or NULL.
static const VIDEO_FRAME_S *_mmf_tile_frame(int vi_ch)
{
	if (vi_ch < 0 || vi_ch >= MMF_VI_MAX_CHN) return NULL;
	if (vi_jpeg_ch == vi_ch) return &vi_jpeg_frame.stVFrame;
	return priv.vi_frame_valid[vi_ch] ? &priv.vi_frame[vi_ch].stVFrame : NULL;
}

bool mmf_tile_frame_supported(int vi_ch)
{
	const VIDEO_FRAME_S *v = _mmf_tile_frame(vi_ch);
	// Planar luma and chroma for the IVE and the planes the JPEG encoder takes
	// from a region (a frame straight from capture is packed 4:2:2). The
	// vendor library cannot report an IVE failure (it ignores the ioctl
	// result), so only layouts it was measured with go to the engine.
	return v && (v->enPixelFormat == PIXEL_FORMAT_NV21 || v->enPixelFormat == PIXEL_FORMAT_NV16)
		&& v->u32Width % 16 == 0 && v->u32Width >= 128 && v->u32Width <= 1920
		&& v->u32Height >= 128 && v->u32Height <= 1920 && v->u32Height % 2 == 0
		&& v->u32Stride[0] >= v->u32Width && v->u32Stride[0] % 16 == 0 && v->u64PhyAddr[0]
		&& v->u32Stride[1] >= v->u32Width && v->u32Stride[1] % 16 == 0 && v->u64PhyAddr[1];
}

int mmf_tile_map(int vi_ch, uint8_t *map, int map_size, int *cols, int *rows, int *changed)
{
	if (!map || !cols || !rows || !changed || !mmf_tile_frame_supported(vi_ch)) {
		tile_map.have_prev = false;
		return -1;
	}
	const VIDEO_FRAME_S &v = *_mmf_tile_frame(vi_ch);
	const int width = v.u32Width, height = v.u32Height;
	const int columns = width / 16, lines = (height + 15) / 16;
	if (map_size < columns * lines) {
		tile_map.have_prev = false;
		return -1;
	}
	if (_mmf_tile_map_images(v) != 0) return -1;
	if (!tile_map.have_prev) return 1;
	memset(map, 0, columns * lines);
	int count = 0;
	// Rows of one parity: block row r of a view covers plane rows from 32 r,
	// pixel rows from 32 r (luma, NV16 chroma) or 64 r (NV21 chroma).
	const int parity = tile_map.parity, scale = tile_map.format == PIXEL_FORMAT_NV21 ? 2 : 1;
	const int stride = tile_map.stride;
	const int luma_rows = (height - parity + 1) / 2, luma_whole = luma_rows / 16 * 16;
	const CVI_U64 kept = tile_map.prev.u64PhyAddr[0], current = v.u64PhyAddr[0];
	_mmf_tile_map_sad(_mmf_tile_view(kept, stride, width, parity, 2, luma_whole),
		_mmf_tile_view(current, stride, width, parity, 2, luma_whole),
		&tile_map.sad, &tile_map.thr, map, columns, lines, 0, 32, &count);
	if (luma_whole != luma_rows) {
		const int first = parity + 2 * (luma_rows - 16), top = first - parity;
		_mmf_tile_map_sad(_mmf_tile_view(kept, stride, width, first, 2, 16),
			_mmf_tile_view(current, stride, width, first, 2, 16),
			&tile_map.strip_sad, &tile_map.strip_thr, map, columns, lines, top, height - top, &count);
	}
	const int view_rows = (tile_map.chroma_rows - parity + 1) / 2, view_whole = view_rows / 16 * 16;
	const int chroma_stride = tile_map.chroma_stride;
	const CVI_U64 kept_uv = tile_map.prev_uv.u64PhyAddr[0], current_uv = v.u64PhyAddr[1];
	_mmf_tile_map_sad(_mmf_tile_view(kept_uv, chroma_stride, width, parity, 2, view_whole),
		_mmf_tile_view(current_uv, chroma_stride, width, parity, 2, view_whole),
		&tile_map.uv_sad, &tile_map.uv_thr, map, columns, lines, 0, 32 * scale, &count);
	if (view_whole != view_rows) {
		const int first = parity + 2 * (view_rows - 16), top = (first - parity) * scale;
		_mmf_tile_map_sad(_mmf_tile_view(kept_uv, chroma_stride, width, first, 2, 16),
			_mmf_tile_view(current_uv, chroma_stride, width, first, 2, 16),
			&tile_map.uv_strip_sad, &tile_map.uv_strip_thr, map, columns, lines, top, height - top, &count);
	}
	tile_map.parity ^= 1;
	*cols = columns;
	*rows = lines;
	*changed = count;
	return 0;
}

static void _mmf_tile_map_copy(CVI_U64 from, CVI_U64 to, int stride, int x, int y, int w, int h)
{
	const CVI_U64 offset = (CVI_U64)y * stride + x;
	IVE_DATA_S source = {}, target = {};
	source.u64PhyAddr = from + offset;
	source.u32Stride = stride;
	source.u32Width = w;
	source.u32Height = h;
	target.u64PhyAddr = to + offset;
	target.u32Stride = stride;
	target.u32Width = w;
	target.u32Height = h;
	IVE_DMA_CTRL_S copy = {};
	copy.enMode = IVE_DMA_MODE_DIRECT_COPY;
	CVI_IVE_DMA(tile_map.ive, &source, &target, &copy, IVE_SLEEP);
}

int mmf_tile_map_keep(int vi_ch, int x, int y, int w, int h)
{
	const VIDEO_FRAME_S *frame = _mmf_tile_frame(vi_ch);
	if (!frame || !tile_map.ive) return -1;
	const VIDEO_FRAME_S &v = *frame;
	const bool whole = x == 0 && y == 0 && w == tile_map.width && h == tile_map.height;
	if ((int)v.u32Width != tile_map.width || (int)v.u32Height != tile_map.height
		|| (int)v.u32Stride[0] != tile_map.stride || (int)v.u32Stride[1] != tile_map.chroma_stride
		|| (int)v.enPixelFormat != tile_map.format || (!whole && !tile_map.have_prev)
		|| x < 0 || y < 0 || w < 16 || h < 2 || x % 16 || w % 16 || y % 2 || h % 2
		|| x + w > tile_map.width || y + h > tile_map.height) {
		tile_map.have_prev = false;
		return -1;
	}
	const int scale = tile_map.format == PIXEL_FORMAT_NV21 ? 2 : 1;
	_mmf_tile_map_copy(v.u64PhyAddr[0], tile_map.prev.u64PhyAddr[0], tile_map.stride, x, y, w, h);
	_mmf_tile_map_copy(v.u64PhyAddr[1], tile_map.prev_uv.u64PhyAddr[0], tile_map.chroma_stride,
		x, y / scale, w, h / scale);
	if (whole) tile_map.have_prev = true;
	return 0;
}

void mmf_set_vi_hmirror(int ch, bool en)
{
	if (ch < 0 || ch >= MMF_VI_MAX_CHN) {
		printf("invalid ch %d, must be [0, %d)\r\n", ch, MMF_VI_MAX_CHN);
		return;
	}

	g_priv.vi_hmirror[ch] = en;
}

void mmf_set_vi_vflip(int ch, bool en)
{
	if (ch < 0 || ch >= MMF_VI_MAX_CHN) {
		printf("invalid ch %d, must be [0, %d)\r\n", ch, MMF_VI_MAX_CHN);
		return;
	}

	g_priv.vi_vflip[ch] = en;
}

/*
 * The stream buffer holds the encoded frames until they are fetched. A frame
 * that does not fit is dropped by the driver, which then halves the bitrate
 * and forces an IDR; 1 MiB was too small for 2560x1440 at 20 Mbit/s (IDRs of
 * 650 KB plus queued deltas). One byte per pixel (3.5 MiB at 2560x1440, 8 MiB
 * at 3840x2160) holds the largest IDR seen with room for the queue.
 */
static CVI_U32 venc_stream_buffer(const mmf_venc_cfg_t *cfg)
{
	CVI_U32 bytes = venc_tuning.buf_kb > 0 ? (CVI_U32)venc_tuning.buf_kb << 10
		: (CVI_U32)cfg->w * (CVI_U32)cfg->h;
	bytes = MAX(bytes, 1u << 20);
	bytes = MIN(bytes, 8u << 20);
	return (bytes + 0xffff) & ~0xffffu;
}

// The IDR interval in frames: venc_tuning.idr_seconds at the output rate.
static CVI_U32 venc_idr_interval(const mmf_venc_cfg_t *cfg)
{
	const int fps = cfg->output_fps > 0 ? cfg->output_fps : 30;
	const int seconds = venc_tuning.idr_seconds > 0 ? venc_tuning.idr_seconds : 10;
	return (CVI_U32)MIN(fps * seconds, 65535);
}

template <typename T>
static void _set_h26x_rate_timing(T &rate, const mmf_venc_cfg_t *cfg)
{
	rate.u32Gop = venc_idr_interval(cfg);
	rate.u32StatTime = 2;
	rate.u32SrcFrameRate = cfg->intput_fps;
	rate.fr32DstFrameRate = cfg->output_fps;
	rate.bVariFpsEn = CVI_FALSE;
}

static void _set_h26x_rc_attr(VENC_CHN_ATTR_S *attr, const mmf_venc_cfg_t *cfg)
{
	if (cfg->type == 2) {
		attr->stRcAttr.enRcMode = VENC_RC_MODE_H264CBR;
		_set_h26x_rate_timing(attr->stRcAttr.stH264Cbr, cfg);
		attr->stRcAttr.stH264Cbr.u32BitRate = cfg->bitrate;
	} else {
		attr->stRcAttr.enRcMode = VENC_RC_MODE_H265CBR;
		_set_h26x_rate_timing(attr->stRcAttr.stH265Cbr, cfg);
		attr->stRcAttr.stH265Cbr.u32BitRate = cfg->bitrate;
	}
}

template <typename T>
static void _set_h26x_rc_limits(T &param)
{
	const venc_tuning_t &t = venc_tuning;
	param.u32MinIprop = 1;
	param.u32MaxIprop = t.max_iprop;
	param.u32MaxQp = t.max_qp;
	param.u32MinQp = t.min_qp;
	param.u32MaxIQp = t.max_iqp;
	param.u32MinIQp = t.min_iqp;
	param.bQpMapEn = CVI_FALSE;
}

static void _set_h26x_cbr_limits(VENC_RC_PARAM_S *param, const mmf_venc_cfg_t *cfg)
{
	if (cfg->type == 2) {
		_set_h26x_rc_limits(param->stParamH264Cbr);
	} else {
		_set_h26x_rc_limits(param->stParamH265Cbr);
	}
}

static int _venc_init_failed(int ch, const char *stage, CVI_S32 error)
{
	fprintf(stderr, "[kvm_mmf] %s failed on VENC channel %d with %#x\n", stage, ch, error);
	fflush(stderr);
	int cleanup = mmf_del_venc_channel(ch);
	if (cleanup != 0) {
		fprintf(stderr, "[kvm_mmf] failed to unwind VENC channel %d after %s: %#x\n",
			ch, stage, cleanup);
		fflush(stderr);
	}
	return error == CVI_SUCCESS ? CVI_FAILURE : error;
}

int mmf_add_venc_channel_v3(int ch, mmf_venc_cfg_t *cfg) {
	CVI_S32 s32Ret = CVI_SUCCESS;
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || priv.venc[ch].is_used) {
		fprintf(stderr, "[kvm_mmf] invalid or busy VENC channel %d\n", ch);
		fflush(stderr);
		return -1;
	}
	if (cfg->type != 1 && cfg->type != 2) {
		fprintf(stderr, "[kvm_mmf] unsupported VENC codec type=%d\n", cfg->type);
		fflush(stderr);
		return -1;
	}
	const uint32_t coded_w = nanokvm::media::coded_size(cfg->type == 2, cfg->w);
	const uint32_t coded_h = nanokvm::media::coded_size(cfg->type == 2, cfg->h);
	// Given another size, the H.264 encoder codes zeros (green) in the rows and columns after it, whatever is in the
	// frame. Opened with whole macroblocks it reads them from the frame (_mmf_venc_send_vi), and mmf_venc_pop puts
	// the picture's size into the SPS. The H.265 driver reads them and writes the size as it is.
	const uint32_t open_w = cfg->type == 2 ? coded_w : cfg->w, open_h = cfg->type == 2 ? coded_h : cfg->h;
	VENC_CHN_ATTR_S stVencChnAttr;
	memset(&stVencChnAttr, 0, sizeof(VENC_CHN_ATTR_S));
	stVencChnAttr.stVencAttr.enType = cfg->type == 1 ? PT_H265 : PT_H264;
	stVencChnAttr.stVencAttr.u32MaxPicWidth = open_w;
	stVencChnAttr.stVencAttr.u32MaxPicHeight = open_h;
	stVencChnAttr.stVencAttr.u32BufSize = venc_stream_buffer(cfg);
	stVencChnAttr.stVencAttr.bByFrame = CVI_TRUE;
	stVencChnAttr.stVencAttr.u32PicWidth = open_w;
	stVencChnAttr.stVencAttr.u32PicHeight = open_h;
	stVencChnAttr.stVencAttr.bEsBufQueueEn = CVI_TRUE;
	stVencChnAttr.stVencAttr.bIsoSendFrmEn = CVI_TRUE;
	// High is Main with the 8x8 transform (SPS 64 00), for a viewer whose decoder was negotiated as High alone.
	if (cfg->type == 2 && cfg->h264_profile == 2) stVencChnAttr.stVencAttr.u32Profile = H264E_PROFILE_HIGH;
	stVencChnAttr.stGopAttr.enGopMode = VENC_GOPMODE_NORMALP;
	stVencChnAttr.stGopAttr.stNormalP.s32IPQpDelta = venc_tuning.ip_qp_delta;
	_set_h26x_rc_attr(&stVencChnAttr, cfg);
	s32Ret = CVI_VENC_CreateChn(ch, &stVencChnAttr);
	if (s32Ret != CVI_SUCCESS) {
		fprintf(stderr,
			"[kvm_mmf] CVI_VENC_CreateChn failed: channel=%d codec=%d "
			"size=%ux%u bitrate=%u error=%#x\n",
			ch, cfg->type, cfg->w, cfg->h, cfg->bitrate, s32Ret);
		fflush(stderr);
		return s32Ret;
	}

	// From this point on, make every failed initialization visible to teardown.
	// Otherwise a successfully created vendor channel can be orphaned while the
	// local bookkeeping still says that the channel is free.
	venc_info_t *info = (venc_info_t *)&priv.venc[ch];
	memset(info, 0, sizeof(venc_info_t));
	info->type = cfg->type;
	info->pool_id = VB_INVALID_POOLID;
	priv.venc_stream_acquired[ch] = false;
	priv.venc_input_vi_ch[ch] = -1;
	memcpy(&info->cfg, cfg, sizeof(mmf_venc_cfg_t));
	info->coded_w = coded_w;
	info->coded_h = coded_h;
	info->is_used = 1;
	info->is_inited = 1;

	// The encoder is opened by StartRecvFrame and reads the QP limits, the
	// I-frame proportion and the start QP only then; set later, they were
	// stored but never used (the stream ran on the driver defaults: QP down
	// to 1, I frames unbounded).
	// The driver writes the profile its coding tools make: it opens every H.264
	// stream with CABAC, which is Main (SPS 4d 40); with CAVLC the same stream
	// is Constrained Baseline (SPS 42 40: one slice group, no redundant
	// pictures). A viewer whose decoder was negotiated as Baseline gets that.
	if (cfg->type == 2 && cfg->h264_profile == 1) {
		VENC_H264_ENTROPY_S entropy;
		s32Ret = CVI_VENC_GetH264Entropy(ch, &entropy);
		if (s32Ret != CVI_SUCCESS) {
			return _venc_init_failed(ch, "CVI_VENC_GetH264Entropy", s32Ret);
		}
		entropy.u32EntropyEncModeI = H264E_ENTROPY_CAVLC;
		entropy.u32EntropyEncModeP = H264E_ENTROPY_CAVLC;
		s32Ret = CVI_VENC_SetH264Entropy(ch, &entropy);
		if (s32Ret != CVI_SUCCESS) {
			return _venc_init_failed(ch, "CVI_VENC_SetH264Entropy", s32Ret);
		}
	}

	VENC_RC_PARAM_S stRcParam;
	s32Ret = CVI_VENC_GetRcParam(ch, &stRcParam);
	if (s32Ret != CVI_SUCCESS) {
		return _venc_init_failed(ch, "CVI_VENC_GetRcParam", s32Ret);
	}
	// The start of a stream: the rate control begins at this QP with this much
	// initial delay. With 35 and 1000 ms, 1440p60 at 20 Mbit/s opened with
	// frames of 372, 318, 232, 172 and 169 KB (2.3 MB in the first 0.5 s,
	// beyond a Wi-Fi link); with 40 and 100 ms, 177, 111, 89, 76 and 55 KB
	// (1.6 MB), the steady 30-40 KB frames from the sixth on.
	stRcParam.s32FirstFrameStartQp = 40;
	stRcParam.s32InitialDelay = 100;
	if (venc_tuning.row_qp_delta >= 0) stRcParam.u32RowQpDelta = venc_tuning.row_qp_delta;
	if (venc_tuning.thrd_lv >= 0) stRcParam.u32ThrdLv = venc_tuning.thrd_lv;
	_set_h26x_cbr_limits(&stRcParam, cfg);
	s32Ret = CVI_VENC_SetRcParam(ch, &stRcParam);
	if (s32Ret != CVI_SUCCESS) {
		return _venc_init_failed(ch, "CVI_VENC_SetRcParam", s32Ret);
	}

	VENC_RECV_PIC_PARAM_S stRecvParam = {0};
	stRecvParam.s32RecvPicNum = -1;
	s32Ret = CVI_VENC_StartRecvFrame(ch, &stRecvParam);
	if (s32Ret != CVI_SUCCESS) {
		return _venc_init_failed(ch, "CVI_VENC_StartRecvFrame", s32Ret);
	}

	VENC_FRAMELOST_S stFL;
	s32Ret = CVI_VENC_GetFrameLostStrategy(ch, &stFL);
	if (s32Ret != CVI_SUCCESS) {
		return _venc_init_failed(ch, "CVI_VENC_GetFrameLostStrategy", s32Ret);
	}
	fprintf(stderr,
		"[kvm_mmf] VENC channel %d frame-loss defaults: codec=%d open=%d threshold=%u mode=%d gap=%u\n",
		ch, cfg->type, stFL.bFrmLostOpen, stFL.u32FrmLostBpsThr,
		stFL.enFrmLostMode, stFL.u32EncFrmGaps);
	fflush(stderr);
	/* A KVM stream must preserve its reference chain. The generic vendor
	 * frame-loss strategy can discard a reference frame when instantaneous
	 * bitrate spikes, after which Direct/WebCodecs cannot decode later deltas. */
	stFL.bFrmLostOpen = CVI_FALSE;
	stFL.enFrmLostMode = FRMLOST_NORMAL;
	stFL.u32EncFrmGaps = 0;
	s32Ret = CVI_VENC_SetFrameLostStrategy(ch, &stFL);
	if (s32Ret != CVI_SUCCESS) {
		return _venc_init_failed(ch, "CVI_VENC_SetFrameLostStrategy", s32Ret);
	}

	// Native VPSS leases can go straight to VENC. Allocate copy storage only
	// when a caller actually needs that path; idle reserves can be trimmed
	// on a codec change, and teardown releases any remaining allocation.
	fprintf(stderr,
		"[kvm_mmf] VENC channel %d initialized: codec=%d h264_profile=%d rc=cbr size=%ux%u "
		"bitrate=%u idr_interval=%u stream_buffer=%uKiB src_fps=%d dst_fps=%d "
		"(rate metadata; wall pacing unmeasured)\n",
		ch, cfg->type, cfg->h264_profile, cfg->w, cfg->h, cfg->bitrate, venc_idr_interval(cfg),
		stVencChnAttr.stVencAttr.u32BufSize >> 10,
		cfg->intput_fps, cfg->output_fps);
	fflush(stderr);
	// A different capture mode is applied by the caller's capture restart.
	_mmf_vi_direct_for_venc(ch, cfg);

	return 0;
}

int mmf_del_venc_channel(int ch) {
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN) {
		return -1;
	}
	venc_info_t *info = (venc_info_t *)&priv.venc[ch];
	if (!info->is_inited) {
		return 0;
	}
	fprintf(stderr, "[kvm_mmf] tearing down VENC channel %d: codec=%d rc=cbr running=%d\n",
		ch, info->cfg.type, info->is_running);
	fflush(stderr);

	// A submitted frame that never completes leaves the input lease held:
	// with both VPSS buffers taken, capture stops for good. Reset the channel
	// and release the lease instead (wedged below), but only once the channel
	// is destroyed: until then the encoder may still read that buffer, and the
	// lease and its bookkeeping stay for the next attempt.
	bool wedged = false;
	if (info->is_running || priv.venc_stream_acquired[ch]) {
		mmf_stream_t stream = {};
		int drained = CVI_SUCCESS;
		if (!priv.venc_stream_acquired[ch]) {
			drained = mmf_venc_pop(ch, &stream);
			if (drained != CVI_SUCCESS && drained != CVI_ERR_VENC_BUSY) return drained;
		}
		if (drained == CVI_ERR_VENC_BUSY) {
			fprintf(stderr, "[kvm_mmf] VENC channel %d is wedged; resetting it and releasing its input\n", ch);
			fflush(stderr);
			wedged = true;
		} else {
			const int released = mmf_venc_free(ch);
			if (released != CVI_SUCCESS) return released;
		}
	}

	CVI_S32 s32Ret = CVI_SUCCESS;
	s32Ret = CVI_VENC_StopRecvFrame(ch);
	if (s32Ret != CVI_SUCCESS) {
		fprintf(stderr, "[kvm_mmf] CVI_VENC_StopRecvFrame(%d) failed with %#x\n", ch, s32Ret);
		fflush(stderr);
	}

	CVI_S32 destroyRet = CVI_FAILURE;
	for (int attempt = 0; attempt < 3; attempt++) {
		if (attempt != 0) {
			usleep(5000 * attempt);
		}
		s32Ret = CVI_VENC_ResetChn(ch);
		if (s32Ret != CVI_SUCCESS) {
			fprintf(stderr, "[kvm_mmf] CVI_VENC_ResetChn(%d) attempt %d failed with %#x\n",
				ch, attempt + 1, s32Ret);
			fflush(stderr);
		}
		destroyRet = CVI_VENC_DestroyChn(ch);
		if (destroyRet == CVI_SUCCESS) {
			break;
		}
		fprintf(stderr, "[kvm_mmf] CVI_VENC_DestroyChn(%d) attempt %d failed with %#x\n",
			ch, attempt + 1, destroyRet);
		fflush(stderr);
	}
	if (destroyRet != CVI_SUCCESS) {
		// Preserve the bookkeeping so the next frame can retry teardown.  In
		// particular, never claim that a still-existing vendor channel is free,
		// and keep a wedged channel's input lease: it may still read it.
		return destroyRet;
	}
	if (wedged) {
		const int wedged_vi = priv.venc_input_vi_ch[ch];
		info->is_running = 0;
		priv.venc_input_vi_ch[ch] = -1;
		if (wedged_vi >= 0) {
			const int released = _mmf_release_vi_frame(wedged_vi);
			fprintf(stderr, "[kvm_mmf] released input %d of wedged VENC channel %d: %#x\n",
				wedged_vi, ch, released);
			fflush(stderr);
		}
	}

	if (info->capture_frame) {
		_mmf_free_frame(info->capture_frame);
		info->capture_frame = NULL;
	}
	/*
	 * Do not release deferred VI frames here. Profile reconfiguration happens
	 * after CameraCviMmf::read() has leased the next zero-copy frame, and that
	 * exact frame must remain valid until it has been sent to the replacement
	 * encoder. An outstanding frame owned by the old encoder is released by
	 * mmf_venc_free() above when info->is_running is true.
	 */
	if (info->pool_id != VB_INVALID_POOLID && info->pool_id < VB_MAX_COMM_POOLS) {
		_destroy_vb_pool(info->pool_id);
	}
	free(venc_pack_storage[ch]);
	venc_pack_storage[ch] = NULL;
	venc_pack_capacity[ch] = 0;

	memset(info, 0, sizeof(venc_info_t));
	priv.venc_stream_acquired[ch] = false;
	priv.venc_input_vi_ch[ch] = -1;
	if (vi_direct_venc == ch) _mmf_vi_direct_off_all();
	fprintf(stderr, "[kvm_mmf] VENC channel %d destroyed\n", ch);
	fflush(stderr);

	return 0;
}

static int mmf_del_venc_channel_all(void) {
	for (int i = 0; i < MMF_VENC_MAX_CHN; i ++) {
		const int result = mmf_del_venc_channel(i);
		if (result != CVI_SUCCESS) return result;
	}
	return 0;
}

static int _mmf_venc_push_copy(int ch, uint8_t *data, int w, int h, int format,
                               const VIDEO_FRAME_INFO_S *source = NULL) {
    if (ch < 0 || ch >= MMF_VENC_MAX_CHN || !data || !priv.venc[ch].is_inited) return CVI_FAILURE;
    venc_info_t *info = &priv.venc[ch];
    if (info->is_running || w != info->cfg.w || h != info->cfg.h || format != info->cfg.fmt)
        return CVI_FAILURE;
    if (!info->capture_frame) {
        const uint32_t size = VDEC_GetPicBufferSize((PAYLOAD_TYPE_E)info->cfg.type,
            w, h, (PIXEL_FORMAT_E)format, DATA_BITWIDTH_8, COMPRESS_MODE_NONE);
        const int pool = _create_vb_pool(size, 1);
        if (pool < 0) {
            note_video_memory(true);
            return CVI_FAILURE;
        }
        VIDEO_FRAME_INFO_S *frame = _mmf_alloc_frame(pool,
            (SIZE_S){(CVI_U32)w, (CVI_U32)h}, (PIXEL_FORMAT_E)format, info->coded_h);
        if (!frame) {
            _destroy_vb_pool(pool);
            return CVI_FAILURE;
        }
        // Publish ownership only after both allocations succeeded. A failed
        // attempt must not orphan a pool or prevent a later native send.
        info->pool_id = pool;
        info->capture_frame = frame;
        fprintf(stderr, "[kvm_mmf] VENC channel %d allocated copy buffer: %u bytes\n", ch, size);
    }
    const int copied = source
        ? nanokvm::media::copy_mapped_nv21_and_flush(info->capture_frame, source, data)
        : nanokvm::media::copy_packed_and_flush(info->capture_frame, data, w, h, (PIXEL_FORMAT_E)format);
    if (copied != CVI_SUCCESS) return copied;
    const int sent = CVI_VENC_SendFrame(ch, info->capture_frame, 1000);
    if (sent == CVI_SUCCESS) info->is_running = 1;
    if (sent == CVI_SUCCESS || sent == CVI_ERR_VENC_NOBUF) note_video_memory(sent != CVI_SUCCESS);
    return sent;
}

// Sends the frame leased on a capture output, with the rows and columns the encoder reads after the picture filled.
static CVI_S32 _mmf_venc_send_vi(int ch, int vi_ch)
{
	VIDEO_FRAME_INFO_S *frame = &priv.vi_frame[vi_ch];
	const int pool = priv.vi_chn_pool_id[vi_ch];
	const uint32_t block = vi_frame_from_vi[vi_ch] ? priv.vi_block_bytes
		: pool >= 0 && pool < VB_MAX_COMM_POOLS ? priv.vb_pool_bytes[pool] : 0;
	const venc_info_t *info = &priv.venc[ch];
	CVI_S32 columns = CVI_SUCCESS, rows = CVI_SUCCESS;
	if ((int)frame->stVFrame.u32Width == info->cfg.w && (int)frame->stVFrame.u32Height == info->cfg.h) {
		// The columns first: the last row is repeated with them.
		columns = nanokvm::media::repeat_last_column(capture_blocks, frame->stVFrame, info->coded_w, block);
		rows = nanokvm::media::repeat_last_row(frame->stVFrame, info->coded_h, block);
	}
	if (columns != CVI_SUCCESS || rows != CVI_SUCCESS) {
		// The picture itself is whole: only its last row or column may show the colour of what is there.
		static bool logged;
		if (!logged) fprintf(stderr, "[kvm_mmf] the edge after a %ux%u picture not filled (block of %u bytes)\n",
			frame->stVFrame.u32Width, frame->stVFrame.u32Height, block);
		logged = true;
	}
	return CVI_VENC_SendFrame(ch, frame, 1000);
}

int mmf_venc_push(int ch, uint8_t *data, int w, int h, int format) {
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || data == NULL || format != PIXEL_FORMAT_NV21) {
		printf("Invalid param. ch:%d data:%p format:%d\r\n", ch, data, format);
		return -1;
	}

	venc_info_t *info = (venc_info_t *)&priv.venc[ch];
    if (!info->is_inited || info->is_running) return CVI_FAILURE;
	if (info->type == 1 || info->type == 2) {
		VIDEO_FRAME_INFO_S *vi_frame = NULL;
        const int vi_ch = _mmf_find_deferred_vi_frame(w, h, format, data, &vi_frame);
        if (vi_ch >= 0) {
            const int sent = _mmf_venc_send_vi(ch, vi_ch);
            if (sent == CVI_SUCCESS) {
                info->is_running = 1;
                priv.venc_input_vi_ch[ch] = vi_ch;
                return 0;
            }
            const int copied = _mmf_venc_push_copy(ch, data, w, h, format, vi_frame);
            if (copied == CVI_SUCCESS) priv.venc_input_vi_ch[ch] = vi_ch;
            return copied;
        }
	}

	return _mmf_venc_push_copy(ch, data, w, h, format);
}

int mmf_trim_idle_copy_buffers(void) {
    MMF_JPG_TEARDOWN;
    // Called under the capture owner's serialization when changing codec.
    // Keep encoders alive for mixed clients, but not unused copy reserves.
    for (int ch = 0; ch < MMF_VENC_MAX_CHN; ++ch) {
        const int released = _mmf_release_venc_copy(ch);
        if (released != CVI_SUCCESS) return released;
    }
    return priv.enc_jpg_running ? CVI_SUCCESS : _mmf_release_jpg_copy();
}

int mmf_venc_set_bitrate(int ch, int kbps) {
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || kbps <= 0) return -1;
	venc_info_t *info = (venc_info_t *)&priv.venc[ch];
	if (!info->is_inited) return -1;
	VENC_CHN_ATTR_S attr = {};
	CVI_S32 ret = CVI_VENC_GetChnAttr(ch, &attr);
	if (ret != CVI_SUCCESS) return ret;
	switch (attr.stRcAttr.enRcMode) {
	case VENC_RC_MODE_H264CBR: attr.stRcAttr.stH264Cbr.u32BitRate = (CVI_U32)kbps; break;
	case VENC_RC_MODE_H265CBR: attr.stRcAttr.stH265Cbr.u32BitRate = (CVI_U32)kbps; break;
	default: return -1;
	}
	ret = CVI_VENC_SetChnAttr(ch, &attr);
	fprintf(stderr, "[kvm_mmf] VENC channel %d bitrate -> %d kbit/s: %#x\n", ch, kbps, ret);
	fflush(stderr);
	return ret;
}

int mmf_venc_push_vi(int ch, int vi_ch) {
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || vi_ch < 0 || vi_ch >= MMF_VI_MAX_CHN
		|| !priv.vi_frame_valid[vi_ch] || !priv.vi_frame_deferred[vi_ch]) {
		printf("Invalid native frame. venc:%d vi:%d\r\n", ch, vi_ch);
		return -1;
	}

	venc_info_t *info = (venc_info_t *)&priv.venc[ch];
    if (!info->is_inited || info->is_running) return CVI_FAILURE;
	const bool direct_codec = _mmf_vi_direct_codec(info->type);
	if (vi_direct[vi_ch] && !vi_frame_from_vi[vi_ch] && direct_codec) {
		// The VPSS frame leased before VI-direct started. The encoder keeps the
		// input format of its first frame, so give it the VI frame instead.
		const int released = _mmf_release_vi_frame(vi_ch);
		if (released != CVI_SUCCESS) return released;
		int len = 0, w = 0, h = 0, format = 0;
		if (_mmf_acquire_vi_frame(vi_ch, &len, &w, &h, &format, 200) != 0) return -1;
		priv.vi_frame_deferred[vi_ch] = true;
	} else if (vi_frame_from_vi[vi_ch] && (!vi_direct[vi_ch] || !direct_codec)) {
		// The reverse: a VI frame leased before VI-direct ended, or for an
		// encoder of the other codec. Take the VPSS frame instead.
		const int released = _mmf_release_vi_frame(vi_ch);
		if (released != CVI_SUCCESS) return released;
		int len = 0, w = 0, h = 0, format = 0;
		if (_mmf_acquire_vi_frame(vi_ch, &len, &w, &h, &format, 200) != 0) return -1;
		priv.vi_frame_deferred[vi_ch] = true;
	}
	VIDEO_FRAME_INFO_S *frame = &priv.vi_frame[vi_ch];
	// A packed VI-direct frame (UYVY) goes to H.265 only; H.264 has no packed
	// input. A 4:2:0 VI frame is NV21.
	const bool packed = frame->stVFrame.enPixelFormat == PIXEL_FORMAT_UYVY && info->type == 1;
	if ((info->type != 1 && info->type != 2) ||
		(frame->stVFrame.enPixelFormat != PIXEL_FORMAT_NV21 && !packed)) {
		printf("Unsupported native frame. venc_type:%d format:%d\r\n",
			info->type, frame->stVFrame.enPixelFormat);
		return -1;
	}

	CVI_S32 ret = _mmf_venc_send_vi(ch, vi_ch);
	if (ret == CVI_SUCCESS || ret == CVI_ERR_VENC_NOBUF) note_video_memory(ret != CVI_SUCCESS);
	if (ret == CVI_ERR_VENC_NOBUF) {
		// Without its buffers the channel cannot encode; a copy would not
		// help and needs more of the same memory. The caller recreates it.
		return ret;
	}
	if (ret == CVI_SUCCESS) {
		// A copy buffer left from a fallback is idle: the encoder finished
		// with it before this frame (see _mmf_release_venc_copy).
		if (info->capture_frame) _mmf_release_venc_copy(ch);
		info->is_running = 1;
		priv.venc_input_vi_ch[ch] = vi_ch;
		return 0;
	}

	printf("CVI_VENC_SendFrame native failed with %#x, fallback to mapped copy\n", ret);
	uint8_t *data = (uint8_t *)_mmf_map_vi_frame(vi_ch);
	if (data == NULL) {
		return -1;
	}
    const int copied = _mmf_venc_push_copy(ch, data, frame->stVFrame.u32Width,
        frame->stVFrame.u32Height, frame->stVFrame.enPixelFormat, frame);
    if (copied == CVI_SUCCESS) priv.venc_input_vi_ch[ch] = vi_ch;
    return copied;
}

/*
 * The picture channel's scaler. VPSS runs in dual mode (_mmf_sys_init): on
 * device 1, channel N of the capture's group is scaler sc_v(N+1), and the
 * picture channel's sc_v3 writes lines of at most 1280 pixels
 * (SC_V3_MAX_LIMIT). The driver accepts a wider channel and leaves it to its
 * tile mode, which delivers an empty picture here (all zeros, or what the
 * channel's last narrower picture left in the buffer). A wider picture is
 * therefore read in pieces of at most this width, side by side.
 */
#define MMF_PICTURE_MAX_W 1280

/*
 * The picture channel set to columns [x, x + w) of the input at 1:1, or, when
 * crop is false, to the whole input scaled to w x height.
 */
static bool _mmf_picture_chn_set(bool crop, int x, int w, int height)
{
	VPSS_CHN_ATTR_S attr = {};
	attr.u32Width = w;
	attr.u32Height = height;
	attr.enVideoFormat = VIDEO_FORMAT_LINEAR;
	attr.enPixelFormat = PIXEL_FORMAT_BGR_888_PLANAR;
	attr.stFrameRate.s32SrcFrameRate = -1;
	attr.stFrameRate.s32DstFrameRate = -1;
	attr.u32Depth = 1;
	attr.bMirror = !g_priv.vi_hmirror[0];
	attr.bFlip = !g_priv.vi_vflip[0];
	attr.stAspectRatio.enMode = ASPECT_RATIO_NONE; // the whole crop, to the size asked
	attr.stNormalize.bEnable = CVI_FALSE;
	VPSS_CROP_INFO_S area = {};
	area.bEnable = crop ? CVI_TRUE : CVI_FALSE;
	area.enCropCoordinate = VPSS_CROP_ABS_COOR;
	area.stCropRect = {x, 0, (CVI_U32)w, (CVI_U32)height};
	return CVI_VPSS_SetChnAttr(0, MMF_PICTURE_CHN, &attr) == CVI_SUCCESS
		&& CVI_VPSS_SetChnCrop(0, MMF_PICTURE_CHN, &area) == CVI_SUCCESS;
}

/*
 * One w x height piece of the picture from the channel as set
 * (_mmf_picture_chn_set), copied into the width x height planes of out at
 * column dst_x. The pool is attached and the VI bound by the caller. A piece
 * VPSS does not take back is held for the next read to return
 * (picture_frame_held).
 */
static int _mmf_picture_piece(int w, int width, int height, uint8_t *out, int dst_x, int timeout_ms)
{
	const int chn = MMF_PICTURE_CHN;
	if (CVI_VPSS_EnableChn(0, chn) != CVI_SUCCESS) {
		CVI_VPSS_DisableChn(0, chn);
		return -1;
	}
	VIDEO_FRAME_INFO_S frame = {};
	int result = CVI_VPSS_GetChnFrame(0, chn, &frame, timeout_ms) == CVI_SUCCESS ? 0 : -3;
	CVI_VPSS_DisableChn(0, chn);
	if (result) return result;
	const VIDEO_FRAME_S &v = frame.stVFrame;
	const uint64_t total = (uint64_t)v.u32Length[0] + v.u32Length[1] + v.u32Length[2];
	bool layout = (int)v.u32Width == w && (int)v.u32Height == height && v.u64PhyAddr[0]
		&& v.u64PhyAddr[1] == v.u64PhyAddr[0] + v.u32Length[0]
		&& v.u64PhyAddr[2] == v.u64PhyAddr[1] + v.u32Length[1];
	// Every row the copy reads lies inside its plane.
	for (int c = 0; c < 3; ++c)
		layout = layout && v.u32Stride[c] >= (CVI_U32)w
			&& v.u32Length[c] >= (uint64_t)v.u32Stride[c] * (height - 1) + w;
	// CVI_SYS_MmapCache invalidates the newly mapped range.
	uint8_t *mapped = layout ? (uint8_t *)CVI_SYS_MmapCache(v.u64PhyAddr[0], total) : NULL;
	if (mapped) {
		const uint8_t *plane = mapped;
		for (int c = 0; c < 3; ++c) {
			for (int y = 0; y < height; ++y)
				memcpy(out + ((size_t)c * height + y) * width + dst_x, plane + (size_t)y * v.u32Stride[c], w);
			plane += v.u32Length[c];
		}
		CVI_SYS_Munmap(mapped, total);
	} else {
		result = -1;
	}
	if (CVI_VPSS_ReleaseChnFrame(0, chn, &frame) != CVI_SUCCESS) {
		picture_frame = frame;
		picture_frame_held = true;
		printf("[mmf] picture not taken back by VPSS; retried by the next read\n");
	}
	return result;
}

/*
 * One picture of the screen as 8-bit B, G and R planes for the TPU models,
 * whose input layout this is: no JPEG and no colour conversion on the CPU.
 * Capture outputs hold VPSS channels 0 and 1 (MMF_VI_MAX_CHN), so channel 2
 * serves the picture for the length of the call: it is set up here,
 * disabled as soon as it has delivered, and its pool destroyed.
 * Video read straight from the VI may have left the VI unbound from VPSS; it
 * is bound for the call and unbound again. The capture owner serializes calls.
 * watermark: the picture is for people and carries the watermark, put on the
 * channel for the call; -5 when it is set and could not be put on. Such a
 * picture is at most MMF_PICTURE_MAX_W wide. Without it the picture is for
 * the models, at the input's own size: wider than MMF_PICTURE_MAX_W it is
 * read in pieces, each from its own frame (the input's next ones).
 */
int mmf_read_bgr_planar(int width, int height, uint8_t *out, size_t size, int timeout_ms, bool watermark)
{
	const int chn = MMF_PICTURE_CHN;
	if (width < 16 || height < 16 || width > 1920 || height > 1920 || width % 2 || height % 2
		|| !out || size < (size_t)width * height * 3 || (watermark && width > MMF_PICTURE_MAX_W)) return -1;
	if (!priv.mmf_used_cnt || !priv.vi_is_inited) return -2;
	const bool pieces = width > MMF_PICTURE_MAX_W;
	if (pieces) {
		// The pieces are cut from the input at 1:1: the picture is the input's size.
		VPSS_GRP_ATTR_S grp = {};
		if (CVI_VPSS_GetGrpAttr(0, &grp) != CVI_SUCCESS || (int)(grp.u32MaxW & ~1u) != width
			|| (int)(grp.u32MaxH & ~1u) != height)
			return -1;
	}
	// The previous read's pool is still busy: like a picture not yet there.
	if (_mmf_release_picture_pool() != CVI_SUCCESS) return -3;
	// Leave a full minimum-width output for the last crop, even just above 1280.
	const int piece_w = pieces ? std::min(MMF_PICTURE_MAX_W, width - VPSS_MIN_IMAGE_WIDTH) : width;
	// The channel has the first piece's size before its pool is made.
	if (!_mmf_picture_chn_set(pieces, 0, piece_w, height)) return -1;
	const uint32_t bytes = COMMON_GetPicBufferSize(piece_w, height, PIXEL_FORMAT_BGR_888_PLANAR,
		DATA_BITWIDTH_8, COMPRESS_MODE_NONE, DEFAULT_ALIGN);
	const int pool = _create_vb_pool(bytes, 2);
	if (pool < 0) {
		note_video_memory(true);
		return -1;
	}
	picture_pool = pool;
	const bool was_bound = priv.vi_source_bound;
	int result = -1;
	picture_pool_attached = CVI_VPSS_AttachVbPool(0, chn, pool) == CVI_SUCCESS;
	// A picture for people carries the watermark the streams carry, or there
	// is no picture.
	const bool marked = !watermark || _wm_attach_picture(chn, width, height);
	if (!marked) {
		result = -5;
	} else if (picture_pool_attached && _mmf_vi_bind_vpss(true) == CVI_SUCCESS) {
		// A mirrored channel mirrors each piece: the input's left piece is
		// then the picture's right one.
		const bool mirror = !g_priv.vi_hmirror[0];
		result = 0;
		for (int x = 0; x < width && !result; x += piece_w) {
			// A piece VPSS kept holds a block of the pool: the picture is
			// not whole, and the next read returns that block first.
			if (picture_frame_held) {
				result = -3;
				break;
			}
			const int w = std::min(piece_w, width - x);
			// The first piece's size was set before the pool was made.
			if (x && !_mmf_picture_chn_set(true, x, w, height)) {
				result = -1;
				break;
			}
			result = _mmf_picture_piece(w, width, height, out, mirror ? width - x - w : x, timeout_ms);
		}
	} else {
		CVI_VPSS_DisableChn(0, chn);
	}
	if (watermark) _wm_detach(chn);
	if (_mmf_release_picture_pool() != CVI_SUCCESS)
		printf("[mmf] picture pool %d still busy; released by the next read\n", pool);
	if (!was_bound) _mmf_vi_bind_vpss(false);
	return result;
}

int mmf_vi_input_fps(void) {
	VI_CHN_STATUS_S status = {};
	if (CVI_VI_QueryChnStatus(0, 0, &status) != CVI_SUCCESS || !status.bEnable) return 0;
	return (int)status.u32FrameRate;
}

static int vpss_last_src_fps, vpss_last_dst_fps;

int mmf_vpss_set_rate(int src_fps, int dst_fps) {
	vpss_last_src_fps = src_fps;
	vpss_last_dst_fps = dst_fps;
	// The VI measurement reads a 50 Hz input as 50 or 51; never thin a stream
	// that already matches the input.
	const int tolerance = src_fps / 20 > 2 ? src_fps / 20 : 2;
	// Group frame-rate control is not applied to a started group; the
	// channel control is, and skips the conversion of dropped frames.
	int result = 0;
	for (int ch = 0; ch < MMF_VI_MAX_CHN; ++ch) {
		if (!priv.vi_chn_is_inited[ch]) continue;
		int src = src_fps, dst = dst_fps;
		if (src > 0 && vpss_chn_max_fps[ch] > 0 && (dst <= 0 || dst > vpss_chn_max_fps[ch]))
			dst = vpss_chn_max_fps[ch];
		if (src <= 0 || dst <= 0 || dst >= src - tolerance) src = dst = -1;
		VPSS_CHN_ATTR_S attr;
		if (CVI_VPSS_GetChnAttr(0, ch, &attr) != CVI_SUCCESS) { result = -1; continue; }
		if (attr.stFrameRate.s32SrcFrameRate == src && attr.stFrameRate.s32DstFrameRate == dst) continue;
		attr.stFrameRate.s32SrcFrameRate = src;
		attr.stFrameRate.s32DstFrameRate = dst;
		if (CVI_VPSS_SetChnAttr(0, ch, &attr) != CVI_SUCCESS) result = -1;
	}
	return result;
}

int mmf_vpss_set_chn_max_rate(int ch, int max_fps) {
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || max_fps < 0) return CVI_FAILURE;
	if (vpss_chn_max_fps[ch] == max_fps) return CVI_SUCCESS;
	vpss_chn_max_fps[ch] = max_fps;
	return mmf_vpss_set_rate(vpss_last_src_fps, vpss_last_dst_fps);
}

// The NV21 output feeds the video encoders (limited-range BT.709) and, with
// 4:2:0 sampling, frame detection or after the 4:2:2 fallback, MJPEG, which
// JPEG decoders read as full-range BT.601. libkvm switches it to JFIF while
// only MJPEG reads it. A new matrix makes the driver drop the frames the
// channel has queued. 1: switched; 0: nothing to do (already so, NV16, a
// kernel without the BT.709 output); -1: error.
int mmf_vi_chn_set_jfif(int ch, int jfif) {
	if (!_mmf_vpss_true_rgb) return 0;
	if (ch < 0 || ch >= MMF_VI_MAX_CHN || !priv.vi_chn_is_inited[ch]) return -1;
	if (vi_direct[ch]) return 0; // VPSS is bypassed: the encoder gets limited BT.709 as captured
	VPSS_CHN_ATTR_S attr;
	if (CVI_VPSS_GetChnAttr(0, ch, &attr) != CVI_SUCCESS) return -1;
	if (attr.enPixelFormat == PIXEL_FORMAT_NV16) return 0;
	const VIDEO_FORMAT_E want = jfif ? VIDEO_FORMAT_LINEAR : VIDEO_FORMAT_LINEAR_BT709;
	if (attr.enVideoFormat == want) return 0;
	attr.enVideoFormat = want;
	return CVI_VPSS_SetChnAttr(0, ch, &attr) == CVI_SUCCESS ? 1 : -1;
}

int mmf_venc_pending_vi(int ch) {
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || !priv.venc[ch].is_inited
		|| !priv.venc[ch].is_running || priv.venc_stream_acquired[ch]) return -1;
	return priv.venc_input_vi_ch[ch];
}

int mmf_venc_request_idr(int ch) {
 if (ch < 0 || ch >= MMF_VENC_MAX_CHN || !priv.venc[ch].is_inited) return -1;
 return CVI_VENC_RequestIDR(ch, CVI_TRUE);
}

int mmf_venc_pop(int ch, mmf_stream_t *stream) {
	CVI_S32 s32Ret = CVI_SUCCESS;
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || !priv.venc[ch].is_inited) {
		printf("Invalid venc ch:%d\r\n", ch);
		return -1;
	}

	venc_info_t *info = (venc_info_t *)&priv.venc[ch];
	VENC_STREAM_S *venc_stream = (VENC_STREAM_S *)&priv.venc[ch].capture_stream;
	if (!info->is_running) {
		/* No frame was submitted, so reporting success would expose an empty
		 * stream to kvm_vision and turn an ordinary profile transition into the
		 * misleading IMG_VENC_ERROR (-2). */
		return -1;
	}
	if (priv.venc_stream_acquired[ch]) {
		fprintf(stderr, "[kvm_mmf] VENC channel %d stream was not released before next pop\n", ch);
		fflush(stderr);
		return -1;
	}
	// One frame was already submitted. GetStream waits for that frame itself;
	// an extra 80 ms select deadline can abandon it while the codec lock is
	// still held. StopRecvFrame/ResetChn do not cancel H.26x encoding in this SDK.

	VENC_CHN_STATUS_S stStatus;
	s32Ret = CVI_VENC_QueryStatus(ch, &stStatus);
	if (s32Ret != CVI_SUCCESS) {
		printf("CVI_VENC_QueryStatus failed with %#x\n", s32Ret);
		return s32Ret;
	}

	/*
	 * QueryStatus reports how many VENC_PACK_S entries GetStream may fill.
	 * Allocating a fixed eight entries and checking u32PackCount afterwards is
	 * too late: a vendor frame with more packs has already overrun the heap.
	 */
	if (stStatus.u32CurPacks == 0 || stStatus.u32CurPacks > 64) {
		fprintf(stderr, "[kvm_mmf] invalid VENC channel %d queried pack count: %u\n",
			ch, stStatus.u32CurPacks);
		fflush(stderr);
		return -1;
	}
	if (venc_pack_capacity[ch] < stStatus.u32CurPacks) {
		VENC_PACK_S *storage = (VENC_PACK_S *)realloc(venc_pack_storage[ch],
			stStatus.u32CurPacks * sizeof(VENC_PACK_S));
		if (storage == NULL) {
			printf("Realloc failed!\r\n");
			return -1;
		}
		venc_pack_storage[ch] = storage;
		venc_pack_capacity[ch] = stStatus.u32CurPacks;
	}
	memset(venc_pack_storage[ch], 0, stStatus.u32CurPacks * sizeof(VENC_PACK_S));
	venc_stream->pstPack = venc_pack_storage[ch];
	if (!venc_stream->pstPack) {
		printf("Malloc failed!\r\n");
		return -1;
	}

	if (stStatus.u32CurPacks > 0) {
		// A frame takes at most one frame period in the hardware. One that is
		// still pending after venc_pending_limit_ms never completes (the
		// channel is wedged); report it so teardown can reset the channel
		// instead of every read waiting forever.
		const uint64_t started = venc_now_us();
		unsigned pending_waits = 0;
		do {
			s32Ret = CVI_VENC_GetStream(ch, venc_stream, 1000);
			if (s32Ret != CVI_ERR_VENC_BUSY) break;
			const uint64_t waited_ms = (venc_now_us() - started) / 1000;
			if (++pending_waits == 1 || pending_waits % 1000 == 0) {
				fprintf(stderr, "[kvm_mmf] VENC channel %d frame still pending after %llu ms; retaining input\n",
					ch, (unsigned long long)waited_ms);
				fflush(stderr);
			}
			if (waited_ms >= venc_pending_limit_ms) {
				fprintf(stderr, "[kvm_mmf] VENC channel %d frame did not complete in %llu ms\n",
					ch, (unsigned long long)waited_ms);
				fflush(stderr);
				return CVI_ERR_VENC_BUSY;
			}
			usleep(1000);
		} while (true);
		if (s32Ret != CVI_SUCCESS) {
			printf("CVI_VENC_GetStream failed with %#x\n", s32Ret);
			return s32Ret;
		}
		priv.venc_stream_acquired[ch] = true;
	} else {
		printf("CVI_VENC_QueryStatus find not pack\r\n");
		return -1;
	}

	if (stream) {
		stream->count = venc_stream->u32PackCount;
		if (stream->count > 8) {
			fprintf(stderr, "[kvm_mmf] VENC channel %d returned too many packs: queried=%u returned=%d\n",
				ch, stStatus.u32CurPacks, stream->count);
			fflush(stderr);
			const int released = mmf_venc_free(ch);
			if (released != CVI_SUCCESS) return released;
			return -1;
		}
		for (int i = 0; i < stream->count; i++) {
			VENC_PACK_S *pack = &venc_stream->pstPack[i];
			stream->data[i] = pack->pu8Addr == NULL ? NULL : pack->pu8Addr + pack->u32Offset;
			stream->data_size[i] = pack->u32Offset > pack->u32Len ? -1 :
				(int)(pack->u32Len - pack->u32Offset);
			if (stream->data[i] == NULL || stream->data_size[i] <= 0) {
				static unsigned int invalid_pack_count = 0;
				invalid_pack_count++;
				if (invalid_pack_count <= 16 ||
					(invalid_pack_count & (invalid_pack_count - 1)) == 0) {
					fprintf(stderr,
						"[kvm_mmf] invalid VENC pack #%u: ch=%d pack=%d/%d queried=%u addr=%p len=%u offset=%u data_num=%u frame_end=%d\n",
						invalid_pack_count, ch, i, stream->count, stStatus.u32CurPacks,
						pack->pu8Addr, pack->u32Len, pack->u32Offset,
						pack->u32DataNum, pack->bFrameEnd);
					fflush(stderr);
				}
				continue;
			}
			if (info->type != 2 || (info->coded_w == (uint32_t)info->cfg.w && info->coded_h == (uint32_t)info->cfg.h)) continue;
			const auto cropped = nanokvm::media::h264::crop_picture(stream->data[i], stream->data_size[i],
				info->cfg.w, info->cfg.h, venc_sps_pack[ch]);
			if (cropped == nanokvm::media::h264::Crop::written) {
				stream->data[i] = venc_sps_pack[ch].data();
				stream->data_size[i] = (int)venc_sps_pack[ch].size();
			} else if (cropped == nanokvm::media::h264::Crop::failed) {
				// Without its crop a viewer would get rows that are not the picture's.
				fprintf(stderr, "[kvm_mmf] VENC channel %d: SPS of %d bytes cannot be cropped to %dx%d\n",
					ch, stream->data_size[i], info->cfg.w, info->cfg.h);
				fflush(stderr);
				const int released = mmf_venc_free(ch);
				return released != CVI_SUCCESS ? released : -1;
			}
		}
	}

	return 0;
}

int mmf_venc_free(int ch) {
	CVI_S32 s32Ret = CVI_SUCCESS;
	if (ch < 0 || ch >= MMF_VENC_MAX_CHN || !priv.venc[ch].is_inited) {
		printf("Invalid venc ch:%d\r\n", ch);
		return -1;
	}

	venc_info_t *info = (venc_info_t *)&priv.venc[ch];
	VENC_STREAM_S *venc_stream = (VENC_STREAM_S *)&priv.venc[ch].capture_stream;
	if (!info->is_running && !priv.venc_stream_acquired[ch]) {
		// Encoder reinitialization happens after CameraCviMmf has already
		// acquired the next VI frame.  With no submitted VENC frame there is
		// nothing to release here; releasing all VI frames would invalidate
		// the Image that is about to be sent to the new encoder.
		return s32Ret;
	}
	if (!priv.venc_stream_acquired[ch]) {
		// A wait error is not a completed frame. Keep both the pending state and
		// VI lease so deletion must drain it before closing the codec channel.
		return CVI_ERR_VENC_BUSY;
	}

	if (priv.venc_stream_acquired[ch]) {
		s32Ret = CVI_VENC_ReleaseStream(ch, venc_stream);
		if (s32Ret != CVI_SUCCESS) {
			printf("CVI_VENC_ReleaseStream failed with %#x\n", s32Ret);
		}
		if (s32Ret != CVI_SUCCESS) return s32Ret;
		priv.venc_stream_acquired[ch] = false;
	}

	info->is_running = 0;
	if (priv.venc_input_vi_ch[ch] >= 0) {
		_mmf_release_vi_frame(priv.venc_input_vi_ch[ch]);
		priv.venc_input_vi_ch[ch] = -1;
	}
	return s32Ret;
}

/*
 * The camera chain: MJPEG pictures of a USB camera decoded by the JPEG unit
 * (VDEC), scaled and watermarked by VPSS group MMF_CAM_GRP on the
 * second VPSS device, encoded to H.264 by VENC MMF_CAM_VENC_CHN. The three
 * stages are bound in the driver; the caller pushes JPEG pictures and pops
 * access units. Pools are the chain's own: three decoded pictures, three
 * outputs.
 *
 * Teardown is in the order the chain was proven in on the board: unbind,
 * encoder, regions, VPSS, decoder, pools; nothing waits in between.
 */
static struct {
	bool vdec, vdec_pool, vpss, vpss_pool, venc, bound_in, bound_out;
	VB_POOL dec_pool = VB_INVALID_POOLID, out_pool = VB_INVALID_POOLID;
	uint32_t in_w, in_h;
	VENC_STREAM_S stream;
	// The driver writes every pack of a frame here: an H.264 frame of one
	// slice has at most four (SPS, PPS, SEI, picture).
	VENC_PACK_S packs[16];
	bool acquired;
} cam;

// The size of a baseline JPEG with 2x2 luma and 1x1 chroma sampling (4:2:0),
// the one sampling the chain runs; false for any other picture.
static bool _cam_jpeg_420(const uint8_t *d, uint32_t n, uint32_t *w, uint32_t *h)
{
	if (!d || n < 4 || d[0] != 0xFF || d[1] != 0xD8) return false;
	uint32_t i = 2;
	while (i + 4 <= n && d[i] == 0xFF) {
		const uint8_t m = d[i + 1];
		const uint32_t len = (uint32_t)d[i + 2] << 8 | d[i + 3];
		if (m == 0xC0 || m == 0xC1) {
			if (len < 17 || i + 2 + len > n) return false;
			const uint8_t *s = d + i + 4;
			if (s[5] != 3 || s[7] != 0x22 || s[10] != 0x11 || s[13] != 0x11) return false;
			*h = (uint32_t)s[1] << 8 | s[2];
			*w = (uint32_t)s[3] << 8 | s[4];
			return true;
		}
		if (m == 0xDA) return false;
		i += 2 + len;
	}
	return false;
}

// True when the picture ends with its end marker (zero padding after it allowed). A picture cut short on its way from
// the camera (USB packets lost while the system is busy) has none: the JPEG decoder would wait for the rest of it until
// its timeout, a pause of the camera picture.
static bool _cam_jpeg_complete(const uint8_t *d, uint32_t n)
{
	while (n > 4 && d[n - 1] == 0) n--;
	return n >= 4 && d[n - 2] == 0xFF && d[n - 1] == 0xD9;
}

/*
 * One JPEG of the chain's output, with the watermark VPSS drew on it: a JPEG
 * encoder bound to the VPSS output beside the H.264 one for one picture, then
 * taken off again. VPSS hands each output picture to every bound receiver,
 * so the H.264 stream goes on meanwhile; the encoder adds no buffer of its
 * own to the chain's pools.
 */
static struct {
	bool made, bound, acquired;
	VENC_STREAM_S stream;
	VENC_PACK_S packs[8];
} cam_jpg;

static void _cam_jpg_end(void)
{
	if (cam_jpg.acquired) {
		CVI_VENC_ReleaseStream(MMF_CAM_JPG_CHN, &cam_jpg.stream);
		cam_jpg.acquired = false;
	}
	if (cam_jpg.bound) {
		MMF_CHN_S a = { CVI_ID_VPSS, MMF_CAM_GRP, cam_pch }, b = { CVI_ID_VENC, 0, MMF_CAM_JPG_CHN };
		CVI_SYS_UnBind(&a, &b);
		cam_jpg.bound = false;
	}
	if (cam_jpg.made) {
		CVI_VENC_StopRecvFrame(MMF_CAM_JPG_CHN);
		CVI_VENC_ResetChn(MMF_CAM_JPG_CHN);
		CVI_VENC_DestroyChn(MMF_CAM_JPG_CHN);
		cam_jpg.made = false;
	}
}

// Return the camera's VPSS group. The driver refuses while a job of it still
// runs; the group stays then, and cam.vpss with it, for a later try.
static bool _cam_vpss_release(void)
{
	if (!cam.vpss) return true;
	CVI_S32 e = CVI_VPSS_DisableChn(MMF_CAM_GRP, cam_pch);
	if (e == CVI_SUCCESS && cam.vpss_pool) {
		CVI_VPSS_DetachVbPool(MMF_CAM_GRP, cam_pch);
		cam.vpss_pool = false;
	}
	if (e == CVI_SUCCESS) e = CVI_VPSS_StopGrp(MMF_CAM_GRP);
	if (e == CVI_SUCCESS) e = CVI_VPSS_DestroyGrp(MMF_CAM_GRP);
	if (e != CVI_SUCCESS) {
		fprintf(stderr, "[kvm_mmf] camera chain: VPSS group not released: %#x\n", (unsigned)e);
		fflush(stderr);
		return false;
	}
	cam.vpss = false;
	return true;
}

// The group, then the pools its jobs use. Does nothing once they are gone.
static bool _cam_release_left(void)
{
	if (!_cam_vpss_release()) return false;
	if (cam.out_pool != VB_INVALID_POOLID) CVI_VB_DestroyPool(cam.out_pool);
	if (cam.dec_pool != VB_INVALID_POOLID) CVI_VB_DestroyPool(cam.dec_pool);
	cam.dec_pool = cam.out_pool = VB_INVALID_POOLID;
	return true;
}

static void _cam_teardown(void)
{
	_cam_jpg_end();
	if (cam.acquired) {
		CVI_VENC_ReleaseStream(MMF_CAM_VENC_CHN, &cam.stream);
		cam.acquired = false;
	}
	if (cam.bound_out) {
		MMF_CHN_S a = { CVI_ID_VPSS, MMF_CAM_GRP, cam_pch }, b = { CVI_ID_VENC, 0, MMF_CAM_VENC_CHN };
		CVI_SYS_UnBind(&a, &b);
	}
	if (cam.bound_in) {
		MMF_CHN_S a = { CVI_ID_VDEC, 0, MMF_CAM_VDEC_CHN }, b = { CVI_ID_VPSS, MMF_CAM_GRP, 0 };
		CVI_SYS_UnBind(&a, &b);
	}
	if (cam.venc) {
		CVI_VENC_StopRecvFrame(MMF_CAM_VENC_CHN);
		CVI_VENC_ResetChn(MMF_CAM_VENC_CHN);
		CVI_VENC_DestroyChn(MMF_CAM_VENC_CHN);
	}
	_wm_detach(MMF_CAM_WM_SLOT);
	const bool vpss_released = _cam_vpss_release();
	if (cam.vdec) {
		CVI_VDEC_StopRecvStream(MMF_CAM_VDEC_CHN);
		CVI_VDEC_ResetChn(MMF_CAM_VDEC_CHN);
		if (cam.vdec_pool) CVI_VDEC_DetachVbPool(MMF_CAM_VDEC_CHN);
		CVI_VDEC_DestroyChn(MMF_CAM_VDEC_CHN);
	}
	if (vpss_released) _cam_release_left();
	cam.vdec = cam.vdec_pool = cam.venc = cam.bound_in = cam.bound_out = false;
}

static int _cam_failed(const char *stage, CVI_S32 error)
{
	fprintf(stderr, "[kvm_mmf] camera chain: %s failed with %#x\n", stage, error);
	fflush(stderr);
	_cam_teardown();
	cam_open = false;
	if (!priv.mmf_used_cnt) _mmf_sys_down();
	return -EIO;
}

int mmf_camera_open(const uint8_t *jpeg, uint32_t size, int out_w, int out_h, int kbps, int fps)
{
	if (cam_open || !_cam_release_left()) return -EBUSY;
	uint32_t w, h;
	if (!_cam_jpeg_420(jpeg, size, &w, &h)) return -EINVAL;
	if (w < 64 || h < 64 || w > 2560 || h > 1440 || ((w | h) & 1)) return -EINVAL;
	if (out_w < 64 || out_h < 64 || out_w > 1920 || out_h > 1080 || ((out_w | out_h) & 1)) return -EINVAL;
	if (fps < 1 || fps > 60 || kbps < 100 || kbps > 20000) return -EINVAL;

	if (!sys_up) {
		SAMPLE_INI_CFG_S ini;
		SIZE_S vi;
		CVI_S32 e = _mmf_ini_size(&ini, &vi);
		if (e == CVI_SUCCESS) e = _mmf_sys_up(vi);
		if (e != CVI_SUCCESS) {
			fprintf(stderr, "[kvm_mmf] camera chain: media system init failed with %#x\n", e);
			fflush(stderr);
			return -EIO;
		}
	}
	// The chain holds SYS from here until mmf_camera_close.
	cam_open = true;
	cam_wm_stale = false;
	// Outputs wider than 1920 come out black on channel 0.
	cam_pch = 0;
	cam.in_w = w;
	cam.in_h = h;
	CVI_S32 e;

	VDEC_MOD_PARAM_S mp = {};
	mp.enVdecVBSource = VB_SOURCE_USER;
	mp.stVideoModParam.u32MaxPicWidth = 2560;
	mp.stVideoModParam.u32MaxPicHeight = 1440;
	mp.stVideoModParam.u32MaxSliceNum = 200;
	mp.stPictureModParam.u32MaxPicWidth = 8192;
	mp.stPictureModParam.u32MaxPicHeight = 8192;
	if ((e = CVI_VDEC_SetModParam(&mp)) != CVI_SUCCESS) return _cam_failed("VDEC_SetModParam", e);
	VB_POOL_CONFIG_S pc = {};
	pc.u32BlkSize = VDEC_GetPicBufferSize(PT_JPEG, w, h, PIXEL_FORMAT_YUV_PLANAR_420, DATA_BITWIDTH_8,
		COMPRESS_MODE_NONE);
	pc.u32BlkCnt = 3;
	pc.enRemapMode = VB_REMAP_MODE_NONE;
	snprintf(pc.acName, sizeof pc.acName, "cam-dec");
	cam.dec_pool = CVI_VB_CreatePool(&pc);
	if (cam.dec_pool == VB_INVALID_POOLID) return _cam_failed("decoder pool", CVI_FAILURE);
	VDEC_CHN_ATTR_S da = {};
	da.enType = PT_JPEG;
	da.enMode = VIDEO_MODE_FRAME;
	da.u32PicWidth = w;
	da.u32PicHeight = h;
	da.u32StreamBufSize = 4u << 20;
	da.u32FrameBufCnt = pc.u32BlkCnt;
	da.u32FrameBufSize = pc.u32BlkSize;
	if ((e = CVI_VDEC_CreateChn(MMF_CAM_VDEC_CHN, &da)) != CVI_SUCCESS) return _cam_failed("VDEC_CreateChn", e);
	cam.vdec = true;
	VDEC_CHN_POOL_S pools = {};
	pools.hPicVbPool = cam.dec_pool;
	pools.hTmvVbPool = VB_INVALID_POOLID;
	if ((e = CVI_VDEC_AttachVbPool(MMF_CAM_VDEC_CHN, &pools)) != CVI_SUCCESS)
		return _cam_failed("VDEC_AttachVbPool", e);
	cam.vdec_pool = true;
	VDEC_CHN_PARAM_S dp;
	if ((e = CVI_VDEC_GetChnParam(MMF_CAM_VDEC_CHN, &dp)) != CVI_SUCCESS) return _cam_failed("VDEC_GetChnParam", e);
	dp.enPixelFormat = PIXEL_FORMAT_YUV_PLANAR_420;
	dp.u32DisplayFrameNum = 0;
	if ((e = CVI_VDEC_SetChnParam(MMF_CAM_VDEC_CHN, &dp)) != CVI_SUCCESS) return _cam_failed("VDEC_SetChnParam", e);
	if ((e = CVI_VDEC_StartRecvStream(MMF_CAM_VDEC_CHN)) != CVI_SUCCESS)
		return _cam_failed("VDEC_StartRecvStream", e);

	VPSS_GRP_ATTR_S ga = {};
	ga.u32MaxW = w;
	ga.u32MaxH = h;
	ga.enPixelFormat = PIXEL_FORMAT_YUV_PLANAR_420;
	ga.stFrameRate.s32SrcFrameRate = -1;
	ga.stFrameRate.s32DstFrameRate = -1;
	ga.u8VpssDev = MMF_CAM_VPSS_DEV;
	if ((e = CVI_VPSS_CreateGrp(MMF_CAM_GRP, &ga)) != CVI_SUCCESS) return _cam_failed("VPSS_CreateGrp", e);
	cam.vpss = true;
	VPSS_CHN_ATTR_S ca = {};
	ca.u32Width = out_w;
	ca.u32Height = out_h;
	ca.enVideoFormat = VIDEO_FORMAT_LINEAR;
	ca.enPixelFormat = PIXEL_FORMAT_NV12;
	ca.stFrameRate.s32SrcFrameRate = -1;
	ca.stFrameRate.s32DstFrameRate = -1;
	ca.u32Depth = 0;
	ca.bMirror = CVI_FALSE;
	ca.stAspectRatio.enMode = ASPECT_RATIO_NONE;
	ca.stAspectRatio.bEnableBgColor = CVI_TRUE;
	ca.stAspectRatio.u32BgColor = 0;
	if ((e = CVI_VPSS_SetChnAttr(MMF_CAM_GRP, cam_pch, &ca)) != CVI_SUCCESS) return _cam_failed("VPSS_SetChnAttr", e);
	pc = {};
	pc.u32BlkSize = COMMON_GetPicBufferSize(out_w, out_h, PIXEL_FORMAT_NV12, DATA_BITWIDTH_8, COMPRESS_MODE_NONE,
		DEFAULT_ALIGN);
	pc.u32BlkCnt = 3;
	pc.enRemapMode = VB_REMAP_MODE_NONE;
	snprintf(pc.acName, sizeof pc.acName, "cam-vpss");
	cam.out_pool = CVI_VB_CreatePool(&pc);
	if (cam.out_pool == VB_INVALID_POOLID) return _cam_failed("VPSS pool", CVI_FAILURE);
	if ((e = CVI_VPSS_AttachVbPool(MMF_CAM_GRP, cam_pch, cam.out_pool)) != CVI_SUCCESS)
		return _cam_failed("VPSS_AttachVbPool", e);
	cam.vpss_pool = true;
	if ((e = CVI_VPSS_EnableChn(MMF_CAM_GRP, cam_pch)) != CVI_SUCCESS) return _cam_failed("VPSS_EnableChn", e);
	if ((e = CVI_VPSS_StartGrp(MMF_CAM_GRP)) != CVI_SUCCESS) return _cam_failed("VPSS_StartGrp", e);
	// The camera's set watermark is on the output before the first picture.
	if (cam_wm_on) {
		_wm_sync();
		if (!cam_wm_ok) return _cam_failed("watermark", CVI_FAILURE);
	}

	mmf_venc_cfg_t cfg = {};
	cfg.type = 2;
	cfg.w = out_w;
	cfg.h = out_h;
	cfg.intput_fps = fps;
	cfg.output_fps = fps;
	cfg.bitrate = kbps;
	VENC_CHN_ATTR_S va = {};
	va.stVencAttr.enType = PT_H264;
	va.stVencAttr.u32MaxPicWidth = out_w;
	va.stVencAttr.u32MaxPicHeight = out_h;
	va.stVencAttr.u32PicWidth = out_w;
	va.stVencAttr.u32PicHeight = out_h;
	va.stVencAttr.u32BufSize = venc_stream_buffer(&cfg);
	va.stVencAttr.bByFrame = CVI_TRUE;
	va.stGopAttr.enGopMode = VENC_GOPMODE_NORMALP;
	va.stGopAttr.stNormalP.s32IPQpDelta = venc_tuning.ip_qp_delta;
	_set_h26x_rc_attr(&va, &cfg);
	if ((e = CVI_VENC_CreateChn(MMF_CAM_VENC_CHN, &va)) != CVI_SUCCESS) return _cam_failed("VENC_CreateChn", e);
	cam.venc = true;
	VENC_RC_PARAM_S rc;
	if ((e = CVI_VENC_GetRcParam(MMF_CAM_VENC_CHN, &rc)) != CVI_SUCCESS) return _cam_failed("VENC_GetRcParam", e);
	rc.s32FirstFrameStartQp = 40;
	rc.s32InitialDelay = 100;
	_set_h26x_cbr_limits(&rc, &cfg);
	if ((e = CVI_VENC_SetRcParam(MMF_CAM_VENC_CHN, &rc)) != CVI_SUCCESS) return _cam_failed("VENC_SetRcParam", e);
	VENC_RECV_PIC_PARAM_S recv = {};
	recv.s32RecvPicNum = -1;
	if ((e = CVI_VENC_StartRecvFrame(MMF_CAM_VENC_CHN, &recv)) != CVI_SUCCESS)
		return _cam_failed("VENC_StartRecvFrame", e);

	MMF_CHN_S vd = { CVI_ID_VDEC, 0, MMF_CAM_VDEC_CHN }, vp_in = { CVI_ID_VPSS, MMF_CAM_GRP, 0 };
	MMF_CHN_S vp_out = { CVI_ID_VPSS, MMF_CAM_GRP, cam_pch }, ve = { CVI_ID_VENC, 0, MMF_CAM_VENC_CHN };
	if ((e = CVI_SYS_Bind(&vd, &vp_in)) != CVI_SUCCESS) return _cam_failed("bind VDEC to VPSS", e);
	cam.bound_in = true;
	if ((e = CVI_SYS_Bind(&vp_out, &ve)) != CVI_SUCCESS) return _cam_failed("bind VPSS to VENC", e);
	cam.bound_out = true;
	// The encoder looks for a bound source when it starts receiving.
	CVI_VENC_StopRecvFrame(MMF_CAM_VENC_CHN);
	if ((e = CVI_VENC_StartRecvFrame(MMF_CAM_VENC_CHN, &recv)) != CVI_SUCCESS)
		return _cam_failed("VENC restart after bind", e);
	return 0;
}

int mmf_camera_push(const uint8_t *jpeg, uint32_t size, uint64_t pts_us, int timeout_ms)
{
	if (!cam_open) return -ENODEV;
	uint32_t w, h;
	// The decoder's buffers are made for the first picture's size and sampling.
	if (!_cam_jpeg_420(jpeg, size, &w, &h) || w != cam.in_w || h != cam.in_h) return -EINVAL;
	if (!_cam_jpeg_complete(jpeg, size)) return -EINVAL;
	VDEC_STREAM_S st = {};
	st.pu8Addr = (CVI_U8 *)jpeg;
	st.u32Len = size;
	st.u64PTS = pts_us;
	st.bEndOfFrame = CVI_TRUE;
	st.bDisplay = CVI_TRUE;
	const CVI_S32 e = CVI_VDEC_SendStream(MMF_CAM_VDEC_CHN, &st, timeout_ms);
	if (e == CVI_SUCCESS) return 0;
	return e == CVI_ERR_VDEC_BUF_FULL ? -EAGAIN : -EIO;
}

void mmf_camera_free(void)
{
	if (!cam.acquired) return;
	CVI_VENC_ReleaseStream(MMF_CAM_VENC_CHN, &cam.stream);
	cam.acquired = false;
}

int mmf_camera_pop(mmf_stream_t *out, uint64_t *pts_us, int timeout_ms)
{
	if (!cam_open) return -ENODEV;
	if (cam.acquired) return -EBUSY;
	cam.stream = {};
	cam.stream.pstPack = cam.packs;
	// GetStream waits for the frame itself; a shorter wait of its own could
	// abandon a frame the encoder still holds.
	const CVI_S32 e = CVI_VENC_GetStream(MMF_CAM_VENC_CHN, &cam.stream, timeout_ms);
	// The encoder answers BUSY when no frame came within the timeout; any
	// other error is the channel's.
	if (e == CVI_ERR_VENC_BUSY) return -EAGAIN;
	if (e != CVI_SUCCESS) {
		fprintf(stderr, "[kvm_mmf] camera chain: VENC_GetStream failed with %#x\n", e);
		fflush(stderr);
		return -EIO;
	}
	cam.acquired = true;
	// No picture leaves without a set watermark: a missing block, or one
	// changed since the chain opened, refuses the stream.
	if (cam_wm_stale || (cam_wm_on && !cam_wm_ok)) {
		mmf_camera_free();
		return -EPERM;
	}
	bool valid = cam.stream.pstPack && cam.stream.u32PackCount <= 8;
	for (CVI_U32 i = 0; valid && i < cam.stream.u32PackCount; ++i) {
		const VENC_PACK_S &p = cam.stream.pstPack[i];
		valid = p.pu8Addr && p.u32Offset <= p.u32Len;
	}
	if (!valid) {
		fprintf(stderr, "[kvm_mmf] camera chain: the encoder returned an invalid stream (%u packs)\n",
			cam.stream.u32PackCount);
		fflush(stderr);
		mmf_camera_free();
		return -EIO;
	}
	out->count = (int)cam.stream.u32PackCount;
	for (CVI_U32 i = 0; i < cam.stream.u32PackCount; ++i) {
		const VENC_PACK_S &p = cam.stream.pstPack[i];
		out->data[i] = p.pu8Addr + p.u32Offset;
		out->data_size[i] = (int)(p.u32Len - p.u32Offset);
	}
	if (pts_us) *pts_us = cam.stream.u32PackCount ? cam.stream.pstPack[0].u64PTS : 0;
	return 0;
}

int mmf_camera_request_idr(void)
{
	if (!cam_open) return -ENODEV;
	return CVI_VENC_RequestIDR(MMF_CAM_VENC_CHN, CVI_TRUE) == CVI_SUCCESS ? 0 : -EIO;
}

int mmf_camera_jpeg(mmf_stream_t *out, int quality, int timeout_ms)
{
	if (!cam_open) return -ENODEV;
	if (cam_jpg.made) return -EBUSY;
	if (cam_wm_stale || (cam_wm_on && !cam_wm_ok)) return -EPERM;
	VPSS_CHN_ATTR_S ca;
	if (CVI_VPSS_GetChnAttr(MMF_CAM_GRP, cam_pch, &ca) != CVI_SUCCESS) return -EIO;
	VENC_CHN_ATTR_S va = {};
	va.stVencAttr.enType = PT_JPEG;
	va.stVencAttr.u32BufSize = jpeg_stream_buffer((int)ca.u32Width, (int)ca.u32Height);
	va.stVencAttr.u32MaxPicWidth = ca.u32Width;
	va.stVencAttr.u32MaxPicHeight = ca.u32Height;
	va.stVencAttr.u32PicWidth = ca.u32Width;
	va.stVencAttr.u32PicHeight = ca.u32Height;
	va.stVencAttr.bByFrame = CVI_TRUE;
	va.stRcAttr.enRcMode = VENC_RC_MODE_MJPEGFIXQP;
	CVI_S32 e = CVI_VENC_CreateChn(MMF_CAM_JPG_CHN, &va);
	if (e != CVI_SUCCESS) {
		fprintf(stderr, "[kvm_mmf] camera picture: VENC_CreateChn failed with %#x\n", e);
		fflush(stderr);
		return -EIO;
	}
	cam_jpg.made = true;
	VENC_JPEG_PARAM_S jp = {};
	if (CVI_VENC_GetJpegParam(MMF_CAM_JPG_CHN, &jp) != CVI_SUCCESS) {
		_cam_jpg_end();
		return -EIO;
	}
	jp.u32Qfactor = _mmf_jpg_qfactor(MIN(MAX(quality, 20), 99));
	if (CVI_VENC_SetJpegParam(MMF_CAM_JPG_CHN, &jp) != CVI_SUCCESS) {
		_cam_jpg_end();
		return -EIO;
	}
	// Bound before it starts receiving: the encoder looks for a bound source then.
	MMF_CHN_S vp_out = { CVI_ID_VPSS, MMF_CAM_GRP, cam_pch }, ve = { CVI_ID_VENC, 0, MMF_CAM_JPG_CHN };
	if ((e = CVI_SYS_Bind(&vp_out, &ve)) != CVI_SUCCESS) {
		fprintf(stderr, "[kvm_mmf] camera picture: bind VPSS to VENC failed with %#x\n", e);
		fflush(stderr);
		_cam_jpg_end();
		return -EIO;
	}
	cam_jpg.bound = true;
	VENC_RECV_PIC_PARAM_S recv = {};
	recv.s32RecvPicNum = 1;
	if (CVI_VENC_StartRecvFrame(MMF_CAM_JPG_CHN, &recv) != CVI_SUCCESS) {
		_cam_jpg_end();
		return -EIO;
	}
	cam_jpg.stream = {};
	cam_jpg.stream.pstPack = cam_jpg.packs;
	// As mmf_camera_pop: BUSY is no picture within the timeout, any other
	// error is the channel's.
	if ((e = CVI_VENC_GetStream(MMF_CAM_JPG_CHN, &cam_jpg.stream, timeout_ms)) != CVI_SUCCESS) {
		if (e != CVI_ERR_VENC_BUSY) {
			fprintf(stderr, "[kvm_mmf] camera picture: VENC_GetStream failed with %#x\n", e);
			fflush(stderr);
		}
		_cam_jpg_end();
		return e == CVI_ERR_VENC_BUSY ? -EAGAIN : -EIO;
	}
	cam_jpg.acquired = true;
	// As for the H.264 stream: no picture leaves without the watermark that is set.
	if (cam_wm_stale || (cam_wm_on && !cam_wm_ok)) {
		_cam_jpg_end();
		return -EPERM;
	}
	bool valid = cam_jpg.stream.pstPack && cam_jpg.stream.u32PackCount >= 1 && cam_jpg.stream.u32PackCount <= 8;
	for (CVI_U32 i = 0; valid && i < cam_jpg.stream.u32PackCount; ++i) {
		const VENC_PACK_S &p = cam_jpg.stream.pstPack[i];
		valid = p.pu8Addr && p.u32Offset <= p.u32Len;
	}
	if (!valid) {
		fprintf(stderr, "[kvm_mmf] camera picture: the encoder returned an invalid stream (%u packs)\n",
			cam_jpg.stream.u32PackCount);
		fflush(stderr);
		_cam_jpg_end();
		return -EIO;
	}
	out->count = (int)cam_jpg.stream.u32PackCount;
	for (CVI_U32 i = 0; i < cam_jpg.stream.u32PackCount; ++i) {
		const VENC_PACK_S &p = cam_jpg.stream.pstPack[i];
		out->data[i] = p.pu8Addr + p.u32Offset;
		out->data_size[i] = (int)(p.u32Len - p.u32Offset);
	}
	return 0;
}

void mmf_camera_jpeg_free(void)
{
	_cam_jpg_end();
}

int mmf_camera_close(void)
{
	if (!cam_open) return 0;
	_cam_teardown();
	cam_open = false;
	cam_wm_stale = false;
	if (!priv.mmf_used_cnt) _mmf_sys_down();
	return 0;
}
