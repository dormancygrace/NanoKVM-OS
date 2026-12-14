// SPDX-License-Identifier: GPL-3.0-or-later
// sgdesk: a prototype desktop for the SG2002, composed by its hardware and shown in a browser.
//
//   wallpaper      small core (C906L) computes each frame's parameters and runs two TPU kernels into a VB frame
//   overlapped     windows that overlap a higher window are "flattened": the CPU converts them once to NV21 + a
//   windows        mask, and the same TPU kernels paste them over the wallpaper every frame (AND/OR)
//   windows,       windows that overlap nothing above them, and the taskbar, are RGN overlay planes (ARGB8888,
//   taskbar        per-pixel alpha) that VPSS blends while it passes the frame on: moving one costs no pixel work
//   video          VENC H.265, one long HTTP response, WebCodecs in the browser; input comes back as POSTs
//   apps, WM       the big core (C906 1 GHz, Linux): terminal on a pty, monitor, settings, about
//
// RGN rules on this chip (from osdrv rgn.c): at most 8 uncompressed overlays per VPSS channel, no overlap between
// them (hidden ones count), no z-order, fully inside the channel. A process that dies with regions attached panics
// the kernel (ion_free -> close_fd without files), so every exit path detaches them.
// Experiment only. Needs: NanoKVM-Server stopped, nanokvm_c906l not loaded, cv181x_tpu and cv181x_rgn loaded, root.
// Usage: sgdesk [fps] [kbit/s] [port]
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "client_html.h"
#include "cvi_buffer.h"
#include "cvi_region.h"
#include "cvi_sys.h"
#include "cvi_vb.h"
#include "cvi_venc.h"
#include "cvi_vpss.h"
#include "gfx.h"
#include "sc_fw.h"
#include "sc_shared.h"
#include "sysinfo.h"
#include "term.h"
#include "tpugp.h"

static const int W = 1920, H = 1080, R = 480, NB = 3;
static const int ROWS_Y = H + R + 2, ROWS_UV = ROWS_Y / 2;
static const uint64_t PER[2] = {640, 1920};
static const int TB_H = 48;                          // taskbar height
static const int SH = 14, TITLE = 34, RAD = 10;      // shadow margin, title bar, corner radius
static const int MAX_PLANES = 8;                     // RGN overlays per VPSS channel
static const VPSS_GRP GRP = 0;
static const VPSS_CHN CHN = 0;
static const VENC_CHN VCH = 0;
static const RGN_HANDLE H_TASKBAR = 40, H_FIRST = 41;  // window planes 41..47

static double now_ms() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

// ======================================================================================= small core
static volatile uint32_t *clk_page, *rst_page, *sec_page;
#define RST_OFF (0x024 / 4)
#define RST_C906L (1u << 6)
#define EFUSE_CLKS ((1u << 11) | (1u << 12))
#define TPU_CLKS ((1u << 4) | (1u << 5))
static uint32_t tpu_clks_saved;
static bool tpu_clks_on;
static std::atomic<bool> stop_flag{false};

static volatile uint32_t *map_page(int fd, off_t pa) {
  void *p = mmap(nullptr, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, pa);
  if (p == MAP_FAILED) {
    perror("mmap /dev/mem");
    exit(1);
  }
  return (volatile uint32_t *)p;
}
static void tpu_clocks(bool on) {
  if (on && !tpu_clks_on) {
    tpu_clks_saved = clk_page[0] & TPU_CLKS;
    clk_page[0] = clk_page[0] | TPU_CLKS;
    tpu_clks_on = true;
  } else if (!on && tpu_clks_on) {
    clk_page[0] = (clk_page[0] & ~TPU_CLKS) | tpu_clks_saved;
    tpu_clks_on = false;
  }
}
static void hold_reset() {
  if (rst_page) rst_page[RST_OFF] &= ~RST_C906L;
  if (clk_page) tpu_clocks(false);
}
static void start_core(uint64_t pa) {
  uint32_t saved = clk_page[0];
  clk_page[0] = saved | EFUSE_CLKS;
  usleep(10);
  rst_page[RST_OFF] &= ~RST_C906L;
  sec_page[1] |= 1u << 13;
  sec_page[0x20 / 4] = (uint32_t)pa;
  sec_page[0x24 / 4] = (uint32_t)(pa >> 32);
  (void)sec_page[0x24 / 4];
  __sync_synchronize();
  rst_page[RST_OFF] |= RST_C906L;
  clk_page[0] = clk_page[0] & ~(EFUSE_CLKS & ~saved);
}

static tg_buf *prog;
static sc_shared *sh;
static uint64_t seq = 100;
static void sc_command(uint64_t cmd) {
  sh->cmd = cmd;
  tg_flush(prog);
  sh->cmd_seq = ++seq;  // after the parameters: the core polls cmd_seq, which sits before them
  tg_flush(prog);
}
static bool sc_wait(double timeout_ms) {
  double t0 = now_ms();
  for (;;) {
    tg_invalidate(prog);
    if (sh->done_seq == seq) return true;
    if (now_ms() - t0 > timeout_ms) return false;
    usleep(100);
  }
}

// ======================================================================================= regions (RGN)
// Every attached region is listed here so that any exit, also a fatal signal, detaches it first.
static std::atomic<int> attached[64];
static std::atomic<bool> dying{false};  // set first by on_fatal: no new attach after it
static const MMF_CHN_S RGN_CHN = {CVI_ID_VPSS, GRP, CHN};

static void detach_all_regions() {
  for (int h = 0; h < 64; h++)
    if (attached[h].exchange(0)) {
      CVI_RGN_DetachFromChn((RGN_HANDLE)h, &RGN_CHN);
      CVI_RGN_Destroy((RGN_HANDLE)h);
    }
}
static void on_fatal(int sig) {
  dying = true;
  detach_all_regions();  // not async-signal-safe, but a kernel panic is worse
  usleep(50000);         // an attach already inside the driver on the UI thread: catch it too
  detach_all_regions();
  hold_reset();
  _exit(128 + sig);
}
// Stop signals are blocked in every thread and taken here: a signal landing in the main thread between
// VENC SendFrame and GetStream would leave the encoder's global mutex held, and DestroyChn then hangs for good.
static void signal_thread(sigset_t set) {
  int sig = 0;
  sigwait(&set, &sig);
  fprintf(stderr, "signal %d: stopping\n", sig);
  stop_flag = true;
}
static std::atomic<bool> venc_pending{false};  // a frame sent to VENC whose stream was not collected

struct Plane {
  RGN_HANDLE h;
  int x = 0, y = 0, w = 0, hgt = 0;
  bool on = false;
  bool attach(int px, int py, int pw, int ph) {
    if (dying) return false;
    attached[h] = 1;  // before the driver sees it, so that on_fatal never misses it
    RGN_ATTR_S a = {};
    a.enType = OVERLAY_RGN;
    a.unAttr.stOverlay.enPixelFormat = PIXEL_FORMAT_ARGB_8888;
    a.unAttr.stOverlay.u32BgColor = 0;
    a.unAttr.stOverlay.stSize.u32Width = pw;
    a.unAttr.stOverlay.stSize.u32Height = ph;
    a.unAttr.stOverlay.u32CanvasNum = 2;  // hardware reads one while push() rewrites the other (always whole)
    a.unAttr.stOverlay.stCompressInfo.enOSDCompressMode = OSD_COMPRESS_MODE_NONE;
    int rc = CVI_RGN_Create(h, &a);
    if (rc) {
      fprintf(stderr, "RGN create %u %dx%d: %#x\n", h, pw, ph, rc);
      attached[h] = 0;
      return false;
    }
    RGN_CHN_ATTR_S c = {};
    c.bShow = CVI_TRUE;
    c.enType = OVERLAY_RGN;
    c.unChnAttr.stOverlayChn.stPoint.s32X = px;
    c.unChnAttr.stOverlayChn.stPoint.s32Y = py;
    c.unChnAttr.stOverlayChn.u32Layer = 0;
    rc = CVI_RGN_AttachToChn(h, &RGN_CHN, &c);
    if (rc) {
      fprintf(stderr, "RGN attach %u at %d,%d %dx%d: %#x\n", h, px, py, pw, ph, rc);
      CVI_RGN_Destroy(h);
      attached[h] = 0;
      return false;
    }
    x = px, y = py, w = pw, hgt = ph, on = true;
    return true;
  }
  void detach() {
    if (!on) return;
    if (attached[h]) {  // cleared only after the driver let go of it
      CVI_RGN_DetachFromChn(h, &RGN_CHN);
      CVI_RGN_Destroy(h);
      attached[h] = 0;
    }
    on = false;
  }
  bool move(int px, int py) {
    if (px == x && py == y) return true;
    RGN_CHN_ATTR_S c = {};
    if (CVI_RGN_GetDisplayAttr(h, &RGN_CHN, &c)) return false;
    c.unChnAttr.stOverlayChn.stPoint.s32X = px;
    c.unChnAttr.stOverlayChn.stPoint.s32Y = py;
    int rc = CVI_RGN_SetDisplayAttr(h, &RGN_CHN, &c);
    if (rc) {
      fprintf(stderr, "RGN move %u to %d,%d: %#x\n", h, px, py, rc);
      return false;
    }
    x = px, y = py;
    return true;
  }
  // The canvas is uncached /dev/mem memory: written once, row by row, never read.
  bool push(const Surface &s, int y0 = 0, int y1 = -1) {
    if (!on) return false;
    RGN_CANVAS_INFO_S ci;
    if (CVI_RGN_GetCanvasInfo(h, &ci)) return false;
    if (y1 < 0 || y1 > s.h) y1 = s.h;
    for (int y = std::max(0, y0); y < y1; y++) memcpy(ci.pu8VirtAddr + (size_t)y * ci.u32Stride, s.row(y), (size_t)s.w * 4);
    CVI_RGN_UpdateCanvas(h);
    return true;
  }
};

// ======================================================================================= statistics
struct Stats {
  std::atomic<float> fps{0}, bg_ms{0}, vpss_ms{0}, venc_ms{0}, ui_ms{0}, mbit{0};
  std::atomic<int> planes{0}, flat{0}, transitions{0};
  std::atomic<float> last_transition_ms{0}, last_flatten_ms{0};
  std::atomic<long> frames{0}, vpss_errors{0}, venc_errors{0};
} st;

// ======================================================================================= desk layer
// Two sets of the flattened-windows layer; the TPU reads the current one, the UI writes the other one only after
// a frame that used the current one has completed.
struct DeskSet {
  tg_buf *nm_y, *d_y, *nm_uv, *d_uv;
};
static DeskSet desk[2];
static std::atomic<int> desk_cur{0};
static std::atomic<long> flip_epoch{0}, issued_epoch{0}, completed_epoch{0};
static double frame_period_ms = 33.3;
// Until a frame rendered with the current desk set has completed (bounded by a few frames).
static void wait_desk_used() {
  const double limit = 4 * frame_period_ms + 1500;  // VENC/VPSS timeouts can stall one frame for ~1.3 s
  for (double t0 = now_ms(); completed_epoch.load() != flip_epoch.load() && !stop_flag && now_ms() - t0 < limit;) usleep(500);
}

// ======================================================================================= windows and apps
struct Rect {
  int x = 0, y = 0, w = 0, h = 0;
  bool empty() const { return w <= 0 || h <= 0; }
  bool hits(const Rect &o) const { return !empty() && !o.empty() && x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
  bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
static Rect unite(const Rect &a, const Rect &b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
  return {x0, y0, std::max(a.x + a.w, b.x + b.w) - x0, std::max(a.y + a.h, b.y + b.h) - y0};
}

struct Theme {
  uint32_t body = rgb(0x1e222a), title = rgb(0x2b303b), title_idle = rgb(0x232731), text = rgb(0xd8dee9),
           dim = rgb(0x8b95a5), accent = rgb(0x61afef), green = rgb(0x98c379), orange = rgb(0xe5a050), red = rgb(0xe06c75);
} th;

struct App {
  virtual ~App() {}
  virtual void draw(Surface &s, int ox, int oy, int cw, int ch, bool focused) = 0;
  virtual bool tick(double) { return false; }  // true: content changed
  virtual void key(int, const std::string &, const std::string &, const std::string &) {}  // mods, code, key, text
  virtual void paste(const std::string &) {}
  virtual void click(int, int) {}
  virtual void wheel(int, int, int) {}
  virtual bool alive() { return true; }
};

struct Window {
  int id;
  std::string title;
  int x, y, w, h;  // the window body on screen (title bar included); even numbers
  bool popup = false, minimized = false, dirty = true, plane = false;
  double no_plane_until = 0;  // after a failed attach: stay flattened for a while
  std::unique_ptr<App> app;
  std::vector<uint32_t> buf, deco;
  int deco_key = -1;  // focus, plane, badges: the decoration is redrawn only when these change
  Surface surf;  // body plus the shadow margin: what a plane shows
  Plane pl{0};
  Rect body() const { return {x, y, w, h}; }
  Rect region() const { return {x - SH, y - SH, w + 2 * SH, h + 2 * SH}; }
};

static std::vector<std::unique_ptr<Window>> wins;  // back = top
static int next_id = 1;
static bool show_badges = true;

struct Settings {
  bool animate = true;
  int speed = 1;  // 0 slow, 1 normal, 2 fast
  int theme = 0;  // 0 aurora, 1 plasma
} cfg;

static void clamp_window(Window &w) {
  w.x = std::max(SH, std::min(w.x, W - SH - w.w)) & ~1;
  w.y = std::max(SH, std::min(w.y, H - TB_H - SH - w.h)) & ~1;
}

struct Window;
static void draw_decoration(Window &w, Surface &s, bool focused);
static Window *top_window() {
  for (auto it = wins.rbegin(); it != wins.rend(); ++it)
    if (!(*it)->minimized) return it->get();
  return nullptr;
}

static void draw_window(Window &w) {
  bool focused = top_window() == &w;
  const int key = (focused ? 1 : 0) | (w.plane ? 2 : 0) | (show_badges ? 4 : 0);
  if (key != w.deco_key) {
    w.deco.resize(w.buf.size());
    Surface ds{w.deco.data(), w.surf.w, w.surf.h, w.surf.stride};
    draw_decoration(w, ds, focused);
    w.deco_key = key;
  }
  memcpy(w.buf.data(), w.deco.data(), w.buf.size() * 4);
  Surface &s = w.surf;
  int top = w.popup ? 0 : TITLE;
  w.app->draw(s, SH, SH + top, w.w, w.h - top, focused);
  w.dirty = false;
}

static void draw_decoration(Window &w, Surface &s, bool focused) {
  clear(s, 0);
  if (w.plane) shadow(s, SH, SH + 3, w.w, w.h, RAD, SH, focused ? 120 : 80);
  if (w.popup) {
    fill_rrect(s, SH, SH, w.w, w.h, RAD, argb(250, 0x22, 0x26, 0x30), true);
  } else {
    fill_rrect(s, SH, SH, w.w, w.h, RAD, focused ? th.title : th.title_idle, true);
    fill_rrect(s, SH, SH + TITLE - RAD, w.w, w.h - TITLE + RAD, RAD, th.body, true);
    fill_rect(s, SH, SH + TITLE, w.w, RAD, th.body);
    hline(s, SH, SH + TITLE - 1, w.w, argb(255, 0x14, 0x17, 0x1d));
    draw_text(s, font_bold, w.title, SH + 14, SH + 9, focused ? th.text : th.dim);
    // close, minimise
    int cx = SH + w.w - 24, cy = SH + TITLE / 2;
    fill_rrect(s, cx - 7, cy - 7, 14, 14, 7, focused ? th.red : rgb(0x4a5060));
    fill_rrect(s, cx - 31, cy - 7, 14, 14, 7, focused ? th.orange : rgb(0x4a5060));
    if (show_badges) {
      const char *b = w.plane ? "RGN" : "TPU";
      int tw = text_width(font_ui, b) + 12, bx = cx - 50 - tw;
      fill_rrect(s, bx, cy - 9, tw, 18, 9, w.plane ? argb(255, 0x2f, 0x5d, 0x3a) : argb(255, 0x6b, 0x47, 0x1e));
      draw_text(s, font_ui, b, bx + 6, cy - 9, th.text);
    }
  }
}

// ---------------------------------------------------------------------------------------- terminal
struct TermApp : App {
  Term t{80, 24};
  bool ok = false, gone = false;
  TermApp() { ok = t.spawn(); }
  void draw(Surface &s, int ox, int oy, int cw, int ch, bool focused) override {
    fill_rect(s, ox, oy, cw, ch - RAD, rgb(Term::palette(0)));
    fill_rrect(s, ox, oy + ch - 2 * RAD, cw, 2 * RAD, RAD, rgb(Term::palette(0)), true);
    t.draw(s, ox + 10, oy + 6, focused);
  }
  bool tick(double) override {
    if (!ok) return false;
    if (!t.pump()) gone = true;
    return t.dirty;
  }
  bool alive() override { return ok && !gone; }
  void key(int mods, const std::string &code, const std::string &k, const std::string &text) override {
    bool ctrl = mods & 1, alt = mods & 2;
    // Ctrl+letter by the physical key, so that it works in any keyboard layout.
    if (ctrl && code.size() == 4 && code.compare(0, 3, "Key") == 0 && code[3] >= 'A' && code[3] <= 'Z') {
      t.send(std::string(1, (char)(code[3] - 'A' + 1)));
      return;
    }
    std::string out;
    if (k == "Enter") out = "\r";
    else if (k == "Backspace") out = "\x7f";
    else if (k == "Tab") out = "\t";
    else if (k == "Escape") out = "\x1b";
    else if (k == "ArrowUp") out = "\x1b[A";
    else if (k == "ArrowDown") out = "\x1b[B";
    else if (k == "ArrowRight") out = "\x1b[C";
    else if (k == "ArrowLeft") out = "\x1b[D";
    else if (k == "Home") out = "\x1b[H";
    else if (k == "End") out = "\x1b[F";
    else if (k == "Delete") out = "\x1b[3~";
    else if (k == "PageUp") out = "\x1b[5~";
    else if (k == "PageDown") out = "\x1b[6~";
    else if (ctrl && k.size() == 1 && isalpha((unsigned char)k[0])) out = std::string(1, (char)(tolower(k[0]) & 0x1f));
    else if (ctrl && (k == "[" || code == "BracketLeft")) out = "\x1b";
    else if (!text.empty()) out = (alt ? "\x1b" : "") + text;
    if (!out.empty()) t.send(out);
  }
  void paste(const std::string &p) override { t.send(p); }
};

// ---------------------------------------------------------------------------------------- monitor
struct MonitorApp : App {
  SysInfo si;
  double last = 0;
  std::deque<float> cpu, fps, net;
  void sample(double now) {
    si.sample(last ? (now - last) / 1e3 : 1);
    last = now;
    auto push = [](std::deque<float> &d, float v) {
      d.push_back(v);
      if (d.size() > 120) d.pop_front();
    };
    push(cpu, (float)si.cpu);
    push(fps, st.fps.load());
    push(net, (float)((si.tx_rate + si.rx_rate) * 8 / 1e6));
  }
  bool tick(double now) override {
    if (now - last < 1000) return false;
    sample(now);
    return true;
  }
  void graph(Surface &s, int x, int y, int w, int h, const std::deque<float> &d, float top, uint32_t c, const std::string &label) {
    fill_rrect(s, x, y, w, h, 6, rgb(0x161a20));
    for (int k = 1; k < 4; k++) hline(s, x + 4, y + h * k / 4, w - 8, argb(40, 255, 255, 255));
    for (size_t i = 1; i < d.size(); i++) {
      float x0 = x + 4 + (w - 8) * (float)(i - 1 + 120 - d.size()) / 119, x1 = x + 4 + (w - 8) * (float)(i + 120 - d.size()) / 119;
      float y0 = y + h - 4 - (h - 8) * std::min(1.0f, d[i - 1] / top), y1 = y + h - 4 - (h - 8) * std::min(1.0f, d[i] / top);
      line(s, x0, y0, x1, y1, c, 1.6f);
    }
    draw_text(s, font_ui, label, x + 8, y + 5, th.dim);
  }
  void draw(Surface &s, int ox, int oy, int cw, int, bool) override {
    char b[160];
    int y = oy + 12, x = ox + 16, gw = cw - 32;
    snprintf(b, sizeof b, "CPU %.0f%%   load %.2f   threads %d   uptime %.0f min", si.cpu, si.load1, si.procs, si.uptime / 60);
    draw_text(s, font_ui, b, x, y, th.text);
    y += 24;
    graph(s, x, y, gw, 70, cpu, 100, th.accent, "CPU (main core), %");
    y += 80;
    graph(s, x, y, gw, 70, fps, 60, th.green, "frames per second");
    y += 80;
    snprintf(b, sizeof b, "Memory: %ld of %ld MB free   CMA: %ld of %ld MB free", si.mem_avail / 1024, si.mem_total / 1024,
             si.cma_free / 1024, si.cma_total / 1024);
    draw_text(s, font_ui, b, x, y, th.text);
    y += 22;
    snprintf(b, sizeof b, "Network: %.1f Mbit/s   video stream %.1f Mbit/s", (si.tx_rate + si.rx_rate) * 8 / 1e6, st.mbit.load());
    draw_text(s, font_ui, b, x, y, th.text);
    y += 30;
    draw_text(s, font_bold, "Frame", x, y, th.accent);
    y += 22;
    // Stage times in a right-aligned column (the font is proportional).
    const std::pair<const char *, float> stages[] = {{"wallpaper + flattened windows (small core + TPU)", st.bg_ms.load()},
                                                     {"RGN overlay planes (VPSS)", st.vpss_ms.load()},
                                                     {"H.265 encoding (VENC)", st.venc_ms.load()}};
    for (auto &sg : stages) {
      draw_text(s, font_ui, sg.first, x, y, th.text);
      snprintf(b, sizeof b, "%.2f ms", sg.second);
      draw_text(s, font_ui, b, x + 470 - text_width(font_ui, b), y, th.text);
      y += 20;
    }
    const int nt = st.transitions.load();
    snprintf(b, sizeof b, "windows: %d RGN planes, %d flattened by the TPU; %d transition%s (last %.0f ms)", st.planes.load(),
             st.flat.load(), nt, nt == 1 ? "" : "s", st.last_transition_ms.load());
    draw_text(s, font_ui, b, x, y, th.text);
  }
};

// ---------------------------------------------------------------------------------------- about
struct AboutApp : App {
  void draw(Surface &s, int ox, int oy, int, int, bool) override {
    int x = ox + 20, y = oy + 16;
    draw_text(s, font_big, "SG2002", x, y - 6, th.text);
    draw_text(s, font_ui, "a desktop prototype composed by the hardware", x + 190, y + 14, th.dim);
    y += 64;
    const char *lines[] = {
        "Who draws what:",
        "  •  wallpaper: the small C906L core computes each frame and runs the TPU",
        "  •  windows on top: RGN hardware overlay planes, blended by VPSS",
        "  •  covered windows: flattened and pasted in by the same TPU kernel",
        "  •  video: the H.265 hardware encoder (VENC); the browser decodes it",
        "  •  apps and window manager: Linux on the main C906 core",
        "",
        "The badge in a title bar: RGN is a hardware overlay plane of its own,",
        "TPU is a window pasted into the frame with the wallpaper.",
        "Drag one window over another to see the switch.",
    };
    for (const char *l : lines) {
      draw_text(s, font_ui, l, x, y, l == lines[0] ? th.accent : th.text);
      y += 22;
    }
  }
};

// ---------------------------------------------------------------------------------------- settings
struct SettingsApp : App {
  struct Row {
    const char *label;
    std::function<std::string()> value;
    std::function<void()> act;
  };
  std::vector<Row> rows;
  SettingsApp() {
    rows.push_back({"Wallpaper animation", [] { return std::string(cfg.animate ? "on" : "off"); }, [] { cfg.animate = !cfg.animate; }});
    rows.push_back({"Speed", [] { return std::string(cfg.speed == 0 ? "slow" : cfg.speed == 1 ? "normal" : "fast"); },
                    [] { cfg.speed = (cfg.speed + 1) % 3; }});
    rows.push_back({"Wallpaper", [] { return std::string(cfg.theme ? "plasma" : "aurora"); }, [] { cfg.theme ^= 1; }});
    rows.push_back({"RGN / TPU badges", [] { return std::string(show_badges ? "shown" : "hidden"); }, [] {
                      show_badges = !show_badges;
                      for (auto &w : wins) w->dirty = true;
                    }});
  }
  void draw(Surface &s, int ox, int oy, int cw, int, bool) override {
    int y = oy + 16;
    for (auto &r : rows) {
      fill_rrect(s, ox + 16, y, cw - 32, 44, 8, rgb(0x262b35));
      draw_text(s, font_ui, r.label, ox + 32, y + 13, th.text);
      std::string v = r.value();
      int tw = text_width(font_bold, v);
      fill_rrect(s, ox + cw - 48 - tw, y + 8, tw + 24, 28, 14, argb(255, 0x2f, 0x4f, 0x72));
      draw_text(s, font_bold, v, ox + cw - 36 - tw, y + 14, th.text);
      y += 54;
    }
    draw_text(s, font_ui, "Wallpaper settings apply from the next frame.", ox + 18, y + 6, th.dim);
  }
  void click(int x, int y) override {
    (void)x;
    if (y < 16) return;
    int i = (y - 16) / 54;
    if (i < (int)rows.size() && (y - 16) % 54 < 44) rows[i].act();
  }
};

// ---------------------------------------------------------------------------------------- launcher menu
static void open_app(const std::string &kind);
struct MenuApp : App {
  std::vector<std::pair<std::string, std::string>> items = {
      {"Terminal", "term"}, {"Monitor", "monitor"}, {"About", "about"}, {"Settings", "settings"}};
  std::string chosen;
  int hover = -1;
  void draw(Surface &s, int ox, int oy, int cw, int, bool) override {
    draw_text(s, font_bold, "Apps", ox + 18, oy + 12, th.dim);
    int y = oy + 40;
    for (size_t i = 0; i < items.size(); i++) {
      fill_rrect(s, ox + 8, y, cw - 16, 36, 8, (int)i == hover ? rgb(0x2f4f72) : rgb(0x262b35));
      draw_text(s, font_ui, items[i].first, ox + 24, y + 10, th.text);
      y += 42;
    }
  }
  void click(int, int y) override {
    if (y < 40 || (y - 40) % 42 >= 36) return;
    int i = (y - 40) / 42;
    if (i < (int)items.size()) chosen = items[i].second;
  }
};

static Window *add_window(const std::string &title, int w, int h, std::unique_ptr<App> app, bool popup = false) {
  auto win = std::make_unique<Window>();
  win->id = next_id++;
  win->title = title;
  win->w = w & ~1, win->h = h & ~1;
  int n = (int)wins.size();
  win->x = 80 + (n % 6) * 60, win->y = 70 + (n % 6) * 50;
  win->popup = popup;
  win->app = std::move(app);
  win->buf.assign((size_t)(win->w + 2 * SH) * (win->h + 2 * SH), 0);
  win->surf = {win->buf.data(), win->w + 2 * SH, win->h + 2 * SH, win->w + 2 * SH};
  clamp_window(*win);
  wins.push_back(std::move(win));
  return wins.back().get();
}

static void open_app(const std::string &kind) {
  if (kind == "term") add_window("Terminal", 740, TITLE + 24 * 18 + 16, std::make_unique<TermApp>());
  else if (kind == "monitor") add_window("Monitor", 600, 520, std::make_unique<MonitorApp>());
  else if (kind == "about") add_window("About", 640, 360, std::make_unique<AboutApp>());
  else if (kind == "settings") add_window("Settings", 460, 320, std::make_unique<SettingsApp>());
}

// ======================================================================================= taskbar
struct Taskbar {
  std::vector<uint32_t> buf;
  Surface s;
  Plane pl{H_TASKBAR};
  std::vector<std::pair<Rect, int>> buttons;  // window id per button
  Rect start{8, 6, 96, 36};
  bool menu_open = false;
  int last_sec = -1;
  Taskbar() {
    buf.assign((size_t)W * TB_H, 0);
    s = {buf.data(), W, TB_H, W};
  }
  void draw() {
    clear(s, argb(225, 0x12, 0x14, 0x19));
    hline(s, 0, 0, W, argb(255, 0x2a, 0x2f, 0x3a));
    fill_rrect(s, start.x, start.y, start.w, start.h, 8, menu_open ? rgb(0x2f4f72) : rgb(0x262b35));
    draw_text(s, font_bold, "Start", start.x + 28, start.y + 10, th.text);
    fill_rrect(s, start.x + 10, start.y + 12, 12, 12, 3, th.accent);
    buttons.clear();
    int x = start.x + start.w + 12;
    Window *top = top_window();
    std::vector<Window *> order;  // opening order, not z-order: buttons stay where they are
    for (auto &w : wins)
      if (!w->popup) order.push_back(w.get());
    std::sort(order.begin(), order.end(), [](Window *a, Window *b) { return a->id < b->id; });
    for (Window *w : order) {
      if (x + 190 > W - 360) break;
      Rect r{x, 6, 190, 36};
      buttons.push_back({r, w->id});
      fill_rrect(s, r.x, r.y, r.w, r.h, 8, w == top ? rgb(0x34415a) : w->minimized ? rgb(0x1b1e25) : rgb(0x262b35));
      std::string t = w->title;
      draw_text(s, font_ui, t, r.x + 12, r.y + 10, w->minimized ? th.dim : th.text);
      if (w == top) fill_rect(s, r.x + 12, r.y + r.h - 3, r.w - 24, 2, th.accent);
      x += 198;
    }
    time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    char b[64];
    strftime(b, sizeof b, "%H:%M:%S", &tmv);
    int tw = text_width(font_bold, b);
    draw_text(s, font_bold, b, W - 16 - tw, 16, th.text);
    char c[64];
    snprintf(c, sizeof c, "%.0f fps · %d of 8 RGN planes", st.fps.load(), st.planes.load() + 1);
    int t2 = text_width(font_ui, c);
    draw_text(s, font_ui, c, W - 32 - tw - t2, 16, th.dim);
    last_sec = (int)now;
  }
};
static Taskbar *tb;

// ======================================================================================= input events
struct Ev {
  char type;
  int x = 0, y = 0, b = 0, mods = 0;
  std::string code, key, text;
};
static std::mutex evm;
static std::deque<Ev> events;

static std::string url_decode(const std::string &s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) {
      o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
      i += 2;
    } else o += s[i];
  }
  return o;
}
static void parse_input(const std::string &body) {
  size_t i = 0;
  std::lock_guard<std::mutex> l(evm);
  while (i < body.size()) {
    size_t e = body.find('\n', i);
    if (e == std::string::npos) e = body.size();
    std::string ln = body.substr(i, e - i);
    i = e + 1;
    if (ln.size() < 2) continue;
    Ev ev;
    ev.type = ln[0];
    char c[64] = "", k[512] = "", t[512] = "";
    if (ev.type == 'm' || ev.type == 'd' || ev.type == 'u' || ev.type == 'w') {
      if (sscanf(ln.c_str() + 2, "%d %d %d", &ev.x, &ev.y, &ev.b) < 2) continue;
    } else if (ev.type == 'k') {
      // k MODS CODE KEY [TEXT], each URL-encoded; TEXT is empty for keys that type nothing
      if (sscanf(ln.c_str() + 2, "%d %63s %511s %511s", &ev.mods, c, k, t) < 3) continue;
      ev.code = url_decode(c), ev.key = url_decode(k), ev.text = url_decode(t);
    } else if (ev.type == 'p') {
      ev.text = url_decode(ln.substr(2));
    } else continue;
    if (ev.type == 'm' && !events.empty() && events.back().type == 'm') events.back() = ev;  // coalesce moves
    else events.push_back(ev);
  }
}

// ======================================================================================= HTTP
static std::mutex qm;
static std::condition_variable qcv;
static std::deque<std::vector<uint8_t>> queue;
static int viewer = -1;
static int sending_fd = -1, deferred_close = -1;  // the sender's fd is closed by the sender only
static std::atomic<int> connections{0};
static std::atomic<bool> want_idr{false};

static void send_all(int fd, const void *p, size_t n) {
  const char *c = (const char *)p;
  while (n) {
    ssize_t k = send(fd, c, n, MSG_NOSIGNAL);
    if (k <= 0) throw 1;
    c += k, n -= k;
  }
}
static void sender() {
  while (!stop_flag) {
    std::vector<uint8_t> msg;
    int fd;
    {
      std::unique_lock<std::mutex> l(qm);
      qcv.wait_for(l, std::chrono::milliseconds(200), [] { return !queue.empty() || stop_flag; });
      if (queue.empty()) continue;
      msg = std::move(queue.front());
      queue.pop_front();
      fd = viewer;
      sending_fd = fd;
    }
    if (fd < 0) continue;
    uint32_t len = (uint32_t)msg.size();
    bool failed = false;
    try {
      send_all(fd, &len, 4);
      send_all(fd, msg.data(), msg.size());
    } catch (int) {
      failed = true;
    }
    std::lock_guard<std::mutex> l(qm);
    sending_fd = -1;
    if (deferred_close == fd) {  // replaced by a new viewer while we wrote
      close(fd);
      deferred_close = -1;
    } else if (failed && viewer == fd) {
      close(fd);
      viewer = -1;
      fprintf(stderr, "viewer gone\n");
    }
  }
}
static void connection(int fd) {
  int one = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  timeval tv{30, 0};
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  std::string in;
  char buf[4096];
  for (;;) {
    size_t he;
    while ((he = in.find("\r\n\r\n")) == std::string::npos) {
      if (in.size() > 65536) {
        close(fd);
        return;
      }
      ssize_t k = recv(fd, buf, sizeof buf, 0);
      if (k <= 0) {
        close(fd);
        return;
      }
      in.append(buf, k);
    }
    std::string head = in.substr(0, he);
    in.erase(0, he + 4);
    size_t cl = 0, p = head.find("Content-Length:");
    if (p == std::string::npos) p = head.find("content-length:");
    if (p != std::string::npos) cl = strtoul(head.c_str() + p + 15, nullptr, 10);
    if (cl > 65536) {
      close(fd);
      return;
    }
    while (in.size() < cl) {
      ssize_t k = recv(fd, buf, sizeof buf, 0);
      if (k <= 0) {
        close(fd);
        return;
      }
      in.append(buf, k);
    }
    std::string body = in.substr(0, cl);
    in.erase(0, cl);
    if (head.compare(0, 12, "POST /input ") == 0) {
      parse_input(body);
      static const char ok[] = "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nCache-Control: no-store\r\n\r\n";
      if (send(fd, ok, sizeof ok - 1, MSG_NOSIGNAL) <= 0) {
        close(fd);
        return;
      }
      continue;
    }
    if (head.compare(0, 12, "GET /stream ") == 0) {
      static const char ok[] = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
      send(fd, ok, sizeof ok - 1, MSG_NOSIGNAL);
      timeval tw{2, 0};
      setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tw, sizeof tw);
      std::lock_guard<std::mutex> l(qm);
      if (viewer >= 0) {
        if (viewer == sending_fd) {
          shutdown(viewer, SHUT_RDWR);
          if (deferred_close >= 0) close(deferred_close);
          deferred_close = viewer;
        } else close(viewer);
      }
      viewer = fd;
      queue.clear();
      want_idr = true;
      fprintf(stderr, "viewer connected\n");
      return;  // the sender owns the socket now
    }
    std::string page(CLIENT_HTML);
    std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nContent-Length: " +
                       std::to_string(page.size()) + "\r\nConnection: close\r\n\r\n" + page;
    send(fd, resp.data(), resp.size(), MSG_NOSIGNAL);
    close(fd);
    return;
  }
}
static void server(int port) {
  int ls = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  if (bind(ls, (sockaddr *)&a, sizeof a) || listen(ls, 8)) {
    perror("listen");
    stop_flag = true;
    return;
  }
  while (!stop_flag) {
    int fd = accept(ls, nullptr, nullptr);
    if (fd < 0) continue;
    if (connections.load() >= 16) {
      close(fd);
      continue;
    }
    connections++;
    std::thread([fd] {
      connection(fd);
      connections--;
    }).detach();
  }
}

// ======================================================================================= picture
static float wave1(float x, float y) {
  return 0.5f + 0.25f * sinf(2 * (float)M_PI * (x / 320 + y / 430)) + 0.25f * sinf(2 * (float)M_PI * (y / 350 + 0.35f * sinf(2 * (float)M_PI * x / 640)));
}
static float wave2(float x, float y) {
  float sx = (W / (float)M_PI) * sinf((float)M_PI * (x - W / 2) / W), dy = y - ROWS_Y / 2.0f;
  return 0.5f + 0.5f * sinf(2 * (float)M_PI * sqrtf(sx * sx + dy * dy) / 210);
}
static uint8_t qz(float v, int top) { return (uint8_t)std::min(top, std::max(0, (int)lrintf(v * top))); }

static void yuv(float r, float g, float b, uint8_t &y, uint8_t &u, uint8_t &v) {  // full-range BT.601
  auto c = [](float t) { return (uint8_t)std::min(255.0f, std::max(0.0f, t + 0.5f)); };
  y = c(0.299f * r + 0.587f * g + 0.114f * b);
  u = c(128 - 0.168736f * r - 0.331264f * g + 0.5f * b);
  v = c(128 + 0.5f * r - 0.418688f * g - 0.081312f * b);
}
static void hsv(float h, float s, float v, float &r, float &g, float &b) {
  h = fmodf(h, 1.0f) * 6;
  int i = (int)h;
  float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  switch (i % 6) {
    case 0: r = v, g = t, b = p; break;
    case 1: r = q, g = v, b = p; break;
    case 2: r = p, g = v, b = t; break;
    case 3: r = p, g = q, b = v; break;
    case 4: r = t, g = p, b = v; break;
    default: r = v, g = p, b = q; break;
  }
}
// 256 luma bytes, then chroma: V for indices 0..127, U for 128..255 (NV21: V first), both of sum 2u.
static void palette(uint8_t *out, int phase, int theme) {
  uint8_t Y[256], U[256], V[256];
  for (int s = 0; s < 256; s++) {
    float t = s / 256.0f, ph = phase / 256.0f, r, g, b;
    if (theme == 0) {  // aurora: deep blue night with teal and violet bands
      float band = 0.5f + 0.5f * sinf(2 * (float)M_PI * (3 * t + ph));
      hsv(0.55f + 0.18f * sinf(2 * (float)M_PI * (t + ph)), 0.75f, 0.10f + 0.42f * band * band, r, g, b);
    } else {  // plasma
      hsv(t + ph, 0.85f, 0.62f + 0.38f * sinf(2 * (float)M_PI * (2 * t + 3 * ph)), r, g, b);
    }
    yuv(r * 255, g * 255, b * 255, Y[s], U[s], V[s]);
  }
  memcpy(out, Y, 256);
  for (int k = 0; k < 128; k++) out[256 + k] = V[std::min(255, 2 * k)], out[384 + k] = U[std::min(255, 2 * k)];
}

static tg_ctx *tgc;
static tg_buf *need_buf(size_t n) {
  tg_buf *b = tg_alloc(tgc, n);
  if (!b) {
    fprintf(stderr, "tg_alloc(%zu): %s\n", n, tg_error());
    exit(1);
  }
  return b;
}

// Flattened windows into the back desk set, inside rect r (even), then flip. Windows: bottom to top.
static void flatten(const std::vector<Window *> &flat, Rect r, bool full) {
  double t0 = now_ms();
  // The back set may still be read by a render issued before the last flip: wait for one with the current set.
  wait_desk_used();
  static Rect pend[2];
  const int back = 1 - desk_cur.load();
  if (full) r = {0, 0, W, H};
  r.x &= ~1, r.y &= ~1, r.w = (r.w + 1) & ~1, r.h = (r.h + 1) & ~1;
  pend[0] = unite(pend[0], r), pend[1] = unite(pend[1], r);
  Rect u = pend[back];
  pend[back] = {};
  u.x = std::max(0, u.x), u.y = std::max(0, u.y);
  u.w = std::min(W, u.x + u.w) - u.x, u.h = std::min(H, u.y + u.h) - u.y;
  DeskSet &d = desk[back];
  uint8_t *nmy = (uint8_t *)tg_ptr(d.nm_y), *dy = (uint8_t *)tg_ptr(d.d_y), *nmu = (uint8_t *)tg_ptr(d.nm_uv), *du = (uint8_t *)tg_ptr(d.d_uv);
  for (int y = u.y; y < u.y + u.h; y++) {
    memset(nmy + (size_t)y * W + u.x, 0xff, u.w);
    memset(dy + (size_t)y * W + u.x, 0, u.w);
    if (!(y & 1)) {
      memset(nmu + (size_t)(y / 2) * W + u.x, 0xff, u.w);
      memset(du + (size_t)(y / 2) * W + u.x, 0, u.w);
    }
  }
  for (Window *w : flat) {
    Rect b = w->body();
    int x0 = std::max(b.x, u.x), x1 = std::min(b.x + b.w, u.x + u.w), y0 = std::max(b.y, u.y), y1 = std::min(b.y + b.h, u.y + u.h);
    for (int y = y0; y < y1; y++) {
      const uint32_t *src = w->surf.row(y - b.y + SH) + SH - b.x;
      uint8_t *ry = dy + (size_t)y * W, *rm = nmy + (size_t)y * W;
      uint8_t *cu = du + (size_t)(y / 2) * W, *cm = nmu + (size_t)(y / 2) * W;
      for (int x = x0; x < x1; x++) {
        uint32_t p = src[x];
        if ((p >> 24) < 128) continue;
        const int rr = (p >> 16) & 255, gg = (p >> 8) & 255, bb = p & 255;  // full-range BT.601, 8-bit fixed point
        ry[x] = (uint8_t)((77 * rr + 150 * gg + 29 * bb + 128) >> 8), rm[x] = 0;
        if (!(y & 1) && !(x & 1)) {
          cu[x] = (uint8_t)std::min(255, std::max(0, ((128 * rr - 107 * gg - 21 * bb + 128) >> 8) + 128));
          cu[x + 1] = (uint8_t)std::min(255, std::max(0, ((-43 * rr - 85 * gg + 128 * bb + 128) >> 8) + 128));
          cm[x] = cm[x + 1] = 0;
        }
      }
    }
  }
  tg_flush(d.nm_y), tg_flush(d.d_y), tg_flush(d.nm_uv), tg_flush(d.d_uv);
  desk_cur = back;
  flip_epoch++;
  st.last_flatten_ms = (float)(now_ms() - t0);
}

// ======================================================================================= compositor (UI side)
static std::vector<Window *> visible_bottom_up() {
  std::vector<Window *> v;
  for (auto &w : wins)
    if (!w->minimized) v.push_back(w.get());
  return v;
}
// A window gets a plane when it overlaps no window above it and planes are left (one goes to the taskbar).
static void assign(std::vector<Window *> &vis, std::vector<char> &want) {
  want.assign(vis.size(), 0);
  int budget = MAX_PLANES - 1;
  for (int i = (int)vis.size() - 1; i >= 0; i--) {
    bool covered = false;
    for (int j = i + 1; j < (int)vis.size() && !covered; j++) covered = vis[i]->region().hits(vis[j]->region());
    if (!covered && budget > 0 && vis[i]->no_plane_until <= now_ms()) want[i] = 1, budget--;
  }
}
static int free_handle() {
  for (int h = (int)H_FIRST; h < (int)H_FIRST + MAX_PLANES - 1; h++) {
    bool used = false;
    for (auto &w : wins) used |= w->pl.on && (int)w->pl.h == h;
    if (!used) return h;
  }
  return -1;
}
// Moves kept planes; one move can collide with another plane's old place, so retry while moves succeed.
static void move_planes(const std::vector<Window *> &vis) {
  for (int pass = 0; pass < 8; pass++) {
    int failed = 0, moved = 0;
    for (Window *w : vis)
      if (w->pl.on && (w->pl.x != w->x - SH || w->pl.y != w->y - SH)) (w->pl.move(w->x - SH, w->y - SH) ? moved : failed)++;
    if (!failed) return;
    if (!moved) break;
  }
  for (Window *w : vis)
    if (w->pl.on && (w->pl.x != w->x - SH || w->pl.y != w->y - SH)) {
      fprintf(stderr, "plane %u cannot move: dropped\n", w->pl.h);
      w->pl.detach(), w->plane = false, w->dirty = true, w->no_plane_until = now_ms() + 1000;
    }
}
static std::string last_flat_sig;
static void count_planes(const std::vector<Window *> &vis) {
  int np = 0, nf = 0;
  for (Window *w : vis) (w->plane ? np : nf)++;
  st.planes = np, st.flat = nf;
}
static std::string flat_signature(const std::vector<Window *> &f) {
  std::string s;
  char b[64];
  for (Window *w : f) s.append(b, snprintf(b, sizeof b, "%d:%d,%d,%d,%d;", w->id, w->x, w->y, w->w, w->h));
  return s;
}
// Brings planes and the desk layer to what assign() says; layout changes go through here.
static void relayout(bool content_only_rect = false, Rect content = {}) {
  std::vector<Window *> vis = visible_bottom_up();
  std::vector<char> want;
  assign(vis, want);
  bool same = true;
  for (size_t i = 0; i < vis.size(); i++) same &= (bool)want[i] == vis[i]->plane;
  for (auto &w : wins)
    if (w->minimized && w->pl.on) same = false;
  auto flat_list = [&](bool with_changing) {
    std::vector<Window *> f;
    for (size_t i = 0; i < vis.size(); i++)
      if (!want[i] || (with_changing && !vis[i]->plane)) f.push_back(vis[i]);
    return f;
  };
  if (same) {
    move_planes(vis);
    std::vector<Window *> f = flat_list(false);
    std::string sig = flat_signature(f);
    if (sig != last_flat_sig) flatten(f, {}, true);  // a flattened window closed, minimised or moved
    else if (content_only_rect) flatten(f, content, false);
    last_flat_sig = sig;
    count_planes(vis);
    return;
  }
  double t0 = now_ms();
  st.transitions++;
  // A: everything that is not staying a plane goes into the desk layer (new planes too, until attached).
  std::vector<Window *> a;
  for (size_t i = 0; i < vis.size(); i++)
    if (!(want[i] && vis[i]->plane)) {
      if (vis[i]->plane != (bool)want[i]) vis[i]->dirty = true;
      a.push_back(vis[i]);
    }
  for (Window *w : a)
    if (w->dirty) {
      w->plane = false;  // drawn as flattened (no shadow) for the desk
      draw_window(*w);
    }
  flatten(a, {}, true);
  wait_desk_used();
  // B: planes leave, stay (and move), arrive.
  for (auto &w : wins) {
    bool keep = false;
    for (size_t i = 0; i < vis.size(); i++)
      if (vis[i] == w.get() && want[i]) keep = true;
    if (w->pl.on && !keep) w->pl.detach(), w->plane = false, w->dirty = true;
  }
  move_planes(vis);
  for (size_t i = 0; i < vis.size(); i++) {
    Window *w = vis[i];
    if (!want[i] || w->pl.on) continue;
    int h = free_handle();
    if (h < 0) {
      w->no_plane_until = now_ms() + 3000;
      continue;
    }
    w->pl.h = (RGN_HANDLE)h;
    w->plane = true;
    draw_window(*w);
    if (!w->pl.attach(w->x - SH, w->y - SH, w->surf.w, w->surf.h)) {
      w->plane = false;
      w->dirty = true;
      w->no_plane_until = now_ms() + 3000;
      continue;
    }
    w->pl.push(w->surf);
  }
  // C: the desk layer holds only the flattened windows.
  std::vector<Window *> c;
  for (Window *w : vis)
    if (!w->plane) {
      if (w->dirty) draw_window(*w);
      c.push_back(w);
    }
  flatten(c, {}, true);
  last_flat_sig = flat_signature(c);
  count_planes(vis);
  st.last_transition_ms = (float)(now_ms() - t0);
}

// ======================================================================================= UI thread
struct Drag {
  Window *w = nullptr;
  int dx = 0, dy = 0;
} drag;

static void raise(Window *w) {
  auto it = std::find_if(wins.begin(), wins.end(), [&](auto &p) { return p.get() == w; });
  if (it == wins.end() || it + 1 == wins.end()) return;
  auto p = std::move(*it);
  wins.erase(it);
  wins.push_back(std::move(p));
  for (auto &x : wins) x->dirty = true;  // focus look changes
}
static void close_window(Window *w) {
  if (drag.w == w) drag.w = nullptr;
  w->pl.detach();
  wins.erase(std::find_if(wins.begin(), wins.end(), [&](auto &p) { return p.get() == w; }));
}
static void toggle_menu() {
  for (auto &w : wins)
    if (w->popup) {
      close_window(w.get());
      tb->menu_open = false;
      return;
    }
  Window *m = add_window("", 260, 40 + 4 * 42 + 8, std::make_unique<MenuApp>(), true);
  m->x = 8 + SH, m->y = H - TB_H - SH - m->h - 6;
  clamp_window(*m);
  tb->menu_open = true;
}

static bool handle(const Ev &e, bool &layout) {
  Window *top = top_window();
  if ((e.type == 'd' || e.type == 'u') && e.b != 0) return true;  // left button only
  if (e.type == 'd') {
    if (e.y >= H - TB_H) {  // taskbar
      int lx = e.x, ly = e.y - (H - TB_H);
      if (tb->start.contains(lx, ly)) {
        toggle_menu();
        layout = true;
        return true;
      }
      for (auto &b : tb->buttons)
        if (b.first.contains(lx, ly))
          for (auto &w : wins)
            if (w->id == b.second) {
              if (w->minimized) w->minimized = false, raise(w.get());
              else if (w.get() == top) {
                w->minimized = true;
                if (drag.w == w.get()) drag.w = nullptr;
              }
              else raise(w.get());
              layout = true;
              return true;
            }
      return true;
    }
    Window *hit = nullptr;
    for (auto it = wins.rbegin(); it != wins.rend() && !hit; ++it)
      if (!(*it)->minimized && (*it)->body().contains(e.x, e.y)) hit = it->get();
    // A click outside the menu closes it.
    for (auto &w : wins)
      if (w->popup && w.get() != hit) {
        close_window(w.get());
        tb->menu_open = false;
        layout = true;
        break;
      }
    if (!hit) return true;
    if (hit != top_window()) raise(hit), layout = true;
    int lx = e.x - hit->x, ly = e.y - hit->y;
    if (hit->popup) {
      hit->app->click(lx, ly);
      auto *m = dynamic_cast<MenuApp *>(hit->app.get());
      if (m && !m->chosen.empty()) {
        std::string k = m->chosen;
        close_window(hit);
        tb->menu_open = false;
        open_app(k);
        layout = true;
      }
      return true;
    }
    if (ly < TITLE) {
      if (lx > hit->w - 34 && lx < hit->w - 14) {
        close_window(hit);
        layout = true;
      } else if (lx > hit->w - 58 && lx < hit->w - 38) {
        hit->minimized = true;
        if (drag.w == hit) drag.w = nullptr;
        layout = true;
      } else drag = {hit, e.x - hit->x, e.y - hit->y};
      return true;
    }
    hit->app->click(lx, ly - TITLE);
    hit->dirty = true;
    return true;
  }
  if (e.type == 'm' && drag.w) {
    int nx = e.x - drag.dx, ny = e.y - drag.dy;
    drag.w->x = nx, drag.w->y = ny;
    clamp_window(*drag.w);
    layout = true;
    return true;
  }
  if (e.type == 'u') {
    if (drag.w) {  // the release point is the last word on where the window goes
      drag.w->x = e.x - drag.dx, drag.w->y = e.y - drag.dy;
      clamp_window(*drag.w);
      layout = true;
    }
    drag.w = nullptr;
    return true;
  }
  if (e.type == 'w' && top && top->body().contains(e.x, e.y)) top->app->wheel(e.x - top->x, e.y - top->y, e.b);
  if (e.type == 'k' && top) top->app->key(e.mods, e.code, e.key, e.text);
  if (e.type == 'p' && top) top->app->paste(e.text);
  return true;
}

static void ui_loop() {
  tb = new Taskbar();
  tb->draw();
  if (!tb->pl.attach(0, H - TB_H, W, TB_H)) fprintf(stderr, "taskbar plane failed\n");
  tb->pl.push(tb->s);
  open_app("term");
  wins.back()->x = 60, wins.back()->y = 60;
  open_app("monitor");
  wins.back()->x = 860, wins.back()->y = 60;
  open_app("about");
  wins.back()->x = 860 + 0, wins.back()->y = 610;
  for (auto &w : wins) clamp_window(*w);
  relayout();
  double last_tb = 0, last_flat = 0;
  Rect pending_flat;
  while (!stop_flag) {
    double t0 = now_ms();
    std::deque<Ev> evs;
    {
      std::lock_guard<std::mutex> l(evm);
      evs.swap(events);
    }
    bool layout = false;
    Window *top0 = top_window();
    for (auto &e : evs) handle(e, layout);
    // App ticks; dead apps close.
    Rect flat_dirty;
    for (size_t i = 0; i < wins.size(); i++) {
      Window *w = wins[i].get();
      if (w->app->tick(t0)) w->dirty = true;
      if (!w->app->alive()) {
        close_window(w);
        layout = true;
        i--;
      }
    }
    Window *top1 = top_window();
    if (top1 != top0) {  // focus look; top0 may be gone
      for (auto &w : wins)
        if (w.get() == top0) w->dirty = true;
      if (top1) top1->dirty = true;
    }
    if (layout) {
      relayout();
      tb->draw();
      tb->pl.push(tb->s);
    }
    for (auto &w : wins) {
      if (!w->dirty || w->minimized) continue;
      draw_window(*w);
      if (w->plane) w->pl.push(w->surf);
      else flat_dirty = unite(flat_dirty, w->body());
    }
    // Flattened windows' content reaches the desk layer at most 10 times a second.
    pending_flat = unite(pending_flat, flat_dirty);
    if (!pending_flat.empty() && t0 - last_flat > 100) {
      relayout(true, pending_flat);
      pending_flat = {};
      last_flat = t0;
    }
    if ((int)time(nullptr) != tb->last_sec || t0 - last_tb > 1000) {
      tb->draw();
      tb->pl.push(tb->s);
      last_tb = t0;
    }
    while (waitpid(-1, nullptr, WNOHANG) > 0) {  // shells of closed terminals
    }
    st.ui_ms = (float)(now_ms() - t0);
    double left = 16 - (now_ms() - t0);
    if (left > 0) usleep((useconds_t)(left * 1e3));
  }
  for (auto &w : wins) w->pl.detach();
  tb->pl.detach();
}

// ======================================================================================= teardown
static bool core_started, sys_up, vpss_up, venc_up, venc_recv;
static void teardown() {
  detach_all_regions();
  if (core_started) {
    // A render still running (two kernels, each given up by the core after ~2 s) must end before the reset.
    if (!sc_wait(0)) sc_wait(4500);
    sc_command(SC_CMD_PARK);
    sc_wait(200);
    hold_reset();  // also restores the TPU clocks
    core_started = false;
  }
  if (venc_pending) {  // DestroyChn would wait forever on the encoder mutex the uncollected frame holds
    VENC_PACK_S packs[16];
    VENC_STREAM_S vs{};
    vs.pstPack = packs;
    if (!CVI_VENC_GetStream(VCH, &vs, 2000)) CVI_VENC_ReleaseStream(VCH, &vs), venc_pending = false;
    else fprintf(stderr, "VENC: a sent frame was never collected; DestroyChn skipped\n");
  }
  if (venc_recv) CVI_VENC_StopRecvFrame(VCH);
  if (venc_pending) venc_up = false;  // better a leaked channel (freed at process exit) than a stuck process
  if (venc_up) CVI_VENC_DestroyChn(VCH);
  if (vpss_up) {
    CVI_VPSS_StopGrp(GRP);
    CVI_VPSS_DisableChn(GRP, CHN);
    CVI_VPSS_DestroyGrp(GRP);
  }
  if (sys_up) {
    CVI_SYS_Exit();
    CVI_VB_Exit();
  }
  venc_recv = venc_up = vpss_up = sys_up = false;
}
static int fail(const char *what, int rc = 0) {
  fprintf(stderr, "%s failed %#x\n", what, rc);
  teardown();
  return 1;
}

// ======================================================================================= main
int main(int argc, char **argv) {
  const int fps = argc > 1 ? atoi(argv[1]) : 30;
  const int kbps = argc > 2 ? atoi(argv[2]) : 8000;
  const int port = argc > 3 ? atoi(argv[3]) : 8088;
  if (fps < 1 || fps > 60 || kbps < 500 || kbps > 40000 || port < 1 || port > 65535) {
    fprintf(stderr, "usage: sgdesk [fps 1..60] [kbit/s 500..40000] [port]\n");
    return 1;
  }
  frame_period_ms = 1000.0 / fps;
  // The OOM killer's SIGKILL would skip the region detach and panic the kernel: never pick this process.
  if (FILE *f = fopen("/proc/self/oom_score_adj", "w")) fputs("-1000", f), fclose(f);
  struct stat stt;
  if (stat("/sys/module/nanokvm_c906l", &stt) == 0) {
    fprintf(stderr, "nanokvm_c906l is loaded: it owns the small core\n");
    return 1;
  }
  if (stat("/sys/module/cv181x_rgn", &stt) != 0) {
    fprintf(stderr, "cv181x_rgn is not loaded\n");
    return 1;
  }
  int memfd = open("/dev/mem", O_RDWR | O_SYNC);
  if (memfd < 0) {
    perror("/dev/mem");
    return 1;
  }
  clk_page = map_page(memfd, 0x03002000);
  rst_page = map_page(memfd, 0x03003000);
  sec_page = map_page(memfd, 0x020b0000);
  sigset_t stop_set;
  sigemptyset(&stop_set);
  sigaddset(&stop_set, SIGINT);
  sigaddset(&stop_set, SIGTERM);
  sigaddset(&stop_set, SIGHUP);
  pthread_sigmask(SIG_BLOCK, &stop_set, nullptr);  // inherited by every thread started below
  std::thread(signal_thread, stop_set).detach();
  for (int s : {SIGSEGV, SIGBUS, SIGABRT, SIGFPE, SIGILL}) signal(s, on_fatal);
  signal(SIGPIPE, SIG_IGN);
  signal(SIGCHLD, SIG_DFL);

  tgc = tg_open();
  if (!tgc) {
    fprintf(stderr, "tg_open: %s\n", tg_error());
    return 1;
  }
  double t0 = now_ms();
  // Wallpaper fields: luma 0..127 each, chroma 0..63 each; G2 carries the V/U half-table bit (+128 on U bytes).
  tg_buf *fy[2], *fuv[2], *pals = need_buf(2 * 256 * 512);
  for (int k = 0; k < 2; k++) {
    fy[k] = need_buf((size_t)W * ROWS_Y);
    fuv[k] = need_buf((size_t)W * ROWS_UV);
    auto *p = (uint8_t *)tg_ptr(fy[k]), *pu = (uint8_t *)tg_ptr(fuv[k]);
    for (int y = 0; y < ROWS_Y; y++)
      for (int x = 0; x < W; x++) {
        float v = k ? wave2(x, y) : wave1(x, y);
        p[(size_t)y * W + x] = qz(v, 127);
        if (!(y & 1) && !(x & 1)) {
          uint8_t c = qz(v, 63);
          pu[(size_t)(y / 2) * W + x] = c;
          pu[(size_t)(y / 2) * W + x + 1] = (uint8_t)(c + (k ? 128 : 0));
        }
      }
    tg_flush(fy[k]);
    tg_flush(fuv[k]);
  }
  for (int t = 0; t < 2; t++)
    for (int p = 0; p < 256; p++) palette((uint8_t *)tg_ptr(pals) + (t * 256 + p) * 512, p, t);
  tg_flush(pals);
  for (auto &d : desk) {
    d.nm_y = need_buf((size_t)W * H), d.d_y = need_buf((size_t)W * H);
    d.nm_uv = need_buf((size_t)W * H / 2), d.d_uv = need_buf((size_t)W * H / 2);
    memset(tg_ptr(d.nm_y), 0xff, tg_size(d.nm_y));
    memset(tg_ptr(d.d_y), 0, tg_size(d.d_y));
    memset(tg_ptr(d.nm_uv), 0xff, tg_size(d.nm_uv));
    memset(tg_ptr(d.d_uv), 0, tg_size(d.d_uv));
    tg_flush(d.nm_y), tg_flush(d.d_y), tg_flush(d.nm_uv), tg_flush(d.d_uv);
  }
  // Kernels: lut(T, A + B) & NM | D, for luma and for chroma. Arguments: A B T NM D OUT.
  auto kernel = [](size_t n) {
    tg_fuse *f = tg_fuse_new(tgc, TG_U8);
    int a = tg_fuse_input(f), b = tg_fuse_input(f), t = tg_fuse_table(f), nm = tg_fuse_input(f), d = tg_fuse_input(f);
    int v = tg_fuse_lut(f, tg_fuse_binary(f, TG_ADD, a, b), t);
    tg_fuse_output(f, tg_fuse_binary(f, TG_OR, tg_fuse_binary(f, TG_AND, v, nm), d));
    tg_kernel *k = tg_fuse_build(f, n);
    tg_fuse_free(f);
    return k;
  };
  tg_kernel *ky = kernel((size_t)W * H), *kuv = kernel((size_t)W * H / 2);
  if (!ky || !kuv) {
    fprintf(stderr, "kernel: %s\n", tg_error());
    return 1;
  }
  printf("setup %.0f ms; kernels %u + %u B\n", now_ms() - t0, tg_kernel_cmdbuf_bytes(ky), tg_kernel_cmdbuf_bytes(kuv));

  // The small core.
  prog = need_buf(SC_SHARED_OFF + 0x10000);
  memset(tg_ptr(prog), 0, tg_size(prog));
  memcpy(tg_ptr(prog), sc_fw, sc_fw_len);
  sh = (sc_shared *)((uint8_t *)tg_ptr(prog) + SC_SHARED_OFF);
  sh->cmd_seq = seq;
  sc_render &rd = sh->rd;
  rd.mode = 1;
  rd.ky = tg_kernel_paddr(ky);
  rd.kuv = tg_kernel_paddr(kuv);
  for (int k = 0; k < 3; k++) rd.fy[k] = tg_paddr(fy[k % 2]), rd.fuv[k] = tg_paddr(fuv[k % 2]), rd.per[k] = PER[k % 2];
  rd.pals = tg_paddr(pals);
  rd.w = W;
  rd.r = R;
  sh->flags = SC_FLAG_MASK_EOD;
  tg_flush(prog);
  tpu_clocks(true);
  start_core(tg_paddr(prog));
  core_started = true;
  for (double s0 = now_ms();;) {
    tg_invalidate(prog);
    if (sh->magic == SC_MAGIC) break;
    if (now_ms() - s0 > 1000) {
      fprintf(stderr, "small core did not come up (step %llu)\n", (unsigned long long)sh->trace[0]);
      hold_reset();
      core_started = false;
      return 1;
    }
    usleep(100);
  }
  const double mhz = 700.0;

  // Media: VB, VPSS (group 0 on device 1, memory input), VENC H.265, RGN through VPSS channel 0.
  VB_CAL_CONFIG_S cal{};
  COMMON_GetPicBufferConfig(W, H, PIXEL_FORMAT_NV21, DATA_BITWIDTH_8, COMPRESS_MODE_NONE, DEFAULT_ALIGN, &cal);
  VB_CONFIG_S vb{};
  vb.u32MaxPoolCnt = 1;
  vb.astCommPool[0].u32BlkSize = cal.u32VBSize;
  vb.astCommPool[0].u32BlkCnt = NB + 4;
  vb.astCommPool[0].enRemapMode = VB_REMAP_MODE_NONE;
  CVI_SYS_Exit();
  CVI_VB_Exit();
  int rc;
  sys_up = true;
  if ((rc = CVI_VB_SetConfig(&vb)) || (rc = CVI_VB_Init()) || (rc = CVI_SYS_Init())) return fail("SYS/VB init", rc);
  VPSS_MODE_S vm = {};
  vm.enMode = VPSS_MODE_DUAL;
  vm.aenInput[0] = vm.aenInput[1] = VPSS_INPUT_MEM;
  if ((rc = CVI_SYS_SetVPSSModeEx(&vm))) fprintf(stderr, "VPSS mode %#x\n", rc);
  VIDEO_FRAME_INFO_S frames[NB];
  for (int i = 0; i < NB; i++) {
    VB_BLK blk = CVI_VB_GetBlock(VB_INVALID_POOLID, cal.u32VBSize);
    if (blk == VB_INVALID_HANDLE) return fail("VB block");
    uint64_t pa = CVI_VB_Handle2PhysAddr(blk);
    VIDEO_FRAME_INFO_S &f = frames[i];
    memset(&f, 0, sizeof f);
    f.u32PoolId = CVI_VB_Handle2PoolId(blk);
    auto &v = f.stVFrame;
    v.enCompressMode = COMPRESS_MODE_NONE;
    v.enPixelFormat = PIXEL_FORMAT_NV21;
    v.enVideoFormat = VIDEO_FORMAT_LINEAR;
    v.enColorGamut = COLOR_GAMUT_BT601;
    v.enDynamicRange = DYNAMIC_RANGE_SDR8;
    v.u32Width = W;
    v.u32Height = H;
    v.u64PhyAddr[0] = pa;
    v.u32Length[0] = cal.u32MainYSize;
    v.u32Stride[0] = cal.u32MainStride;
    v.u64PhyAddr[1] = ALIGN(pa + cal.u32MainYSize, cal.u16AddrAlign);
    v.u32Length[1] = cal.u32MainCSize;
    v.u32Stride[1] = cal.u32CStride;
  }
  VPSS_GRP_ATTR_S ga = {};
  ga.u32MaxW = W;
  ga.u32MaxH = H;
  ga.enPixelFormat = PIXEL_FORMAT_NV21;
  ga.stFrameRate.s32SrcFrameRate = ga.stFrameRate.s32DstFrameRate = -1;
  ga.u8VpssDev = 1;
  VPSS_CHN_ATTR_S ca = {};
  ca.u32Width = W;
  ca.u32Height = H;
  ca.enVideoFormat = VIDEO_FORMAT_LINEAR;
  ca.enPixelFormat = PIXEL_FORMAT_NV21;
  ca.stFrameRate.s32SrcFrameRate = ca.stFrameRate.s32DstFrameRate = -1;
  ca.u32Depth = 1;
  ca.stAspectRatio.enMode = ASPECT_RATIO_NONE;
  if ((rc = CVI_VPSS_CreateGrp(GRP, &ga))) return fail("VPSS group", rc);
  vpss_up = true;
  if ((rc = CVI_VPSS_SetChnAttr(GRP, CHN, &ca)) || (rc = CVI_VPSS_EnableChn(GRP, CHN)) || (rc = CVI_VPSS_StartGrp(GRP)))
    return fail("VPSS setup", rc);
  VENC_CHN_ATTR_S va{};
  va.stVencAttr.enType = PT_H265;
  va.stVencAttr.u32MaxPicWidth = va.stVencAttr.u32PicWidth = W;
  va.stVencAttr.u32MaxPicHeight = va.stVencAttr.u32PicHeight = H;
  va.stVencAttr.u32BufSize = 2 << 20;
  va.stVencAttr.bByFrame = CVI_TRUE;
  va.stVencAttr.bEsBufQueueEn = CVI_TRUE;
  va.stVencAttr.bIsoSendFrmEn = CVI_TRUE;
  va.stGopAttr.enGopMode = VENC_GOPMODE_NORMALP;
  va.stGopAttr.stNormalP.s32IPQpDelta = 2;
  va.stRcAttr.enRcMode = VENC_RC_MODE_H265CBR;
  va.stRcAttr.stH265Cbr.u32Gop = fps * 4;
  va.stRcAttr.stH265Cbr.u32StatTime = 2;
  va.stRcAttr.stH265Cbr.u32SrcFrameRate = fps;
  va.stRcAttr.stH265Cbr.fr32DstFrameRate = fps;
  va.stRcAttr.stH265Cbr.u32BitRate = kbps;
  if ((rc = CVI_VENC_CreateChn(VCH, &va))) return fail("VENC create", rc);
  venc_up = true;
  VENC_H265_VUI_S vui;
  if (!CVI_VENC_GetH265Vui(VCH, &vui)) {
    vui.stVuiVideoSignal.video_signal_type_present_flag = 1;
    vui.stVuiVideoSignal.video_format = 5;
    vui.stVuiVideoSignal.video_full_range_flag = 1;  // VPSS works full range (VIDEO_FORMAT_LINEAR)
    if ((rc = CVI_VENC_SetH265Vui(VCH, &vui))) fprintf(stderr, "VUI %#x\n", rc);
  }
  VENC_RC_PARAM_S rp;
  if (!CVI_VENC_GetRcParam(VCH, &rp)) {
    rp.s32FirstFrameStartQp = 34;
    rp.s32InitialDelay = 100;
    CVI_VENC_SetRcParam(VCH, &rp);
  }
  VENC_RECV_PIC_PARAM_S recv{};
  recv.s32RecvPicNum = -1;
  if ((rc = CVI_VENC_StartRecvFrame(VCH, &recv))) return fail("VENC start", rc);
  venc_recv = true;
  VENC_FRAMELOST_S fl;
  if (!CVI_VENC_GetFrameLostStrategy(VCH, &fl)) {
    fl.bFrmLostOpen = CVI_FALSE;
    CVI_VENC_SetFrameLostStrategy(VCH, &fl);
  }

  // First wallpaper frame, then the threads.
  rd.frame = 0;
  rd.out_y = frames[0].stVFrame.u64PhyAddr[0];
  rd.out_uv = frames[0].stVFrame.u64PhyAddr[1];
  rd.nm_y = tg_paddr(desk[0].nm_y), rd.d_y = tg_paddr(desk[0].d_y), rd.nm_uv = tg_paddr(desk[0].nm_uv), rd.d_uv = tg_paddr(desk[0].d_uv);
  sc_command(SC_CMD_RENDER);
  if (!sc_wait(1000) || rd.err) return fail("first render", (int)rd.err);
  std::thread srv(server, port), snd(sender), ui(ui_loop);
  srv.detach();
  printf("serving http://<device>:%d/ : %dx%d H.265 %d fps %d kbit/s\n", port, W, H, fps, kbps);
  fflush(stdout);

  VENC_PACK_S packs[16];
  const double period = 1000.0 / fps, start = now_ms();
  double anim = 0, stat0 = start, vpss_sum = 0, venc_sum = 0, bg_sum = 0;
  long nstat = 0, bytes = 0;
  float bg_last = (float)((rd.cyc_y + rd.cyc_uv) / mhz / 1e3), vpss_last = 0, venc_last = 0;
  for (uint64_t t = 0; !stop_flag; t++) {
    VIDEO_FRAME_INFO_S &cur = frames[t % NB];
    cur.stVFrame.u64PTS = t * 1000000ULL / fps;
    // The next wallpaper on the small core + TPU while VPSS and VENC handle this one.
    VIDEO_FRAME_INFO_S &nxt = frames[(t + 1) % NB];
    anim += cfg.animate ? (cfg.speed == 0 ? 0.4 : cfg.speed == 1 ? 1.0 : 2.5) * 60.0 / fps : 0;
    rd.frame = (uint64_t)anim;
    rd.pals = tg_paddr(pals) + (uint64_t)cfg.theme * 256 * 512;
    rd.out_y = nxt.stVFrame.u64PhyAddr[0];
    rd.out_uv = nxt.stVFrame.u64PhyAddr[1];
    const long ep = flip_epoch.load();  // before the set: a flip in between only makes the UI wait longer
    const int ds = desk_cur.load();
    rd.nm_y = tg_paddr(desk[ds].nm_y), rd.d_y = tg_paddr(desk[ds].d_y), rd.nm_uv = tg_paddr(desk[ds].nm_uv), rd.d_uv = tg_paddr(desk[ds].d_uv);
    issued_epoch = ep;
    sc_command(SC_CMD_RENDER);
    if (want_idr.exchange(false)) CVI_VENC_RequestIDR(VCH, CVI_TRUE);
    double v0 = now_ms();
    VIDEO_FRAME_INFO_S out;
    bool have_out = false;
    rc = CVI_VPSS_SendFrame(GRP, &cur, 100);
    if (!rc) rc = CVI_VPSS_GetChnFrame(GRP, CHN, &out, 200);
    if (rc) st.vpss_errors++;
    else have_out = true;
    double v1 = now_ms();
    vpss_last = (float)(v1 - v0);
    if (have_out) {
      out.stVFrame.u64PTS = cur.stVFrame.u64PTS;
      VENC_STREAM_S vs{};
      vs.pstPack = packs;
      if (venc_pending) {  // an earlier stream that timed out: collect it first
        VENC_STREAM_S old{};
        old.pstPack = packs;
        if (!CVI_VENC_GetStream(VCH, &old, 1000)) CVI_VENC_ReleaseStream(VCH, &old), venc_pending = false;
        want_idr = true;  // that frame was dropped: the next ones must not refer to it
      }
      rc = venc_pending ? -1 : CVI_VENC_SendFrame(VCH, &out, 1000);
      if (!rc) {
        venc_pending = true;
        rc = CVI_VENC_GetStream(VCH, &vs, 1000);
        if (!rc) venc_pending = false;
      }
      venc_last = (float)(now_ms() - v1);
      CVI_VPSS_ReleaseChnFrame(GRP, CHN, &out);
      if (rc) st.venc_errors++;
      else {
        std::vector<uint8_t> msg(24);
        bool key = false;
        for (uint32_t i = 0; i < vs.u32PackCount && i < 16; i++) {
          const uint8_t *d = packs[i].pu8Addr + packs[i].u32Offset;
          size_t n = packs[i].u32Len - packs[i].u32Offset;
          for (size_t j = 0; j + 4 < n && j < 64; j++)
            if (d[j] == 0 && d[j + 1] == 0 && d[j + 2] == 1 && ((d[j + 3] >> 1) & 0x3f) == 32) key = true;
          msg.insert(msg.end(), d, d + n);
        }
        CVI_VENC_ReleaseStream(VCH, &vs);
        uint32_t hdr[2] = {(uint32_t)t, key ? 1u : 0u};
        float m[4] = {bg_last, venc_last, vpss_last, st.ui_ms.load()};
        memcpy(msg.data(), hdr, 8);
        memcpy(msg.data() + 8, m, 16);
        bytes += msg.size();
        std::lock_guard<std::mutex> l(qm);
        if (viewer >= 0) {
          if (queue.size() > 2 * (size_t)fps) queue.clear(), want_idr = true;
          else queue.push_back(std::move(msg)), qcv.notify_one();
        }
      }
    }
    if (!sc_wait(1000) || rd.err) {
      fprintf(stderr, "frame %llu: render %s err 0x%llx\n", (unsigned long long)t + 1, rd.err ? "failed" : "timed out", (unsigned long long)rd.err);
      break;
    }
    completed_epoch = issued_epoch.load();
    bg_last = (float)((rd.cyc_y + rd.cyc_uv) / mhz / 1e3);
    bg_sum += bg_last, vpss_sum += vpss_last, venc_sum += venc_last, nstat++;
    st.frames++;
    double now = now_ms(), next = start + (t + 1) * period;
    if (next > now) usleep((useconds_t)((next - now) * 1e3));
    if (now - stat0 >= 2000) {
      double dt = (now - stat0) / 1e3;
      st.fps = (float)(nstat / dt), st.mbit = (float)(bytes * 8 / dt / 1e6);
      st.bg_ms = (float)(bg_sum / nstat), st.vpss_ms = (float)(vpss_sum / nstat), st.venc_ms = (float)(venc_sum / nstat);
      printf("%6.1f s: %.1f fps %.2f Mbit/s; TPU %.2f VPSS %.2f VENC %.2f ms; UI %.1f ms; planes %d flat %d; transitions %d (last %.0f ms, "
             "flatten %.0f ms); errors vpss %ld venc %ld; viewer %s\n",
             (now - start) / 1e3, st.fps.load(), st.mbit.load(), st.bg_ms.load(), st.vpss_ms.load(), st.venc_ms.load(), st.ui_ms.load(),
             st.planes.load(), st.flat.load(), st.transitions.load(), st.last_transition_ms.load(), st.last_flatten_ms.load(),
             st.vpss_errors.load(), st.venc_errors.load(), viewer >= 0 ? "yes" : "no");
      fflush(stdout);
      stat0 = now, bg_sum = vpss_sum = venc_sum = 0, nstat = 0, bytes = 0;
    }
  }
  stop_flag = true;
  completed_epoch = flip_epoch.load();  // let a waiting UI go
  ui.join();
  qcv.notify_all();
  snd.join();
  fprintf(stderr, "stopping: vpss errors %ld, venc errors %ld, stream pending %d\n", st.vpss_errors.load(), st.venc_errors.load(),
          (int)venc_pending.load());
  teardown();
  printf("stopped: regions detached, small core parked and held in reset, TPU clocks restored, VPSS/VENC released\n");
  return 0;
}
