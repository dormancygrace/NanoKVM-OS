/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * tpugp: general-purpose compute on the SG2002 (CV181x) TPU.
 *
 * Programming model
 * -----------------
 * - Buffers live in DDR (dma-buf from the CMA heap) and are mapped into the
 *   process. The CPU writes them, the TPU reads and writes them. tg_run()
 *   flushes the CPU cache for every argument before a launch and invalidates
 *   it after.
 * - A kernel is a command buffer for the TPU's two engines (TDMA moves data
 *   between DDR and the 8 x 32 KiB local memory, TIU computes there). It is
 *   generated once for an operation and a size ("JIT"), and launched any
 *   number of times with different buffers: the command buffer addresses its
 *   arguments through base registers 2..7, which tg_run() sets per launch.
 *   So a kernel takes at most 6 buffer arguments.
 * - Data are streamed through local memory in tiles; loads, computation and
 *   stores of consecutive tiles overlap (TDMA and TIU run in parallel).
 * - Types: bf16 is the floating type (the TPU has no fp32 arithmetic);
 *   u8/i8 for integers, with i32 results from integer GEMM.
 */
#ifndef TPUGP_H
#define TPUGP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct tg_ctx tg_ctx;
typedef struct tg_buf tg_buf;
typedef struct tg_kernel tg_kernel;

typedef enum { TG_BF16, TG_U8, TG_I8 } tg_type;

typedef enum {
  TG_ADD, TG_SUB, TG_MUL, TG_MAX, TG_MIN, /* bf16 */
  TG_AND, TG_OR, TG_XOR                   /* u8/i8 */
} tg_binop;

tg_ctx *tg_open(void);
void tg_close(tg_ctx *ctx);

tg_buf *tg_alloc(tg_ctx *ctx, size_t bytes);
void tg_free(tg_buf *buf);
void *tg_ptr(tg_buf *buf);
size_t tg_size(const tg_buf *buf);

/* y[i] = a[i] op b[i], n elements. Arguments: a, b, y. */
tg_kernel *tg_binary(tg_ctx *ctx, tg_binop op, tg_type type, size_t n);
/* y[i] = a[i] op s (bf16; ADD, MUL, MAX, MIN). Arguments: a, y. */
tg_kernel *tg_binary_scalar(tg_ctx *ctx, tg_binop op, float s, size_t n);
/* y[i] += alpha * x[i] (bf16). Arguments: x, y. */
tg_kernel *tg_axpy(tg_ctx *ctx, float alpha, size_t n);
/* y[i] = table[x[i]], u8, any function of a byte. Arguments: x, table (256 bytes), y. */
tg_kernel *tg_lut8(tg_ctx *ctx, size_t n);
/*
 * C[m x n] = A[m x k] * B[k x n], row-major.
 * TG_BF16: A, B, C bf16, accumulation in fp32 (partial sums in local memory).
 * TG_I8 / TG_U8: A, B 8-bit, C int32, exact, any k (convolution engine,
 * 32-bit partial sums across k pieces).
 * Arguments: A, B, C.
 */
tg_kernel *tg_gemm(tg_ctx *ctx, tg_type type, uint32_t m, uint32_t k, uint32_t n);
/* int8 GEMM with int8 output, all row-major int8, any k:
 *   s = A*B (exact, 32-bit); if relu, s = max(s, 0);
 *   C = sat8((s + 2^(shift-1)) >> shift)   (round half up; shift 0: C = sat8(s))
 * Shift (0..31), rounding and saturation are done by the TPU convolution
 * engine. Arguments: A, B, C. */
tg_kernel *tg_gemm_q8(tg_ctx *ctx, uint32_t m, uint32_t k, uint32_t n, unsigned shift, int relu);

/* Raw access, for driving the TPU without the runtime (experiments): physical
 * addresses of a buffer and of a kernel's command buffer (the runtime's dmabuf:
 * header, CPU sync descriptors, TIU and TDMA descriptors), and cache upkeep of
 * a buffer's CPU mapping. */
uint64_t tg_paddr(const tg_buf *b);
uint64_t tg_kernel_paddr(const tg_kernel *k);
void tg_flush(tg_buf *b);
void tg_invalidate(tg_buf *b);

/*
 * Fused elementwise kernels: a chain of operations on whole arrays, run as
 * one kernel. Every tile is loaded from DDR once, goes through all the
 * operations in local memory, and only the outputs are stored: intermediate
 * values never touch DDR.
 *
 *   tg_fuse *f = tg_fuse_new(ctx, TG_BF16);
 *   int x = tg_fuse_input(f), a = tg_fuse_input(f), b = tg_fuse_input(f);
 *   int y = tg_fuse_scalar(f, TG_MAX, tg_fuse_binary(f, TG_ADD,
 *                          tg_fuse_binary(f, TG_MUL, a, x), b), 0.0f);
 *   tg_fuse_output(f, y);
 *   tg_kernel *k = tg_fuse_build(f, n);   // arguments: x, a, b, y
 *   tg_fuse_free(f);
 *
 * Values are ints returned by the builder (negative on error; the error
 * carries through and tg_fuse_build() reports it). Kernel arguments are the
 * inputs and tables in the order they were declared, then the outputs in the
 * order tg_fuse_output() was called. tg_fuse_output_inplace() stores a value
 * back into an input's buffer instead (no extra argument).
 * One element type per kernel: TG_BF16 (ADD SUB MUL MAX MIN, scalar ADD MUL
 * MAX MIN, mac) or TG_U8/TG_I8 (ADD (saturating) AND OR XOR MAX MIN, scalar MAX MIN, lut).
 */
typedef struct tg_fuse tg_fuse;
tg_fuse *tg_fuse_new(tg_ctx *ctx, tg_type type);
void tg_fuse_free(tg_fuse *f);
int tg_fuse_input(tg_fuse *f);
int tg_fuse_binary(tg_fuse *f, tg_binop op, int a, int b);
int tg_fuse_scalar(tg_fuse *f, tg_binop op, int a, float s);
/* acc + s * x (bf16) */
int tg_fuse_mac(tg_fuse *f, int acc, int x, float s);
/* A 256-byte table argument, and table[x] (u8). */
int tg_fuse_table(tg_fuse *f);
int tg_fuse_lut(tg_fuse *f, int x, int table);
void tg_fuse_output(tg_fuse *f, int v);
void tg_fuse_output_inplace(tg_fuse *f, int v, int input);
tg_kernel *tg_fuse_build(tg_fuse *f, size_t n);

/* Launch and wait. Returns 0 on success. */
int tg_run(tg_kernel *k, tg_buf *const *args, int nargs);
void tg_kernel_free(tg_kernel *k);
/* Size of the generated command buffer, how many tiles it streams, and how
 * many local-memory slots (live values) each tile needs. */
uint32_t tg_kernel_cmdbuf_bytes(const tg_kernel *k);
uint32_t tg_kernel_tiles(const tg_kernel *k);
uint32_t tg_kernel_slots(const tg_kernel *k);
/* Last error text, or "". */
const char *tg_error(void);

uint16_t tg_f2bf(float f);   /* round to nearest even */
float tg_bf2f(uint16_t b);

#ifdef __cplusplus
}
#endif

#endif
