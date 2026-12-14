// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Small-core program: runs TPU command buffers made by cviruntime (dmabuf: header, CPU sync descriptors, TIU and
 * TDMA descriptors) by the register sequence of the cv181x_tpu driver (platform_run_dmabuf), polling for the end
 * instead of waiting for the interrupt. Per frame it computes the frame's parameters and runs the frame's kernels
 * (SC_CMD_RENDER), timing them with mcycle. Experiment only; machine mode, physical addresses, D-cache off.
 */
#include "sc_shared.h"

#define TDMA ((volatile uint32_t *)0x0c100000UL)
#define BD ((volatile uint32_t *)(0x0c101000UL + 0x100))
#define R(off) TDMA[(off) / 4]
#define TDMA_CTRL 0x0
#define TDMA_DES_BASE 0x4
#define TDMA_INT_MASK 0x8
#define TDMA_SYNC_STATUS 0xc
#define TDMA_ARRAYBASE0_L 0x70
#define TDMA_ARRAYBASE0_H 0x90
#define TDMA_ARRAYBASE1_H 0x94
#define TDMA_DEBUG_MODE 0xa0
#define TDMA_DCM_DISABLE 0xa4
#define TIMEOUT 1400000000ULL /* ~2 s at 700 MHz */

static inline uint64_t mcycle(void) {
  uint64_t v;
  __asm__ volatile("csrr %0, mcycle" : "=r"(v));
  return v;
}

/* 0 ok; else an error code (low byte) with the register that timed out above it */
static volatile struct sc_shared *g_sh;
#define STEP(n, reg) do { g_sh->trace[0] = (n); g_sh->trace[4] = (reg); g_sh->trace[5] = mcycle(); } while (0)

static uint64_t run_buf(uint64_t dmabuf, const volatile uint64_t *args, uint64_t nargs, uint64_t flags) {
  STEP(1, 0);
  const volatile uint32_t *hdr = (const volatile uint32_t *)dmabuf;
  if ((hdr[0] & 0xffff) != 0xb5b5) return 1;
  for (int i = 0; i < 8; i++) R(TDMA_ARRAYBASE0_L + 4 * i) = (i >= 2 && (uint64_t)(i - 2) < nargs) ? (uint32_t)args[i - 2] : 0;
  R(TDMA_ARRAYBASE0_H) = 0;
  R(TDMA_ARRAYBASE1_H) = 0;
  STEP(2, R(TDMA_CTRL));
  uint32_t count = hdr[2];
  const volatile uint32_t *desc = hdr + 32; /* 128-byte header; descriptors of 224 bytes (56 words) */
  for (uint32_t d = 0; d < count; d++, desc += 56) {
    uint32_t bd = desc[1] & 0xffff, td = desc[2] & 0xffff, bd_off = desc[3], td_off = desc[4];
    uint32_t v;
    g_sh->trace[3] = d;
    STEP(3, BD[0]);
    /* resync_cmd_id */
    v = BD[3];
    BD[3] = v | 1;
    BD[3] = v & ~1u;
    v = BD[0];
    BD[0] = v & ~((1u << 0) | (1u << 30));
    v = BD[0];
    BD[0] = v | (1u << 1);
    R(TDMA_CTRL) = 1u << 2;
    R(TDMA_CTRL) = 0;
    R(TDMA_INT_MASK) = 0xffffffffu; /* clear every status, mask every interrupt: Linux must see none */
    STEP(4, BD[0]);
    if (bd) {
      uint64_t a = (uint64_t)bd_off << 8;
      BD[1] = (uint32_t)a;
      v = BD[2];
      BD[2] = (v & 0xffffff00u) | ((a >> 32) & 0xff);
      v = BD[3];
      BD[3] = v | (1u << 11);
      v = BD[0] & ~0x3fc00000u;
      BD[0] = v | (3u << 22);
      v = BD[0];
      BD[0] = v | (1u << 30) | (1u << 31) | 1u;
    }
    STEP(5, BD[0]);
    if (td) {
      R(TDMA_DES_BASE) = td_off;
      R(TDMA_DEBUG_MODE) = 0;
      R(TDMA_DCM_DISABLE) = 0;
      R(TDMA_INT_MASK) = (flags & SC_FLAG_MASK_EOD) ? 0xffffu : 0x20;
      R(TDMA_CTRL) = 1u | (1u << 1) | (td << 16) | (3u << 8) | (1u << 5) | (1u << 13) | (1u << 10);
    }
    STEP(6, R(TDMA_CTRL));
    uint64_t t0 = mcycle();
    if (td) {
      while ((R(TDMA_SYNC_STATUS) >> 16) < td)
        if (mcycle() - t0 > TIMEOUT) return 2 | ((uint64_t)R(TDMA_SYNC_STATUS) << 8) | ((uint64_t)R(TDMA_INT_MASK) << 40);
    }
    STEP(7, R(TDMA_SYNC_STATUS));
    if (bd) {
      for (;;) {
        v = BD[0];
        if (((v >> 6) & 0xffff) >= bd && (v & 2)) {
          BD[0] = v | 2;
          break;
        }
        if (mcycle() - t0 > TIMEOUT) return 3 | ((uint64_t)v << 8);
      }
    }
    R(TDMA_INT_MASK) = 0xffffffffu; /* clear every status, mask every interrupt: Linux must see none */
    STEP(8, BD[0]);
  }
  return 0;
}

/* sin for the frame parameters: reduce to [-pi/2, pi/2], Taylor to x^9. */
static float fsin(float x) {
  const float pi = 3.14159265f, tau = 6.28318531f;
  float q = x / tau;
  long n = (long)(q + (q >= 0 ? 0.5f : -0.5f));
  x -= (float)n * tau;
  if (x > pi / 2) x = pi - x;
  if (x < -pi / 2) x = -pi - x;
  float x2 = x * x;
  return x * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72))));
}

static uint64_t even(float v) { return ((uint64_t)(v < 0 ? 0 : v)) & ~1ULL; }

static void render(volatile struct sc_render *rd, uint64_t flags) {
  uint64_t c0 = mcycle();
  const uint64_t f = rd->frame, w = rd->w, half = rd->r / 2;
  const float s = (float)f / 60.0f;
  uint64_t dx[3], dy[3];
  dx[0] = (f * 2) % rd->per[0];
  dx[1] = (rd->per[1] - (f * 4) % rd->per[1]) % rd->per[1];
  dx[2] = even((float)rd->per[2] / 2 * (1 + 0.5f * fsin(0.31f * s))) % rd->per[2];
  dy[0] = even(half * (1 + fsin(0.70f * s)));
  dy[1] = even(half * (1 + fsin(0.45f * s + 2.0f)));
  dy[2] = even(half * (1 + fsin(0.60f * s + 4.0f)));
  const uint64_t phase = f & 255;
  uint64_t ay[6], auv[6];
  for (int i = 0; i < 3; i++) {
    rd->oy[i] = dy[i] * w + dx[i];
    rd->ouv[i] = dy[i] / 2 * w + dx[i];
    ay[i] = rd->fy[i] + rd->oy[i];
    auv[i] = rd->fuv[i] + rd->ouv[i];
  }
  uint64_t ny, nuv;
  if (rd->mode == 1) {  /* F1 F2 T NM D OUT */
    ay[2] = rd->pals + phase * 512;
    ay[3] = rd->nm_y;
    ay[4] = rd->d_y;
    ay[5] = rd->out_y;
    auv[2] = rd->pals + phase * 512 + 256;
    auv[3] = rd->nm_uv;
    auv[4] = rd->d_uv;
    auv[5] = rd->out_uv;
    ny = nuv = 6;
  } else {              /* F1 F2 F3 T OUT / G1 G2 G3 M T OUT */
    ay[3] = rd->pals + phase * 512;
    ay[4] = rd->out_y;
    auv[3] = rd->mask;
    auv[4] = rd->pals + phase * 512 + 256;
    auv[5] = rd->out_uv;
    ny = 5, nuv = 6;
  }
  rd->phase = phase;
  uint64_t c1 = mcycle();
  uint64_t e = run_buf(rd->ky, ay, ny, flags);
  uint64_t c2 = mcycle();
  if (!e) e = run_buf(rd->kuv, auv, nuv, flags) << 4;
  uint64_t c3 = mcycle();
  rd->cyc_param = c1 - c0;
  rd->cyc_y = c2 - c1;
  rd->cyc_uv = c3 - c2;
  rd->err = e;
}

void sc_main(uint64_t base) {
  volatile struct sc_shared *sh = (volatile struct sc_shared *)(base + SC_SHARED_OFF);
  g_sh = sh;
  uint64_t last = sh->cmd_seq;
  /* Probe: one read of each TPU block, with breadcrumbs in DDR around it. */
  STEP(100, 0);
  uint32_t tdma_ctrl = R(TDMA_CTRL);
  STEP(101, tdma_ctrl);
  uint32_t bd_ctrl = BD[0];
  STEP(102, bd_ctrl);
  R(TDMA_INT_MASK) = 0xffffffffu;  /* the clocks were just turned on: no interrupt to Linux from here */
  sh->boot_cycles = mcycle();
  sh->magic = SC_MAGIC;
  for (;;) {
    uint64_t seq = sh->cmd_seq;
    if (seq == last) {
      sh->heartbeat++;
      continue;
    }
    last = seq;
    if (sh->cmd == SC_CMD_PARK) {
      R(TDMA_INT_MASK) = 0xffffffffu;
      sh->done_seq = seq;
      for (;;) __asm__ volatile("wfi");
    }
    if (sh->cmd == SC_CMD_RENDER) {
      render(&sh->rd, sh->flags);
      __asm__ volatile("fence rw, rw" ::: "memory"); /* results before the sequence number */
      sh->done_seq = seq;
      continue;
    }
    sh->done_seq = seq;
  }
}
