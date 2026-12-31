/* SPDX-License-Identifier: GPL-3.0-only
 * The capture library (libkvm.so, parts/capture/kvm_vision.h) of a NanoKVM without a video input (pgo/README.md,
 * "Without a device"): the pictures come encoded from files that pgo/emulated/clips.py makes, in the packs and at the
 * times the encoder gives them. The server's own work on a frame starts at the callback and is the same.
 * NKOS_CLIPS is the directory of h264, h265, jpeg and tiles: records of u32le size, u8 key, data. */
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "kvm_vision.h"

struct clip {
    const uint8_t *start, *end, *next;
};

static struct clip videos[2], jpegs, tiles;
static pthread_once_t loaded = PTHREAD_ONCE_INIT;
static pthread_mutex_t picture_lock = PTHREAD_MUTEX_INITIALIZER;
static int want_key = 1;
static uint8_t input_fps = 60;

static void load(struct clip *clip, const char *name) {
    const char *directory = getenv("NKOS_CLIPS");
    char path[512];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", directory ? directory : "/var/tmp/nkos-clips", name);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0 || fstat(fd, &st) || st.st_size < 6) {
        fprintf(stderr, "[capture stub] no clip %s\n", path);
        abort();
    }
    clip->start = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE | MAP_POPULATE, fd, 0);
    if (clip->start == MAP_FAILED) abort();
    clip->end = clip->start + st.st_size;
    clip->next = clip->start;
    close(fd);
}

static void load_all(void) {
    load(&videos[0], "h264");
    load(&videos[1], "h265");
    load(&jpegs, "jpeg");
    load(&tiles, "tiles");
}

/* The next record; with key the next one that has the mark. The clip starts with one. */
static const uint8_t *take(struct clip *clip, int key, uint32_t *size, int *is_key) {
    for (;;) {
        if (clip->next >= clip->end) clip->next = clip->start;
        const uint8_t *r = clip->next;
        *size = r[0] | r[1] << 8 | r[2] << 16 | (uint32_t)r[3] << 24;
        *is_key = r[4];
        clip->next = r + 5 + *size;
        if (!key || *is_key) return r + 5;
    }
}

static void write_value(const char *name, unsigned value) {
    char path[64];
    snprintf(path, sizeof path, "/run/nanokvm/%s", name);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%u", value);
    fclose(f);
}

void kvmv_init(uint8_t debug) {
    (void)debug;
    pthread_once(&loaded, load_all);
    mkdir("/run/nanokvm", 0755);
    static const char *const widths[] = {"width", "stream_width", "video_width", "mjpeg_width"};
    static const char *const heights[] = {"height", "stream_height", "video_height", "mjpeg_height"};
    for (int i = 0; i < 4; i++) write_value(widths[i], 1920), write_value(heights[i], 1080);
    write_value("input_fps", input_fps);
    write_value("state", 1);
}

/* A key frame's parameter sets and slices are packs of their own; a delta frame is one. */
static int packs(const uint8_t *data, uint32_t size, int key, kvmv_video_sink sink, uintptr_t context) {
    uint32_t at = 0;
    while (at < size) {
        uint32_t next = size;
        if (key)
            for (uint32_t i = at + 4; i + 4 <= size && i < at + 1024; i++)
                if (!data[i] && !data[i + 1] && !data[i + 2] && data[i + 3] == 1) {
                    next = i;
                    break;
                }
        if (sink(context, data + at, next - at, at, size)) return -1;
        at = next;
    }
    return 0;
}

int kvmv_read_video_sink_v3(uint16_t width, uint16_t height, uint8_t codec, uint8_t h264_profile, uint16_t bitrate,
                            uint8_t fps, kvmv_video_sink sink, uintptr_t context) {
    (void)width, (void)height, (void)h264_profile, (void)bitrate, (void)fps;
    static uint8_t last;
    uint32_t size;
    int key;
    pthread_once(&loaded, load_all);
    if (codec != 1 && codec != 2) return IMG_VENC_ERROR;
    int want = __atomic_exchange_n(&want_key, 0, __ATOMIC_ACQ_REL) || last != codec;
    last = codec;
    const uint8_t *data = take(&videos[codec - 1], want, &size, &key);
    if (packs(data, size, key, sink, context)) {
        __atomic_store_n(&want_key, 1, __ATOMIC_RELEASE);
        return IMG_BUFFER_FULL;
    }
    return key ? IMG_VIDEO_TYPE_KEY : IMG_VIDEO_TYPE_DELTA;
}

void kvmv_video_times(int32_t *capture_us, int32_t *encode_us) { *capture_us = 9000, *encode_us = 7000; }
void kvmv_request_keyframe(void) { __atomic_store_n(&want_key, 1, __ATOMIC_RELEASE); }

static int picture(struct clip *clip, int key, int result, kvmv_video_sink sink, uintptr_t context) {
    uint32_t size;
    int is_key;
    pthread_once(&loaded, load_all);
    pthread_mutex_lock(&picture_lock);
    const uint8_t *data = take(clip, key, &size, &is_key);
    pthread_mutex_unlock(&picture_lock);
    return sink(context, data, size, 0, size) ? IMG_BUFFER_FULL : result;
}

int kvmv_read_mjpeg_sink(uint16_t w, uint16_t h, uint16_t q, kvmv_video_sink sink, uintptr_t context) {
    (void)w, (void)h, (void)q;
    return picture(&jpegs, 0, IMG_MJPEG_TYPE, sink, context);
}

int kvmv_read_screenshot_sink(uint16_t w, uint16_t h, uint16_t q, kvmv_video_sink sink, uintptr_t context) {
    return kvmv_read_mjpeg_sink(w, h, q, sink, context);
}

int kvmv_read_mjpeg_tiles_sink(uint16_t w, uint16_t h, uint16_t q, uint8_t key, uint16_t max_tiles,
                               kvmv_video_sink sink, uintptr_t context) {
    (void)w, (void)h, (void)q, (void)max_tiles;
    return picture(&tiles, key, IMG_MJPEG_TILES, sink, context);
}

/* A plain picture: what reads it (the text of the screen, the models) runs on the TPU. */
int kvmv_read_bgr_planar(uint16_t w, uint16_t h, uint8_t *out, uint32_t size) {
    if (size < 3u * w * h) return -5;
    memset(out, 0x40, 3u * w * h);
    return 0;
}
int kvmv_read_bgr_scaled(uint16_t w, uint16_t h, uint8_t *out, uint32_t size) {
    return kvmv_read_bgr_planar(w, h, out, size);
}

int set_mjpeg_chroma(uint8_t enable) { (void)enable; return 0; }
uint8_t get_mjpeg_chroma_status(void) { return 0; }
int kvmv_mjpeg_tiles_release(void) { return 0; }
void set_frame_detact(uint8_t on) { (void)on; }
void kvmv_deinit(void) {}
int kvmv_hdmi_control(uint8_t on) { (void)on; return 0; }
int kvmv_edid_maintenance(uint8_t pause) { (void)pause; return 0; }
int kvmv_set_capture_fps(uint8_t fps) { (void)fps; return 0; }
int kvmv_set_first_capture_yuv420(uint8_t want) { (void)want; return 0; }
void kvmv_set_video_session_active(int active) { (void)active; }
int kvmv_set_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin) {
    (void)argb, (void)geometry, (void)ref_width, (void)margin;
    return count;
}
int kvmv_watermark_missing(void) { return 0; }
int kvmv_set_camera_watermark(const uint32_t *argb, const int *geometry, int count, int ref_width, int margin) {
    return kvmv_set_watermark(argb, geometry, count, ref_width, margin);
}
int kvmv_camera_watermark_missing(void) { return 0; }
uint8_t kvmv_hdmi_signal_active(void) { return 1; }
int8_t kvmv_hdmi_source_connected(void) { return -1; }
int kvmv_set_capture_parked(uint8_t parked) { (void)parked; return 0; }
int kvmv_capture_reclaim_pending(void) { return 0; }

/* No USB camera. */
int kvmv_camera_open(const uint8_t *jpeg, uint32_t size, uint16_t w, uint16_t h, uint16_t kbps, uint8_t fps) {
    (void)jpeg, (void)size, (void)w, (void)h, (void)kbps, (void)fps;
    return -5;
}
int kvmv_camera_push(const uint8_t *jpeg, uint32_t size, uint64_t pts) { (void)jpeg, (void)size, (void)pts; return -5; }
int kvmv_camera_read(kvmv_video_sink sink, uintptr_t context, uint16_t timeout, uint64_t *pts) {
    (void)sink, (void)context, (void)timeout, (void)pts;
    return -2;
}
int kvmv_camera_idr(void) { return 0; }
int kvmv_camera_snapshot(kvmv_video_sink sink, uintptr_t context, uint8_t quality, uint16_t timeout) {
    (void)sink, (void)context, (void)quality, (void)timeout;
    return -2;
}
int kvmv_camera_close(void) { return 0; }
