#include "internal/capture_rate.hpp"
#include <algorithm>
#include <utility>
#include <vector>
#include <atomic>
#include <initializer_list>
#include "stream_size.hpp"
#include "capture_pacing.hpp"
#include "mjpeg_policy.hpp"
#include "geometry_gate.hpp"
#include "capture_park.hpp"
#include "kvm_vision.h"
#include "kvm_mmf.hpp"
#include "kvm_capture.hpp"
#include "kvm_i2c.hpp"
#include "hdmi_receiver.hpp"
#include "../../../../mpi/nanokvm_receiver_recovery.h"
#include "hdmi_events.hpp"
#include "kvm_frame_sampler.hpp"
#include <cstdarg>
#include "vi_state_shared.hpp"
#include "internal/vi_state_writer.hpp"
#include "internal/small_file.hpp"
#include "internal/file_stamp.hpp"

#include <cstdlib>
#include <cstring>
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define default_venc_chn        1

#define VENC_MJPEG              0
#define VENC_H264               1
#define VENC_H265               2

#define KVMV_MAX_TRY_NUM	   	2
#define vi_min_width            32
#define vi_min_height           3
#define vi_max_width            3840
#define vi_max_height           2160


#define default_vi_width        1920
#define default_vi_height       1080
#define default_vpss_width      1920
#define default_vpss_height     1080
#define default_h264_fps        60
#define fresh_frame_discard_count 5

#define Try_rounds_HDMI_err_res 5

#define vi_width_path           "/run/nanokvm/width"
#define vi_height_path          "/run/nanokvm/height"
#define rejected_input_path     "/run/nanokvm/rejected_input"
#define rejected_input_tmp_path "/run/nanokvm/rejected_input.tmp"
#define hdmi_mode_path          "/etc/nkos/hdmi_mode"
#define hdmi_signal_file_path   "/run/nanokvm/state"
#define vi_state_publish_interval_ms 10000U
#define vi_state_unreadable_interval_ms 3000U // the receiver does not answer: VI alone reports the signal
#define vi_detection_active_poll_ms 10U
#define vi_detection_idle_poll_ms 100U
#define hdmi_mode_max_age_ms 1000U
/* 3840x2160 H.265 holds 102.7 MiB of ION on a NanoKVM, H.264 no more, the
 * same after bitrate, fps and codec changes: the VI blocks, three NV21 VPSS
 * buffers, the reconstruction frames, an 8 MiB bitstream and codec tables.
 * MJPEG is not available at 2160p. The 144 MiB CMA region holds it. */
#define uhd_ion_mib             104U
/* Legacy three-VI-buffer layouts measured 53.9 MiB at QHD60 with MJPEG.
 * This remains the admission floor for those older layouts. The four-buffer
 * policy is used only with shared CMA >=144 MiB; see docs/VIDEO.md. */
#define qhd_ion_mib             54U

pthread_mutex_t vi_mutex;
pthread_mutex_t hdmi_signal_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_t vi_detection_thread;
static uint8_t vi_detection_thread_started = 0;

static nanokvm::I2c LT6911_i2c(4);
static nanokvm::ReceiverAccess receiver_access;
static std::atomic<bool> receiver_retry_pending{false};
static std::atomic<bool> receiver_diagnostics_pending{true};
// The receiver was reset or identified after VI started. VI is rebuilt at the
// next supported input, unless another restart rebuilds it first.
static std::atomic<bool> vi_restart_pending{false};
static nanokvm::HdmiReceiver<nanokvm::I2c> hdmi_receiver(LT6911_i2c);

struct kvmv_cfg_t {
	// The detected input size is not here: it is owned by vi_geometry (geometry_gate.hpp).
	uint16_t vpss_width = default_vpss_width;
	uint16_t vpss_height = default_vpss_height;
	uint8_t venc_type;
	uint8_t stream_stop;
	uint8_t frame_detact = 0;
    uint8_t reinit_flag = 1;
    std::atomic<uint8_t> reopen_cam_flag{0};   // set by detection, taken by check_kvmv
    uint8_t hdmi_cable_state = 0;
    uint8_t try_exit_thread = 0;
    uint8_t thread_is_running = 0;
    std::atomic<nanokvm::ReceiverKind> receiver{nanokvm::ReceiverKind::Unknown};
    uint8_t hw_version = 0;
    uint8_t hdmi_mode = 0;
    std::atomic<uint8_t> hdmi_res_type{0};     // written by detection, read by kvmv_read_img
    std::atomic<uint8_t> hdmi_res_err{0};
    uint8_t hdmi_try_rounds = 0;
    std::atomic<uint8_t> vi_detect_state{0};
    uint8_t fresh_frame_count = 0;
};

// What one read produced; the bytes went to the caller's sink.
struct kvmv_data_t {
    uint8_t img_data_type = 0;
    uint32_t img_data_size = 0;
};

struct kvm_venc_t {
    uint8_t mmf_venc_chn;
	uint8_t enc_video_init;
    mmf_venc_cfg_t kvm_venc_cfg;
};

static nanokvm::Capture capture(default_vpss_width, default_vpss_height);
static nanokvm::Capture *const cam = &capture;

kvmv_cfg_t kvmv_cfg;
// Detected HDMI input size: published by the detection thread, snapshotted
// once per pass by kvmv_read_img. See geometry_gate.hpp for the contract.
static nanokvm::GeometryGate vi_geometry(default_vi_width, default_vi_height);

uint8_t debug_en = 0;
uint8_t last_vi_state_code = 0;
uint32_t last_vi_state_refresh_ms = 0;
static bool receiver_unreadable = false; // detector thread: refresh_vi_state() decides about the signal
uint8_t hdmi_capture_enabled = 0;
uint8_t hdmi_signal_active = 0;
// A source on the HDMI input while there is no signal: 1 yes, 0 no, -1 unread.
static std::atomic<int8_t> hdmi_source_connected{-1};

static void high_rate_log_request(uint16_t width, uint16_t height, uint8_t requested_fps,
    uint8_t effective_fps)
{
    if (requested_fps <= 60) return;

    static uint16_t last_width = 0;
    static uint16_t last_height = 0;
    static uint8_t last_requested_fps = 0;
    static uint8_t last_effective_fps = 0;
    if (last_width == width && last_height == height
        && last_requested_fps == requested_fps && last_effective_fps == effective_fps) {
        return;
    }
    last_width = width;
    last_height = height;
    last_requested_fps = requested_fps;
    last_effective_fps = effective_fps;
    fprintf(stderr,
        "[kvmv] high-rate request=%ux%u requested_fps=%u effective_fps=%u "
        "(VENC rate metadata; wall pacing unmeasured)\n",
        width, height, requested_fps, effective_fps);
    fflush(stderr);
}

void debug(const char *format, ...) __attribute__((format(printf, 1, 2)));

kvm_venc_t kvm_venc;

/* With no reader, disable VPSS outputs and reclaim their private pools.
   Configuration is retained; resume recreates a reclaimed pool before enabling
   the output. Repeated park calls retry a pool held by a late VPSS job. */
static nanokvm::CapturePark capture_park;
static int set_capture_parked_locked(bool parked);
static void reset_hdmi_for_detection();

// The stop latch is checked again under vi_mutex before any allocation. The
// detector may already be waiting to restart when the user disables capture.
static std::atomic<bool> capture_stopped{false};
// Serializes control intent across full capture changes and receiver-only
// maintenance. Detector reset must not hold vi_mutex while waiting for I2C.
static std::mutex hdmi_control_mutex;
static bool hdmi_maintenance_active = false;
static bool capture_shutdown_pending = false; // protected by vi_mutex

static void shutdown_capture_locked()
{
    // MMF drains JPEG and retires video encoders before releasing VI/VPSS.
    const int result = cam->shutdown();
    capture_shutdown_pending = result != 0;
    if (result == 0) {
        kvm_venc.enc_video_init = 0;
        kvmv_cfg.reopen_cam_flag = 0;
        kvmv_cfg.vpss_width = 0;
        kvmv_cfg.vpss_height = 0;
        kvmv_cfg.reinit_flag = 1;
    } else {
        std::fprintf(stderr, "[kvmv] capture shutdown pending: %d\n", result);
    }
}

static bool service_stopped_capture()
{
    if (!capture_stopped.load()) return false;
    pthread_mutex_lock(&vi_mutex);
    const bool stopped = capture_stopped.load();
    if (stopped && capture_shutdown_pending) shutdown_capture_locked();
    pthread_mutex_unlock(&vi_mutex);
    return stopped;
}

static bool restart_capture_now()
{
    // A pipelined frame leases a VPSS buffer; retire it before the restart.
    if (kvm_venc.enc_video_init && mmf_venc_pending_vi(kvm_venc.mmf_venc_chn) >= 0)
        mmf_del_venc_channel(kvm_venc.mmf_venc_chn);
    kvm_venc.enc_video_init = 0;
    vi_restart_pending.store(false);
    const int result = cam->restart(default_vpss_width, default_vpss_height);
    kvmv_cfg.reopen_cam_flag = result != 0;
    if (result != 0) {
        debug("[kvmv]capture restart failed: %d\n", result);
        return false;
    }
    capture_shutdown_pending = false;
    kvmv_cfg.vpss_width = default_vpss_width;
    kvmv_cfg.vpss_height = default_vpss_height;
    kvmv_cfg.reinit_flag = 1;
    return true;
}

// Caller holds vi_mutex, which protects frame and encoder lifetimes.
// CapturePark preserves the idle state when the outputs are recreated.
static bool restart_capture_locked()
{
    if (capture_stopped.load()) return false;
    bool restarted = false;
    capture_park.restart([&] { restarted = restart_capture_now(); return restarted ? 0 : -1; },
                         [](bool enabled) { return cam->set_enabled(enabled); });
    return restarted;
}

// Detector and initialization entry point. Lock order: vi_mutex -> CapturePark.
static bool restart_capture()
{
    pthread_mutex_lock(&vi_mutex);
    const bool restarted = restart_capture_locked();
    pthread_mutex_unlock(&vi_mutex);
    return restarted;
}


static bool write_hdmi_signal_file(uint8_t active)
{
    char temp_path[] = "/run/nanokvm/.state.tmp.XXXXXX";
    const char *state = active != 0 ? "1\n" : "0\n";
    const size_t state_size = 2;
    int fd = mkstemp(temp_path);
    if(fd < 0){
        debug("[hdmi] failed to create state file: %d\n", errno);
        return false;
    }

    int failure = 0;
    if(fchmod(fd, 0644) != 0){
        failure = errno;
    }

    size_t written = 0;
    while(failure == 0 && written < state_size){
        ssize_t result = write(fd, state + written, state_size - written);
        if(result > 0){
            written += (size_t)result;
        } else if(result < 0 && errno == EINTR){
            continue;
        } else {
            failure = result < 0 ? errno : EIO;
        }
    }

    if(failure == 0 && fsync(fd) != 0){
        failure = errno;
    }
    if(close(fd) != 0 && failure == 0){
        failure = errno;
    }
    if(failure == 0 && rename(temp_path, hdmi_signal_file_path) != 0){
        failure = errno;
    }
    if(failure != 0){
        unlink(temp_path);
        debug("[hdmi] failed to publish state file: %d\n", failure);
        return false;
    }
    return true;
}

static void set_hdmi_signal_state(uint8_t active)
{
    pthread_mutex_lock(&hdmi_signal_mutex);
    uint8_t enabled = __atomic_load_n(&hdmi_capture_enabled, __ATOMIC_ACQUIRE);
    uint8_t next = enabled != 0 && active != 0 ? 1 : 0;
    uint8_t previous = __atomic_exchange_n(&hdmi_signal_active, next, __ATOMIC_ACQ_REL);
    if(previous != next){
        write_hdmi_signal_file(next);
    }
    pthread_mutex_unlock(&hdmi_signal_mutex);
}

static void set_hdmi_capture_enabled(uint8_t enabled)
{
    pthread_mutex_lock(&hdmi_signal_mutex);
    __atomic_store_n(&hdmi_capture_enabled, enabled != 0 ? 1 : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&hdmi_signal_active, 0, __ATOMIC_RELEASE);
    // A reading from before a pause or resume is not current.
    hdmi_source_connected.store(-1, std::memory_order_relaxed);
    write_hdmi_signal_file(0);
    pthread_mutex_unlock(&hdmi_signal_mutex);
}

static void set_hdmi_detection_state(uint8_t active)
{
    __atomic_store_n(&kvmv_cfg.hdmi_cable_state, active != 0 ? 1 : 0, __ATOMIC_RELEASE);
    set_hdmi_signal_state(active);
}

void debug(const char *format, ...)
{
    if(debug_en){
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
    }
}

uint8_t refresh_vi_state()
{
	// The driver read blocks for about a second; mark the deadline before it so
	// that the publication cadence measures wall-clock time, not read time plus it.
    last_vi_state_refresh_ms = vi_state_shared::monotonic_ms();
    last_vi_state_code = vi_state_shared::refresh();
    set_hdmi_detection_state(last_vi_state_code == 1 || last_vi_state_code >= 3);
    return last_vi_state_code;
}

int maxmin_data(int _max, int _min, int _data)
{
	if(_data > _max) return _max;
	if(_data < _min) return _min;
	return _data;
}

// ====HDMI RES==================================================

uint16_t hdmi_res_list[][2] = {
    {1920, 1080},
    {3840, 2160},
    {2560, 1440},
    {1920, 1200},
    {2560, 1600},
    {2560, 1080},
    {3440, 1440},
    {1280, 1440},
    {2560, 2880},
    {720, 1280},
    {1080, 1920},
    {1088, 1920},
    {1440, 2560},
    {1050, 1680},
    {1200, 1920},
    {1600, 2560},
    {1080, 2560},
    {1440, 3440},
    {1680, 1050},
    {1600, 900},
    {1440, 1080},
    {1440, 900},
    {1280, 1024},
    {1280, 960},
    {1280, 800},
    {1280, 720},
    {1152, 864},
    {1024, 768},
    {800, 600},
	{640, 480},
};

uint16_t hdmi_unsupported_res_list[][2] = {
    {1440, 1050},
    {1400, 1050},
    {1368, 768},
    {1366, 768},
    {720, 576},
};

/* return 0 : normal res;
 * return 1 : new res;
 * return 2 : unsupport res;
 * return 3 : unknow res;
 */
/* Whether the video memory of this boot holds a capture of this size. */
static bool res_fits_video_memory(uint16_t _width, uint16_t _height)
{
    if (_width > 1920 || _height > 1080) {
        // Extended capture profiles require the qualified carveout, including Auto.
        uint8_t ion_size[4] = {};
        FILE *ion = fopen("/proc/device-tree/reserved-memory/ion/size", "rb");
        size_t count = ion ? fread(ion_size, 1, sizeof(ion_size), ion) : 0;
        if (ion) fclose(ion);
        uint32_t bytes = ((uint32_t)ion_size[0] << 24) | ((uint32_t)ion_size[1] << 16)
            | ((uint32_t)ion_size[2] << 8) | ion_size[3];
        // More pixels than 2560x1440, or a side over 2560, need the UHD pool.
        const bool above_qhd = (uint32_t)_width * _height > 2560U * 1440U
            || _width > 2560 || _height > 2560;
        const uint32_t required_mib = above_qhd ? uhd_ion_mib : qhd_ion_mib;
        if (count != sizeof(ion_size) || bytes < required_mib * 1024U * 1024U) return false;
        // Legacy CMA pools need the same slack as the server capability gate.
        if (required_mib == uhd_ion_mib && bytes < 144U * 1024U * 1024U
                && access("/proc/device-tree/reserved-memory/ion/reusable", F_OK) == 0)
            return false;
    }
    return true;
}

uint8_t check_res(uint16_t _width, uint16_t _height)
{
    if (!res_fits_video_memory(_width, _height)) return UNSUPPORT_RES;
    uint8_t i;
    for(i = 0; i < sizeof(hdmi_res_list)/4; i++){
        if(_width == hdmi_res_list[i][0] && _height == hdmi_res_list[i][1]) return NORMAL_RES;
    }
    for(i = 0; i < sizeof(hdmi_unsupported_res_list)/4; i++){
        if(_width == hdmi_unsupported_res_list[i][0] && _height == hdmi_unsupported_res_list[i][1]) return UNSUPPORT_RES;
    }
    return UNKNOWN_RES;
}

/* A size capture supports with enough video memory (the list check_res uses). */
static bool listed_res(uint16_t _width, uint16_t _height)
{
    for (size_t i = 0; i < sizeof(hdmi_res_list) / sizeof(hdmi_res_list[0]); i++) {
        if (_width == hdmi_res_list[i][0] && _height == hdmi_res_list[i][1]) return true;
    }
    return false;
}

/* An input that the video memory of this boot cannot hold is refused without
   publishing its size, so the server only saw "unsupported resolution". Its
   size is published here instead (0x0 removes the record) for a message that
   names the video memory mode it needs. Only the detection path calls this. */
static void publish_rejected_input(uint16_t _width, uint16_t _height)
{
    // One writer: detection thread (or init before that thread starts).
    // Readers must see both dimensions from the same detection, never a
    // truncated record or one side of the preceding input.
    static int published_width = -1, published_height = -1;
    if (published_width == _width && published_height == _height) return;
    if (_width && _height) {
        char text[32];
        std::snprintf(text, sizeof(text), "%u %u\n", _width, _height);
        if (!nanokvm::write_small_file(rejected_input_tmp_path, text) ||
            rename(rejected_input_tmp_path, rejected_input_path) != 0) {
            unlink(rejected_input_tmp_path);
            return; // Retry this same size on the next detection.
        }
    } else if (unlink(rejected_input_path) != 0 && errno != ENOENT) {
        return;
    }
    published_width = _width;
    published_height = _height;
}

void write_res_to_file(uint16_t _width, uint16_t _height)
{
    nanokvm::write_small_uint(vi_width_path, _width);
    nanokvm::write_small_uint(vi_height_path, _height);
}

// Only the detection thread reads/writes the mode and owns this stamp.
static nanokvm::FileStamp hdmi_mode_stamp;

int set_hdmi_mode(uint8_t _hdmi_mode)
{
    if(_hdmi_mode <= 2){
        const bool written = nanokvm::write_small_uint(hdmi_mode_path, _hdmi_mode, true);
        // Even a failed write may have truncated the file. Own writes must be
        // visible on the next pass despite coarse filesystem timestamps.
        hdmi_mode_stamp.valid = false;
        return written ? 1 : 0;
    } else {
        debug("[kvmv] Incorrect HDMI mode.\n");
        return 0;
    }
}

// Preserve the changed-mode return value used by the capture state machine.
int get_hdmi_mode(void)
{
    struct stat st;
    if(stat(hdmi_mode_path, &st) == 0){
        const uint32_t now_ms = vi_state_shared::monotonic_ms();
        if (!nanokvm::file_stamp_due(hdmi_mode_stamp, st, now_ms, hdmi_mode_max_age_ms)) {
            return 0;
        }
        // A one-second refresh also sees same-size rewrites with an unchanged
        // timestamp; polling otherwise only stats the small configuration file.
        FILE *fp = fopen(hdmi_mode_path, "r");
        if (fp == NULL) {
            hdmi_mode_stamp.valid = false;
            kvmv_cfg.hdmi_mode = 0;
            return 0;
        }
        uint8_t RW_Data[3] = {0};
        const size_t read_size = fread(RW_Data, sizeof(char), sizeof(RW_Data) - 1, fp);
        RW_Data[read_size] = 0;
        const bool read_failed = ferror(fp) != 0;
        const int close_result = fclose(fp);
        if (read_failed || close_result != 0) {
            hdmi_mode_stamp.valid = false;
            kvmv_cfg.hdmi_mode = 0;
            return 0;
        }
        nanokvm::file_stamp_record(hdmi_mode_stamp, st, now_ms);
        uint8_t tmp8 = atoi((char*)RW_Data);
        if(tmp8 > 2) {
            tmp8 = 0;
            set_hdmi_mode(0);
        }
        if(tmp8 != kvmv_cfg.hdmi_mode){
            kvmv_cfg.hdmi_mode = tmp8;
            debug("[kvmv] hdmi mode = %d\n", kvmv_cfg.hdmi_mode);
            return 1;
        } else {
            return 0;
        }
    }
    hdmi_mode_stamp.valid = false;
    kvmv_cfg.hdmi_mode = 0;
    return 0;
}

int get_manual_resolution(void)
{
    char RW_Data[35];
    uint16_t tmp_width, tmp_height;
    int res = 0;

    // get res; a missing or unreadable file keeps the default
    if(nanokvm::read_small_file("/run/nanokvm/width", RW_Data, sizeof(RW_Data)) > 0){
        tmp_width = atoi(RW_Data);
    } else {
        tmp_width = 1920;
    }
    if(nanokvm::read_small_file("/run/nanokvm/height", RW_Data, sizeof(RW_Data)) > 0){
        tmp_height = atoi(RW_Data);
    } else {
        tmp_height = 1080;
    }

    // res min limit
    if(tmp_width < vi_min_width){
        tmp_width = vi_min_width;
        nanokvm::write_small_uint(vi_width_path, vi_min_width);
    }
    if(tmp_height < vi_min_height){
        tmp_height = vi_min_height;
        nanokvm::write_small_uint(vi_height_path, vi_min_height);
    }
    // res max limit
    if(tmp_width > vi_max_width){
        tmp_width = vi_max_width;
        nanokvm::write_small_uint(vi_width_path, vi_max_width);
    }
    // A size that the video memory cannot hold (3840x2160 on a pool under
    // 104 MiB) fails the capture start with "Out of memory"; the file can
    // still ask for it after the computer switched to such a mode. Start at
    // the default size and let detection report it.
    if(!res_fits_video_memory(tmp_width, tmp_height)){
        tmp_width = default_vi_width;
        tmp_height = default_vi_height;
        nanokvm::write_small_uint(vi_width_path, tmp_width);
        nanokvm::write_small_uint(vi_height_path, tmp_height);
    }
    // The listed portrait and 8:9 sizes may be taller.
    if(tmp_height > vi_max_height && !listed_res(tmp_width, tmp_height)){
        tmp_height = vi_max_height;
        nanokvm::write_small_uint(vi_height_path, vi_max_height);
    }

    // res change ? (against the last size published)
    if(vi_geometry.publish(tmp_width, tmp_height)){
        printf("[kvmk] get new resolution = %d x %d\n", tmp_width, tmp_height);
        res = 1;
    }
    return res;
}

uint8_t auto_try_res()
{
    uint8_t err_code;
    uint8_t auto_trying_times = 0;

    for (auto_trying_times = 0; auto_trying_times < sizeof(hdmi_res_list)/4; auto_trying_times++){
        err_code = refresh_vi_state();
        switch(err_code){
        case 0:
            // shouldn't be possible to run here
            restart_capture();
            printf("[kvmv] VI not init\n");
            break;
        case 1:
            printf("[kvmv] VI subsystem is normal\n");
            return 1;
            break;
        case 2:
            // Nothing readable on the port: no resolution in the list can
            // help. Decrementing the index here undid the loop's increment,
            // so the walk never ended while the input stayed dead, and the
            // detection thread never saw try_exit_thread. Return; the thread
            // looks again after its own pause.
            debug("[kvmv] Cannot obtain HDMI input\n");
            return 2;
        case 3: // width too small
        case 4: // width too large
        case 5: // height too small
        case 6: // height too large
            // CSI abnormal due to resolution error
            // The test list is short; sequential testing can be performed
            // Not with a size the video memory cannot hold: starting the
            // capture at it fails with "Out of memory" and ends the process.
            if (!res_fits_video_memory(hdmi_res_list[auto_trying_times][0], hdmi_res_list[auto_trying_times][1])) break;
            printf("[kvmv] Trying %d * %d res ..\n", hdmi_res_list[auto_trying_times][0], hdmi_res_list[auto_trying_times][1]);
            nanokvm::write_small_uint(vi_width_path, hdmi_res_list[auto_trying_times][0]);
            nanokvm::write_small_uint(vi_height_path, hdmi_res_list[auto_trying_times][1]);

            vi_geometry.publish(hdmi_res_list[auto_trying_times][0], hdmi_res_list[auto_trying_times][1]);
            printf("[kvmv] restart cam...\n");
            restart_capture();
            nanokvm::sleep_ms(50);
            break;
        case 7: // Unknown reason
            printf("[kvmv] CSI abnormal: Unknown reason\n");
            break;
        }
    }
    err_code = refresh_vi_state();
    if (err_code == 1 || err_code == 2) return err_code;
    return 0;
}

/* Publish only a complete sample whose external-control cleanup succeeded. */
static uint8_t lt6911_get_csi_res(uint16_t Hactive, uint16_t Vactive,
    uint16_t *p_width, uint16_t *p_height)
{
    uint8_t res_type;
    static uint16_t old_Vactive, old_Hactive;
    res_type = check_res(Hactive, Vactive);
    if(res_type == NORMAL_RES)
    {
        if(old_Hactive != Hactive || old_Vactive != Vactive){
            old_Hactive = Hactive;
            old_Vactive = Vactive;
            *p_width = Hactive;
            *p_height = Vactive;
            res_type = NEW_RES;
        }
    }

    switch (res_type)
    {
    case NORMAL_RES:
        debug("[hdmi] get res : %d * %d\n", Hactive, Vactive);
        publish_rejected_input(0, 0);
        break;
    case NEW_RES:
        printf("[hdmi] get new res : %d * %d\n", Hactive, Vactive);
        write_res_to_file(Hactive, Vactive);
        publish_rejected_input(0, 0);
        break;
    case UNSUPPORT_RES:
        printf("[hdmi] get unsupport res : %d * %d\n", Hactive, Vactive);
        // Only a listed size: another mode would not help an unlisted one.
        if (!res_fits_video_memory(Hactive, Vactive) && listed_res(Hactive, Vactive))
            publish_rejected_input(Hactive, Vactive);
        else
            publish_rejected_input(0, 0);
        break;
    case UNKNOWN_RES:
        printf("[hdmi] get unknown res : %d * %d\n", Hactive, Vactive);
        break;
    }

	return res_type;
}

/* The one place where the detection thread reports a new input size: it is
   read into locals and published through the gate; the size files are already
   written when lt6911_get_csi_res returns. Called by the detection thread, and
   by kvmv_init before that thread exists. */
static uint8_t detect_csi_res(const nanokvm::ReceiverSnapshot &snapshot)
{
    uint16_t width = 0, height = 0;
    const uint8_t res_type = lt6911_get_csi_res(snapshot.width, snapshot.height, &width, &height);
    if (res_type == NEW_RES) vi_geometry.publish(width, height);
    kvmv_cfg.hdmi_res_type = res_type;
    return res_type;
}

/* Optional telemetry is sampled on receiver/mode transitions. Unavailable or
 * invalid telemetry never changes the detector's result or CSI geometry. */
static void log_receiver_diagnostics(const nanokvm::ReceiverSnapshot &sample,
    nanokvm::ReceiverKind kind)
{
    static nanokvm::DiagnosticSchedule schedule;
    static std::string previous;
    const auto now = std::chrono::steady_clock::now();
    if (receiver_diagnostics_pending.exchange(false, std::memory_order_relaxed)) schedule.reset();
    const uint64_t key = (uint64_t(kind) << 40) | (uint64_t(sample.state) << 32) |
        (uint64_t(sample.width) << 16) | sample.height;
    if (!schedule.due(key, now)) return;
    const auto diagnostic = hdmi_receiver.diagnostics(kind);
    schedule.completed(diagnostic, now);
    const auto text = nanokvm::format_receiver_diagnostics(diagnostic);
    if (text != previous) {
        fprintf(stderr, "%s\n", text.c_str());
        previous = text;
    }
}

// Resolve the register protocol before any model-specific transfer. The
// helper takes its own EDID lock. Keep admission, but drop the file lock
// before spawning it, and take a fresh sample on the next detector pass.
static int read_receiver_model(bool quiet)
{
    const int status = system(quiet ? "/usr/libexec/nanokvm/hardware get_hdmi_version 2>/dev/null" :
        "/usr/libexec/nanokvm/hardware get_hdmi_version");
    if (status != 0) {
        if (status != -1 && WIFEXITED(status) && nanokvm_stuck_bus(WEXITSTATUS(status)))
            return WEXITSTATUS(status);
        return ENODEV;
    }
    char model[8]{};
    if (nanokvm::read_small_file("/var/lib/nanokvm/device/hdmi_version", model, sizeof(model)) <= 0)
        return ENODEV;
    model[std::strcspn(model, "\r\n")] = 0;
    using nanokvm::ReceiverKind;
    if (!std::strcmp(model, "ux")) kvmv_cfg.receiver = ReceiverKind::UXC;
    else if (!std::strcmp(model, "d")) kvmv_cfg.receiver = ReceiverKind::D;
    else if (!std::strcmp(model, "c")) kvmv_cfg.receiver = ReceiverKind::C;
    else return ENODEV;
    receiver_diagnostics_pending.store(true, std::memory_order_relaxed);
    return 0;
}

// Logs the first failure with the helper's own message, then only a change
// between a stuck bus and other failures: a dead receiver is probed for as
// long as the server runs.
static int identify_hdmi_receiver()
{
    static int last_error = 0;
    const int error = read_receiver_model(last_error != 0);
    if (error && (!last_error || nanokvm_stuck_bus(error) != nanokvm_stuck_bus(last_error)))
        std::fprintf(stderr, "[hdmi] receiver not identified (%s); retrying\n", std::strerror(error));
    else if (!error && last_error)
        std::fprintf(stderr, "[hdmi] receiver identified as %s\n", nanokvm::receiver_name(kvmv_cfg.receiver.load()));
    last_error = error;
    return error;
}

// The retry deadlines are absolute. The 32-bit VI timestamp wraps after 49 days.
static uint64_t capture_monotonic_ms()
{
    timespec time{};
    clock_gettime(CLOCK_MONOTONIC, &time);
    return static_cast<uint64_t>(time.tv_sec) * 1000 + time.tv_nsec / 1000000;
}

static nanokvm::IdentifyPace identify_pace; // detector thread

static void retry_hdmi_identification(nanokvm::ReceiverAccess::Read &access,
    nanokvm::PcieRecovery *recovery)
{
    if (!identify_pace.due(access.generation, capture_monotonic_ms())) return;
    access.release_device();
    const int error = identify_hdmi_receiver();
    if (error) identify_pace.failed(capture_monotonic_ms());
    else vi_restart_pending.store(true);
    if (recovery) recovery->observe(access.generation, error ?
        nanokvm::ReceiverSnapshot{nanokvm::ReceiverState::IoError, 0, 0, error} :
        nanokvm::ReceiverSnapshot{nanokvm::ReceiverState::Ready});
}

/* A bus error is not a cable event: video does not pass through I2C. While
 * the receiver cannot be read, the signal follows the frames VI receives. Three
 * polls that find it not ready withdraw the signal. Both retain the last valid
 * geometry for recovery. */
static bool poll_hdmi_receiver(bool allow_auto_mode, bool initial = false,
    bool receiver_event = false, nanokvm::PcieRecovery *recovery = nullptr)
{
    // IRQs can represent a refresh-rate change without changing CSI dimensions.
    // Preserve the request across paused/settling admission as well.
    if (receiver_event) receiver_diagnostics_pending.store(true, std::memory_order_relaxed);
    auto access = receiver_access.read();
    if (!access && recovery) recovery->skip();
    if (!access && access.state != nanokvm::ReceiverState::IoError) {
        receiver_retry_pending.store(true, std::memory_order_relaxed);
        return false;
    }
    if (access && kvmv_cfg.receiver.load() == nanokvm::ReceiverKind::Unknown) {
        retry_hdmi_identification(access, recovery);
        receiver_unreadable = true;
        receiver_retry_pending.store(true, std::memory_order_relaxed);
        return false;
    }
    static unsigned failed_polls = 0, settling_polls = 0;
    static uint64_t observed_generation = 0;
    if (observed_generation != access.generation) {
        failed_polls = settling_polls = 0;
        observed_generation = access.generation;
    }
    const auto kind = kvmv_cfg.receiver.load();
    const auto sample = access ? hdmi_receiver.snapshot(kind) :
        nanokvm::ReceiverSnapshot{nanokvm::ReceiverState::IoError, 0, 0, access.error, 0};
    if (access && recovery) recovery->observe(access.generation, sample);
    if (access && sample.state != nanokvm::ReceiverState::IoError)
        log_receiver_diagnostics(sample, kind);
    // Publish records pending geometry without waiting for frame leases.
    // Release the device first so an MMF probe may proceed independently;
    // admission still orders this sample's publication before maintenance.
    access.release_device();
    if (sample.state == nanokvm::ReceiverState::IoError ||
        sample.state == nanokvm::ReceiverState::Settling) {
        if (failed_polls == 0 || failed_polls == 2)
            fprintf(stderr, "[hdmi] receiver %s (error=%d cleanup=%d); retaining geometry\n",
                sample.state == nanokvm::ReceiverState::IoError ? "I2C failure" : "not ready",
                sample.error, sample.cleanup_error);
        receiver_retry_pending.store(true, std::memory_order_relaxed);
        if (failed_polls < 3) ++failed_polls;
        // A transfer error tells us nothing about lock. Only three consecutive
        // not-ready replies can overrule the picture VI is still receiving.
        if (sample.state == nanokvm::ReceiverState::IoError) settling_polls = 0;
        else if (settling_polls < 3) ++settling_polls;
        receiver_unreadable = failed_polls >= 3 && settling_polls < 3;
        if (settling_polls >= 3) set_hdmi_detection_state(0);
        return false;
    }
    failed_polls = settling_polls = 0;
    receiver_unreadable = false;
    receiver_retry_pending.store(false, std::memory_order_relaxed);
    if (sample.state == nanokvm::ReceiverState::NoSignal) {
        set_hdmi_detection_state(0);
        return false;
    }
    const uint8_t type = detect_csi_res(sample);
    set_hdmi_detection_state(1);
    // A reset can stop VI even if the source comes back at the same size.
    // An EDID write in between keeps VI running, so it does not clear this.
    const bool rebuild = !initial && (type == NORMAL_RES || type == NEW_RES) && vi_restart_pending.exchange(false);
    if (!initial && (type == NEW_RES || rebuild)) kvmv_cfg.reopen_cam_flag = 1;
    if (!initial && type == UNKNOWN_RES && allow_auto_mode) {
        set_hdmi_mode(1);
        return true;
    }
    return false;
}

/* Without a signal, check once a second whether a source is connected. A
 * cable moved without a signal raises no receiver edge, so this is polled.
 * With a signal it is not read. Only LT6911D has the register, and only on
 * Cube and Lite: the PCIe board leaves the connector +5V pin unwired, and
 * what E5E0 senses is known only from the Cube. Runs after the signal edges
 * of the pass are serviced. */
static void poll_hdmi_source(uint64_t now, bool supported)
{
    static uint64_t last_read_ms = 0;
    static bool due = true;
    if (!supported) return;
    // A window left open stalls the receiver: close it first, also with a signal.
    if (hdmi_receiver.d_window_owed()) {
        auto access = receiver_access.read();
        if (!access) return;
        const bool closed = hdmi_receiver.release_d_window();
        access.release_device();
        if (!closed) return;
    }
    if (!__atomic_load_n(&hdmi_capture_enabled, __ATOMIC_ACQUIRE) || kvmv_hdmi_signal_active()) {
        hdmi_source_connected.store(-1, std::memory_order_relaxed);
        due = true;
        return;
    }
    if (!due && now - last_read_ms < 1000) return;
    auto access = receiver_access.read();
    if (!access) return; // busy, paused or settling: the next pass retries
    const int connected = hdmi_receiver.source_connected();
    access.release_device();
    last_read_ms = now;
    due = false;
    const int previous = hdmi_source_connected.exchange(int8_t(connected), std::memory_order_relaxed);
    if (connected != previous && connected >= 0)
        std::fprintf(stderr, "[hdmi] source %s\n", connected ? "connected" : "not connected");
}

// ==============================================================

// Called after dropping the poll's locks. Follow the control lock order,
// recheck the generation and keep raw EDID/sensor users out through settling.
// No frame mutex is held while the receiver boots.
static void recover_pcie(nanokvm::PcieRecovery &recovery, uint64_t now)
{
    if (!recovery.due(now, last_vi_state_code == 1)) return;
    std::unique_lock<std::mutex> guard(hdmi_control_mutex, std::try_to_lock);
    if (!guard || hdmi_maintenance_active || capture_stopped.load() ||
        !__atomic_load_n(&hdmi_capture_enabled, __ATOMIC_ACQUIRE) ||
        __atomic_load_n(&kvmv_cfg.try_exit_thread, __ATOMIC_ACQUIRE)) return;
    auto access = receiver_access.read();
    if (!access || access.generation != recovery.generation()) return;
    const bool deep = recovery.begin(now);
    const auto kind = kvmv_cfg.receiver.load();
    std::fprintf(stderr, "[hdmi] persistent I2C errors, %s PCIe receiver reset\n", deep ? "deep" : "normal");
    set_hdmi_detection_state(0); // no frames, and no VI restart by a reader, until it is back
    if (nanokvm_recover_pcie(nanokvm::receiver_settle_ms(kind), deep, &kvmv_cfg.try_exit_thread) != 0) {
        if (errno == ECANCELED) return; // the server is stopping
        perror("PCIe HDMI recovery");
    }
    vi_restart_pending.store(true);
    identify_pace.restart();
    receiver_diagnostics_pending.store(true, std::memory_order_relaxed);
}

// A real edge retains permission for automatic mode detection across a paused
// or failed read; a fallback read only updates the checked receiver snapshot.
template<class Events>
static bool service_hdmi_events(Events &events, uint64_t now, nanokvm::PcieRecovery *recovery,
    bool vi_refreshed = false, uint8_t vi_state = 0)
{
    if (vi_refreshed && !capture_park.parked()) events.observe_vi(vi_state);
    const auto request = events.next(now, receiver_retry_pending.load(std::memory_order_relaxed));
    if (!request) return false;
    const bool changed = poll_hdmi_receiver(request.edge, false, request.edge || request.resync, recovery);
    if (recovery) recover_pcie(*recovery, capture_monotonic_ms());
    events.completed(!receiver_retry_pending.load(std::memory_order_relaxed));
    return changed;
}

void* vi_subsystem_detection(void *)
{
    uint8_t auto_change_mode = 0;
    kvmv_cfg.thread_is_running = 1;
    char board[2] = {};
    const bool known_board = nanokvm::read_small_file("/var/lib/nanokvm/device/hw", board, sizeof(board)) > 0;
    nanokvm::PcieRecovery pcie_recovery;
    auto *recovery = known_board && board[0] == 'p' ? &pcie_recovery : nullptr;
    nanokvm::HdmiEvents<> events;
    auto previous_kind = nanokvm::ReceiverKind::Unknown;
    bool gpio_announced = false, previous_gpio_active = false;
    int previous_gpio_error = 0;

    // Refresh on elapsed time, not loop iterations whose work varies widely.
    last_vi_state_refresh_ms = vi_state_shared::monotonic_ms() - vi_state_publish_interval_ms;
    while(true)
    {
        if(__atomic_load_n(&kvmv_cfg.try_exit_thread, __ATOMIC_ACQUIRE) == 1)
            break;

        if (service_stopped_capture()) {
            // Retry incomplete driver cleanup without reopening an output or
            // consuming HDMI mode changes while capture is switched off.
            nanokvm::sleep_ms(1000);
            continue;
        }
        const uint64_t now = vi_state_shared::monotonic_ms();
        // Drain all edges, also during manual modes. The schedule latches the
        // applicable edge until a successful receiver read consumes it.
        const auto receiver_kind = kvmv_cfg.receiver.load();
        const bool source_detect = receiver_kind == nanokvm::ReceiverKind::D && known_board && board[0] != 'p';
        if (receiver_kind != previous_kind) {
            previous_kind = receiver_kind;
            gpio_announced = false;
        }
        events.observe(receiver_kind, now);
        if (!gpio_announced || previous_gpio_active != events.active() ||
            previous_gpio_error != events.error()) {
            std::fprintf(stderr, "[hdmi] INT 5021000.gpio:1 %s edge=%s error=%d\n",
                events.active() ? "GPIO-v2" : "unavailable; polling every 1s",
                receiver_kind == nanokvm::ReceiverKind::C ? "rising" : "falling", events.error());
            gpio_announced = true;
            previous_gpio_active = events.active();
            previous_gpio_error = events.error();
        }
        uint8_t get_new_hdmi_mode = get_hdmi_mode();
        uint8_t try_res;
        uint8_t err_code;
        uint8_t vi_state_refreshed = 0;
        uint8_t vi_state_due = vi_state_shared::monotonic_ms() - last_vi_state_refresh_ms >=
            (receiver_unreadable ? vi_state_unreadable_interval_ms : vi_state_publish_interval_ms);
        uint8_t manual_vi_init_now =
            (kvmv_cfg.hdmi_mode == 2 &&
             (get_new_hdmi_mode == 1 || kvmv_cfg.vi_detect_state == 0));
        uint8_t defer_vi_state_refresh =
            (kvmv_cfg.hdmi_mode == 1 &&
             (kvmv_cfg.vi_detect_state == 1 || get_new_hdmi_mode == 1)) ||
            (kvmv_cfg.hdmi_mode == 2 &&
             (manual_vi_init_now || kvmv_cfg.vi_detect_state == 1));

        if (vi_state_due && !defer_vi_state_refresh) {
            refresh_vi_state();
            vi_state_refreshed = 1;
        }

        switch (kvmv_cfg.hdmi_mode){
        case 0: {
            // Switching to Mode 0 requires restarting HDMI (effective only for PCIe version)
            // Handling of automatic detection situations
            if(get_new_hdmi_mode == 1){
                kvmv_cfg.vi_detect_state = 0;
                // reset hdmi
                reset_hdmi_for_detection();
            }
            if (service_hdmi_events(events, now, recovery, vi_state_refreshed, last_vi_state_code)) auto_change_mode = 1;
            break;
        }
        /* Mode 1 & 2 will disable API access to the image during detection,
           and will output -4: Modifying image resolution, please wait.*/
        case 1: // Automatically trying common resolutions
            /* kvmv_cfg.vi_detect_state :
             * 0: HDMI standard mode, detection program does not interfere with the camera
             * 1: Preparing / Testing in progress
             * 2: Test completed: Suitable resolution found,
             */

            if(get_new_hdmi_mode == 1){
                kvmv_cfg.vi_detect_state = 1;
            }
            if(kvmv_cfg.vi_detect_state == 1){
                try_res = auto_try_res();
                if (try_res == 1) {
                    kvmv_cfg.hdmi_res_err = NORMAL_RES;
                    kvmv_cfg.hdmi_try_rounds = 0;
                    kvmv_cfg.vi_detect_state = 2;
                } else if (try_res == 0) {
                    /*  There may be a situation where the correct resolution cannot be recognized
                        after one round of detection. By default, Try_rounds_HDMI_err_res rounds will be detected,
                        and if it cannot be detected, jump to the next mode */
                    kvmv_cfg.hdmi_res_err = ERROR_RES;
                    kvmv_cfg.hdmi_try_rounds++;
                    if(kvmv_cfg.hdmi_try_rounds >= Try_rounds_HDMI_err_res){
                        kvmv_cfg.hdmi_try_rounds = 0;
                        kvmv_cfg.vi_detect_state = 1;
                        if(auto_change_mode == 1){
                            auto_change_mode = 0;
                            set_hdmi_mode(0);
                        } else {
                            set_hdmi_mode(2);
                        }
                    }
                } else if (try_res == 2) {
                    kvmv_cfg.hdmi_try_rounds = 0;
                    // Cannot obtain HDMI input / No signal on HDMI. Pause one
                    // second instead of probing again after the 10 ms
                    // active poll.
                    nanokvm::sleep_ms(1000);
                }
            } else if (kvmv_cfg.vi_detect_state == 2){
                // Low-frequency detection of HDMI status, no log output
                if (vi_state_refreshed && last_vi_state_code != 1) {
                    kvmv_cfg.vi_detect_state = 1;
                }
            } else {
                kvmv_cfg.vi_detect_state = 1;
            }
            break;
        case 2:
            // Manually initialize VI.
            if (manual_vi_init_now) {
                // Initialize immediately when entering manual mode instead of
                // waiting for the next periodic state refresh.
                kvmv_cfg.vi_detect_state = 1;
            }
            if(manual_vi_init_now || vi_state_due){
                if (kvmv_cfg.vi_detect_state == 1){
                    // detect_res
                    if (get_manual_resolution()) {
                        debug("[kvmv] restart cam...\n");
                        restart_capture();
                    }

                    // Sample after a manual resolution change.
                    err_code = refresh_vi_state();
                    switch(err_code){
                    case 0:
                        debug("[kvmv] VI not init\n");
                        break;
                    case 1:
                        debug("[kvmv] HDMI and CSI status are normal\n");
                        kvmv_cfg.vi_detect_state = 2;
                        break;
                    case 2:
                        debug("[kvmv] HDMI abnormal\n");
                        break;
                    case 3:
                        debug("[kvmv] CSI abnormal: width too small\n");
                        break;
                    case 4:
                        debug("[kvmv] CSI abnormal: width too large\n");
                        break;
                    case 5:
                        debug("[kvmv] CSI abnormal: height too small\n");
                        break;
                    case 6:
                        debug("[kvmv] CSI abnormal: height too large\n");
                        break;
                    case 7:
                        debug("[kvmv] CSI abnormal: Unknown reason\n");
                        break;
                    }
                } else if (kvmv_cfg.vi_detect_state == 2){
                    // detection of HDMI status, no log output
                    err_code = last_vi_state_code;
                    if (err_code != 1) kvmv_cfg.vi_detect_state = 1;
                } else {
                    kvmv_cfg.vi_detect_state = 1;
                }
            }
            break;

        default:
            debug("Non-existent hdmi state = %d\n", kvmv_cfg.hdmi_mode);
            break;
        }
        poll_hdmi_source(vi_state_shared::monotonic_ms(), source_detect);

		const uint32_t poll_interval_ms =
			(kvmv_cfg.hdmi_mode == 0 || kvmv_cfg.vi_detect_state == 2)
				? vi_detection_idle_poll_ms
				: vi_detection_active_poll_ms;
		nanokvm::sleep_ms(poll_interval_ms);
    }
    kvmv_cfg.thread_is_running = 0;
    return NULL;
}

uint8_t frame_changed(nanokvm::Nv21Frame *raw)
{
    static nanokvm::FrameSampler sampler;
    return raw == nullptr || sampler.changed(raw->data(), raw->data_size(), raw->width(), raw->height());
}

// Per-calling-thread intent; actual encoder access remains serialized by vi_mutex.
static thread_local kvmv_video_sink video_sink = nullptr;
static thread_local uintptr_t video_sink_context = 0;

bool jpg_dump(kvmv_data_t* dump_to, nanokvm::JpegBuffer *raw)
{
    if(dump_to == NULL || raw == NULL || raw->data() == NULL || raw->data_size() == 0
            || raw->data_size() > UINT32_MAX || video_sink == nullptr){
        return false;
    }
    dump_to->img_data_size = raw->data_size();
    dump_to->img_data_type = VENC_MJPEG;
    return video_sink(video_sink_context, raw->data(), dump_to->img_data_size,
                      0, dump_to->img_data_size) == 0;
}

// Protected by vi_mutex; GUI intent is applied by the next capture, never by
// the HTTP thread. Wide video keeps channel 1; native MJPEG fits channel 0.
static bool mjpeg_422_disabled = false;
static unsigned mjpeg_422_frame_failures = 0;
static unsigned mjpeg_422_video_failures = 0; // video encoder failures in a row
static int mjpeg_chroma_choice = -1; // 4:2:2 until explicitly selected.
static uint64_t mjpeg_last_video_ms = 0, mjpeg_last_jpeg_ms = 0;
static unsigned mjpeg_last_video_width = 0;
static bool mjpeg_resolution_limited = false;
// Keep MJPEG's own VPSS output ahead of the server's 30 fps reader at every
// video resolution, reducing waits that pause the Go video capture worker.
static constexpr int mjpeg_next_to_video_fps = 33;
// Callers hold vi_mutex.
static bool mjpeg_422_requested()
{
    return mjpeg_chroma_choice != 0;
}
static std::atomic<bool> video_session_active{false};

void kvmv_set_video_session_active(int active)
{
    video_session_active.store(active != 0, std::memory_order_relaxed);
}

static bool mjpeg_video_reader_active(uint64_t now_ms)
{
    return video_session_active.load(std::memory_order_relaxed) || nanokvm::reader_active(mjpeg_last_video_ms, now_ms);
}
static bool mjpeg_jpeg_reader_active(uint64_t now_ms)
{
    return nanokvm::reader_active(mjpeg_last_jpeg_ms, now_ms);
}
static void disable_mjpeg_422(const char *reason)
{
    if (!mjpeg_422_disabled) {
        fprintf(stderr, "[kvmv] MJPEG 4:2:2 fallback until explicit retry or restart: %s\n", reason);
        mjpeg_422_disabled = true;
    }
}
static nanokvm::StreamSize mjpeg_parallel_size(nanokvm::StreamSize size, uint8_t codec,
                                              uint64_t now_ms)
{
    if (codec != VENC_MJPEG) return size;
    mjpeg_resolution_limited = size.width > 1920
        && mjpeg_last_video_width > 1920 && mjpeg_video_reader_active(now_ms);
    return mjpeg_resolution_limited ? nanokvm::limit_stream_width(size, 1920) : size;
}

using nanokvm::CaptureOutput;
static CaptureOutput capture_output(uint8_t codec, bool frame_detect, uint64_t now_ms, unsigned width)
{
    if (codec == VENC_H264 || codec == VENC_H265) {
        mjpeg_last_video_ms = now_ms;
        mjpeg_last_video_width = width;
    } else if (codec == VENC_MJPEG) {
        mjpeg_last_jpeg_ms = now_ms;
    }
    if (codec != VENC_MJPEG) return CaptureOutput::Video;
    if (!mjpeg_422_requested() || mjpeg_422_disabled || frame_detect || mjpeg_video_reader_active(now_ms))
        return CaptureOutput::Jpeg420;
    return CaptureOutput::Jpeg422;
}
int set_mjpeg_chroma(uint8_t enable_422)
{
    if (enable_422 > 1) return -1;
    pthread_mutex_lock(&vi_mutex);
    mjpeg_chroma_choice = enable_422;
    mjpeg_422_disabled = false; // An explicit GUI retry can recover without a reboot.
    mjpeg_422_frame_failures = 0;
    mjpeg_422_video_failures = 0;
    pthread_mutex_unlock(&vi_mutex);
    return 0;
}
uint8_t get_mjpeg_chroma_status()
{
    pthread_mutex_lock(&vi_mutex);
    uint8_t state = 0;
    const uint64_t now = capture_monotonic_ms();
    const bool video = mjpeg_video_reader_active(now);
    const bool capture_420 = mmf_vi_yuv420_active() != 0;
    if (cam->jpeg_422_open() && mjpeg_422_requested() && !capture_420
        && !mjpeg_422_disabled && kvmv_cfg.frame_detact == 0) state |= MJPEG_CHROMA_ACTIVE_422;
    if (video) state |= MJPEG_CHROMA_CAPTURE_420;
    if (mjpeg_422_disabled) state |= MJPEG_CHROMA_FALLBACK_ERROR;
    if (mjpeg_resolution_limited && video && mjpeg_jpeg_reader_active(now))
        state |= MJPEG_CHROMA_LIMIT_WIDTH;
    if (kvmv_cfg.frame_detact != 0) state |= MJPEG_CHROMA_FRAME_DETECT;
    pthread_mutex_unlock(&vi_mutex);
    return state;
}

// Tiled MJPEG request of the calling reader (kvmv_read_mjpeg_tiles_sink).
struct tile_request_t {
    bool key;
    int max_tiles;
};
static thread_local const tile_request_t *tile_request = nullptr;

// Region channels of kvm_mmf: tiles on one, whole pictures on the other, so
// neither is created again for every change of size.
static constexpr int tile_chn = 2, whole_chn = 3;

static void tile_put16(uint8_t *at, unsigned value) { at[0] = value & 0xff; at[1] = value >> 8 & 0xff; }
static void tile_put32(uint8_t *at, uint32_t value) { tile_put16(at, value & 0xffff); tile_put16(at + 2, value >> 16); }

// Logs a failed tile encode once per distinct result (every read retries).
static void tile_error(const char *what, int result)
{
    static int last = 0;
    if (result == last) return;
    last = result;
    fprintf(stderr, "[kvmv] %s failed: %#x\n", what, result);
    fflush(stderr);
}

// One tiled MJPEG message of the frame on vi_ch (width x height), see
// kvm_vision.h. Called with the frame and the JPEG hold held, without
// vi_mutex on MJPEG's own output.
static int8_t frame_to_tiles(int vi_ch, int width, int height, int quality)
{
    constexpr int tile = KVMV_TILE_SIZE, header = 8, record = 12;
    static thread_local std::vector<uint8_t> message;
    static uint8_t map[(1920 / 16) * (1920 / 16 + 1)];
    int cols = 0, rows = 0, changed = 0;
    if (tile_request->key) mmf_tile_map_reset();
    const int mapped = mmf_tile_map(vi_ch, map, sizeof(map), &cols, &rows, &changed);
    if (mapped == 0 && changed == 0) return 5;
    if (mapped < 0) {
        // No change map (no IVE driver that waits long enough): a bare JPEG
        // of the whole picture, which the server sends only when it differs.
        uint8_t *data = NULL;
        int size = 0, recreated = 0;
        const int encoded = mmf_enc_jpg_region(whole_chn, vi_ch, 0, 0, width, height, quality, &data, &size,
                                               &recreated);
        if (encoded != 0 || size <= 0) {
            tile_error("whole JPEG", encoded);
            return IMG_VENC_ERROR;
        }
        const int copied = video_sink(video_sink_context, data, size, 0, size);
        if (mmf_enc_jpg_region_free(whole_chn) != 0) return IMG_VENC_ERROR;
        return copied != 0 ? IMG_BUFFER_FULL : IMG_MJPEG_TYPE;
    }
    // Tiles whose rectangle covers a changed block. The last map row may
    // cover the bottom rows only (a strip ending at the bottom).
    struct rect { int x, y; } tiles[(1920 / tile + 1) * (1920 / tile + 1)];
    int count = 0;
    bool whole = mapped != 0;
    if (!whole) {
        const int tile_cols = (width + tile - 1) / tile, tile_rows = (height + tile - 1) / tile;
        for (int ty = 0; ty < tile_rows && !whole; ++ty) {
            const int y0 = std::min(ty * tile, height - tile);
            for (int tx = 0; tx < tile_cols; ++tx) {
                const int x0 = std::min(tx * tile, width - tile);
                bool hit = false;
                for (int row = 0; row < rows && !hit; ++row) {
                    const int top = row == rows - 1 && height % 16 ? height - 16 : row * 16;
                    if (top >= y0 + tile || top + 16 <= y0) continue;
                    for (int column = x0 / 16; column < (x0 + tile) / 16 && !hit; ++column)
                        hit = map[row * cols + column] != 0;
                }
                if (!hit) continue;
                if (count == tile_request->max_tiles) { whole = true; break; }
                tiles[count++] = {x0, y0};
            }
        }
    }
    if (whole) {
        tiles[0] = {0, 0};
        count = 1;
    }
    message.resize(header + record * count);
    message[0] = 1;
    message[1] = whole ? KVMV_TILE_FLAG_WHOLE : 0;
    tile_put16(&message[2], count);
    tile_put16(&message[4], width);
    tile_put16(&message[6], height);
    for (int i = 0; i < count; ++i) {
        const int w = whole ? width : tile, h = whole ? height : tile, ch = whole ? whole_chn : tile_chn;
        uint8_t *data = NULL;
        int size = 0, recreated = 0;
        const int encoded = mmf_enc_jpg_region(ch, vi_ch, tiles[i].x, tiles[i].y, w, h, quality, &data, &size,
                                               &recreated);
        if (encoded != 0 || size <= 0) {
            tile_error("tile JPEG", encoded);
            mmf_tile_map_reset();
            return IMG_VENC_ERROR;
        }
        uint8_t *at = &message[header + record * i];
        tile_put16(at, tiles[i].x);
        tile_put16(at + 2, tiles[i].y);
        tile_put16(at + 4, w);
        tile_put16(at + 6, h);
        tile_put32(at + 8, size);
        message.insert(message.end(), data, data + size);
        if (mmf_enc_jpg_region_free(ch) != 0) {
            mmf_tile_map_reset();
            return IMG_VENC_ERROR;
        }
        // The map compares with what the viewer has: keep what was sent. An
        // unchanged block equals the kept one already.
        if (const int kept = mmf_tile_map_keep(vi_ch, tiles[i].x, tiles[i].y, w, h); kept != 0) {
            tile_error("keeping a tile", kept);
            mmf_tile_map_reset();
            return IMG_VENC_ERROR;
        }
    }
    // The sink copies; a refused message leaves the client behind the map.
    if (video_sink(video_sink_context, message.data(), message.size(), 0, message.size()) != 0) {
        mmf_tile_map_reset();
        return IMG_BUFFER_FULL;
    }
    return IMG_MJPEG_TILES;
}

// Called with vi_mutex held. The dedicated JPEG lease stays protected by
// the MMF JPEG hold while video reads continue. Returns with vi_mutex released.
static int8_t frame_to_jpeg(int vi_ch, int width, int height, kvmv_data_t* dump_to, uint16_t quality)
{
    mmf_jpg_hold();
    // A frame the change map does not take (packed straight from capture,
    // wider than 1920, a width not a multiple of 16) is a bare JPEG from the
    // classic path, which the server sends only when it differs.
    if (tile_request && !mmf_tile_frame_supported(vi_ch))
        mmf_tile_map_reset();
    else if (tile_request) {
        // The change map and the tiles do not touch the capture: on MJPEG's
        // own output the video stream reads on meanwhile.
        pthread_mutex_unlock(&vi_mutex);
        const int8_t result = frame_to_tiles(vi_ch, width, height, quality);
        mmf_vi_frame_release(vi_ch);
        mmf_jpg_unhold();
        return result;
    }
    int8_t result = IMG_MJPEG_TYPE;
    int ret = mmf_enc_jpg_push_vi_with_quality(0, vi_ch, quality);
    pthread_mutex_unlock(&vi_mutex);
    uint8_t *data = NULL;
    int data_size = 0;
    if (ret != 0) {
        result = IMG_VENC_ERROR;
    } else if ((ret = mmf_enc_jpg_pop(0, &data, &data_size)) != 0 || data == NULL || data_size <= 0) {
        mmf_enc_jpg_deinit(0);
        result = IMG_VENC_ERROR;
    } else {
        // The sink copies before the encoder buffer is returned.
        int copied = video_sink(video_sink_context, data, data_size, 0, data_size);
        dump_to->img_data_size = data_size;
        dump_to->img_data_type = VENC_MJPEG;
        if (mmf_enc_jpg_free(0) != 0) {
            mmf_enc_jpg_deinit(0);
            dump_to->img_data_size = 0;
            dump_to->img_data_type = 0;
            result = IMG_VENC_ERROR;
        } else if (copied != 0) {
            result = IMG_BUFFER_FULL;
        }
    }
    mmf_vi_frame_release(vi_ch);
    mmf_jpg_unhold();
    return result;
}

uint8_t kvmvenc_fps = default_h264_fps;
// The H.264 profile of the read in progress (kvmv_read_video_sink_v3): 0 Main, 1 Constrained Baseline, 2 High.
uint8_t kvmvenc_h264_profile = 0;

static uint8_t h264_profile_for(uint8_t codec) { return codec == VENC_H265 ? 0 : kvmvenc_h264_profile; }

int init_venc_video(uint16_t width, uint16_t height, uint16_t bitrate, uint8_t codec,
	uint8_t fps)
{
	mmf_venc_cfg_t cfg{};
	cfg.type = codec == VENC_H265 ? 1 : 2; // MMF/PAYLOAD_TYPE_E: 1 h265, 2 h264
	cfg.h264_profile = h264_profile_for(codec);
    cfg.w = width;
    cfg.h = height;
    cfg.fmt = nanokvm::nv21_format();
	cfg.intput_fps = fps;
	cfg.output_fps = fps;
	cfg.bitrate = bitrate;

    kvm_venc.mmf_venc_chn = default_venc_chn;
	kvm_venc.enc_video_init = 0;
    kvm_venc.kvm_venc_cfg = cfg;

	int ret = mmf_del_venc_channel(kvm_venc.mmf_venc_chn);
	if (ret != 0) {
		fprintf(stderr,
			"[kvmv] VENC teardown failed: channel=%d codec=%d bitrate=%u error=%#x\n",
			kvm_venc.mmf_venc_chn, codec, bitrate, ret);
		fflush(stderr);
		return ret;
	}
	ret = mmf_add_venc_channel_v3(kvm_venc.mmf_venc_chn, &kvm_venc.kvm_venc_cfg);
	if (ret != 0) {
		fprintf(stderr,
			"[kvmv] VENC initialization failed: channel=%d codec=%d "
			"size=%ux%u bitrate=%u error=%#x\n",
			kvm_venc.mmf_venc_chn, codec, width, height, bitrate, ret);
		fflush(stderr);
		return ret;
	}
	kvm_venc.enc_video_init = 1;
	return 0;
}

// Classifies a pack by its first VCL NAL unit: 1 for an IDR/IRAP picture, 0
// for any other picture, -1 when the pack holds only parameter sets or SEI.
// All slices of a picture share the IDR/IRAP type, so the scan stops at the
// first slice header instead of walking the whole slice payload for the
// start codes that emulation prevention guarantees are absent.
static int annexb_picture_type(const uint8_t *data, int size, uint8_t codec)
{
	for (int i = 0; i + 3 < size;) {
		int prefix_size = 0;
		if (i + 4 < size && data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 0 && data[i + 3] == 1) {
			prefix_size = 4;
		} else if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1) {
			prefix_size = 3;
		}
		if (prefix_size == 0) {
			i++;
			continue;
		}

		int nal = i + prefix_size;
		if (nal >= size) {
			break;
		}
		if (codec == VENC_H264) {
			uint8_t nal_type = data[nal] & 0x1f;
			if (nal_type >= 1 && nal_type <= 5) {
				return nal_type == 5;
			}
		}
		if (codec == VENC_H265) {
			uint8_t nal_type = (data[nal] >> 1) & 0x3f;
			if (nal_type < 32) {
				return nal_type >= 16 && nal_type <= 21;
			}
		}
		i = nal + 1;
	}
	return -1;
}

int video_stream_dump(kvmv_data_t *dump_to, mmf_stream_t *dump_from, uint8_t codec)
{
	if (dump_from->count < 1 || dump_from->count > 8) {
		debug("[kvmv]invalid venc pack count: %d\n", dump_from->count);
		return IMG_VENC_ERROR;
	}

	uint32_t total_size = 0;
	int picture = -1;
	for (int i = 0; i < dump_from->count; i++) {
		if (dump_from->data[i] == NULL || dump_from->data_size[i] <= 0) {
			debug("[kvmv]invalid venc pack %d\n", i);
			return IMG_VENC_ERROR;
		}
		if ((uint32_t)dump_from->data_size[i] > UINT32_MAX - total_size) {
			debug("[kvmv]venc frame is too large\n");
			return IMG_VENC_ERROR;
		}
		total_size += dump_from->data_size[i];
		if (picture < 0) {
			picture = annexb_picture_type(dump_from->data[i], dump_from->data_size[i], codec);
		}
	}
	bool keyframe = picture == 1;

	// CVITEK normally emits SPS/PPS/IDR as three H.264 packs and
	// VPS/SPS/PPS/IDR as four H.265 packs. Keep that as a fallback for SDK
	// builds that do not expose Annex-B prefixes in every pack.
	keyframe = keyframe || (codec == VENC_H264 && dump_from->count >= 3) ||
		(codec == VENC_H265 && dump_from->count >= 4);

	uint32_t offset = 0;
	for (int i = 0; i < dump_from->count; i++) {
		if (video_sink(video_sink_context, dump_from->data[i],
		               dump_from->data_size[i], offset, total_size) != 0) {
			dump_to->img_data_size = 0;
			return IMG_BUFFER_FULL;
		}
		offset += dump_from->data_size[i];
	}
	dump_to->img_data_size = total_size;
	dump_to->img_data_type = keyframe ? IMG_H264_TYPE_IF : IMG_H264_TYPE_PF;
	return dump_to->img_data_type;
}

void set_frame_detact(uint8_t _frame_detact)
{
    uint8_t frame_detact = maxmin_data(100, 0, (int)_frame_detact);
    kvmv_cfg.frame_detact = frame_detact;
    debug("[kvmv] set_frame_detact = %d\n", kvmv_cfg.frame_detact);
    kvmv_cfg.stream_stop = 0;
}

// Cross-thread callers only enqueue intent; VENC is touched under vi_mutex.
static std::atomic<bool> requested_keyframe{false};

/*
 * The stream rate the server will request (0: unknown). When the HDMI input
 * is faster, VPSS drops the surplus input frames before converting them, so a
 * 30 fps stream of a 60 Hz source does half the VPSS work and DDR traffic.
 * Applied under vi_mutex by kvmv_read_img, at most once per second.
 */
static std::atomic<int> capture_target_fps{0};
// The nominal HDMI input rate (0: unknown), updated with the capture rate.
static std::atomic<int> capture_input_fps{0};
int kvmv_set_capture_fps(uint8_t fps)
{
    capture_target_fps.store(fps, std::memory_order_relaxed);
    return 0;
}

int kvmv_set_first_capture_yuv420(uint8_t want)
{
    mmf_vi_yuv420_request(want);
    return 0;
}

// Under vi_mutex like every other change of the VPSS outputs: a region is
// never attached between an output's detach and its stop or reconfiguration.
int kvmv_set_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
    pthread_mutex_lock(&vi_mutex);
    const int result = mmf_watermark_set(argb, geometry, count, ref_width, margin);
    pthread_mutex_unlock(&vi_mutex);
    return result;
}

int kvmv_watermark_missing(void)
{
    return mmf_watermark_missing();
}

// Under vi_mutex as well: the chain opens and closes under it.
int kvmv_set_camera_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin)
{
    pthread_mutex_lock(&vi_mutex);
    const int result = mmf_camera_watermark_set(argb, geometry, count, ref_width, margin);
    pthread_mutex_unlock(&vi_mutex);
    return result;
}

int kvmv_camera_watermark_missing(void)
{
    return mmf_camera_watermark_missing();
}

static void apply_capture_rate(void)
{
    static uint64_t last_ms = 0;
    const uint64_t now = vi_state_shared::monotonic_ms();
    if (now - last_ms < 1000) return;
    last_ms = now;
    const int input_fps = mmf_vi_input_fps();
    static nanokvm::InputRateFilter input_rate;
    capture_input_fps.store(input_rate.update(input_fps), std::memory_order_relaxed);
    mmf_vpss_set_rate(input_fps, capture_target_fps.load(std::memory_order_relaxed));
    static int published_fps = -1;
    if (input_fps != published_fps) {
        nanokvm::write_small_uint("/run/nanokvm/input_fps", input_fps);
        published_fps = input_fps;
    }
    // Straight from capture or through VPSS, and why (kvm_mmf.hpp).
    static int published_path = -1;
    const int path = mmf_video_path();
    if (path != published_path) {
        nanokvm::write_small_uint("/run/nanokvm/video_path", path);
        published_path = path;
    }
}
void kvmv_request_keyframe(void) {
 requested_keyframe.store(true, std::memory_order_relaxed);
}

static uint8_t video_output_fps(const nanokvm::GeometrySnapshot &src, int width, int height, uint8_t fps)
{
    const int limit = nanokvm::capture_stream_rate_limit(src.width, src.height, width, height);
    if (fps > limit) fps = limit;
    // Never configure the encoder above the rate that arrives: a 60 Hz input
    // with a 100 fps setting (a Cube keeps 60 Hz) would get the rate control
    // and the pre-submit pacing of 100 fps.
    const int input = capture_input_fps.load(std::memory_order_relaxed);
    if (input > 0 && fps > input) fps = input;
    return fps;
}

/*
 * Whether the running encoder module takes a new bit rate at a requested IDR (osdrv 0030, the read-only parameter
 * nk_idr_bitrate). Only then is a bit rate set on the running channel; the previous module, which runs until the
 * reboot after an update, may defer it indefinitely, so a change of the bit rate recreates the channel there.
 */
static bool encoder_takes_bitrate(void)
{
	static int takes = -1;
	if (takes < 0) {
		int v = 0;
		FILE *f = fopen("/sys/module/cvi_vc_driver/parameters/nk_idr_bitrate", "r");
		takes = f && fscanf(f, "%d", &v) == 1 && v == 1;
		if (f) fclose(f);
	}
	return takes;
}

static bool video_encoder_matches(const nanokvm::GeometrySnapshot &src, int width, int height,
	uint16_t bitrate, uint8_t codec, uint8_t fps)
{
	return kvm_venc.enc_video_init == 1 && width == kvm_venc.kvm_venc_cfg.w &&
		height == kvm_venc.kvm_venc_cfg.h && bitrate == kvm_venc.kvm_venc_cfg.bitrate &&
		(codec == VENC_H265 ? 1 : 2) == kvm_venc.kvm_venc_cfg.type &&
		h264_profile_for(codec) == kvm_venc.kvm_venc_cfg.h264_profile &&
		video_output_fps(src, width, height, fps) == kvm_venc.kvm_venc_cfg.output_fps;
}

// The camera chain is open (kvmv_camera_open until kvmv_camera_close).
// Guarded by vi_mutex.
static bool camera_chain_open;

// The picture submitted to the video encoder last (kvmv_video_times): its age
// at that moment and the moment. Then the times of the last one taken.
static int32_t submitted_age_us = -1;
static uint64_t submitted_at_us;
static int32_t video_capture_us = -1, video_encode_us = -1;

static uint64_t monotonic_us()
{
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (uint64_t)time.tv_sec * 1000000 + time.tv_nsec / 1000;
}

// Before the push: the frame's lease may end with it.
static void note_submission(int vi_ch)
{
	submitted_age_us = vi_ch >= 0 ? mmf_vi_frame_age_us(vi_ch) : -1;
	submitted_at_us = monotonic_us();
}

void kvmv_video_times(int32_t *capture_us, int32_t *encode_us)
{
	*capture_us = video_capture_us;
	*encode_us = video_encode_us;
}

/*
 * After the stream of frame N is out, submit the newest queued frame right
 * away so the hardware encodes it while frame N is copied and delivered; the
 * next read collects it (see kvmv_read_img). Wait briefly for a frame that is
 * about to finish, so it does not wait for the caller instead; otherwise the
 * next read acquires one as usual. nanokvm::presubmit_next_video_frame decides
 * when: without a JPEG reader at a high pixel rate, where one frame takes the
 * encoder about a whole frame period (3840x2160@30, 2560x1440@60,
 * 1920x1080@120); with a JPEG reader on its own output beside a video output
 * straight from capture also above 30 fps and half that pixel rate; with a
 * JPEG reader on the video output never, as the lease would block its reads.
 */
static void submit_next_video_frame(int vi_ch, int width, int height)
{
	// An H.264/H.265 frame holds the VPU core from its submission until it is
	// taken: one submitted ahead would stop the camera's encoder between reads,
	// for good once the reads stop.
	if (camera_chain_open) return;
	// MJPEG on its own output beside a video output straight from
	// capture holds no buffer of the video output.
	const bool jpeg_apart = mmf_vi_chn_direct(vi_ch) && cam->has_output(true);
	const int fps = kvm_venc.kvm_venc_cfg.output_fps;
	if (!nanokvm::presubmit_next_video_frame((long)width * height * fps, nanokvm::fast_pixel_rate, fps,
			mjpeg_jpeg_reader_active(capture_monotonic_ms()), jpeg_apart)) return;
	int len = 0, w = 0, h = 0, format = 0;
	if (mmf_vi_frame_try_pop_native(vi_ch, 5, &len, &w, &h, &format) != 0) return;
	note_submission(vi_ch);
	if (w != width || h != height || format != nanokvm::nv21_format()
		|| mmf_venc_push_vi(kvm_venc.mmf_venc_chn, vi_ch) != 0)
		mmf_vi_frame_release(vi_ch);
}

// The capture must supply a fresh frame after a channel or capture-mode change.
static constexpr int8_t IMG_RETRY_CAPTURE = -100;

int8_t frame_to_video(const nanokvm::GeometrySnapshot &src, uint8_t *data, int width, int height,
	int format, int vi_ch, kvmv_data_t *ret_stream, uint16_t bitrate, uint8_t codec,
	uint8_t fps, bool submitted = false)
{
	fps = video_output_fps(src, width, height, fps);
	int8_t ret = 0;
	mmf_stream_t stream = {};
	const uint16_t running_rate = encoder_takes_bitrate() ? kvm_venc.kvm_venc_cfg.bitrate : bitrate;
	bool recreate = !video_encoder_matches(src, width, height, running_rate, codec, fps);
	if (!recreate && bitrate != kvm_venc.kvm_venc_cfg.bitrate) {
		// Only the bit rate, on a module that takes it at the next IDR: set on the running channel. A channel
		// that refuses it is recreated, as with the previous module.
		if (mmf_venc_set_bitrate(kvm_venc.mmf_venc_chn, bitrate) == 0) kvm_venc.kvm_venc_cfg.bitrate = bitrate;
		else recreate = true;
	}
	if (recreate) {
		debug("[kvmv]init video codec=%d %dx%d bitrate=%d fps=%d\n",
			codec, width, height, bitrate, fps);
		if (init_venc_video(width, height, bitrate, codec, fps) != 0) {
			return -1;
		}
		// Teardown drained the pre-submitted frame and released its VI lease.
		if (submitted) return IMG_RETRY_CAPTURE;
	}

 if (requested_keyframe.exchange(false, std::memory_order_relaxed)) {
  // A failed request leaves the natural GOP cadence intact.
  mmf_venc_request_idr(kvm_venc.mmf_venc_chn);
 }

	if (!submitted) note_submission(vi_ch);
	int push_ret = submitted ? 0 : vi_ch >= 0
		? mmf_venc_push_vi(kvm_venc.mmf_venc_chn, vi_ch)
		: mmf_venc_push(kvm_venc.mmf_venc_chn, data, width, height, format);
	if (push_ret) {
		mmf_del_venc_channel(kvm_venc.mmf_venc_chn);
		if (vi_ch >= 0) {
			mmf_vi_frame_release(vi_ch);
		}
		kvm_venc.enc_video_init = 0;
		debug("[kvmv]mmf venc push failed!\n");
		return -1;
	}
	if (mmf_venc_pop(kvm_venc.mmf_venc_chn, &stream)) {
		mmf_venc_free(kvm_venc.mmf_venc_chn);
		mmf_del_venc_channel(kvm_venc.mmf_venc_chn);
		kvm_venc.enc_video_init = 0;
		debug("[kvmv]mmf venc pop failed!\n");
		return -1;
	}

	video_capture_us = submitted_age_us;
	video_encode_us = (int32_t)(monotonic_us() - submitted_at_us);
	ret = video_stream_dump(ret_stream, &stream, codec);
	mmf_venc_free(kvm_venc.mmf_venc_chn);
	if (ret >= 0 && vi_ch >= 0) submit_next_video_frame(vi_ch, width, height);
	debug("[kvmv]Frame size = %d; dump ret = %d\n", ret_stream->img_data_size, ret);
	return ret;
}

void kvmv_init(uint8_t _debug_info_en)
{
    pthread_mutex_init(&vi_mutex, NULL);
    if(_debug_info_en == 0) debug_en = 0;
    else                    debug_en = 1;

    // The HDMI source may already be stable before the detection thread starts.
    // Read the receiver's dimensions before MMF allocates VI pools: starting at
    // the provisional FHD geometry on another input fails every frame (CSI
    // bridge size errors, pre-raw retries) until detection restarts the
    // capture. The later detection thread still handles hot-plug/resolution
    // changes, and a failed read here leaves the provisional geometry.
    kvmv_cfg.receiver = nanokvm::ReceiverKind::Unknown;
    if (identify_hdmi_receiver() == 0) poll_hdmi_receiver(false, true);
    else receiver_retry_pending.store(true, std::memory_order_relaxed);

    cam->hmirror(1);
    cam->vflip(1);
    restart_capture();
    __atomic_store_n(&kvmv_cfg.try_exit_thread, 0, __ATOMIC_RELEASE);

    if(kvmv_cfg.thread_is_running == 1 || vi_detection_thread_started == 1){
        debug("[kvmv]thread is running!\r\n");
    } else {
        if (0 != pthread_create(&vi_detection_thread, NULL, vi_subsystem_detection, NULL)) {
            debug("[kvmv]create vi_subsystem_detection thread failed!\r\n");
        } else {
            vi_detection_thread_started = 1;
        }
    }
}

uint8_t check_kvmv(uint8_t _try_num)
{
    if(__atomic_load_n(&kvmv_cfg.hdmi_cable_state, __ATOMIC_ACQUIRE) == 0){
        debug("[kvmv]HDMI Cable not exist!\n");
        return 0;
    }
    if(_try_num >= KVMV_MAX_TRY_NUM){
        debug("[kvmv]try_num >= KVMV_MAX_TRY_NUM!\n");
        return 0;
    }
    if(kvmv_cfg.reopen_cam_flag.exchange(0) == 1){
        // Called by kvmv_read_img with vi_mutex already held.
        restart_capture_locked();
        debug("[kvmv]vi size changed, try again\n");
        return 1;
    }
    debug("[kvmv]just try again\n");
    return 1;
}

/* A step that creates, reconfigures or submits to the JPEG channel is admitted
   against the pass snapshot and runs under a lease on it (geometry_gate.hpp):
   the checked size stays valid until the lease is released, and a size that was
   published after the snapshot makes the step stale. Other codecs do not reach
   the JPEG encoder, whose wedge at a 4K input is what the gate prevents; they
   use the snapshot as it is. */
static nanokvm::JpegAdmission admit_capture_step(uint8_t type, const nanokvm::GeometrySnapshot &geometry)
{
    if (type != VENC_MJPEG)
        return {nanokvm::JpegVerdict::Allowed, nanokvm::GeometryGate::Lease()};
    return nanokvm::admit_jpeg_step(vi_geometry, geometry);
}

/*
 * One capture pass: encode the frame for the requested size and codec and hand
 * the bytes to the calling thread's sink (kvmv_read_video_sink_v3 or
 * kvmv_read_mjpeg_sink). _qlty is the MJPEG quality (20-99) or the H.264/H.265
 * bitrate (500-20000 Kbit/s). Return codes are listed in kvm_vision.h.
 */
static int kvmv_read_img_locked(uint16_t _width, uint16_t _height, uint8_t _type, uint16_t _qlty, bool screenshot);

// JPEG readers (the MJPEG stream, screenshots, MCP) take turns: one encodes
// outside vi_mutex (frame_to_jpeg), and another must not take its output's
// frame slot meanwhile. Lock order: jpeg_reader_mutex -> vi_gate -> vi_mutex
// -> the JPEG hold (kvm_mmf). Video reads pass vi_gate and take vi_mutex.
static pthread_mutex_t jpeg_reader_mutex = PTHREAD_MUTEX_INITIALIZER;

// A video read holds vi_mutex while its frame is in the encoder (15 of every
// 16.7 ms at 2560x1440 and 60 Hz) and its thread takes the mutex again at
// once, before a waiter runs. A JPEG read on its own output takes vi_mutex
// twice for a short time and waited a video frame each time. The gate gives
// it the next turn: it holds vi_gate while it waits for vi_mutex, and a video
// read passes vi_gate before it takes vi_mutex. Never taken with vi_mutex held.
static pthread_mutex_t vi_gate = PTHREAD_MUTEX_INITIALIZER;

static void vi_lock_jpeg(void)
{
    pthread_mutex_lock(&vi_gate);
    pthread_mutex_lock(&vi_mutex);
    pthread_mutex_unlock(&vi_gate);
}

static int kvmv_read_img(uint16_t _width, uint16_t _height, uint8_t _type, uint16_t _qlty, bool screenshot = false)
{
    if (_type != VENC_MJPEG) return kvmv_read_img_locked(_width, _height, _type, _qlty, screenshot);
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 1;
    if (pthread_mutex_timedlock(&jpeg_reader_mutex, &ts) != 0) return -5;
    const int result = kvmv_read_img_locked(_width, _height, _type, _qlty, screenshot);
    pthread_mutex_unlock(&jpeg_reader_mutex);
    return result;
}

static int kvmv_read_img_locked(uint16_t _width, uint16_t _height, uint8_t _type, uint16_t _qlty, bool screenshot)
{
    if (video_sink == nullptr) return IMG_VENC_ERROR;
    static uint8_t frame_undetact_count = 0;
    debug("[kvmv]kvmv_read_img type = %d...\n", _type);
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 1;
    if (pthread_mutex_timedlock(&vi_gate, &ts) != 0) return -5;
    // A video read only passes the gate; a JPEG read keeps it while it waits.
    if (_type != VENC_MJPEG) pthread_mutex_unlock(&vi_gate);
    int mutex_res = pthread_mutex_timedlock(&vi_mutex, &ts);
    if (_type == VENC_MJPEG) pthread_mutex_unlock(&vi_gate);
    if(mutex_res != 0){
        return -5;
    }
    if (capture_stopped.load()) {
        pthread_mutex_unlock(&vi_mutex);
        return -1;
    }
    if (set_capture_parked_locked(false) != 0) {
        pthread_mutex_unlock(&vi_mutex);
        return IMG_VENC_ERROR;
    }
    /* Auto-detection remains in vi_detect_state == 1 while HDMI is absent so
       that a newly connected source is discovered.  Report the cable state
       before that transient state; otherwise callers see an endless -4
       ("Modifying image resolution") even though no signal is present. */
    if (__atomic_load_n(&kvmv_cfg.hdmi_cable_state, __ATOMIC_ACQUIRE) == 0){
        pthread_mutex_unlock(&vi_mutex);
        return -1;
    }
    if (kvmv_cfg.hdmi_res_err == ERROR_RES){
        pthread_mutex_unlock(&vi_mutex);
        return -7;
    }
    if (kvmv_cfg.hdmi_res_type == UNSUPPORT_RES){
        pthread_mutex_unlock(&vi_mutex);
        return -6;
    }
    if (kvmv_cfg.vi_detect_state == 1){
        pthread_mutex_unlock(&vi_mutex);
        return -4;
    }
    uint8_t try_num = 0;
    // A pass whose geometry went stale starts again from a new snapshot; it does
    // not count as a failed try (check_kvmv would restart the capture).
    constexpr unsigned max_stale_passes = 4;
    unsigned stale_passes = 0;
    bool geometry_stale = false;
    do {
        geometry_stale = false;
        /* One snapshot of the detected input size per pass: everything below
           (stream size, MJPEG allowed or not, the frame rate limit) derives from
           it, nothing reads the live size again. */
        const nanokvm::GeometrySnapshot geometry = vi_geometry.snapshot();
        /* Authoritative MJPEG gate (the server file check is only a fast path).
           It runs on every pass, before any VPSS/JPEG channel is configured:
           a 4K input wedges the JPEG encoder. The steps that create or submit to
           the channel below are admitted again, under a lease on this snapshot. */
        if (_type == VENC_MJPEG && !nanokvm::mjpeg_input_allowed(geometry.width, geometry.height)) {
            pthread_mutex_unlock(&vi_mutex);
            return IMG_MJPEG_INPUT_BLOCKED;
        }
        const uint64_t capture_now = capture_monotonic_ms();
        const auto requested_output = screenshot
            ? nanokvm::screenshot_size(geometry.width, geometry.height, _width, _height)
            : nanokvm::stream_size(geometry.width, geometry.height, _width, _height);
        const auto output = mjpeg_parallel_size(requested_output, _type, capture_now);
        // H.264 encodes up to 2560x1440 (1080x1920 in portrait): above that
        // the encoder corrupts the picture or rejects it. Refuse before any
        // channel is set up; larger pictures need H.265.
        if (_type == VENC_H264 && !nanokvm::h264_output_allowed(output)) {
            pthread_mutex_unlock(&vi_mutex);
            return IMG_VENC_ERROR;
        }
        if (!output.width || !output.height) {
            pthread_mutex_unlock(&vi_mutex);
            return IMG_VENC_ERROR;
        }
        const auto kind = capture_output(_type, kvmv_cfg.frame_detact != 0, capture_now, output.width);
        const bool jpeg = kind != CaptureOutput::Video;
        const int capture_format = nanokvm::pixel_format(kind);
        mmf_vi_yuv420_request(kind != CaptureOutput::Jpeg422);
        if (mmf_vi_yuv420_pending()) {
            if (restart_capture_locked()) continue;
            pthread_mutex_unlock(&vi_mutex);
            return IMG_VENC_ERROR;
        }
        int retired = 0;
        if (jpeg && !mjpeg_video_reader_active(capture_now)) {
            // Release the provisional or expired NV21 output before a wide JPEG.
            retired = kvm_venc.enc_video_init ? mmf_del_venc_channel(kvm_venc.mmf_venc_chn) : 0;
            if (!retired) { kvm_venc.enc_video_init = 0; retired = cam->close_output(false); }
        }
        const bool jpeg_active = mjpeg_jpeg_reader_active(capture_now);
        if (!retired && !jpeg && cam->has_output(true) &&
                (!jpeg_active || (output.width > 1920 && cam->output_width(true) > 1920))) {
            retired = mmf_enc_jpg_deinit(0);
            if (!retired) retired = cam->close_output(true);
        }
        if (retired) {
            pthread_mutex_unlock(&vi_mutex);
            return IMG_VENC_ERROR;
        }
        if (!cam->matches_output(kind, output.width, output.height)) {
            // Allocate producer surfaces before encoder reference pools. This
            // avoids fragmentation on a live resolution/format change.
            retired = mmf_enc_jpg_deinit(0);
            if (!retired && kvm_venc.enc_video_init) retired = mmf_del_venc_channel(kvm_venc.mmf_venc_chn);
            if (!retired) { kvm_venc.enc_video_init = 0; retired = mmf_trim_idle_copy_buffers(); }
            if (retired) {
                pthread_mutex_unlock(&vi_mutex);
                return IMG_VENC_ERROR;
            }
        }
        if (cam->get_channel() < 0 || kvmv_cfg.vpss_width != output.width ||
                kvmv_cfg.vpss_height != output.height || cam->selected() != kind) {
            // The VPSS output the JPEG channel will use is configured under the lease.
            nanokvm::JpegAdmission resize_step = admit_capture_step(_type, geometry);
            if (resize_step.verdict == nanokvm::JpegVerdict::Blocked) {
                pthread_mutex_unlock(&vi_mutex);
                return IMG_MJPEG_INPUT_BLOCKED;
            }
            if (resize_step.verdict == nanokvm::JpegVerdict::Stale) {
                geometry_stale = true;
                continue;
            }
            if (cam->set_resolution(output.width, output.height, kind) != 0) {
                if (capture_format == nanokvm::nv16_format()) {
                    disable_mjpeg_422("VPSS configuration failed");
                    continue; // Preserve a working video output and retry JPEG as NV21.
                }
                kvmv_cfg.reopen_cam_flag = 1;
                pthread_mutex_unlock(&vi_mutex);
                return IMG_VENC_ERROR;
            }
            kvmv_cfg.vpss_width = output.width;
            kvmv_cfg.vpss_height = output.height;
            kvmv_cfg.reinit_flag = 1;
        }

        static uint16_t reported_width = 0, reported_height = 0;
        if (reported_width != output.width || reported_height != output.height) {
            for (const auto &value : {std::pair<const char *, unsigned>("/run/nanokvm/stream_width", output.width),
                    std::pair<const char *, unsigned>("/run/nanokvm/stream_height", output.height)}) {
                FILE *status = fopen(value.first, "w");
                if (status) { fprintf(status, "%u", value.second); fclose(status); }
            }
            reported_width = output.width;
            reported_height = output.height;
        }

        static nanokvm::StreamSize reported_jpeg{}, reported_video{};
        auto &reported_codec = _type == VENC_MJPEG ? reported_jpeg : reported_video;
        if (reported_codec.width != output.width || reported_codec.height != output.height) {
            const char *paths[] = {_type == VENC_MJPEG ? "/run/nanokvm/mjpeg_width" : "/run/nanokvm/video_width",
                                  _type == VENC_MJPEG ? "/run/nanokvm/mjpeg_height" : "/run/nanokvm/video_height"};
            const unsigned values[] = {output.width, output.height};
            for (int index=0; index<2; ++index) {
                FILE *status = fopen(paths[index], "w");
                if (status) { fprintf(status, "%u", values[index]); fclose(status); }
            }
            reported_codec = output;
        }
        if (kvmv_cfg.reinit_flag == 1) {
            if (cam->hmirror(1) != 0 || cam->vflip(1) != 0) {
                kvmv_cfg.reopen_cam_flag = 1;
                pthread_mutex_unlock(&vi_mutex);
                return IMG_VENC_ERROR;
            }
            kvmv_cfg.reinit_flag = 0;
        }
        // A paused consumer must not fill its queue and stall the shared input.
        if (cam->discard_other_pending(_type != VENC_MJPEG && mjpeg_jpeg_reader_active(capture_now)) != 0) {
            pthread_mutex_unlock(&vi_mutex);
            return IMG_VENC_ERROR;
        }
        // MJPEG's own output next to a video stream: a little above the rate
        // the server reads it at, so the VPSS converts few frames that are
        // dropped. The read waits for its frame outside vi_mutex. Any other
        // output runs at the capture rate.
        if (cam->get_channel() >= 0 && mmf_vpss_set_chn_max_rate(cam->get_channel(),
                !jpeg || !mjpeg_video_reader_active(capture_now) ? 0
                : mjpeg_next_to_video_fps) != 0) {
            pthread_mutex_unlock(&vi_mutex);
            return IMG_VENC_ERROR;
        }
        apply_capture_rate();
        nanokvm::Nv21Frame *img = NULL;
        int native_vi_ch = -1;
        int native_len = 0;
        int native_width = 0;
        int native_height = 0;
        int native_format = 0;
        // Collect a frame that the previous read already submitted when this
        // read asks for the same stream; otherwise retire it first.
        bool submitted = false;
        const int pending_vi = kvm_venc.enc_video_init ? mmf_venc_pending_vi(kvm_venc.mmf_venc_chn) : -1;
        // MJPEG on its own output leaves a video frame pre-submitted on the
        // video output alone; the next video read collects it. Retiring the
        // video encoder there on every JPEG read recreated it each time.
        const bool jpeg_beside_pending = jpeg
            && pending_vi >= 0 && pending_vi != cam->get_channel();
        if (pending_vi >= 0 && !jpeg_beside_pending) {
            // The encoder check compares the codec; the last read may have been
            // MJPEG's, beside this stream.
            if ((_type == VENC_H264 || _type == VENC_H265)
                    && pending_vi == cam->get_channel() && capture_format == nanokvm::nv21_format()
                    && kvmv_cfg.fresh_frame_count == 0
                    // On a module that takes a new bit rate at an IDR, the bit rate alone does not end the
                    // channel: frame_to_video sets it on the running one.
                    && video_encoder_matches(geometry, output.width, output.height,
                        encoder_takes_bitrate() ? kvm_venc.kvm_venc_cfg.bitrate : maxmin_data(20000, 500, (int)_qlty),
                        _type, kvmvenc_fps)) {
                submitted = true;
                native_vi_ch = pending_vi;
                native_width = output.width;
                native_height = output.height;
                native_format = capture_format;
            } else if (mmf_del_venc_channel(kvm_venc.mmf_venc_chn) == 0) {
                kvm_venc.enc_video_init = 0;
            } else {
                pthread_mutex_unlock(&vi_mutex);
                return IMG_VENC_ERROR;
            }
        }
        if (submitted) {
        } else if (_type == VENC_H264 || _type == VENC_H265 ||
                (_type == VENC_MJPEG && kvmv_cfg.frame_detact == 0)) {
            native_vi_ch = cam->get_channel();
            int native_result;
            if (jpeg) {
                // MJPEG's own output: wait for its frame outside vi_mutex, so
                // the video stream reads on meanwhile. A teardown waits for
                // the JPEG hold; one between the hold and vi_mutex again
                // releases the frame or deletes the output: start again
                // rather than count it as a failed 4:2:2 read. (A video read
                // meanwhile switches cam's current format, not this output.)
                mmf_jpg_hold();
                pthread_mutex_unlock(&vi_mutex);
                native_result = mmf_vi_frame_pop_own(native_vi_ch, &native_len, &native_width,
                        &native_height, &native_format);
                mmf_jpg_unhold();
                vi_lock_jpeg();
                if (native_result == 0 ? !mmf_vi_frame_leased(native_vi_ch)
                        : !cam->matches_output(kind, output.width, output.height)) {
                    native_vi_ch = -1;
                    geometry_stale = true;
                    continue;
                }
            } else {
                native_result = mmf_vi_frame_pop_native(native_vi_ch, &native_len, &native_width,
                        &native_height, &native_format);
            }
            // Another reader can select a different output while MJPEG waits
            // outside vi_mutex. Validate against this pass, not that selection.
            if (native_result != 0 || native_width != output.width
                    || native_height != output.height || native_format != capture_format) {
                if (native_result == 0) mmf_vi_frame_release(native_vi_ch);
                native_vi_ch = -1;
                if (capture_format == nanokvm::nv16_format()) {
                    // First frames may time out while the HDMI receiver warms.
                    // Retry before treating missing frames as a format failure.
                    if (native_result != 0 && ++mjpeg_422_frame_failures < 3) continue;
                    fprintf(stderr,"[kvmv] NV16 frame rejected: ch=%d result=%#x got=%dx%d fmt=%d expected=%ux%u fmt=%d\n", cam->get_channel(), native_result,native_width,native_height,native_format,output.width,output.height,capture_format);
                    disable_mjpeg_422("native VPSS frame unavailable or invalid");
                    continue; // Reconfigure to NV21 before attempting its copied path.
                }
                img = cam->read(kind, output.width, output.height);
            }
        } else {
            img = cam->read(kind, output.width, output.height);
        }
        if (native_vi_ch >= 0 && native_format == nanokvm::nv16_format()) mjpeg_422_frame_failures = 0;

        if(img != NULL || native_vi_ch >= 0){
            if(kvmv_cfg.fresh_frame_count != 0){
                // Do not restart VI after HDMI idle. Reopening the MMF
                // channel can exhaust the carveout heap when the detector
                // thread is also transitioning. Consume queued frames
                // instead; the camera buffer contains at most three frames.
                kvmv_cfg.fresh_frame_count--;
                if (native_vi_ch >= 0) {
                    mmf_vi_frame_release(native_vi_ch);
                } else {
                    delete img;
                }
                continue;
            }

            // Screenshots share the stream's capture format but leave its change detector alone.
            if (_type == VENC_MJPEG && !screenshot && kvmv_cfg.frame_detact != 0) {
                if(kvmv_cfg.stream_stop == 0){
                    frame_undetact_count++;
                } else {
                    frame_undetact_count = kvmv_cfg.frame_detact;
                }

                if(frame_undetact_count == kvmv_cfg.frame_detact){
                    frame_undetact_count = 0;

                    if(frame_changed(img) == 0){
                        debug("[kvmv]frame not changed...\n");
                        kvmv_cfg.stream_stop = 1;
                        delete img;
                        pthread_mutex_unlock(&vi_mutex);
                        return 5;
                    } else {
                        kvmv_cfg.stream_stop = 0;
                    }
                }
            }
        } else {
            delete img;
            debug("[kvmv]can`t get img...\n");
            continue;
        }

        // img exist
        // The input may have changed to 4K while the frame was prepared; the
        // JPEG channel must not be created or submitted to at that size. The
        // lease stays held to the end of the pass, through frame_to_jpeg and
        // to_jpeg, so the size checked here is the size they run at.
        nanokvm::JpegAdmission encode_step = admit_capture_step(_type, geometry);
        if (encode_step.verdict != nanokvm::JpegVerdict::Allowed) {
            if (native_vi_ch >= 0) mmf_vi_frame_release(native_vi_ch);
            else delete img;
            if (encode_step.verdict == nanokvm::JpegVerdict::Blocked) {
                pthread_mutex_unlock(&vi_mutex);
                return IMG_MJPEG_INPUT_BLOCKED;
            }
            geometry_stale = true;
            continue;
        }
        // Encode. Copy reserves are trimmed when a reader type changes, not
        // while MJPEG and a video stream take turns: the trim is a teardown
        // and waits for a JPEG encode outside vi_mutex.
        const bool other_reader = _type == VENC_MJPEG ? mjpeg_video_reader_active(capture_now)
                                                      : mjpeg_jpeg_reader_active(capture_now);
        if (kvmv_cfg.venc_type != _type && !other_reader && mmf_trim_idle_copy_buffers() != 0) {
            if (native_vi_ch >= 0) mmf_vi_frame_release(native_vi_ch);
            else delete img;
            pthread_mutex_unlock(&vi_mutex);
            return IMG_VENC_ERROR;
        }

        kvmv_cfg.venc_type = _type;

        if(kvmv_cfg.venc_type == VENC_MJPEG){
            kvmv_data_t frame;
            if (native_vi_ch >= 0) {
                int ret = frame_to_jpeg(native_vi_ch, native_width, native_height, &frame,
                    maxmin_data(99, 20, (int)_qlty));
                // On its own output frame_to_jpeg returned with vi_mutex
                // released; only a failure needs it again.
                if (native_format == nanokvm::nv16_format() && ret == IMG_VENC_ERROR && !tile_request) {
                    vi_lock_jpeg();
                    disable_mjpeg_422("native JPEG encoding failed");
                    pthread_mutex_unlock(&vi_mutex);
                }
                return ret;
            }
            if (tile_request) mmf_tile_map_reset(); // a copied frame bypasses the map
            nanokvm::JpegBuffer *jpg = img->to_jpeg(maxmin_data(99, 20, (int)_qlty));
            if(jpg == NULL || !jpg_dump(&frame, jpg)){
                delete jpg;
			    delete img;
                debug("[kvmv]JPEG encoding or the sink failed\n");
                pthread_mutex_unlock(&vi_mutex);
                return IMG_BUFFER_FULL;
            }
            delete jpg;
			delete img;
            pthread_mutex_unlock(&vi_mutex);
            return IMG_MJPEG_TYPE;
		} else if (kvmv_cfg.venc_type == VENC_H264 || kvmv_cfg.venc_type == VENC_H265){
            int ret;
            kvmv_data_t frame;
			uint8_t *frame_data = img == NULL ? NULL : (uint8_t *)img->data();
			int frame_width = img == NULL ? native_width : img->width();
			int frame_height = img == NULL ? native_height : img->height();
			int frame_format = img == NULL ? native_format : img->format();
			ret = frame_to_video(geometry, frame_data, frame_width, frame_height, frame_format,
				native_vi_ch, &frame, maxmin_data(20000, 500, (int)_qlty),
				kvmv_cfg.venc_type, kvmvenc_fps, submitted);
			delete img;
            // The previous frame is gone; acquire one for the current channel.
            if (ret == IMG_RETRY_CAPTURE) continue;
            if(ret < 0){
                if (native_vi_ch >= 0) mmf_vi_frame_release(native_vi_ch);
                // One failure is the VI-direct path switch: an encoder keeps
                // the input format of its first frame, so its first frame on
                // the other path fails and the next read creates a new one
                // (kvm_mmf, _mmf_vi_direct_recheck). Only failures in a row
                // point at the separate outputs.
                if (cam->jpeg_422_open() && !mjpeg_422_disabled
                        && ++mjpeg_422_video_failures >= 3) {
                    disable_mjpeg_422("video encoder failed with separate outputs");
                    // Retry through the existing NV21 output on the next read.
                    // Never close a producer until its JPEG lease is retired.
                    if (mmf_enc_jpg_deinit(0) == 0) cam->close_output(true);
                }
                pthread_mutex_unlock(&vi_mutex);
                return ret;
            }
            mjpeg_422_video_failures = 0;
            pthread_mutex_unlock(&vi_mutex);
            return ret;
        }
    } while (geometry_stale ? ++stale_passes <= max_stale_passes : check_kvmv(try_num++));
    pthread_mutex_unlock(&vi_mutex);
    // The input kept changing: report the resolution change, not a missing image.
    return geometry_stale ? -4 : IMG_NOT_EXIST;
}

static int kvmv_read_video(uint16_t _width, uint16_t _height, uint8_t _codec, uint8_t _h264_profile,
	uint16_t _bitrate, uint8_t _fps)
{
	if (_codec != VENC_H264 && _codec != VENC_H265) {
		return IMG_VENC_ERROR;
	}
	kvmvenc_h264_profile = _h264_profile <= 2 ? _h264_profile : 0;

    // Source geometry comes from the pass snapshot in kvmv_read_img.
    const int fps_limit = nanokvm::capture_rate_limit(_width, _height);
	kvmvenc_fps = maxmin_data(fps_limit, 10, (int)_fps);
	if (_width != 0 && _height != 0) {
		high_rate_log_request(_width, _height, _fps, kvmvenc_fps);
	}
	return kvmv_read_img(_width, _height, _codec,
		maxmin_data(20000, 500, (int)_bitrate));
}

int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile,
    uint16_t bitrate, uint8_t fps, kvmv_video_sink sink, uintptr_t context)
{
    if (sink == nullptr || video_sink != nullptr) return IMG_VENC_ERROR;
    video_sink = sink;
    video_sink_context = context;
    int result = kvmv_read_video(width, height, codec, h264_profile, bitrate, fps);
    video_sink = nullptr;
    video_sink_context = 0;
    return result;
}

static int read_full_jpeg_sink(uint16_t width, uint16_t height, uint16_t quality,
    kvmv_video_sink sink, uintptr_t context, bool screenshot)
{
    if (sink == nullptr || video_sink != nullptr) return IMG_VENC_ERROR;
    video_sink = sink;
    video_sink_context = context;
    int result = kvmv_read_img(width, height, VENC_MJPEG, quality, screenshot);
    video_sink = nullptr;
    video_sink_context = 0;
    return result;
}

int kvmv_read_mjpeg_sink(uint16_t width, uint16_t height, uint16_t quality,
    kvmv_video_sink sink, uintptr_t context)
{
    return read_full_jpeg_sink(width, height, quality, sink, context, false);
}

int kvmv_read_screenshot_sink(uint16_t width, uint16_t height, uint16_t quality,
    kvmv_video_sink sink, uintptr_t context)
{
    return read_full_jpeg_sink(width, height, quality, sink, context, true);
}

int kvmv_read_mjpeg_tiles_sink(uint16_t width, uint16_t height, uint16_t quality,
    uint8_t key, uint16_t max_tiles, kvmv_video_sink sink, uintptr_t context)
{
    if (sink == nullptr || video_sink != nullptr || max_tiles == 0) return IMG_VENC_ERROR;
    const tile_request_t request{key != 0, max_tiles};
    tile_request = &request;
    video_sink = sink;
    video_sink_context = context;
    int result = kvmv_read_img(width, height, VENC_MJPEG, quality);
    video_sink = nullptr;
    video_sink_context = 0;
    tile_request = nullptr;
    return result;
}

int kvmv_mjpeg_tiles_release(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 1;
    // JPEG readers take turns: no tiled read is in flight meanwhile; a
    // capture teardown (_mmf_deinit, under vi_mutex) frees the same.
    if (pthread_mutex_timedlock(&jpeg_reader_mutex, &ts) != 0) return -5;
    if (pthread_mutex_timedlock(&vi_mutex, &ts) != 0) {
        pthread_mutex_unlock(&jpeg_reader_mutex);
        return -5;
    }
    // A channel that could not be destroyed stays with its frame; the next
    // read or capture teardown tries again.
    const int closed = mmf_enc_jpg_region_close();
    mmf_tile_map_close();
    pthread_mutex_unlock(&vi_mutex);
    pthread_mutex_unlock(&jpeg_reader_mutex);
    return closed;
}

// A failed close stalls the LT6911D MCU. Stop and EDID maintenance must
// release it before pausing the detector. Caller holds admission and device ownership.
static int release_owed_receiver_window()
{
    if (hdmi_receiver.release_d_window()) return 0;
    errno = EIO;
    return -1;
}

// Caller owns receiver admission. Stop and teardown need the device lock
// only when the detector left a window open.
static int lock_and_release_owed_receiver_window()
{
    if (!hdmi_receiver.d_window_owed()) return 0;
    nanokvm::ReceiverFileLock ownership(NANOKVM_RECEIVER_CONTROL_TIMEOUT_MS);
    if (!ownership) return -1;
    return release_owed_receiver_window();
}

void kvmv_deinit()
{
    __atomic_store_n(&kvmv_cfg.try_exit_thread, 1, __ATOMIC_RELEASE);
    if (vi_detection_thread_started == 1) {
        pthread_join(vi_detection_thread, NULL);
        vi_detection_thread_started = 0;
    }

    // The detector has joined, so it can no longer retry a failed close.
    if (hdmi_receiver.d_window_owed()) {
        auto control = receiver_access.control();
        if (!control || lock_and_release_owed_receiver_window() != 0)
            std::fprintf(stderr, "[hdmi] failed to close LT6911D window on shutdown: %s\n",
                std::strerror(control ? errno : ETIMEDOUT));
    }
    set_hdmi_capture_enabled(0);
    /*
     * kvmv owns the whole MMF process lifetime. JPEG takes an additional MMF
     * reference while active, so a balanced single decrement can leave all
     * global JPEG/VENC/VB pools alive when Direct was selected last. There are
     * no workers left at this point; force the process-wide teardown. MMF
     * closes encoders before the camera channel so an encoder cannot retain a
     * frame whose VI producer has already been destroyed.
     */
    cam->shutdown();
    pthread_mutex_destroy(&vi_mutex);
}

static int set_owned_hdmi_reset(bool asserted)
{
    const char *path = "/sys/bus/platform/devices/hdmi-reset/asserted";
    FILE *file = fopen(path, "w");
    if (!file) { perror("HDMI reset open"); return -1; }
    const char value = asserted ? '1' : '0';
    const bool written = fwrite(&value, 1, 1, file) == 1;
    const int closed = fclose(file);
    if (!written || closed != 0) { perror("HDMI reset write"); return -1; }
    return 0;
}

static void load_hdmi_board()
{
    if(kvmv_cfg.hw_version == 0){

	    char RW_Data[2];
        if(nanokvm::read_small_file("/var/lib/nanokvm/device/hw", RW_Data, sizeof(RW_Data)) >= 0){
            switch(RW_Data[0]){
                case 'a':
                case 'b':
                case 'p':
                    kvmv_cfg.hw_version = RW_Data[0];
                    break;
                default :
                    kvmv_cfg.hw_version = 'a';
            }
        }
    }
}

// Called with the server's capture worker paused. Maintenance never changes
// the MMF lifetime: preserve a running pipeline, or leave a stopped one empty.
// The EDID utility may pulse reset itself, so restore its entry state on exit.
int kvmv_edid_maintenance(uint8_t pause)
{
    std::lock_guard<std::mutex> guard(hdmi_control_mutex);
    if (pause ? hdmi_maintenance_active : !hdmi_maintenance_active) {
        errno = pause ? EBUSY : EINVAL;
        return -1;
    }
    // End the session even when cleanup cannot acquire receiver ownership.
    // A subsequent explicit capture control must remain able to recover it.
    if (!pause) hdmi_maintenance_active = false;
    auto control = receiver_access.control();
    if (!control) { errno = ETIMEDOUT; return -1; }
    nanokvm::ReceiverFileLock ownership(NANOKVM_RECEIVER_CONTROL_TIMEOUT_MS);
    if (!ownership) return -1;
    load_hdmi_board();
    const bool pcie = kvmv_cfg.hw_version == 'p';
    static uint8_t previous_capture = 0;
    if (pause) {
        // Failed admission leaves capture intent unchanged; the caller must
        // not resume a maintenance session that never started.
        if (release_owed_receiver_window() != 0) return -1;
        if (pcie && set_owned_hdmi_reset(true) != 0) return -1;
        previous_capture = __atomic_load_n(&hdmi_capture_enabled, __ATOMIC_ACQUIRE);
        control.pause();
        set_hdmi_capture_enabled(0);
        hdmi_maintenance_active = true;
    } else {
        const bool resume = previous_capture != 0 && !capture_stopped.load();
        // Until a successful restore the detector remains paused.
        if (pcie && set_owned_hdmi_reset(!resume) != 0) return -1;
        kvmv_cfg.fresh_frame_count = fresh_frame_discard_count;
        if (resume) {
            const int settle = pcie ? nanokvm::receiver_settle_ms(
                kvmv_cfg.receiver.load()) : NANOKVM_RECEIVER_MAINTENANCE_MS;
            control.resume(std::chrono::milliseconds(settle), !pcie);
            receiver_diagnostics_pending = true;
            receiver_retry_pending.store(true, std::memory_order_relaxed);
        }
        set_hdmi_capture_enabled(resume);
    }
    return 0;
}

static int control_hdmi_receiver(uint8_t _en)
{
    load_hdmi_board();
    auto control = receiver_access.control();
    if (!control) { errno = ETIMEDOUT; return -1; }
    // Cube/Lite have no reset GPIO, but still pause the detector and release
    // the capture pipeline through the same logical enable/disable path.
    if(kvmv_cfg.hw_version != 'p'){
        if (_en == 0) {
            if (lock_and_release_owed_receiver_window() != 0) return -1;
            control.pause();
        } else control.resume();
        set_hdmi_capture_enabled(_en != 0);
        return 0;
    }
    // A raw EDID client may also own the receiver. Never reset underneath it.
    nanokvm::ReceiverFileLock ownership(NANOKVM_RECEIVER_CONTROL_TIMEOUT_MS);
    if (!ownership) return -1;
    if (_en == 0) {
        control.pause();
        set_hdmi_capture_enabled(0);
        return set_owned_hdmi_reset(true);
    }
    if (set_owned_hdmi_reset(false) != 0) return -1;
    // Readiness is a monotonic admission deadline, not a sleep on the frame
    // path. Each model has its own minimum quiet window.
    kvmv_cfg.fresh_frame_count = fresh_frame_discard_count;
    control.resume(std::chrono::milliseconds(nanokvm::receiver_settle_ms(
            kvmv_cfg.receiver.load())));
    receiver_diagnostics_pending = true;
    receiver_retry_pending.store(true, std::memory_order_relaxed);
    set_hdmi_capture_enabled(1);
    return 0;
}

// Lock order: vi_mutex -> receiver admission/device ownership. Release the
// receiver locks before MMF calls into the sensor driver, which owns the same
// device lock. hdmi_control_mutex serializes intent before these locks.
// JPEG teardown waits for its in-flight frame through MMF's hold.
int kvmv_hdmi_control(uint8_t enabled)
{
    std::lock_guard<std::mutex> guard(hdmi_control_mutex);
    if (hdmi_maintenance_active) { errno = EBUSY; return -1; }
    pthread_mutex_lock(&vi_mutex);
    int result = control_hdmi_receiver(enabled);
    if (result == 0) {
        if (!enabled) {
            capture_stopped.store(true);
            // A leased frame can defer teardown. The stopped loop retries it,
            // and restart checks the full teardown again before opening VI.
            shutdown_capture_locked();
        } else if (capture_stopped.exchange(false)) {
            // Reinitialization probes the sensor: respect the receiver's quiet
            // window before rebuilding VI, even without a viewer yet.
            if (kvmv_cfg.hw_version == 'p')
                nanokvm::sleep_ms(nanokvm::receiver_settle_ms(
                    kvmv_cfg.receiver.load()));
            if (!restart_capture_locked()) result = -1;
        }
    }
    pthread_mutex_unlock(&vi_mutex);
    return result;
}

static void reset_hdmi_for_detection()
{
    std::lock_guard<std::mutex> guard(hdmi_control_mutex);
    // A detector pass queued before disable/maintenance must not turn capture
    // back on. Receiver ownership can wait without blocking frame readers.
    if (!capture_stopped.load() && !hdmi_maintenance_active && control_hdmi_receiver(0) == 0) {
        nanokvm::sleep_ms(10);
        control_hdmi_receiver(1);
    }
}

/* Caller holds vi_mutex. Parking deletes the video and JPEG encoder
   channels: a frame pre-submitted to the video encoder leases a VPSS buffer
   until collected, the next viewer starts with a new channel and an IDR
   anyway, and the encoder memory is free while nobody watches. Disabled
   output pools are reclaimed after existing leases end and restored before
   the next consumer enables the output. */
static int set_capture_parked_locked(bool parked)
{
    return capture_park.set(parked, [] {
        if (kvm_venc.enc_video_init) {
            const int retired = mmf_del_venc_channel(kvm_venc.mmf_venc_chn);
            if (retired != 0) return retired;
            kvm_venc.enc_video_init = 0;
        }
        return mmf_enc_jpg_deinit(0);
    }, [](bool enabled) { return cam->set_enabled(enabled); });
}

// scaled: a small picture of the whole screen whatever the input's size, for
// people to look at. Otherwise the picture is the input's own size, for the
// models, and the input is at most Full HD.
static int read_bgr_planar(uint16_t width, uint16_t height, uint8_t *out, uint32_t size, bool scaled)
{
    pthread_mutex_lock(&vi_mutex);
    // The same states the stream reader reports (kvmv_read_img): no cable,
    // then a capture that is changing or cannot run.
    if (capture_stopped.load() ||
        __atomic_load_n(&kvmv_cfg.hdmi_cable_state, __ATOMIC_ACQUIRE) == 0) {
        pthread_mutex_unlock(&vi_mutex);
        return -10;
    }
    if (kvmv_cfg.hdmi_res_err == ERROR_RES || kvmv_cfg.hdmi_res_type == UNSUPPORT_RES) {
        pthread_mutex_unlock(&vi_mutex);
        return -12;
    }
    if (kvmv_cfg.vi_detect_state == 1) {
        pthread_mutex_unlock(&vi_mutex);
        return -11;
    }
    // A new input size seen without a viewer: restart the capture for it, as
    // the stream reader would (check_kvmv), so VPSS gives the new picture.
    if (kvmv_cfg.reopen_cam_flag.exchange(0) == 1) restart_capture_locked();
    // Admitted against the protected input geometry (geometry_gate.hpp), as
    // the JPEG steps are: the size asked for is the input's (even), and the
    // input is at most Full HD, whose video buffers leave the models room.
    // The lease keeps the geometry from changing until the picture is taken.
    const nanokvm::GeometrySnapshot geometry = vi_geometry.snapshot();
    if (!scaled && (uint32_t(geometry.width) * geometry.height > 1920u * 1080u || geometry.width > 1920
        || geometry.height > 1920)) {
        pthread_mutex_unlock(&vi_mutex);
        return -14;
    }
    // A scaled picture is never larger than the screen.
    const bool fits = scaled ? width <= geometry.width && height <= geometry.height
                             : (geometry.width & ~1) == width && (geometry.height & ~1) == height;
    nanokvm::GeometryGate::Lease lease;
    if (!fits || !(lease = vi_geometry.lease(geometry))) {
        pthread_mutex_unlock(&vi_mutex);
        return -13;
    }
    // The models read the screen as it is; a picture for people is marked.
    const int result = mmf_read_bgr_planar(width, height, out, size, 500, scaled);
    lease.release();
    pthread_mutex_unlock(&vi_mutex);
    return result;
}

int kvmv_read_bgr_planar(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
    return read_bgr_planar(width, height, out, size, false);
}

int kvmv_read_bgr_scaled(uint16_t width, uint16_t height, uint8_t *out, uint32_t size)
{
    return read_bgr_planar(width, height, out, size, true);
}

int kvmv_set_capture_parked(uint8_t parked)
{
    pthread_mutex_lock(&vi_mutex);
    const int result = capture_stopped.load() ? 0 : set_capture_parked_locked(parked != 0);
    pthread_mutex_unlock(&vi_mutex);
    if (result != 0) debug("[kvmv]capture %s failed: %d\n", parked ? "park" : "resume", result);
    return result;
}

int kvmv_capture_reclaim_pending(void)
{
    pthread_mutex_lock(&vi_mutex);
    const int pending = mmf_vi_has_pending_pool();
    pthread_mutex_unlock(&vi_mutex);
    return pending;
}

uint8_t kvmv_hdmi_signal_active()
{
    uint8_t enabled = __atomic_load_n(&hdmi_capture_enabled, __ATOMIC_ACQUIRE);
    uint8_t active = __atomic_load_n(&hdmi_signal_active, __ATOMIC_ACQUIRE);
    return enabled != 0 && active != 0 ? 1 : 0;
}

int8_t kvmv_hdmi_source_connected()
{
    if (!__atomic_load_n(&hdmi_capture_enabled, __ATOMIC_ACQUIRE) || kvmv_hdmi_signal_active()) return -1;
    return hdmi_source_connected.load(std::memory_order_relaxed);
}

// The camera chain holds the media system the capture also uses: open and
// close under vi_mutex like the capture's own start and stop.
int kvmv_camera_open(const uint8_t *jpeg, uint32_t size, uint16_t width, uint16_t height,
    uint16_t kbps, uint8_t fps)
{
    pthread_mutex_lock(&vi_mutex);
    // No video frame is submitted ahead from here on; one that is now gives
    // its channel up with it (a new channel starts with an IDR).
    camera_chain_open = true;
    if (kvm_venc.enc_video_init && mmf_venc_pending_vi(kvm_venc.mmf_venc_chn) >= 0
            && mmf_del_venc_channel(kvm_venc.mmf_venc_chn) == 0)
        kvm_venc.enc_video_init = 0;
    const int result = mmf_camera_open(jpeg, size, width, height, kbps, fps);
    if (result != 0) camera_chain_open = false;
    pthread_mutex_unlock(&vi_mutex);
    return result;
}

int kvmv_camera_push(const uint8_t *jpeg, uint32_t size, uint64_t pts_us)
{
    return mmf_camera_push(jpeg, size, pts_us, 1000);
}

int kvmv_camera_read(kvmv_video_sink sink, uintptr_t context, uint16_t timeout_ms, uint64_t *pts_us)
{
    if (!sink) return IMG_VENC_ERROR;
    mmf_stream_t stream = {};
    const int popped = mmf_camera_pop(&stream, pts_us, timeout_ms);
    if (popped == -EAGAIN) return IMG_NOT_EXIST;
    if (popped == -EPERM) return KVMV_CAMERA_NO_WATERMARK;
    if (popped != 0) return IMG_VENC_ERROR;
    uint32_t total = 0;
    bool key = false;
    for (int i = 0; i < stream.count; ++i) {
        total += (uint32_t)stream.data_size[i];
        key = key || annexb_picture_type(stream.data[i], stream.data_size[i], VENC_H264) == 1;
    }
    uint32_t offset = 0;
    for (int i = 0; i < stream.count; ++i) {
        if (sink(context, stream.data[i], (uint32_t)stream.data_size[i], offset, total) != 0) {
            mmf_camera_free();
            return IMG_BUFFER_FULL;
        }
        offset += (uint32_t)stream.data_size[i];
    }
    mmf_camera_free();
    return key ? IMG_H264_TYPE_IF : IMG_H264_TYPE_PF;
}

int kvmv_camera_snapshot(kvmv_video_sink sink, uintptr_t context, uint8_t quality, uint16_t timeout_ms)
{
    if (!sink) return IMG_VENC_ERROR;
    mmf_stream_t stream = {};
    const int made = mmf_camera_jpeg(&stream, quality, timeout_ms);
    if (made == -EAGAIN) return IMG_NOT_EXIST;
    if (made == -EPERM) return KVMV_CAMERA_NO_WATERMARK;
    if (made != 0) return IMG_VENC_ERROR;
    uint32_t total = 0;
    for (int i = 0; i < stream.count; ++i) total += (uint32_t)stream.data_size[i];
    uint32_t offset = 0;
    for (int i = 0; i < stream.count; ++i) {
        if (sink(context, stream.data[i], (uint32_t)stream.data_size[i], offset, total) != 0) {
            mmf_camera_jpeg_free();
            return IMG_BUFFER_FULL;
        }
        offset += (uint32_t)stream.data_size[i];
    }
    mmf_camera_jpeg_free();
    return 0;
}

int kvmv_camera_idr(void)
{
    return mmf_camera_request_idr();
}

int kvmv_camera_close(void)
{
    pthread_mutex_lock(&vi_mutex);
    const int result = mmf_camera_close();
    camera_chain_open = false;
    pthread_mutex_unlock(&vi_mutex);
    return result;
}
