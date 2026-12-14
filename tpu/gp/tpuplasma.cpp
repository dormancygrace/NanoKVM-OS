// SPDX-License-Identifier: GPL-3.0-or-later
// tpuplasma: a "GPU" demo. The small core (C906L) is the command processor: per frame it computes the frame's
// parameters and runs two TPU kernels that draw a plasma straight into a video buffer (NV21); the hardware encoder
// makes H.265 of it, served as one long HTTP response to a WebCodecs page. The big core only hands frames to VENC.
// Experiment only. Needs: NanoKVM-Server stopped (VENC, VB, CMA), nanokvm_c906l not loaded, cv181x_tpu loaded, root.
// Usage: tpuplasma [fps] [kbit/s] [port] [seconds]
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
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "cvi_buffer.h"
#include "cvi_sys.h"
#include "cvi_vb.h"
#include "cvi_venc.h"
#include "sc_fw.h"
#include "sc_shared.h"
#include "tpugp.h"

static const int W = 1920, H = 1080, R = 480, NB = 3;
static const int ROWS_Y = H + R + 2, ROWS_UV = ROWS_Y / 2;
static const uint64_t PER[3] = {320, 640, 1920};

// ---- small core control ----
static volatile uint32_t *clk_page, *rst_page, *sec_page;
#define RST_OFF (0x024 / 4)
#define RST_C906L (1u << 6)
#define EFUSE_CLKS ((1u << 11) | (1u << 12))
#define TPU_CLKS ((1u << 4) | (1u << 5))
static uint32_t tpu_clks_saved;
static bool tpu_clks_on;
static std::atomic<bool> stop_flag{false};
static bool venc_pending;  // a frame sent to VENC whose stream was not collected (it holds VENC's global mutex)

static volatile uint32_t *map(int fd, off_t pa) {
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
static void on_fatal(int) {
  hold_reset();
  _exit(3);
}
// Stop signals are blocked in every thread and taken here: one landing in the main thread between VENC SendFrame
// and GetStream would leave the encoder's mutex held, and DestroyChn would then sleep for good.
static void qcv_notify();
static void signal_thread(sigset_t set) {
  int sig = 0;
  sigwait(&set, &sig);
  stop_flag = true;
  qcv_notify();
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
static double now_ms() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

static tg_buf *prog;
static sc_shared *sh;
static uint64_t seq = 100;
// Parameters first, then the sequence number in a second flush: the core polls cmd_seq, which sits before rd.
static void command(uint64_t cmd) {
  sh->cmd = cmd;
  tg_flush(prog);
  sh->cmd_seq = ++seq;
  tg_flush(prog);
}
static bool wait_done(double timeout_ms) {
  double t0 = now_ms();
  for (;;) {
    tg_invalidate(prog);
    if (sh->done_seq == seq) return true;
    if (now_ms() - t0 > timeout_ms) return false;
    usleep(100);
  }
}

// ---- HTTP server (one viewer at a time): the page, and /stream, one long response of length-prefixed messages ----
static const char *PAGE = R"HTML(<!doctype html><meta charset=utf-8><title>SG2002: small core + TPU plasma</title>
<style>body{margin:0;background:#111;color:#ccc;font:14px system-ui,sans-serif}canvas{width:100%;max-width:1280px;display:block;margin:auto;background:#000}
#s{padding:8px;text-align:center;font-variant-numeric:tabular-nums}</style>
<div id=s>connecting...</div><canvas id=c width=1920 height=1080></canvas>
<script>
const st=document.getElementById('s'),cv=document.getElementById('c'),g=cv.getContext('2d');
let dec,shown=0,bytes=0,last=performance.now(),info={},err='';
function mk(){dec=new VideoDecoder({output:f=>{g.drawImage(f,0,0,cv.width,cv.height);f.close();shown++},error:e=>{err=String(e)}});
 dec.configure({codec:'hev1.1.6.L150.B0',optimizeForLatency:true});}
if(!('VideoDecoder' in window)){st.textContent='WebCodecs is not available (the page needs https or localhost)';}
else{mk();let started=false;
 const onmsg=u=>{const d=new DataView(u.buffer,u.byteOffset,u.byteLength),key=d.getUint32(4,true)&1;
  info={n:d.getUint32(0,true),y:d.getFloat32(8,true),uv:d.getFloat32(12,true),enc:d.getFloat32(16,true),par:d.getFloat32(20,true)};
  bytes+=u.byteLength;if(dec.state=='closed'){mk();started=false}if(!started&&!key)return;started=true;
  dec.decode(new EncodedVideoChunk({type:key?'key':'delta',timestamp:info.n*16667,data:u.subarray(24)}));};
 // One long HTTP response: messages of [u32 length][24-byte header][H.265 access unit].
 (async()=>{const r=(await fetch('/stream',{cache:'no-store'})).body.getReader();let buf=new Uint8Array(0);
  for(;;){const {value,done}=await r.read();if(done){err='stream ended';break}
   const nb=new Uint8Array(buf.length+value.length);nb.set(buf);nb.set(value,buf.length);buf=nb;
   while(buf.length>=4){const n=new DataView(buf.buffer,buf.byteOffset).getUint32(0,true);if(buf.length<4+n)break;
    onmsg(buf.slice(4,4+n));buf=buf.subarray(4+n)}}})().catch(e=>{err=String(e)});}
setInterval(()=>{const t=performance.now(),dt=(t-last)/1000;
 st.textContent=`${(shown/dt).toFixed(1)} fps · ${(bytes*8/dt/1e6).toFixed(2)} Mbit/s · frame ${info.n} · small core: parameters ${info.par?.toFixed(1)} µs, TPU luma ${info.y?.toFixed(2)} ms + chroma ${info.uv?.toFixed(2)} ms · VENC ${info.enc?.toFixed(2)} ms${err?' · '+err:''}`;
 shown=0;bytes=0;last=t},1000);
</script>)HTML";

static std::mutex qm;
static std::condition_variable qcv;
static std::deque<std::vector<uint8_t>> queue;
static int client = -1;
static std::atomic<bool> want_idr{false};
static void qcv_notify() { qcv.notify_all(); }
static std::atomic<long> dropped{0};

static void send_all(int fd, const void *p, size_t n) {
  const char *c = (const char *)p;
  while (n) {
    ssize_t k = send(fd, c, n, MSG_NOSIGNAL);
    if (k <= 0) throw 1;
    c += k, n -= k;
  }
}
static void sender() {
  for (;;) {
    std::vector<uint8_t> msg;
    int fd;
    {
      std::unique_lock<std::mutex> l(qm);
      qcv.wait_for(l, std::chrono::milliseconds(200), [] { return !queue.empty() || stop_flag; });
      if (stop_flag) return;
      if (queue.empty()) continue;  // timed out
      msg = std::move(queue.front());
      queue.pop_front();
      fd = client;
    }
    if (fd < 0) continue;
    uint32_t len = (uint32_t)msg.size();
    try {
      send_all(fd, &len, 4);
      send_all(fd, msg.data(), msg.size());
    } catch (int) {
      std::lock_guard<std::mutex> l(qm);
      if (client == fd) {
        close(fd);
        client = -1;
        fprintf(stderr, "viewer gone\n");
      }
    }
  }
}
static void server(int port) {
  int ls = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  if (bind(ls, (sockaddr *)&a, sizeof a) || listen(ls, 4)) {
    perror("listen");
    stop_flag = 1;
    return;
  }
  while (!stop_flag) {
    int fd = accept(ls, nullptr, nullptr);
    if (fd < 0) continue;
    timeval tv{2, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    std::string req;
    char buf[2048];
    while (req.find("\r\n\r\n") == std::string::npos && req.size() < 8192) {
      ssize_t k = recv(fd, buf, sizeof buf, 0);
      if (k <= 0) break;
      req.append(buf, k);
    }
    if (req.compare(0, 12, "GET /stream ") == 0) {
      std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nCache-Control: no-store\r\n"
                         "Connection: close\r\n\r\n";
      send(fd, resp.data(), resp.size(), MSG_NOSIGNAL);
      setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
      std::lock_guard<std::mutex> l(qm);
      if (client >= 0) close(client);
      client = fd;
      queue.clear();
      want_idr = true;
      fprintf(stderr, "viewer connected\n");
    } else {
      std::string body = PAGE;
      std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nContent-Length: " +
                         std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
      send(fd, resp.data(), resp.size(), MSG_NOSIGNAL);
      close(fd);
    }
  }
}

// ---- the picture ----
static float f1(float x, float y) { return 0.5f + 0.5f * sinf(2 * (float)M_PI * (x / 320 + y / 430)); }
static float f2(float x, float y) { return 0.5f + 0.5f * sinf(2 * (float)M_PI * (y / 350 + 0.35f * sinf(2 * (float)M_PI * x / 640))); }
static float f3(float x, float y) {
  float sx = (W / (float)M_PI) * sinf((float)M_PI * (x - W / 2) / W), dy = y - ROWS_Y / 2.0f;
  return 0.5f + 0.5f * sinf(2 * (float)M_PI * sqrtf(sx * sx + dy * dy) / 170);
}
static uint8_t q(float v, int top) { return (uint8_t)std::min(top, std::max(0, (int)lrintf(v * top))); }

static void palette(uint8_t *out, int phase) {
  // 256 luma bytes, then chroma: V for indices 0..127, U for 128..255 (NV21: V first), both of sum 2u.
  float y[256], u[256], v[256];
  for (int s = 0; s < 256; s++) {
    float hue = fmodf(s / 256.0f + phase / 256.0f, 1.0f) * 6;
    float val = 0.62f + 0.38f * sinf(2 * (float)M_PI * (2 * s / 256.0f + 3 * phase / 256.0f)), sat = 0.85f;
    int i = (int)hue;
    float f = hue - i, p = val * (1 - sat), qq = val * (1 - sat * f), t = val * (1 - sat * (1 - f)), r, g, b;
    switch (i % 6) {
      case 0: r = val, g = t, b = p; break;
      case 1: r = qq, g = val, b = p; break;
      case 2: r = p, g = val, b = t; break;
      case 3: r = p, g = qq, b = val; break;
      case 4: r = t, g = p, b = val; break;
      default: r = val, g = p, b = qq; break;
    }
    y[s] = 16 + 65.481f * r + 128.553f * g + 24.966f * b;
    u[s] = 128 - 37.797f * r - 74.203f * g + 112.0f * b;
    v[s] = 128 + 112.0f * r - 93.786f * g - 18.214f * b;
  }
  for (int s = 0; s < 256; s++) out[s] = (uint8_t)lrintf(y[s]);
  for (int k = 0; k < 128; k++) {
    out[256 + k] = (uint8_t)lrintf(v[std::min(255, 2 * k)]);
    out[384 + k] = (uint8_t)lrintf(u[std::min(255, 2 * k)]);
  }
}

static tg_buf *need_buf(tg_ctx *c, size_t n) {
  tg_buf *b = tg_alloc(c, n);
  if (!b) {
    fprintf(stderr, "tg_alloc(%zu): %s\n", n, tg_error());
    exit(1);
  }
  return b;
}

int main(int argc, char **argv) {
  const int fps = argc > 1 ? atoi(argv[1]) : 60;
  const int kbps = argc > 2 ? atoi(argv[2]) : 8000;
  const int port = argc > 3 ? atoi(argv[3]) : 8088;
  const double seconds = argc > 4 ? atof(argv[4]) : 0;
  struct stat st;
  if (stat("/sys/module/nanokvm_c906l", &st) == 0) {
    fprintf(stderr, "nanokvm_c906l is loaded: it owns the small core\n");
    return 1;
  }
  int memfd = open("/dev/mem", O_RDWR | O_SYNC);
  if (memfd < 0) {
    perror("/dev/mem");
    return 1;
  }
  clk_page = map(memfd, 0x03002000);
  rst_page = map(memfd, 0x03003000);
  sec_page = map(memfd, 0x020b0000);
  sigset_t stop_set;
  sigemptyset(&stop_set);
  sigaddset(&stop_set, SIGINT);
  sigaddset(&stop_set, SIGTERM);
  sigaddset(&stop_set, SIGHUP);
  pthread_sigmask(SIG_BLOCK, &stop_set, nullptr);  // inherited by every thread started below
  std::thread(signal_thread, stop_set).detach();
  signal(SIGSEGV, on_fatal);
  signal(SIGBUS, on_fatal);
  signal(SIGPIPE, SIG_IGN);
  atexit(hold_reset);

  tg_ctx *c = tg_open();
  if (!c) {
    fprintf(stderr, "tg_open: %s\n", tg_error());
    return 1;
  }
  // Fields and palettes, once.
  double t0 = now_ms();
  tg_buf *fy[3], *fuv[3], *mask = need_buf(c, (size_t)W * H / 2), *pals = need_buf(c, 256 * 512);
  float (*fn[3])(float, float) = {f1, f2, f3};
  for (int k = 0; k < 3; k++) {
    fy[k] = need_buf(c, (size_t)W * ROWS_Y);
    fuv[k] = need_buf(c, (size_t)W * ROWS_UV);
    auto *p = (uint8_t *)tg_ptr(fy[k]), *pu = (uint8_t *)tg_ptr(fuv[k]);
    for (int y = 0; y < ROWS_Y; y++)
      for (int x = 0; x < W; x++) {
        float v = fn[k](x, y);
        p[(size_t)y * W + x] = q(v, 85);
        if (!(y & 1) && !(x & 1)) pu[(size_t)(y / 2) * W + x] = pu[(size_t)(y / 2) * W + x + 1] = q(v, 42);
      }
    tg_flush(fy[k]);
    tg_flush(fuv[k]);
  }
  auto *pm = (uint8_t *)tg_ptr(mask);
  for (size_t i = 0; i < (size_t)W * H / 2; i++) pm[i] = (i & 1) ? 128 : 0;
  tg_flush(mask);
  for (int p = 0; p < 256; p++) palette((uint8_t *)tg_ptr(pals) + p * 512, p);
  tg_flush(pals);
  printf("fields and palettes: %.0f ms\n", now_ms() - t0);

  // The two kernels: luma lut(Ty, F1 + F2 + F3), chroma lut(Tuv, G1 + G2 + G3 + M); u8 adds saturate.
  tg_kernel *ky, *kuv;
  {
    tg_fuse *f = tg_fuse_new(c, TG_U8);
    int a = tg_fuse_input(f), b = tg_fuse_input(f), d = tg_fuse_input(f), t = tg_fuse_table(f);
    tg_fuse_output(f, tg_fuse_lut(f, tg_fuse_binary(f, TG_ADD, tg_fuse_binary(f, TG_ADD, a, b), d), t));
    ky = tg_fuse_build(f, (size_t)W * H);
    tg_fuse_free(f);
    f = tg_fuse_new(c, TG_U8);
    a = tg_fuse_input(f), b = tg_fuse_input(f), d = tg_fuse_input(f);
    int m = tg_fuse_input(f);
    t = tg_fuse_table(f);
    tg_fuse_output(f, tg_fuse_lut(f, tg_fuse_binary(f, TG_ADD, tg_fuse_binary(f, TG_ADD, tg_fuse_binary(f, TG_ADD, a, b), d), m), t));
    kuv = tg_fuse_build(f, (size_t)W * H / 2);
    tg_fuse_free(f);
  }
  if (!ky || !kuv) {
    fprintf(stderr, "kernel: %s\n", tg_error());
    return 1;
  }
  printf("kernels: luma %u B cmdbuf %u tiles, chroma %u B %u tiles\n", tg_kernel_cmdbuf_bytes(ky), tg_kernel_tiles(ky),
         tg_kernel_cmdbuf_bytes(kuv), tg_kernel_tiles(kuv));

  // The small core.
  prog = need_buf(c, SC_SHARED_OFF + 0x10000);
  memset(tg_ptr(prog), 0, tg_size(prog));
  memcpy(tg_ptr(prog), sc_fw, sc_fw_len);
  sh = (sc_shared *)((uint8_t *)tg_ptr(prog) + SC_SHARED_OFF);
  sh->cmd_seq = seq;
  sc_render &rd = sh->rd;
  rd.ky = tg_kernel_paddr(ky);
  rd.kuv = tg_kernel_paddr(kuv);
  for (int k = 0; k < 3; k++) rd.fy[k] = tg_paddr(fy[k]), rd.fuv[k] = tg_paddr(fuv[k]), rd.per[k] = PER[k];
  rd.mask = tg_paddr(mask);
  rd.pals = tg_paddr(pals);
  rd.w = W;
  rd.r = R;
  sh->flags = SC_FLAG_MASK_EOD;
  tg_flush(prog);
  tpu_clocks(true);
  start_core(tg_paddr(prog));
  t0 = now_ms();
  while (true) {
    tg_invalidate(prog);
    if (sh->magic == SC_MAGIC) break;
    if (now_ms() - t0 > 1000) {
      fprintf(stderr, "small core did not come up (step %llu)\n", (unsigned long long)sh->trace[0]);
      return 1;
    }
    usleep(100);
  }
  const double mhz = 700.0;  // the small core's clock (its mcycle counts at 700 MHz on the NanoKVM)

  // Check: two frames into a plain buffer, against the CPU.
  {
    tg_buf *test = need_buf(c, (size_t)W * H * 3 / 2);
    for (uint64_t fr : {0ULL, 1234ULL}) {
      memset(tg_ptr(test), 0, tg_size(test));
      tg_flush(test);
      rd.frame = fr;
      rd.out_y = tg_paddr(test);
      rd.out_uv = tg_paddr(test) + (size_t)W * H;
      command(SC_CMD_RENDER);
      if (!wait_done(2000) || rd.err) {
        fprintf(stderr, "render check: %s (err 0x%llx, step %llu)\n", rd.err ? "TPU error" : "no answer",
                (unsigned long long)rd.err, (unsigned long long)sh->trace[0]);
        return 1;
      }
      tg_invalidate(test);
      const uint8_t *o = (const uint8_t *)tg_ptr(test), *pal = (const uint8_t *)tg_ptr(pals) + rd.phase * 512;
      const uint8_t *a[3], *u[3];
      for (int k = 0; k < 3; k++) a[k] = (uint8_t *)tg_ptr(fy[k]) + rd.oy[k], u[k] = (uint8_t *)tg_ptr(fuv[k]) + rd.ouv[k];
      size_t bad = 0;
      for (size_t i = 0; i < (size_t)W * H; i++) bad += o[i] != pal[std::min(255, a[0][i] + a[1][i] + a[2][i])];
      for (size_t i = 0; i < (size_t)W * H / 2; i++)
        bad += o[W * H + i] != pal[256 + std::min(255, u[0][i] + u[1][i] + u[2][i] + pm[i])];
      printf("check frame %llu: offsets %llu %llu %llu, phase %llu: %zu wrong bytes of %d; small core %.1f us params, "
             "TPU %.2f + %.2f ms\n",
             (unsigned long long)fr, (unsigned long long)rd.oy[0], (unsigned long long)rd.oy[1], (unsigned long long)rd.oy[2],
             (unsigned long long)rd.phase, bad, W * H * 3 / 2, rd.cyc_param / mhz, rd.cyc_y / mhz / 1e3, rd.cyc_uv / mhz / 1e3);
      if (bad) return 1;
    }
    tg_free(test);
  }

  // Video: VB pool of NB frames, H.265 channel 0.
  VB_CAL_CONFIG_S cal{};
  COMMON_GetPicBufferConfig(W, H, PIXEL_FORMAT_NV21, DATA_BITWIDTH_8, COMPRESS_MODE_NONE, DEFAULT_ALIGN, &cal);
  VB_CONFIG_S vb{};
  vb.u32MaxPoolCnt = 1;
  vb.astCommPool[0].u32BlkSize = cal.u32VBSize;
  vb.astCommPool[0].u32BlkCnt = NB;
  vb.astCommPool[0].enRemapMode = VB_REMAP_MODE_NONE;
  CVI_SYS_Exit();
  CVI_VB_Exit();
  int rc;
  if ((rc = CVI_VB_SetConfig(&vb)) || (rc = CVI_VB_Init()) || (rc = CVI_SYS_Init())) {
    fprintf(stderr, "SYS/VB init failed %#x\n", rc);
    return 1;
  }
  VIDEO_FRAME_INFO_S frames[NB];
  for (int i = 0; i < NB; i++) {
    VB_BLK blk = CVI_VB_GetBlock(VB_INVALID_POOLID, cal.u32VBSize);
    if (blk == VB_INVALID_HANDLE) {
      fprintf(stderr, "VB block\n");
      return 1;
    }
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
    if (v.u32Stride[0] != (uint32_t)W || v.u32Stride[1] != (uint32_t)W) {
      fprintf(stderr, "unexpected strides %u %u\n", v.u32Stride[0], v.u32Stride[1]);
      return 1;
    }
  }
  VENC_CHN_ATTR_S ca{};
  ca.stVencAttr.enType = PT_H265;
  ca.stVencAttr.u32MaxPicWidth = W;
  ca.stVencAttr.u32MaxPicHeight = H;
  ca.stVencAttr.u32PicWidth = W;
  ca.stVencAttr.u32PicHeight = H;
  ca.stVencAttr.u32BufSize = 2 << 20;
  ca.stVencAttr.bByFrame = CVI_TRUE;
  ca.stVencAttr.bEsBufQueueEn = CVI_TRUE;
  ca.stVencAttr.bIsoSendFrmEn = CVI_TRUE;
  ca.stGopAttr.enGopMode = VENC_GOPMODE_NORMALP;
  ca.stGopAttr.stNormalP.s32IPQpDelta = 2;
  ca.stRcAttr.enRcMode = VENC_RC_MODE_H265CBR;
  ca.stRcAttr.stH265Cbr.u32Gop = fps * 2;
  ca.stRcAttr.stH265Cbr.u32StatTime = 2;
  ca.stRcAttr.stH265Cbr.u32SrcFrameRate = fps;
  ca.stRcAttr.stH265Cbr.fr32DstFrameRate = fps;
  ca.stRcAttr.stH265Cbr.u32BitRate = kbps;
  const VENC_CHN ch = 0;
  if ((rc = CVI_VENC_CreateChn(ch, &ca))) {
    fprintf(stderr, "CVI_VENC_CreateChn %#x\n", rc);
    return 1;
  }
  VENC_RC_PARAM_S rp;
  if (!CVI_VENC_GetRcParam(ch, &rp)) {
    rp.s32FirstFrameStartQp = 34;
    rp.s32InitialDelay = 100;
    CVI_VENC_SetRcParam(ch, &rp);
  }
  VENC_RECV_PIC_PARAM_S recv{};
  recv.s32RecvPicNum = -1;
  if ((rc = CVI_VENC_StartRecvFrame(ch, &recv))) {
    fprintf(stderr, "CVI_VENC_StartRecvFrame %#x\n", rc);
    return 1;
  }
  VENC_FRAMELOST_S fl;
  if (!CVI_VENC_GetFrameLostStrategy(ch, &fl)) {
    fl.bFrmLostOpen = CVI_FALSE;
    CVI_VENC_SetFrameLostStrategy(ch, &fl);
  }

  std::thread srv(server, port), snd(sender);
  srv.detach();
  printf("serving http://<device>:%d/ : %dx%d H.265 %d fps %d kbit/s\n", port, W, H, fps, kbps);
  fflush(stdout);

  // Frame loop: render t+1 on the small core + TPU while VENC encodes t.
  rd.frame = 0;
  rd.out_y = frames[0].stVFrame.u64PhyAddr[0];
  rd.out_uv = frames[0].stVFrame.u64PhyAddr[1];
  command(SC_CMD_RENDER);
  if (!wait_done(1000) || rd.err) {
    fprintf(stderr, "first render failed: err 0x%llx\n", (unsigned long long)rd.err);
    stop_flag = true;
  }
  float ry = rd.cyc_y / mhz / 1e3, ruv = rd.cyc_uv / mhz / 1e3, rpar = rd.cyc_param / mhz;
  VENC_PACK_S packs[16];
  const double period = 1000.0 / fps, start = now_ms();
  double stat0 = start, enc_sum = 0, ren_sum = 0, ren_max = 0, enc_max = 0, late = 0;
  long bytes = 0, nstat = 0, errors = 0;
  for (uint64_t t = 0; !stop_flag; t++) {
    if (seconds > 0 && now_ms() - start > seconds * 1e3) break;
    VIDEO_FRAME_INFO_S &cur = frames[t % NB];
    cur.stVFrame.u64PTS = t * 1000000ULL / fps;
    if (want_idr.exchange(false)) CVI_VENC_RequestIDR(ch, CVI_TRUE);
    double e0 = now_ms();
    VENC_STREAM_S vs{};
    vs.pstPack = packs;
    if (venc_pending) {  // a stream that timed out earlier: collect it first, then restart from a key frame
      if (!CVI_VENC_GetStream(ch, &vs, 1000)) CVI_VENC_ReleaseStream(ch, &vs), venc_pending = false;
      want_idr = true;
      vs = {};
      vs.pstPack = packs;
    }
    rc = venc_pending ? -1 : CVI_VENC_SendFrame(ch, &cur, 1000);
    if (!rc) venc_pending = true;
    // The next frame on the small core and the TPU, meanwhile.
    VIDEO_FRAME_INFO_S &nxt = frames[(t + 1) % NB];
    rd.frame = t + 1;
    rd.out_y = nxt.stVFrame.u64PhyAddr[0];
    rd.out_uv = nxt.stVFrame.u64PhyAddr[1];
    command(SC_CMD_RENDER);
    if (!rc) rc = CVI_VENC_GetStream(ch, &vs, 1000);
    if (!rc) venc_pending = false;
    double enc = now_ms() - e0;
    if (rc) {
      errors++;
      fprintf(stderr, "frame %llu: VENC %#x\n", (unsigned long long)t, rc);
    } else {
      std::vector<uint8_t> msg(24);
      bool key = false;
      for (uint32_t i = 0; i < vs.u32PackCount && i < 16; i++) {
        const uint8_t *d = packs[i].pu8Addr + packs[i].u32Offset;
        size_t n = packs[i].u32Len - packs[i].u32Offset;
        for (size_t j = 0; j + 4 < n && j < 64; j++)
          if (d[j] == 0 && d[j + 1] == 0 && d[j + 2] == 1 && ((d[j + 3] >> 1) & 0x3f) == 32) key = true;
        msg.insert(msg.end(), d, d + n);
      }
      CVI_VENC_ReleaseStream(ch, &vs);
      uint32_t hdr[2] = {(uint32_t)t, key ? 1u : 0u};
      float m[4] = {ry, ruv, (float)enc, rpar};
      memcpy(msg.data(), hdr, 8);
      memcpy(msg.data() + 8, m, 16);
      bytes += msg.size() - 24;
      {
        std::lock_guard<std::mutex> l(qm);
        if (client >= 0) {
          if (queue.size() > 2 * (size_t)fps) {  // a viewer that cannot keep up: start it again at a key frame
            queue.clear();
            want_idr = true;
            dropped++;
          } else if (queue.empty() && !key && want_idr) {
          } else {
            queue.push_back(std::move(msg));
            qcv.notify_one();
          }
        }
      }
    }
    if (!wait_done(1000) || rd.err) {
      fprintf(stderr, "frame %llu: render %s err 0x%llx\n", (unsigned long long)t + 1, rd.err ? "failed" : "timed out",
              (unsigned long long)rd.err);
      break;
    }
    ry = rd.cyc_y / mhz / 1e3, ruv = rd.cyc_uv / mhz / 1e3, rpar = rd.cyc_param / mhz;
    enc_sum += enc, enc_max = std::max(enc_max, enc);
    ren_sum += ry + ruv, ren_max = std::max(ren_max, (double)(ry + ruv));
    nstat++;
    double next = start + (t + 1) * period, now = now_ms();
    if (next > now) usleep((useconds_t)((next - now) * 1e3));
    else late++;
    if (now - stat0 >= 5000) {
      printf("%6.1f s: %.1f fps, %.2f Mbit/s, render (small core + TPU) mean %.2f max %.2f ms, VENC send+get mean %.2f max %.2f "
             "ms, late %.0f, viewer %s\n",
             (now - start) / 1e3, nstat / ((now - stat0) / 1e3), bytes * 8 / ((now - stat0) * 1e3), ren_sum / nstat, ren_max,
             enc_sum / nstat, enc_max, late, client >= 0 ? "yes" : "no");
      fflush(stdout);
      stat0 = now, enc_sum = ren_sum = ren_max = enc_max = late = 0, bytes = nstat = 0;
    }
  }
  stop_flag = true;
  qcv.notify_all();
  snd.join();
  // A render still running (two kernels, each given up by the core after ~2 s) must end before the reset.
  if (!wait_done(0)) wait_done(4500);
  command(SC_CMD_PARK);
  wait_done(200);
  hold_reset();
  if (venc_pending) {  // DestroyChn would wait forever on the mutex the uncollected frame holds
    VENC_STREAM_S vs{};
    vs.pstPack = packs;
    if (!CVI_VENC_GetStream(ch, &vs, 2000)) CVI_VENC_ReleaseStream(ch, &vs), venc_pending = false;
  }
  CVI_VENC_StopRecvFrame(ch);
  if (!venc_pending) {
    CVI_VENC_ResetChn(ch);
    CVI_VENC_DestroyChn(ch);
  } else fprintf(stderr, "VENC: a sent frame was never collected; the channel is left to the process exit\n");
  CVI_SYS_Exit();
  CVI_VB_Exit();
  printf("stopped: small core parked and held in reset, TPU clocks restored, VENC released; errors %ld, viewer resets %ld\n",
         errors, dropped.load());
  return errors ? 1 : 0;
}
