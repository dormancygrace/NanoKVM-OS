// SPDX-License-Identifier: GPL-3.0-or-later
// A small terminal: /bin/sh on a pty, a VT100/ANSI subset (cursor moves, erase, SGR 16 colours, scroll region,
// insert/delete lines), drawn with the mono font into a window's surface.
#pragma once
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "gfx.h"

struct Term {
  struct Cell {
    uint32_t cp = ' ';
    uint8_t fg = 7, bg = 0, bold = 0, inv = 0;
  };
  int cols, rows;
  std::vector<Cell> cells;
  int cx = 0, cy = 0, top = 0, bot;  // cursor, scroll region [top, bot]
  int scx = 0, scy = 0;
  Cell pen;
  int fd = -1;
  pid_t pid = -1;
  bool dirty = true, cursor_on = true, wrap_next = false;
  enum { NORMAL, ESC, CSI, OSC } st = NORMAL;
  std::string par;
  uint32_t ucp = 0;
  int uneed = 0;

  static uint32_t palette(int i) {
    static const uint32_t p[16] = {0x1d1f24, 0xe06c75, 0x98c379, 0xe5c07b, 0x61afef, 0xc678dd, 0x56b6c2, 0xd8dee9,
                                   0x5c6370, 0xff7b86, 0xb5e890, 0xffd88a, 0x82c4ff, 0xdc96ef, 0x7fd8e2, 0xffffff};
    return p[i & 15];
  }

  Term(int c, int r) : cols(c), rows(r), cells((size_t)c * r), bot(r - 1) {}

  bool spawn() {
    struct winsize ws = {(unsigned short)rows, (unsigned short)cols, 0, 0};
    pid = forkpty(&fd, nullptr, nullptr, &ws);
    if (pid < 0) return false;
    if (pid == 0) {
      // The parent blocks its stop signals and handles faults itself: the shell starts with defaults.
      sigset_t all;
      sigemptyset(&all);
      sigprocmask(SIG_SETMASK, &all, nullptr);
      for (int sg = 1; sg < NSIG; sg++) signal(sg, SIG_DFL);
      // Nothing of the desktop's: no /dev/mem, sockets or driver handles, and the OOM killer may pick the shell.
      for (int f = 3, m = (int)sysconf(_SC_OPEN_MAX); f < m && f < 65536; f++) close(f);
      int o = open("/proc/self/oom_score_adj", O_WRONLY);
      if (o >= 0) write(o, "0", 1), close(o);
      setenv("TERM", "vt100", 1);
      setenv("PS1", "\\u@sg2002:\\w\\$ ", 1);
      setenv("LANG", "C.UTF-8", 1);
      chdir("/root");
      execl("/bin/sh", "sh", "-i", (char *)nullptr);
      _exit(127);
    }
    fcntl(fd, F_SETFL, O_NONBLOCK);
    return true;
  }
  ~Term() {
    if (pid > 0) {
      kill(pid, SIGHUP);
      waitpid(pid, nullptr, WNOHANG);
    }
    if (fd >= 0) close(fd);
  }

  Cell &at(int x, int y) { return cells[(size_t)y * cols + x]; }
  void clear_cells(int from, int to) {  // [from, to) linear
    for (int i = std::max(0, from); i < std::min((int)cells.size(), to); i++) cells[i] = Cell{' ', pen.fg, pen.bg, 0, 0};
  }
  // Rows top..bot are contiguous: one move per scroll; more than the region height clears it.
  void scroll_up(int n) {
    const int h = bot - top + 1;
    n = std::min(std::max(n, 0), h);
    if (n < h) std::copy(cells.begin() + (size_t)(top + n) * cols, cells.begin() + (size_t)(bot + 1) * cols, cells.begin() + (size_t)top * cols);
    clear_cells((bot + 1 - n) * cols, (bot + 1) * cols);
  }
  void scroll_down(int n) {
    const int h = bot - top + 1;
    n = std::min(std::max(n, 0), h);
    if (n < h)
      std::copy_backward(cells.begin() + (size_t)top * cols, cells.begin() + (size_t)(bot + 1 - n) * cols, cells.begin() + (size_t)(bot + 1) * cols);
    clear_cells(top * cols, (top + n) * cols);
  }
  void newline() {
    if (cy == bot) scroll_up(1);
    else if (cy < rows - 1) cy++;
  }
  void put(uint32_t cp) {
    if (wrap_next) {
      cx = 0;
      newline();
      wrap_next = false;
    }
    Cell c = pen;
    c.cp = cp;
    at(cx, cy) = c;
    if (cx == cols - 1) wrap_next = true;
    else cx++;
  }
  std::vector<int> nums(int def) {
    std::vector<int> v;
    std::string p = par;
    if (!p.empty() && p[0] == '?') p = p.substr(1);
    size_t i = 0;
    while (i <= p.size()) {
      size_t j = p.find(';', i);
      if (j == std::string::npos) j = p.size();
      std::string t = p.substr(i, j - i);
      v.push_back(t.empty() ? def : (int)std::min(9999L, strtol(t.c_str(), nullptr, 10)));  // bounded: no overflow in cursor math
      i = j + 1;
    }
    return v;
  }
  void csi(char f) {
    std::vector<int> n = nums(-1);
    auto a = [&](int i, int d) { return i < (int)n.size() && n[i] >= 0 ? n[i] : d; };
    bool priv = !par.empty() && par[0] == '?';
    wrap_next = false;
    switch (f) {
      case 'A': cy = std::max(0, cy - std::max(1, a(0, 1))); break;
      case 'B': cy = std::min(rows - 1, cy + std::max(1, a(0, 1))); break;
      case 'C': cx = std::min(cols - 1, cx + std::max(1, a(0, 1))); break;
      case 'D': cx = std::max(0, cx - std::max(1, a(0, 1))); break;
      case 'G': cx = std::min(cols - 1, std::max(0, a(0, 1) - 1)); break;
      case 'd': cy = std::min(rows - 1, std::max(0, a(0, 1) - 1)); break;
      case 'H':
      case 'f':
        cy = std::min(rows - 1, std::max(0, a(0, 1) - 1));
        cx = std::min(cols - 1, std::max(0, a(1, 1) - 1));
        break;
      case 'J': {
        int m = a(0, 0), p = cy * cols + cx;
        if (m == 0) clear_cells(p, rows * cols);
        else if (m == 1) clear_cells(0, p + 1);
        else clear_cells(0, rows * cols);
        break;
      }
      case 'K': {
        int m = a(0, 0), p = cy * cols;
        if (m == 0) clear_cells(p + cx, p + cols);
        else if (m == 1) clear_cells(p, p + cx + 1);
        else clear_cells(p, p + cols);
        break;
      }
      case 'L':
        if (cy >= top && cy <= bot) {
          int t = top;
          top = cy;
          scroll_down(std::max(1, a(0, 1)));
          top = t;
        }
        break;
      case 'M':
        if (cy >= top && cy <= bot) {
          int t = top;
          top = cy;
          scroll_up(std::max(1, a(0, 1)));
          top = t;
        }
        break;
      case 'P': {
        int k = std::max(1, a(0, 1));
        for (int x = cx; x < cols; x++) at(x, cy) = k < cols - x ? at(x + k, cy) : Cell{' ', pen.fg, pen.bg, 0, 0};
        break;
      }
      case '@': {
        int k = std::max(1, a(0, 1));
        for (int x = cols - 1; x >= cx; x--) at(x, cy) = x - k >= cx ? at(x - k, cy) : Cell{' ', pen.fg, pen.bg, 0, 0};
        break;
      }
      case 'X': clear_cells(cy * cols + cx, cy * cols + std::min(cols, cx + std::max(1, a(0, 1)))); break;
      case 'r':
        top = std::max(0, a(0, 1) - 1);
        bot = std::min(rows - 1, a(1, rows) - 1);
        if (top >= bot) top = 0, bot = rows - 1;
        cx = cy = 0;
        break;
      case 's': scx = cx, scy = cy; break;
      case 'u': cx = scx, cy = scy; break;
      case 'h':
      case 'l':
        if (priv && a(0, 0) == 25) cursor_on = f == 'h';
        break;
      case 'm':
        if (n.empty()) n.push_back(0);
        for (size_t i = 0; i < n.size(); i++) {
          int v = n[i] < 0 ? 0 : n[i];
          if (v == 0) pen = Cell{};
          else if (v == 1) pen.bold = 1;
          else if (v == 22) pen.bold = 0;
          else if (v == 7) pen.inv = 1;
          else if (v == 27) pen.inv = 0;
          else if (v >= 30 && v <= 37) pen.fg = v - 30;
          else if (v == 39) pen.fg = 7;
          else if (v >= 40 && v <= 47) pen.bg = v - 40;
          else if (v == 49) pen.bg = 0;
          else if (v >= 90 && v <= 97) pen.fg = v - 90 + 8;
          else if (v >= 100 && v <= 107) pen.bg = v - 100 + 8;
          else if ((v == 38 || v == 48) && i + 2 < n.size() && n[i + 1] == 5) {
            int col = n[i + 2] & 15;  // 256-colour: nearest of the first 16
            (v == 38 ? pen.fg : pen.bg) = (uint8_t)col;
            i += 2;
          }
        }
        break;
      case 'n':
        if (a(0, 0) == 6) {
          char b[32];
          int k = snprintf(b, sizeof b, "\033[%d;%dR", cy + 1, cx + 1);
          write(fd, b, k);
        }
        break;
      default: break;
    }
  }
  void feed(const char *s, size_t len) {
    dirty = true;
    for (size_t i = 0; i < len; i++) {
      unsigned char c = (unsigned char)s[i];
      if (st == OSC) {
        if (c == 7 || c == 0x9c) st = NORMAL;
        else if (c == 27) st = ESC;
        continue;
      }
      if (st == ESC) {
        st = NORMAL;
        if (c == '[') st = CSI, par.clear();
        else if (c == ']') st = OSC;
        else if (c == 'M') {
          if (cy == top) scroll_down(1);
          else if (cy > 0) cy--;
        } else if (c == 'D') newline();
        else if (c == 'E') cx = 0, newline();
        else if (c == '7') scx = cx, scy = cy;
        else if (c == '8') cx = scx, cy = scy;
        else if (c == 'c') {
          clear_cells(0, rows * cols);
          cx = cy = 0, top = 0, bot = rows - 1, pen = Cell{};
        }
        continue;
      }
      if (st == CSI) {
        if ((c >= '0' && c <= '9') || c == ';' || c == '?' || c == '>' || c == '=') par += (char)c;
        else if (c >= 0x40 && c <= 0x7e) st = NORMAL, csi((char)c);
        continue;
      }
      if (uneed) {
        if ((c & 0xc0) == 0x80) {
          ucp = ucp << 6 | (c & 0x3f);
          if (--uneed == 0) put(ucp);
          continue;
        }
        uneed = 0;
      }
      if (c == 27) st = ESC;
      else if (c == '\r') cx = 0, wrap_next = false;
      else if (c == '\n' || c == 11 || c == 12) newline(), wrap_next = false;
      else if (c == 8) cx = std::max(0, cx - 1), wrap_next = false;
      else if (c == '\t') cx = std::min(cols - 1, (cx / 8 + 1) * 8);
      else if (c == 7 || c < 32) {
      } else if (c < 0x80) put(c);
      else if (c >= 0xc0) {
        uneed = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
        ucp = c & (0x3f >> uneed);
      }
    }
  }
  // Reads what the shell wrote; false when the shell is gone.
  // At most 64 KiB per call, so a fast writer (yes) cannot hold the UI thread.
  bool pump() {
    char b[8192];
    for (int i = 0; i < 8; i++) {
      ssize_t k = read(fd, b, sizeof b);
      if (k > 0) feed(b, (size_t)k);
      else if (k < 0 && (errno == EAGAIN || errno == EINTR)) return true;
      else return false;
    }
    return true;
  }
  void send(const std::string &s) {
    if (fd >= 0) write(fd, s.data(), s.size());
  }
  static const int CW = 9, CH = 18;
  void draw(Surface &s, int ox, int oy, bool focused) {
    for (int y = 0; y < rows; y++)
      for (int x = 0; x < cols; x++) {
        const Cell &c = at(x, y);
        int fg = c.fg + (c.bold && c.fg < 8 ? 8 : 0), bg = c.bg;
        uint32_t f = palette(fg), b = palette(bg);
        if (c.inv) std::swap(f, b);
        bool cur = cursor_on && focused && x == cx && y == cy;
        if (cur) std::swap(f, b), b = 0x9fd3ff, f = 0x101418;
        fill_rect(s, ox + x * CW, oy + y * CH, CW, CH, rgb(b));
        if (c.cp != ' ') draw_glyph(s, font_mono, c.cp, ox + x * CW, oy + y * CH + font_mono.ascent, rgb(f));
      }
    dirty = false;
  }
};
