// tune-bench: time of library code that differs only in the compiler's schedule. ./tune-bench: ms, best of 7.
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <zlib.h>
#include <zstd.h>
#include <jpeglib.h>
#include <opus.h>
#define W 1280
#define H 720
#define N (4 << 20)
static unsigned char *text, *packed, *back, *rgb, *jpg, *row;
static size_t zl, zs; static unsigned long jl; static unsigned long sum;
static ZSTD_CCtx *cc; static ZSTD_DCtx *dc;
static short pcm[48000 * 2]; static unsigned char pkt[100][4000]; static int pl[100];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void deflate1(void) { uLongf n = 2 * N; compress2(packed, &n, text, N, 1); zl = n; }
static void deflate6(void) { uLongf n = 2 * N; compress2(packed, &n, text, N, 6); zl = n; }
static void inflate_(void) { uLongf n = N; if (uncompress(back, &n, packed, zl)) abort(); }
static void adler(void) { for (int i = 0; i < 8; i++) sum += adler32(1, text, N); }
static void crc(void) { for (int i = 0; i < 8; i++) sum += crc32(0, text, N); }
static void zstd1(void) { zs = ZSTD_compressCCtx(cc, packed, 2 * N, text, N, 1); }
static void zstd3(void) { zs = ZSTD_compressCCtx(cc, packed, 2 * N, text, N, 3); }
static void unzstd(void) { if (ZSTD_decompressDCtx(dc, back, N, packed, zs) != N) abort(); }
static void jenc(void) {
	struct jpeg_compress_struct c; struct jpeg_error_mgr e; c.err = jpeg_std_error(&e); jpeg_create_compress(&c);
	unsigned long n = W * H * 3; unsigned char *p = jpg; jpeg_mem_dest(&c, &p, &n);
	c.image_width = W; c.image_height = H; c.input_components = 3; c.in_color_space = JCS_RGB; jpeg_set_defaults(&c); jpeg_set_quality(&c, 80, 1);
	jpeg_start_compress(&c, 1); while (c.next_scanline < H) { JSAMPROW r = rgb + c.next_scanline * W * 3; jpeg_write_scanlines(&c, &r, 1); }
	jpeg_finish_compress(&c); jpeg_destroy_compress(&c); jl = n; if (p != jpg) abort();
}
static void jdec(void) {
	struct jpeg_decompress_struct d; struct jpeg_error_mgr e; d.err = jpeg_std_error(&e); jpeg_create_decompress(&d); jpeg_mem_src(&d, jpg, jl); jpeg_read_header(&d, 1);
	jpeg_start_decompress(&d); while (d.output_scanline < H) { JSAMPROW r = row; jpeg_read_scanlines(&d, &r, 1); sum += row[5]; } jpeg_finish_decompress(&d); jpeg_destroy_decompress(&d);
}
static void openc(void) {
	int e; OpusEncoder *o = opus_encoder_create(48000, 2, OPUS_APPLICATION_AUDIO, &e); opus_encoder_ctl(o, OPUS_SET_BITRATE(128000)); opus_encoder_ctl(o, OPUS_SET_COMPLEXITY(5));
	for (int i = 0; i < 50; i++) pl[i] = opus_encode(o, pcm + i * 1920, 960, pkt[i], 4000); opus_encoder_destroy(o);
}
static void opdec(void) { int e; short out[1920]; OpusDecoder *o = opus_decoder_create(48000, 2, &e); for (int i = 0; i < 50; i++) sum += opus_decode(o, pkt[i], pl[i], out, 960, 0) + out[7]; opus_decoder_destroy(o); }
static unsigned long hash(const unsigned char *p, size_t n) { unsigned long h = 1469598103934665603ul; while (n--) h = (h ^ *p++) * 1099511628211ul; return h; }
int main(void)
{
	cpu_set_t s; CPU_ZERO(&s); CPU_SET(1, &s); sched_setaffinity(0, sizeof(s), &s);
	text = malloc(N); packed = malloc(2 * N); back = malloc(N); rgb = malloc(W * H * 3); jpg = malloc(W * H * 3); row = malloc(W * 3); cc = ZSTD_createCCtx(); dc = ZSTD_createDCtx();
	unsigned r = 1; static const char *w[] = { "the ", "video ", "frame", "\n\t", "0x", "return ", "{ \"id\": ", "encoder", "12", ", ", "nano", "buffer_" };
	for (size_t i = 0; i + 16 < N;) { r = r * 1103515245 + 12345; const char *p = w[(r >> 16) % 12]; if ((r >> 24) < 40) { text[i++] = r >> 8; continue; } while (*p) text[i++] = *p++; }
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int c = 0; c < 3; c++) { r = r * 1103515245 + 12345; int v = 128 + 90 * sin(x / 37. + c) * cos(y / 23.) + ((x / 64 + y / 48) & 1) * 30 + (int)((r >> 20) % 12); rgb[(y * W + x) * 3 + c] = v < 0 ? 0 : v > 255 ? 255 : v; }
	for (int i = 0; i < 48000; i++) { r = r * 1103515245 + 12345; pcm[2 * i] = 9000 * sin(i * .031) + 5000 * sin(i * .21) + (r >> 20); pcm[2 * i + 1] = 8000 * sin(i * .029 + 1) + (r >> 21); }
	struct { const char *n; void (*f)(void); } t[] = { { "deflate 1", deflate1 }, { "deflate 6", deflate6 }, { "inflate", inflate_ }, { "adler32", adler }, { "crc32", crc }, { "zstd 1", zstd1 }, { "zstd 3", zstd3 }, { "unzstd", unzstd }, { "jpeg encode", jenc }, { "jpeg decode", jdec }, { "opus encode", openc }, { "opus decode", opdec } };
	for (unsigned i = 0; i < sizeof(t) / sizeof(*t); i++) { double b = 1e9; for (int k = 0; k < 7; k++) { double a = now(); t[i].f(); a = now() - a; if (a < b) b = a; } printf("%-12s %8.3f ms\n", t[i].n, b); }
	printf("results %lx %zu %lx %lu\n", hash(jpg, jl), zs, hash(packed, zs), sum);
	return 0;
}
