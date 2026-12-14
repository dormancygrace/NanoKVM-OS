// SPDX-License-Identifier: GPL-3.0-or-later
// tpugp: general-purpose compute on the CV181x TPU (see tpugp.h).
#include "tpugp.h"

#include <cviruntime_context.h>
#include <cvikernel/cvikernel.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>

namespace {

thread_local char g_err[256];

void set_err(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(g_err, sizeof g_err, fmt, ap);
  va_end(ap);
}

constexpr uint32_t kMaxDim = 4095;  // TIU/TDMA shape fields are 12 bits
constexpr uint32_t kCmdbufBytes = 16u << 20;
constexpr int kFirstArgReg = 2;     // base registers 0/1 belong to models
constexpr int kMaxArgs = 6;

uint32_t align_up(uint32_t x, uint32_t a) { return (x + a - 1) / a * a; }
uint32_t ceil_div(uint32_t x, uint32_t a) { return (x + a - 1) / a; }

}  // namespace

struct tg_ctx {
  CVI_RT_HANDLE rt = nullptr;
  cvk_context_t *cvk = nullptr;
  std::vector<uint8_t> cmdbuf;
  uint32_t npu = 0, eu = 0, lmem = 0;
};

struct tg_buf {
  tg_ctx *ctx;
  CVI_RT_MEM mem;
  size_t size;
};

struct tg_kernel {
  tg_ctx *ctx;
  CVI_RT_MEM cmdbuf = nullptr;
  uint32_t bytes = 0;
  uint32_t tiles = 0;
  uint32_t slots = 0;
  int nargs = 0;
};

extern "C" {

const char *tg_error(void) { return g_err; }

uint16_t tg_f2bf(float f) {
  uint32_t u;
  memcpy(&u, &f, 4);
  if ((u & 0x7fffffff) > 0x7f800000) return (uint16_t)((u >> 16) | 0x40);  // NaN
  u += 0x7fff + ((u >> 16) & 1);
  return (uint16_t)(u >> 16);
}

float tg_bf2f(uint16_t b) {
  uint32_t u = (uint32_t)b << 16;
  float f;
  memcpy(&f, &u, 4);
  return f;
}

tg_ctx *tg_open(void) {
  auto *c = new tg_ctx;
  if (CVI_RT_Init(&c->rt) != 0 || !c->rt) {
    set_err("CVI_RT_Init failed (is cv181x_tpu loaded?)");
    delete c;
    return nullptr;
  }
  c->cmdbuf.resize(kCmdbufBytes);
  cvk_reg_info_t info;
  memset(&info, 0, sizeof info);
  strncpy(info.chip_ver_str, "cv181x", sizeof info.chip_ver_str - 1);
  info.cmdbuf_size = kCmdbufBytes;
  info.cmdbuf = c->cmdbuf.data();
  c->cvk = cvikernel_register(&info);
  if (!c->cvk) {
    set_err("cvikernel_register(cv181x) failed");
    CVI_RT_DeInit(c->rt);
    delete c;
    return nullptr;
  }
  c->npu = c->cvk->info.npu_num;
  c->eu = c->cvk->info.eu_num;
  c->lmem = c->cvk->info.lmem_size;
  return c;
}

void tg_close(tg_ctx *c) {
  if (!c) return;
  c->cvk->ops->cleanup(c->cvk);
  free(c->cvk);
  CVI_RT_DeInit(c->rt);
  delete c;
}

tg_buf *tg_alloc(tg_ctx *c, size_t bytes) {
  CVI_RT_MEM m = CVI_RT_MemAlloc(c->rt, bytes);
  if (!m) {
    set_err("CVI_RT_MemAlloc(%zu) failed", bytes);
    return nullptr;
  }
  return new tg_buf{c, m, bytes};
}

void tg_free(tg_buf *b) {
  if (!b) return;
  CVI_RT_MemFree(b->ctx->rt, b->mem);
  delete b;
}

void *tg_ptr(tg_buf *b) { return CVI_RT_MemGetVAddr(b->mem); }
size_t tg_size(const tg_buf *b) { return b->size; }

}  // extern "C"

namespace {

// ---------------------------------------------------------------------------
// Code generation helpers

// Finish code generation: hand the command buffer to the runtime.
tg_kernel *finish(tg_ctx *c, int nargs, uint32_t tiles) {
  cvk_context_t *cvk = c->cvk;
  uint32_t size = 0;
  uint8_t *buf = cvk->ops->acquire_cmdbuf(cvk, &size);
  auto *k = new tg_kernel{c};
  k->nargs = nargs;
  k->tiles = tiles;
  k->bytes = size;
  int rc = CVI_RT_LoadCmdbuf(c->rt, buf, size, 0, 0, false, &k->cmdbuf);
  cvk->ops->reset(cvk);
  if (rc != 0) {
    set_err("CVI_RT_LoadCmdbuf failed (%d)", rc);
    delete k;
    return nullptr;
  }
  return k;
}

uint32_t fmt_bytes(cvk_fmt_t f) { return f == CVK_FMT_BF16 ? 2 : 1; }

// A local-memory tensor view: shape (1, c, h, w) at address addr.
cvk_tl_t tl_view(cvk_context_t *cvk, uint32_t addr, cvk_fmt_t fmt, uint32_t c, uint32_t h, uint32_t w) {
  cvk_tl_t t;
  memset(&t, 0, sizeof t);
  t.start_address = addr;
  t.fmt = fmt;
  t.shape = {1, c, h, w};
  t.stride = cvk->ops->tl_default_stride(cvk, t.shape, fmt, 1);
  t.eu_align = 1;
  return t;
}

// A DDR tensor at byte offset off of argument arg, contiguous, shape (1, c, h, w).
cvk_tg_t tg_view(cvk_context_t *cvk, int arg, uint64_t off, cvk_fmt_t fmt, uint32_t c, uint32_t h, uint32_t w) {
  cvk_tg_t t;
  memset(&t, 0, sizeof t);
  t.base_reg_index = (uint8_t)(kFirstArgReg + arg);
  t.start_address = off;
  t.fmt = fmt;
  t.shape = {1, c, h, w};
  t.stride = cvk->ops->tg_default_stride(cvk, t.shape, fmt);
  return t;
}

void load(cvk_context_t *cvk, const cvk_tg_t &src, const cvk_tl_t &dst) {
  cvk_tdma_g2l_tensor_copy_param_t p;
  memset(&p, 0, sizeof p);
  p.src = &src;
  p.dst = &dst;
  if (dst.fmt == CVK_FMT_BF16)
    cvk->ops->tdma_g2l_bf16_tensor_copy(cvk, &p);
  else
    cvk->ops->tdma_g2l_tensor_copy(cvk, &p);
}

void store(cvk_context_t *cvk, const cvk_tl_t &src, const cvk_tg_t &dst) {
  cvk_tdma_l2g_tensor_copy_param_t p;
  memset(&p, 0, sizeof p);
  p.src = &src;
  p.dst = &dst;
  if (src.fmt == CVK_FMT_BF16)
    cvk->ops->tdma_l2g_bf16_tensor_copy(cvk, &p);
  else
    cvk->ops->tdma_l2g_tensor_copy(cvk, &p);
}

// One tile of a flat array: elements [first, first + c*h*w), laid out as
// (1, c, h, w): channel i (in lane i) holds a contiguous run of h*w elements.
struct Tile {
  uint64_t first;
  uint32_t c, h, w;
};

// Split n elements into tiles of at most per_lane elements in each of the npu lanes.
std::vector<Tile> split(uint64_t n, uint32_t npu, uint32_t per_lane, uint32_t w) {
  std::vector<Tile> t;
  uint32_t h = per_lane / w;
  uint64_t full = (uint64_t)npu * h * w, pos = 0;
  for (; n - pos >= full; pos += full) t.push_back({pos, npu, h, w});
  uint64_t rest = n - pos;
  uint32_t hr = (uint32_t)(rest / ((uint64_t)npu * w));
  if (hr) {
    t.push_back({pos, npu, hr, w});
    pos += (uint64_t)npu * hr * w;
    rest = n - pos;
  }
  if (rest) t.push_back({pos, 1, 1, (uint32_t)rest});  // rest < npu*w <= kMaxDim
  return t;
}

// Stream a flat elementwise computation through local memory. Each tile has
// nslots slots; loads fill slots from arguments, op() computes on the slot
// views, stores write slots to arguments. Three sets of slots: in step s the
// TDMA loads tile s and stores tile s-2 while the TIU computes tile s-1.
struct Stream {
  tg_ctx *c;
  cvk_fmt_t fmt;
  std::vector<std::pair<int, int>> loads;   // (argument, slot)
  std::vector<std::pair<int, int>> stores;  // (argument, slot)
  int nslots;
  int nargs;
  uint32_t reserved = 0;          // bytes per lane at address 0 kept for tables
  std::function<void()> pre;      // emitted once before the pipeline
  std::function<void(const std::vector<cvk_tl_t> &)> op;
};

tg_kernel *stream(const Stream &s, uint64_t n) {
  tg_ctx *c = s.c;
  cvk_context_t *cvk = c->cvk;
  const uint32_t eb = fmt_bytes(s.fmt);
  const uint32_t w = 64;
  uint32_t per_lane = (c->lmem - s.reserved) / (3 * s.nslots * eb);
  per_lane = std::min<uint32_t>(per_lane, kMaxDim) / w * w;
  // Slots start on an EU boundary; shrink until the aligned slots fit.
  while (per_lane > w && s.reserved + 3 * s.nslots * align_up(per_lane * eb, c->eu) > c->lmem) per_lane -= w;
  if (per_lane < w) {
    set_err("fused kernel needs %d live values: does not fit local memory", s.nslots);
    return nullptr;
  }
  const uint32_t slot_bytes = align_up(per_lane * eb, c->eu);
  auto tiles = split(n, c->npu, per_lane, w);

  auto views = [&](const Tile &t, int set) {
    std::vector<cvk_tl_t> v;
    for (int i = 0; i < s.nslots; i++)
      v.push_back(tl_view(cvk, s.reserved + (set * s.nslots + i) * slot_bytes, s.fmt, t.c, t.h, t.w));
    return v;
  };

  if (s.pre) s.pre();
  const int T = (int)tiles.size();
  for (int step = 0; step < T + 2; step++) {
    cvk->ops->parallel_enable(cvk);
    if (step < T) {
      const Tile &t = tiles[step];
      auto v = views(t, step % 3);
      for (auto &l : s.loads) load(cvk, tg_view(cvk, l.first, t.first * eb, s.fmt, t.c, t.h, t.w), v[l.second]);
    }
    if (step >= 1 && step <= T) s.op(views(tiles[step - 1], (step - 1) % 3));
    if (step >= 2) {
      const Tile &t = tiles[step - 2];
      auto v = views(t, (step - 2) % 3);
      for (auto &st : s.stores) store(cvk, v[st.second], tg_view(cvk, st.first, t.first * eb, s.fmt, t.c, t.h, t.w));
    }
    cvk->ops->parallel_disable(cvk);
  }
  tg_kernel *k = finish(c, s.nargs, (uint32_t)T);
  if (k) k->slots = (uint32_t)s.nslots;
  return k;
}

}  // namespace

// ---------------------------------------------------------------------------
// Fused elementwise kernels

struct tg_fuse {
  enum Kind { IN, TABLE, BIN, SCAL, MAC, LUT };
  struct Node {
    Kind kind;
    tg_binop op = TG_ADD;
    int a = -1, b = -1;  // operands (MAC: a = acc, b = x; LUT: b = table node)
    int16_t s = 0;       // scalar (bf16 bits or integer)
    int arg = -1;        // IN, TABLE: argument number
    int table = -1;      // TABLE: index in the reserved area
  };
  tg_ctx *c;
  tg_type type;
  std::vector<Node> nodes;
  std::vector<std::pair<int, int>> outs;  // (value, input node for in-place or -1)
  int nargs = 0, ntables = 0;
  char err[160] = "";

  bool bf16() const { return type == TG_BF16; }
  int fail(const char *msg) {
    if (!err[0]) snprintf(err, sizeof err, "%s", msg);
    return -1;
  }
  bool data(int v) const { return v >= 0 && v < (int)nodes.size() && nodes[v].kind != TABLE; }
  int add(const Node &n) {
    nodes.push_back(n);
    return (int)nodes.size() - 1;
  }
};

namespace {

bool op_ok(const tg_fuse *f, tg_binop op, bool scalar) {
  if (f->bf16()) return scalar ? (op == TG_ADD || op == TG_MUL || op == TG_MAX || op == TG_MIN) : op <= TG_MIN;
  return scalar ? (op == TG_MAX || op == TG_MIN) : (op >= TG_AND || op == TG_MAX || op == TG_MIN || op == TG_ADD);
}

// One TIU operation on slots, as the register allocator left it.
struct MicroOp {
  tg_fuse::Kind kind;  // BIN, SCAL, MAC, LUT, or IN for a copy
  tg_binop op;
  int res, a, b;       // slots (LUT: b = table index)
  int16_t s;
};

void emit(cvk_context_t *cvk, const MicroOp &m, const std::vector<cvk_tl_t> &v, const std::vector<cvk_tl_t> &tables,
          bool is_signed) {
  const cvk_tl_t *r = &v[m.res], *a = &v[m.a], *b = m.b >= 0 && m.kind == tg_fuse::BIN ? &v[m.b] : nullptr;
  const int scalar = m.kind == tg_fuse::SCAL;
  switch (m.kind) {
    case tg_fuse::IN: {  // copy
      cvk_tiu_copy_param_t p = {a, r, 0};
      cvk->ops->tiu_copy(cvk, &p);
      return;
    }
    case tg_fuse::LUT: {
      cvk_tiu_lookup_table_param_t p;
      memset(&p, 0, sizeof p);
      p.ofmap = r;
      p.ifmap = a;
      p.table = &tables[m.b];
      cvk->ops->tiu_lookup_table(cvk, &p);
      return;
    }
    case tg_fuse::MAC: {
      cvk_tiu_mac_param_t p;
      memset(&p, 0, sizeof p);
      p.res_low = r;  // res == acc
      p.a = &v[m.b];
      p.b_is_const = 1;
      p.b_const.val = m.s;
      p.b_const.is_signed = 1;
      cvk->ops->tiu_mac(cvk, &p);
      return;
    }
    default:
      break;
  }
  switch (m.op) {
    case TG_ADD: {
      cvk_tiu_add_param_t p;
      memset(&p, 0, sizeof p);
      p.res_low = r;
      p.a_low = a;
      if (scalar) {
        p.b_is_const = 1;
        p.b_const.val = m.s;
        p.b_const.is_signed = 1;
      } else {
        p.b.low = b;
      }
      if (a->fmt != CVK_FMT_BF16) {
        // 8-bit add is a 16-bit add on the TIU: the high bytes come from a zeroed
        // slot above every other one (m.s), the result saturates to 8 bits.
        p.a_high = &v[m.s];
        p.b.high = &v[m.s];
      }
      cvk->ops->tiu_add(cvk, &p);
      break;
    }
    case TG_SUB: {
      cvk_tiu_sub_param_t p;
      memset(&p, 0, sizeof p);
      p.res_low = r;
      p.a_low = a;
      p.b_low = b;
      cvk->ops->tiu_sub(cvk, &p);
      break;
    }
    case TG_MUL: {
      cvk_tiu_mul_param_t p;
      memset(&p, 0, sizeof p);
      p.res_low = r;
      p.a = a;
      if (scalar) {
        p.b_is_const = 1;
        p.b_const.val = m.s;
        p.b_const.is_signed = 1;
      } else {
        p.b = b;
      }
      cvk->ops->tiu_mul(cvk, &p);
      break;
    }
    case TG_MAX: {
      cvk_tiu_max_param_t p;
      memset(&p, 0, sizeof p);
      p.max = r;
      p.a = a;
      if (scalar) {
        p.b_is_const = 1;
        p.b_const.val = m.s;
        p.b_const.is_signed = is_signed;
      } else {
        p.b = b;
      }
      cvk->ops->tiu_max(cvk, &p);
      break;
    }
    case TG_MIN: {
      cvk_tiu_min_param_t p;
      memset(&p, 0, sizeof p);
      p.min = r;
      p.a = a;
      if (scalar) {
        p.b_is_const = 1;
        p.b_const.val = m.s;
        p.b_const.is_signed = is_signed;
      } else {
        p.b = b;
      }
      cvk->ops->tiu_min(cvk, &p);
      break;
    }
    case TG_AND: {
      cvk_tiu_and_int8_param_t p = {r, a, b, 0};
      cvk->ops->tiu_and_int8(cvk, &p);
      break;
    }
    case TG_OR: {
      cvk_tiu_or_int8_param_t p = {r, a, b, 0};
      cvk->ops->tiu_or_int8(cvk, &p);
      break;
    }
    case TG_XOR: {
      cvk_tiu_xor_int8_param_t p = {r, a, b, 0};
      cvk->ops->tiu_xor_int8(cvk, &p);
      break;
    }
  }
}

}  // namespace

extern "C" {

tg_fuse *tg_fuse_new(tg_ctx *c, tg_type type) {
  auto *f = new tg_fuse;
  f->c = c;
  f->type = type;
  return f;
}

void tg_fuse_free(tg_fuse *f) { delete f; }

int tg_fuse_input(tg_fuse *f) {
  tg_fuse::Node n{tg_fuse::IN};
  n.arg = f->nargs++;
  return f->add(n);
}

int tg_fuse_table(tg_fuse *f) {
  if (f->bf16()) return f->fail("tables are for 8-bit kernels");
  tg_fuse::Node n{tg_fuse::TABLE};
  n.arg = f->nargs++;
  n.table = f->ntables++;
  return f->add(n);
}

int tg_fuse_binary(tg_fuse *f, tg_binop op, int a, int b) {
  if (!f->data(a) || !f->data(b)) return f->fail("binary: bad operand");
  if (!op_ok(f, op, false)) return f->fail("binary: operation not available for this type");
  tg_fuse::Node n{tg_fuse::BIN};
  n.op = op;
  n.a = a;
  n.b = b;
  return f->add(n);
}

int tg_fuse_scalar(tg_fuse *f, tg_binop op, int a, float s) {
  if (!f->data(a)) return f->fail("scalar: bad operand");
  if (!op_ok(f, op, true)) return f->fail("scalar: operation not available for this type");
  tg_fuse::Node n{tg_fuse::SCAL};
  n.op = op;
  n.a = a;
  if (f->bf16()) {
    n.s = (int16_t)tg_f2bf(s);
  } else {
    long v = lrintf(s);
    if (f->type == TG_U8 ? (v < 0 || v > 255) : (v < -128 || v > 127)) return f->fail("scalar: out of range");
    n.s = (int16_t)v;
  }
  return f->add(n);
}

int tg_fuse_mac(tg_fuse *f, int acc, int x, float s) {
  if (!f->bf16()) return f->fail("mac is bf16 only");
  if (!f->data(acc) || !f->data(x)) return f->fail("mac: bad operand");
  tg_fuse::Node n{tg_fuse::MAC};
  n.a = acc;
  n.b = x;
  n.s = (int16_t)tg_f2bf(s);
  return f->add(n);
}

int tg_fuse_lut(tg_fuse *f, int x, int table) {
  if (f->bf16()) return f->fail("lut is for 8-bit kernels");
  if (!f->data(x) || table < 0 || table >= (int)f->nodes.size() || f->nodes[table].kind != tg_fuse::TABLE)
    return f->fail("lut: bad operand");
  tg_fuse::Node n{tg_fuse::LUT};
  n.a = x;
  n.b = table;
  return f->add(n);
}

void tg_fuse_output(tg_fuse *f, int v) {
  if (!f->data(v)) {
    f->fail("output: bad value");
    return;
  }
  f->outs.push_back({v, -1});
}

void tg_fuse_output_inplace(tg_fuse *f, int v, int input) {
  if (!f->data(v) || input < 0 || input >= (int)f->nodes.size() || f->nodes[input].kind != tg_fuse::IN) {
    f->fail("output_inplace: bad value or input");
    return;
  }
  f->outs.push_back({v, input});
}

tg_kernel *tg_fuse_build(tg_fuse *f, size_t n) {
  if (f->err[0]) {
    set_err("%s", f->err);
    return nullptr;
  }
  if (f->outs.empty()) {
    set_err("fused kernel has no output");
    return nullptr;
  }
  const int N = (int)f->nodes.size();
  int nargs = f->nargs;
  std::vector<std::pair<int, int>> out_args;  // (value, argument)
  for (auto &o : f->outs) out_args.push_back({o.first, o.second < 0 ? nargs++ : f->nodes[o.second].arg});
  if (nargs > kMaxArgs) {
    set_err("fused kernel has %d arguments, at most %d", nargs, kMaxArgs);
    return nullptr;
  }

  // Liveness: the last operation that reads each value; outputs live to the end.
  std::vector<int> last(N, -1);
  std::vector<char> pinned(N, 0);
  for (int i = 0; i < N; i++) {
    const auto &nd = f->nodes[i];
    if (nd.kind == tg_fuse::BIN || nd.kind == tg_fuse::MAC) last[nd.a] = last[nd.b] = i;
    if (nd.kind == tg_fuse::SCAL || nd.kind == tg_fuse::LUT) last[nd.a] = i;
  }
  for (auto &o : f->outs) pinned[o.first] = 1;

  // Slot allocation over one tile. Inputs are loaded before any operation.
  std::vector<int> slot(N, -1), free_slots;
  int nslots = 0;
  auto alloc = [&]() {
    if (!free_slots.empty()) {
      int s = free_slots.back();
      free_slots.pop_back();
      return s;
    }
    return nslots++;
  };
  std::vector<std::pair<int, int>> loads;
  for (int i = 0; i < N; i++)
    if (f->nodes[i].kind == tg_fuse::IN) {
      slot[i] = alloc();
      loads.push_back({f->nodes[i].arg, slot[i]});
    }
  std::vector<MicroOp> prog;
  for (int i = 0; i < N; i++) {
    const auto &nd = f->nodes[i];
    if (nd.kind == tg_fuse::IN || nd.kind == tg_fuse::TABLE) continue;
    auto dying = [&](int v) { return v >= 0 && f->nodes[v].kind != tg_fuse::TABLE && last[v] == i && !pinned[v]; };
    int res;
    MicroOp m{nd.kind, nd.op, -1, slot[nd.a], -1, nd.s};
    if (nd.kind == tg_fuse::MAC) {
      // The TIU accumulates into res: it must hold acc.
      if (dying(nd.a)) {
        res = slot[nd.a];
      } else {
        res = alloc();
        prog.push_back({tg_fuse::IN, TG_ADD, res, slot[nd.a], -1, 0});
      }
      m.b = slot[nd.b];
    } else if (nd.kind == tg_fuse::LUT) {
      res = alloc();
      m.b = f->nodes[nd.b].table;
    } else {
      if (nd.kind == tg_fuse::BIN) m.b = slot[nd.b];
      if (dying(nd.a)) res = slot[nd.a];
      else if (nd.kind == tg_fuse::BIN && dying(nd.b)) res = slot[nd.b];
      else res = alloc();
    }
    m.res = res;
    prog.push_back(m);
    slot[i] = res;
    // Release operands read for the last time (once, and not the result's slot).
    int ops[2] = {nd.a, nd.kind == tg_fuse::LUT ? -1 : nd.b};
    for (int k = 0; k < 2; k++) {
      int v = ops[k];
      if (v < 0 || (k == 1 && v == ops[0]) || !dying(v) || slot[v] == res) continue;
      free_slots.push_back(slot[v]);
    }
    if (last[i] < 0 && !pinned[i]) free_slots.push_back(res);  // computed but never used
  }

  // An 8-bit add reads its operands' high bytes from a slot zeroed per tile, the highest one.
  if (f->type != TG_BF16) {
    bool adds = false;
    for (auto &m : prog)
      if (m.kind == tg_fuse::BIN && m.op == TG_ADD) adds = true;
    if (adds) {
      const int z = nslots++;
      for (auto &m : prog)
        if (m.kind == tg_fuse::BIN && m.op == TG_ADD) m.s = (int16_t)z;
      prog.insert(prog.begin(), MicroOp{tg_fuse::BIN, TG_XOR, z, z, z, 0});
    }
  }

  tg_ctx *c = f->c;
  cvk_context_t *cvk = c->cvk;
  Stream s;
  s.c = c;
  s.fmt = f->type == TG_BF16 ? CVK_FMT_BF16 : f->type == TG_I8 ? CVK_FMT_I8 : CVK_FMT_U8;
  s.loads = loads;
  for (auto &oa : out_args) s.stores.push_back({oa.second, slot[oa.first]});
  s.nslots = std::max(nslots, 1);
  s.nargs = nargs;
  s.reserved = f->ntables * 256;
  std::vector<cvk_tl_t> tables;
  for (int t = 0; t < f->ntables; t++) tables.push_back(tl_view(cvk, t * 256, CVK_FMT_U8, c->npu, 16, 16));
  std::vector<int> table_args(f->ntables);
  for (auto &nd : f->nodes)
    if (nd.kind == tg_fuse::TABLE) table_args[nd.table] = nd.arg;
  s.pre = [cvk, c, tables, table_args]() {
    // Each table: the same 256 bytes in every lane (channel stride 0).
    for (size_t t = 0; t < tables.size(); t++) {
      cvk_tg_t src = tg_view(cvk, table_args[t], 0, CVK_FMT_U8, c->npu, 16, 16);
      src.stride.c = 0;
      src.stride.n = 0;
      load(cvk, src, tables[t]);
    }
  };
  const bool is_signed = f->type == TG_I8;
  s.op = [cvk, prog, tables, is_signed](const std::vector<cvk_tl_t> &v) {
    for (auto &m : prog) emit(cvk, m, v, tables, is_signed);
  };
  return stream(s, n);
}

// The single-operation kernels are fused kernels of one operation.

tg_kernel *tg_binary(tg_ctx *c, tg_binop op, tg_type type, size_t n) {
  tg_fuse *f = tg_fuse_new(c, type);
  int a = tg_fuse_input(f), b = tg_fuse_input(f);
  tg_fuse_output(f, tg_fuse_binary(f, op, a, b));
  tg_kernel *k = tg_fuse_build(f, n);
  tg_fuse_free(f);
  return k;
}

tg_kernel *tg_binary_scalar(tg_ctx *c, tg_binop op, float sv, size_t n) {
  tg_fuse *f = tg_fuse_new(c, TG_BF16);
  tg_fuse_output(f, tg_fuse_scalar(f, op, tg_fuse_input(f), sv));
  tg_kernel *k = tg_fuse_build(f, n);
  tg_fuse_free(f);
  return k;
}

tg_kernel *tg_axpy(tg_ctx *c, float alpha, size_t n) {
  tg_fuse *f = tg_fuse_new(c, TG_BF16);
  int x = tg_fuse_input(f), y = tg_fuse_input(f);
  tg_fuse_output_inplace(f, tg_fuse_mac(f, y, x, alpha), y);
  tg_kernel *k = tg_fuse_build(f, n);
  tg_fuse_free(f);
  return k;
}

tg_kernel *tg_lut8(tg_ctx *c, size_t n) {
  tg_fuse *f = tg_fuse_new(c, TG_U8);
  int x = tg_fuse_input(f), t = tg_fuse_table(f);
  tg_fuse_output(f, tg_fuse_lut(f, x, t));
  tg_kernel *k = tg_fuse_build(f, n);
  tg_fuse_free(f);
  return k;
}

}  // extern "C"

// ---------------------------------------------------------------------------
// GEMM

namespace {

cvk_ml_t ml_view(cvk_context_t *cvk, uint32_t addr, cvk_fmt_t fmt, uint32_t row, uint32_t col) {
  cvk_ml_t m;
  memset(&m, 0, sizeof m);
  m.start_address = addr;
  m.fmt = fmt;
  m.shape = cvk->ops->ml_default_shape(cvk, row, col, fmt);
  m.stride = cvk->ops->ml_default_stride(cvk, m.shape, fmt, 1);
  m.eu_align = 1;
  return m;
}

cvk_mg_t mg_view(int arg, uint64_t off, cvk_fmt_t fmt, uint32_t row, uint32_t col, uint32_t row_bytes) {
  cvk_mg_t m;
  memset(&m, 0, sizeof m);
  m.base_reg_index = (uint8_t)(kFirstArgReg + arg);
  m.start_address = off;
  m.fmt = fmt;
  m.shape = {row, col};
  m.stride.row = row_bytes;
  return m;
}

void mload(cvk_context_t *cvk, const cvk_mg_t &src, const cvk_ml_t &dst) {
  cvk_tdma_g2l_matrix_copy_param_t p;
  memset(&p, 0, sizeof p);
  p.src = &src;
  p.dst = &dst;
  if (dst.fmt == CVK_FMT_BF16)
    cvk->ops->tdma_g2l_bf16_matrix_copy(cvk, &p);
  else
    cvk->ops->tdma_g2l_matrix_copy(cvk, &p);
}

void mstore(cvk_context_t *cvk, const cvk_ml_t &src, const cvk_mg_t &dst) {
  cvk_tdma_l2g_matrix_copy_param_t p;
  memset(&p, 0, sizeof p);
  p.src = &src;
  p.dst = &dst;
  if (src.fmt == CVK_FMT_BF16)
    cvk->ops->tdma_l2g_bf16_matrix_copy(cvk, &p);
  else
    cvk->ops->tdma_l2g_matrix_copy(cvk, &p);
}

struct GemmTiles {
  uint32_t m, k, n;
};


struct GemmLayout {
  uint32_t l, r, y, i;  // bytes per lane of one L, R, Y (partial sums) and int32 interleave buffer
  // nbuf copies of L and R; ny of Y (and of the interleave buffer).
  uint32_t total(int nbuf, int ny) const { return nbuf * (l + r) + ny * (y + i); }
};

// The convolution engine: C = A*B is a 1x1 convolution with B as the input
// map (k channels of n points), A as the weights (m output channels of k
// inputs) and C as the output map (m channels of n points). All three are
// the row-major matrices as they are, without transposes. Partial sums are
// 32-bit planes (bf16: 2 16-bit planes, int8: 4 byte planes).
uint32_t conv_plane(cvk_context_t *cvk, cvk_fmt_t fmt, uint32_t m, uint32_t n) {
  return tl_view(cvk, 0, fmt, m, 1, n).stride.n;
}

// q8: int8 output (shifted and saturated by the conv itself): one byte plane
// when k is whole, no interleave buffer.
GemmLayout conv_layout(cvk_context_t *cvk, cvk_fmt_t fmt, uint32_t m, uint32_t k, uint32_t n, bool k_whole, bool q8) {
  GemmLayout g;
  g.l = align_up(cvk->ops->lmem_tensor_to_size(cvk, {1, m, 1, k}, fmt, 0), 32);
  g.r = align_up(cvk->ops->lmem_tensor_to_size(cvk, {1, k, 1, n}, fmt, 1), 32);
  g.y = align_up((fmt == CVK_FMT_BF16 ? 2 : q8 && k_whole ? 1 : 4) * conv_plane(cvk, fmt, m, n), 32);
  g.i = fmt == CVK_FMT_BF16 || q8 ? 0 : align_up(cvk->ops->lmem_tensor_to_size(cvk, {1, m, 1, 4 * n}, fmt, 1), 32);
  return g;
}

GemmLayout gemm_layout(cvk_context_t *cvk, cvk_fmt_t fmt, uint32_t m, uint32_t k, uint32_t n, uint32_t K, bool conv,
                       bool q8) {
  if (conv) return conv_layout(cvk, fmt, m, k, n, k >= K, q8);
  auto L = cvk->ops->ml_default_shape(cvk, m, k, fmt);
  auto R = cvk->ops->ml_default_shape(cvk, k, n, fmt);
  auto Y = cvk->ops->ml_default_shape(cvk, m, n, fmt);
  GemmLayout g;
  g.l = cvk->ops->lmem_matrix_to_size(cvk, L, fmt, 1);
  g.r = cvk->ops->lmem_matrix_to_size(cvk, R, fmt, 1);
  g.y = cvk->ops->lmem_ps32_matrix_to_size(cvk, Y, fmt, 1);
  g.i = 0;
  if (fmt != CVK_FMT_BF16) {  // the four byte planes interleaved into int32
    cvk_tl_shape_t s = {Y.n, Y.c, 1, 4 * Y.w};
    g.i = cvk->ops->lmem_tensor_to_size(cvk, s, fmt, 1);
  }
  return g;
}

struct GemmPlan {
  GemmTiles t;
  int nbuf, ny;
  double cost;
};

// Estimated time (ns) of a tiling: DDR traffic and TIU work overlap; each
// step costs a fixed overhead; with one Y copy every store is exposed.
// Rates measured on the SG2002 (Cube, 2026-12-14): DDR ~2.8 GB/s for the
// TPU; the TIU matrix unit at 700 MHz does about 64 bf16 MACs a cycle
// (1024^3: 78-85 GFLOPS for every tiling tried) and about 90 int8 MACs a
// cycle with 32-bit results.
double gemm_cost(tg_ctx *c, cvk_fmt_t fmt, uint32_t M, uint32_t K, uint32_t N, const GemmTiles &t, int ny, bool conv, bool q8) {
  const bool bf16 = fmt == CVK_FMT_BF16;
  const double eb = bf16 ? 2 : 1, ob = bf16 ? 2 : q8 ? 1 : 4;
  const double nm = ceil_div(M, t.m), nn = ceil_div(N, t.n), nk = ceil_div(K, t.k);
  double a = nk == 1 ? (double)M * K : (double)M * K * nn;  // A stays in local memory across n when k is whole
  double bytes = (a + (double)K * N * nm) * eb + (double)M * N * ob;
  double ddr_ns = bytes / 2.8;
  const double lanes = std::min<double>(ceil_div(std::min(t.n, N), c->eu), c->npu) / c->npu;
  const double macs_per_ns = 0.7 * (bf16 ? 64 : conv ? 256 : 90) * lanes;
  double tiu_ns = (double)M * N * K / macs_per_ns;
  // On the conv engine output channels (m) are spread over the lanes: a
  // partly filled last row of lanes idles the rest.
  if (conv) tiu_ns *= (double)ceil_div(t.m, c->npu) * c->npu / t.m;
  double steps = nm * nn * nk;
  double exposed = ny == 1 ? (double)M * N * ob / 2.8 : 0;
  // Each further k piece also reads and rewrites the 32-bit partial sums.
  double ps32_ns = conv && !bf16 ? (nk - 1) * nm * nn * (double)t.m * t.n * 4 / 2500.0 : 0;
  // Per step: ~3 us; int8 on the conv engine ~8 us (measured: 1024^3 with
  // 256 steps 8.9 ms, 384 steps 9.75 ms).
  return std::max(ddr_ns, tiu_ns) + exposed + ps32_ns + steps * (conv && !bf16 && !q8 ? 8000.0 : 3000.0);
}

bool pick_plan(tg_ctx *c, cvk_fmt_t fmt, uint32_t M, uint32_t K, uint32_t N, bool conv, bool q8, GemmPlan *best) {
  cvk_context_t *cvk = c->cvk;
  const bool k_whole = !conv && fmt != CVK_FMT_BF16;
  best->cost = 1e300;
  // A fixed tiling, for experiments: TPUGP_GEMM_TILE=m,k,n[,nbuf,ny].
  if (const char *e = getenv("TPUGP_GEMM_TILE")) {
    GemmPlan p{};
    if (sscanf(e, "%u,%u,%u,%d,%d", &p.t.m, &p.t.k, &p.t.n, &p.nbuf, &p.ny) < 5) p.nbuf = p.ny = 2;
    p.t.m = std::min(p.t.m, M), p.t.k = std::min(p.t.k, K), p.t.n = std::min(p.t.n, N);
    if (gemm_layout(cvk, fmt, p.t.m, p.t.k, p.t.n, K, conv, q8).total(p.nbuf, p.ny) > c->lmem) return false;
    p.cost = 0;
    *best = p;
    return true;
  }
  std::vector<uint32_t> ks;
  for (uint32_t parts = 1; parts <= K; parts++) {
    uint32_t ks1 = std::min(align_up(ceil_div(K, parts), c->eu), std::min(K, kMaxDim));
    if (k_whole && ks1 < K) break;
    if (ks.empty() || ks1 < ks.back()) ks.push_back(ks1);
    if (k_whole || ks1 <= c->eu || ks.size() > 24) break;
  }
  const uint32_t lane_cols = c->eu * c->npu;
  std::vector<uint32_t> ns;
  for (uint32_t q = 1; q <= 16; q++) ns.push_back(std::min(N, q * lane_cols));
  for (uint32_t v : {64u, 32u, 16u}) ns.push_back(std::min(N, v));
  for (int nbuf = 2; nbuf >= 1; nbuf--)
    for (int ny = 2; ny >= 1; ny--)
      for (uint32_t ks1 : ks)
        for (uint32_t ns1 : ns) {
          uint32_t lo = 0, hi = std::min(M, kMaxDim);
          while (lo < hi) {
            uint32_t mid = (lo + hi + 1) / 2;
            if (gemm_layout(cvk, fmt, mid, ks1, ns1, K, conv, q8).total(nbuf, ny) <= c->lmem) lo = mid; else hi = mid - 1;
          }
          if (!lo) continue;
          // m: rows spread evenly over as many tiles as needed, or (conv
          // engine) a multiple of the 8 lanes.
          for (uint32_t mt : {ceil_div(M, ceil_div(M, lo)), lo >= c->npu ? lo / c->npu * c->npu : lo}) {
            GemmPlan p{{mt, ks1, ns1}, nbuf, ny, 0};
            p.cost = gemm_cost(c, fmt, M, K, N, p.t, ny, conv, q8) * (nbuf == 1 ? 1.5 : 1.0);
            if (p.cost < best->cost) *best = p;
          }
        }
  return best->cost < 1e300;
}

// One step: multiply an (m x k) block of A by a (k x n) block of B into the
// partial sums of output tile `tile`.
struct GemmStep {
  uint32_t m0, n0, k0, m, n, k;
  bool new_l;      // A block differs from the previous step's
  uint8_t ps32;    // 0 one piece; 2 first; 3 middle; 1 last
  bool last;       // output tile complete after this step
  int lb, rb, yb;  // buffer copies used
  int tile;
};

// q8 >= 0: int8 output C = sat8(round(relu?(A*B)) >> q8) (conv engine only).
tg_kernel *gemm(tg_ctx *c, cvk_fmt_t f, uint32_t M, uint32_t K, uint32_t N, int q8 = -1, bool relu = false) {
  cvk_context_t *cvk = c->cvk;
  const bool bf16 = f == CVK_FMT_BF16;
  const uint32_t eb = bf16 ? 2 : 1;
  // Engine: int8 on the convolution engine (1024^3: 220 GOPS vs 98 on the
  // matrix unit); bf16 on the matrix unit (85 vs 79 GFLOPS: both engines
  // run bf16 at about 64 MACs a cycle). TPUGP_GEMM_ENGINE=conv|matmul overrides.
  const char *eng = getenv("TPUGP_GEMM_ENGINE");
  const bool conv = q8 >= 0 || (eng ? !strcmp(eng, "conv") : !bf16);
  GemmPlan plan{};
  if (!pick_plan(c, f, M, K, N, conv, q8 >= 0, &plan)) {
    set_err(bf16 ? "gemm %ux%ux%u: no tiling fits local memory" : "gemm %ux%ux%u: k does not fit local memory in one piece",
            M, K, N);
    return nullptr;
  }
  if (const char *e = getenv("TPUGP_GEMM_NBUF")) plan.nbuf = plan.ny = atoi(e) == 1 ? 1 : plan.nbuf;
  const GemmTiles t = plan.t;
  const int nbuf = plan.nbuf, ny = std::min(plan.ny, plan.nbuf);
  if (getenv("TPUGP_DEBUG"))
    fprintf(stderr, "tpugp gemm %ux%ux%u %s %s: tile m=%u k=%u n=%u, L/R copies %d, Y copies %d, est %.2f ms\n", M, K, N,
            bf16 ? "bf16" : q8 >= 0 ? "int8->int8" : "int8", conv ? "conv" : "matmul", t.m, t.k, t.n, nbuf, ny, plan.cost / 1e6);

  // The steps, output tile by output tile (k innermost).
  std::vector<GemmStep> steps;
  int tile = 0, lb = nbuf - 1;
  uint32_t prev_m0 = ~0u, prev_k0 = ~0u;
  const uint32_t nk = ceil_div(K, t.k);
  for (uint32_t m0 = 0; m0 < M; m0 += t.m)
    for (uint32_t n0 = 0; n0 < N; n0 += t.n, tile++)
      for (uint32_t ki = 0; ki < nk; ki++) {
        GemmStep s;
        s.m0 = m0;
        s.n0 = n0;
        s.k0 = ki * t.k;
        s.m = std::min(t.m, M - m0);
        s.n = std::min(t.n, N - n0);
        s.k = std::min(t.k, K - s.k0);
        s.new_l = m0 != prev_m0 || s.k0 != prev_k0;
        if (s.new_l) lb = (lb + 1) % nbuf;
        prev_m0 = m0;
        prev_k0 = s.k0;
        // int8 keeps 32-bit sums to the end: first piece 2, later pieces 3.
        s.ps32 = !bf16 && q8 < 0 ? (ki == 0 ? 2 : 3) : nk == 1 ? 0 : ki == 0 ? 2 : ki == nk - 1 ? 1 : 3;
        s.last = ki == nk - 1;
        s.lb = lb;
        s.rb = (int)(steps.size() % nbuf);
        s.yb = tile % ny;
        s.tile = tile;
        steps.push_back(s);
      }

  const GemmLayout g = gemm_layout(cvk, f, t.m, t.k, t.n, K, conv, q8 >= 0);
  auto laddr = [&](int b) { return (uint32_t)b * g.l; };
  auto raddr = [&](int b) { return nbuf * g.l + (uint32_t)b * g.r; };
  auto yaddr = [&](int b) { return nbuf * (g.l + g.r) + (uint32_t)b * g.y; };
  auto iaddr = [&](int b) { return nbuf * (g.l + g.r) + ny * g.y + (uint32_t)b * g.i; };

  // int8 sums: 4 byte planes -> int32 interleaved (byte i of every int32 from plane i).
  auto interleave = [&](const GemmStep &s, uint32_t plane, uint32_t rows, uint32_t ch, uint32_t w) {
    cvk_tl_shape_t sh = {rows, ch, 1, w};
    cvk_tl_t src;
    memset(&src, 0, sizeof src);
    src.shape = sh;
    src.stride = cvk->ops->tl_default_stride(cvk, sh, CVK_FMT_U8, 1);
    src.fmt = CVK_FMT_U8;
    cvk_tl_t dst;
    memset(&dst, 0, sizeof dst);
    dst.shape = sh;
    dst.stride = {ceil_div(ch, c->npu) * w * 4, w * 4, w * 4, 4};
    dst.fmt = CVK_FMT_U8;
    for (uint32_t i = 0; i < 4; i++) {
      src.start_address = yaddr(s.yb) + i * plane;
      dst.start_address = iaddr(s.yb) + i;
      cvk_tiu_copy_param_t cp = {&src, &dst, 0};
      cvk->ops->tiu_copy(cvk, &cp);
    }
  };
  auto weight_view = [&](const GemmStep &s) {  // (1, m, 1, k) as TDMA sees it
    cvk_tl_t w;
    memset(&w, 0, sizeof w);
    w.start_address = laddr(s.lb);
    w.fmt = f;
    w.shape = {1, s.m, 1, s.k};
    w.stride = cvk->ops->tl_default_stride(cvk, w.shape, f, 0);
    return w;
  };
  auto conv_load = [&](const GemmStep &s) {
    if (s.new_l) {
      cvk_tg_t a = tg_view(cvk, 0, ((uint64_t)s.m0 * K + s.k0) * eb, f, s.m, 1, s.k);
      a.stride.n = a.stride.c = K * eb;
      load(cvk, a, weight_view(s));
    }
    cvk_tg_t b = tg_view(cvk, 1, ((uint64_t)s.k0 * N + s.n0) * eb, f, s.k, 1, s.n);
    b.stride.n = b.stride.c = N * eb;
    load(cvk, b, tl_view(cvk, raddr(s.rb), f, s.k, 1, s.n));
  };
  auto conv_compute = [&](const GemmStep &s) {
    cvk_tl_t in = tl_view(cvk, raddr(s.rb), f, s.k, 1, s.n);
    cvk_tl_t out = tl_view(cvk, yaddr(s.yb), f, s.m, 1, s.n);
    cvk_tl_t w = weight_view(s);
    w.shape = {s.k, s.m, 1, 1};  // the TIU reads the weights as (ic, oc, kh, kw)
    cvk_tiu_pt_convolution_param_t p;
    memset(&p, 0, sizeof p);
    p.ofmap = &out;
    p.ifmap = &in;
    p.weight = &w;
    p.stride_h = p.stride_w = 1;
    p.dilation_h = p.dilation_w = 1;
    p.ps32_mode = s.ps32;
    if (q8 >= 0 && !(s.ps32 & 2)) {  // the step that writes the int8 result
      p.rshift_bits = (uint8_t)q8;
      p.relu_enable = relu;
    }
    cvk->ops->tiu_pt_convolution(cvk, &p);
    if (!bf16 && q8 < 0 && s.last) interleave(s, out.stride.n, 1, s.m, s.n);
  };
  auto conv_store = [&](const GemmStep &s) {
    if (!s.last) return;
    if (q8 >= 0) {
      cvk_tg_t y = tg_view(cvk, 2, (uint64_t)s.m0 * N + s.n0, f, s.m, 1, s.n);
      y.stride.n = y.stride.c = N;
      store(cvk, tl_view(cvk, yaddr(s.yb), f, s.m, 1, s.n), y);
      return;
    }
    if (bf16) {
      cvk_tg_t y = tg_view(cvk, 2, ((uint64_t)s.m0 * N + s.n0) * 2, f, s.m, 1, s.n);
      y.stride.n = y.stride.c = N * 2;
      store(cvk, tl_view(cvk, yaddr(s.yb), f, s.m, 1, s.n), y);
      return;
    }
    cvk_tl_t r;
    memset(&r, 0, sizeof r);
    r.start_address = iaddr(s.yb);
    r.fmt = CVK_FMT_U8;
    r.shape = {1, s.m, 1, 4 * s.n};
    r.stride = {ceil_div(s.m, c->npu) * s.n * 4, s.n * 4, s.n * 4, 1};
    cvk_tg_t y = tg_view(cvk, 2, ((uint64_t)s.m0 * N + s.n0) * 4, CVK_FMT_U8, s.m, 1, 4 * s.n);
    y.stride.n = y.stride.c = N * 4;
    store(cvk, r, y);
  };

  auto mm_load = [&](const GemmStep &s) {
    if (s.new_l)
      mload(cvk, mg_view(0, ((uint64_t)s.m0 * K + s.k0) * eb, f, s.m, s.k, K * eb), ml_view(cvk, laddr(s.lb), f, s.m, s.k));
    mload(cvk, mg_view(1, ((uint64_t)s.k0 * N + s.n0) * eb, f, s.k, s.n, N * eb), ml_view(cvk, raddr(s.rb), f, s.k, s.n));
  };
  auto mm_compute = [&](const GemmStep &s) {
    cvk_ml_t L = ml_view(cvk, laddr(s.lb), f, s.m, s.k), R = ml_view(cvk, raddr(s.rb), f, s.k, s.n);
    cvk_ml_t Y = ml_view(cvk, yaddr(s.yb), f, s.m, s.n);
    cvk_tiu_matrix_multiplication_param_t p;
    memset(&p, 0, sizeof p);
    p.res = &Y;
    p.left = &L;
    p.right = &R;
    p.ps32_mode = s.ps32;
    cvk->ops->tiu_matrix_multiplication(cvk, &p);
    if (bf16 || !s.last) return;
    interleave(s, cvk->ops->lmem_tensor_to_size(cvk, {Y.shape.n, Y.shape.c, 1, Y.shape.w}, CVK_FMT_U8, 1), Y.shape.n,
               Y.shape.c, Y.shape.w);
  };
  auto mm_store = [&](const GemmStep &s) {
    if (!s.last) return;
    if (bf16) {
      mstore(cvk, ml_view(cvk, yaddr(s.yb), f, s.m, s.n), mg_view(2, ((uint64_t)s.m0 * N + s.n0) * 2, f, s.m, s.n, N * 2));
      return;
    }
    cvk_ml_t Y = ml_view(cvk, yaddr(s.yb), f, s.m, s.n);
    cvk_ml_t res;
    memset(&res, 0, sizeof res);
    res.shape = {Y.shape.n, Y.shape.c, 4 * Y.shape.w, 4 * Y.shape.col};
    res.fmt = CVK_FMT_U8;
    res.stride = cvk->ops->ml_default_stride(cvk, res.shape, CVK_FMT_U8, 0);
    res.start_address = iaddr(s.yb);
    mstore(cvk, res, mg_view(2, ((uint64_t)s.m0 * N + s.n0) * 4, CVK_FMT_U8, s.m, 4 * s.n, 4 * N));
  };

  auto emit_load = [&](const GemmStep &s) { conv ? conv_load(s) : mm_load(s); };
  auto emit_compute = [&](const GemmStep &s) { conv ? conv_compute(s) : mm_compute(s); };
  auto emit_store = [&](const GemmStep &s) { conv ? conv_store(s) : mm_store(s); };

  const size_t S = steps.size();
  if (nbuf == 1) {
    for (auto &s : steps) {
      emit_load(s);
      emit_compute(s);
      emit_store(s);
    }
  } else {
    // Block i: TIU step i, TDMA loads step i+1 and stores step i-1. Buffers
    // alternate, so nothing in a block touches what another command of the
    // same block uses; blocks run one after another.
    emit_load(steps[0]);
    // With one Y copy a finished tile is stored before the next tile starts.
    for (size_t i = 0; i < S; i++) {
      bool store_first = ny == 1 && i >= 1;
      if (store_first) emit_store(steps[i - 1]);
      cvk->ops->parallel_enable(cvk);
      if (i + 1 < S) emit_load(steps[i + 1]);
      emit_compute(steps[i]);
      if (i >= 1 && !store_first) emit_store(steps[i - 1]);
      cvk->ops->parallel_disable(cvk);
    }
    emit_store(steps[S - 1]);
  }
  tg_kernel *k = finish(c, 3, (uint32_t)S);
  if (k) k->slots = (uint32_t)(nbuf * 10 + ny);
  return k;
}

}  // namespace

extern "C" {

tg_kernel *tg_gemm(tg_ctx *c, tg_type type, uint32_t m, uint32_t k, uint32_t n) {
  if (!m || !k || !n) {
    set_err("gemm: empty matrix");
    return nullptr;
  }
  return gemm(c, type == TG_BF16 ? CVK_FMT_BF16 : type == TG_I8 ? CVK_FMT_I8 : CVK_FMT_U8, m, k, n);
}

tg_kernel *tg_gemm_q8(tg_ctx *c, uint32_t m, uint32_t k, uint32_t n, unsigned shift, int relu) {
  if (shift > 31) {
    set_err("gemm_q8: shift %u out of range 0..31", shift);
    return nullptr;
  }
  return gemm(c, CVK_FMT_I8, m, k, n, (int)shift, relu != 0);
}

int tg_run(tg_kernel *k, tg_buf *const *args, int nargs) {
  if (nargs != k->nargs || nargs > kMaxArgs) {
    set_err("kernel takes %d arguments, got %d", k->nargs, nargs);
    return -1;
  }
  CVI_RT_ARRAYBASE base;
  memset(&base, 0, sizeof base);
  uint64_t *b = &base.gaddr_base0;
  for (int i = 0; i < nargs; i++) {
    b[kFirstArgReg + i] = CVI_RT_MemGetPAddr(args[i]->mem);
    CVI_RT_MemFlush(k->ctx->rt, args[i]->mem);
  }
  int rc = CVI_RT_RunCmdbufEx(k->ctx->rt, k->cmdbuf, &base);
  for (int i = 0; i < nargs; i++) CVI_RT_MemInvld(k->ctx->rt, args[i]->mem);
  if (rc) set_err("CVI_RT_RunCmdbufEx failed (%d)", rc);
  return rc;
}

uint64_t tg_paddr(const tg_buf *b) { return CVI_RT_MemGetPAddr(b->mem); }
uint64_t tg_kernel_paddr(const tg_kernel *k) { return CVI_RT_MemGetPAddr(k->cmdbuf); }
void tg_flush(tg_buf *b) { CVI_RT_MemFlush(b->ctx->rt, b->mem); }
void tg_invalidate(tg_buf *b) { CVI_RT_MemInvld(b->ctx->rt, b->mem); }

void tg_kernel_free(tg_kernel *k) {
  if (!k) return;
  if (k->cmdbuf) CVI_RT_MemFree(k->ctx->rt, k->cmdbuf);
  delete k;
}

uint32_t tg_kernel_cmdbuf_bytes(const tg_kernel *k) { return k->bytes; }
uint32_t tg_kernel_tiles(const tg_kernel *k) { return k->tiles; }
uint32_t tg_kernel_slots(const tg_kernel *k) { return k->slots; }

}  // extern "C"
