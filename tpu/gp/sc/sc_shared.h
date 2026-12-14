/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared block between the Linux host (tpuplasma, sgdesk) and the small-core program (sc_main.c). Experiment only. */
#ifndef SC_SHARED_H
#define SC_SHARED_H
#include <stdint.h>

#define SC_MAGIC 0x5c7c906c0de00001ULL
#define SC_SHARED_OFF 0x10000 /* from the start of the program buffer */

enum { SC_CMD_PARK = 2, SC_CMD_RENDER = 4 };
enum { SC_FLAG_MASK_EOD = 1 };

/* SC_CMD_RENDER: one frame of the plasma demo. The small core computes the frame's parameters (scroll offsets of
 * three fields, palette phase) and runs two TPU kernels: luma lut(Ty, F1 + F2 + F3) and chroma
 * lut(Tuv, G1 + G2 + G3 + M). Fields are x-periodic, so a frame is a window at a byte offset. */
struct sc_render {
  uint64_t ky, kuv;              /* dmabufs: args F1 F2 F3 T OUT / G1 G2 G3 M T OUT */
  uint64_t fy[3], fuv[3], mask;  /* fields and the V/U mask plane */
  uint64_t pals;                 /* 256 phases x (256 luma + 256 chroma bytes) */
  uint64_t w, r, per[3];         /* width, extra field rows, x periods */
  uint64_t frame, out_y, out_uv; /* host: frame number (animation time) and destination planes */
  /* mode 1 (desktop): luma lut(Ty, F1 + F2) & NMy | Dy, chroma lut(Tuv, G1 + G2') & NMuv | Duv, where the flattened
   * windows are D (their pixels) and NM (0 under them, 0xff elsewhere); G2' carries the V/U half-table bit. */
  uint64_t mode, nm_y, d_y, nm_uv, d_uv;
  /* core: what it used and how long it took (cycles) */
  uint64_t oy[3], ouv[3], phase;
  uint64_t cyc_param, cyc_y, cyc_uv, err;
};

struct sc_shared {
  uint64_t magic;    /* written by the small core when it is up */
  uint64_t boot_cycles;
  uint64_t cmd_seq;  /* host: a new command when it changes */
  uint64_t done_seq; /* core: the last command finished */
  uint64_t cmd, flags;
  uint64_t trace[8];       /* progress: step, -, -, descriptor, register, mcycle */
  uint64_t heartbeat;      /* incremented by the idle loop */
  struct sc_render rd;
};
#endif
