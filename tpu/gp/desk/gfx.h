// SPDX-License-Identifier: GPL-3.0-or-later
// CPU 2D drawing into ARGB8888 surfaces (premultiplied-free, straight alpha): what the windows' own content needs.
// Composition of windows is not done here: the hardware does it.
#pragma once
#include <stdint.h>
#include <string.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "font.h"

struct Surface {
  uint32_t *px = nullptr;
  int w = 0, h = 0, stride = 0;  // stride in pixels
  uint32_t *row(int y) const { return px + (size_t)y * stride; }
};

static inline uint32_t argb(int a, int r, int g, int b) { return (uint32_t)a << 24 | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b; }
static inline uint32_t rgb(uint32_t c) { return 0xff000000u | c; }
static inline int ch_a(uint32_t c) { return c >> 24; }

// Source-over for straight alpha, coverage cov 0..255 on top of the source alpha.
static inline uint32_t over(uint32_t dst, uint32_t src, int cov = 255) {
  int sa = (int)(src >> 24) * cov / 255;
  if (sa == 0) return dst;
  if (sa == 255) return src | 0xff000000u;
  int da = dst >> 24;
  int oa = sa + da * (255 - sa) / 255;
  if (oa == 0) return 0;
  auto mix = [&](int sh) {
    int s = (src >> sh) & 255, d = (dst >> sh) & 255;
    return (s * sa + d * da * (255 - sa) / 255) / oa;
  };
  return (uint32_t)oa << 24 | (uint32_t)mix(16) << 16 | (uint32_t)mix(8) << 8 | (uint32_t)mix(0);
}

static inline void clear(Surface &s, uint32_t c) {
  for (int y = 0; y < s.h; y++) std::fill(s.row(y), s.row(y) + s.w, c);
}

static inline void fill_rect(Surface &s, int x, int y, int w, int h, uint32_t c, bool blend = false) {
  int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(s.w, x + w), y1 = std::min(s.h, y + h);
  for (int j = y0; j < y1; j++) {
    uint32_t *r = s.row(j);
    if (!blend) std::fill(r + x0, r + x1, c);
    else
      for (int i = x0; i < x1; i++) r[i] = over(r[i], c);
  }
}

// Vertical gradient from c0 (top) to c1 (bottom), opaque replace.
static inline void fill_vgrad(Surface &s, int x, int y, int w, int h, uint32_t c0, uint32_t c1) {
  for (int j = 0; j < h; j++) {
    int t = h > 1 ? j * 255 / (h - 1) : 0;
    auto m = [&](int sh) { return (((c0 >> sh) & 255) * (255 - t) + ((c1 >> sh) & 255) * t) / 255; };
    uint32_t c = (uint32_t)m(24) << 24 | (uint32_t)m(16) << 16 | (uint32_t)m(8) << 8 | (uint32_t)m(0);
    fill_rect(s, x, y + j, w, 1, c);
  }
}

// Coverage of a rounded rectangle at pixel centre (px+0.5, py+0.5), anti-aliased over one pixel.
static inline float rrect_cov(float px, float py, float x, float y, float w, float h, float r) {
  float cx = std::min(std::max(px, x + r), x + w - r), cy = std::min(std::max(py, y + r), y + h - r);
  float dx = px - cx, dy = py - cy;
  float d = std::sqrt(dx * dx + dy * dy) - r;  // <0 inside
  if (px < x || px > x + w || py < y || py > y + h) d = std::max(d, 0.5f);
  return std::min(1.0f, std::max(0.0f, 0.5f - d));
}

// Filled rounded rectangle; replace = write colour with coverage as alpha (for window shapes on a clear canvas).
static inline void fill_rrect(Surface &s, float x, float y, float w, float h, float r, uint32_t c, bool replace = false) {
  int x0 = std::max(0, (int)std::floor(x)), y0 = std::max(0, (int)std::floor(y));
  int x1 = std::min(s.w, (int)std::ceil(x + w)), y1 = std::min(s.h, (int)std::ceil(y + h));
  for (int j = y0; j < y1; j++) {
    uint32_t *row = s.row(j);
    bool inner_row = j + 0.5f > y + r && j + 0.5f < y + h - r;
    for (int i = x0; i < x1; i++) {
      float cov = inner_row && i >= x + 1 && i + 1 <= x + w - 1 ? 1.0f : rrect_cov(i + 0.5f, j + 0.5f, x, y, w, h, r);
      if (cov <= 0) continue;
      int k = (int)(cov * 255 + 0.5f);
      if (replace) row[i] = (c & 0xffffff) | (uint32_t)(ch_a(c) * k / 255) << 24;
      else row[i] = over(row[i], c, k);
    }
  }
}

// Soft drop shadow: blurred rounded rect (separable approximation by distance), blended under nothing (canvas clear).
static inline void shadow(Surface &s, float x, float y, float w, float h, float r, float blur, int alpha) {
  for (int j = 0; j < s.h; j++) {
    uint32_t *row = s.row(j);
    for (int i = 0; i < s.w; i++) {
      float px = i + 0.5f, py = j + 0.5f;
      float cx = std::min(std::max(px, x + r), x + w - r), cy = std::min(std::max(py, y + r), y + h - r);
      float d = std::sqrt((px - cx) * (px - cx) + (py - cy) * (py - cy)) - r;
      if (d >= blur) continue;
      float t = d <= 0 ? 1.0f : 1.0f - d / blur;
      int a = (int)(alpha * t * t);
      if (a > ch_a(row[i])) row[i] = (uint32_t)a << 24;
    }
  }
}

static inline const font_glyph *glyph(const font &f, uint32_t cp) {
  // Table (gen_font.py): ASCII, Cyrillic, Latin-1, each indexed directly; then a few symbols, searched.
  if (cp >= 32 && cp < 127) return &f.g[cp - 32];
  if (cp >= 0x400 && cp < 0x460) return &f.g[95 + cp - 0x400];
  if (cp >= 0xA0 && cp < 0x100) return &f.g[95 + 96 + cp - 0xA0];
  for (int i = 95 + 96 + 96; i < f.n; i++)
    if (f.g[i].cp == cp) return &f.g[i];
  return &f.g['?' - 32];
}

static inline uint32_t utf8_next(const char *&p, const char *end) {
  unsigned c = (unsigned char)*p++;
  if (c < 0x80) return c;
  int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
  uint32_t cp = c & (0x3f >> n);
  while (n-- && p < end && ((unsigned char)*p & 0xc0) == 0x80) cp = cp << 6 | ((unsigned char)*p++ & 0x3f);
  return cp;
}

// Draws one glyph with its origin at (x, baseline); returns the advance.
static inline int draw_glyph(Surface &s, const font &f, uint32_t cp, int x, int baseline, uint32_t c) {
  const font_glyph *g = glyph(f, cp);
  const int top = baseline - f.ascent + g->y, left = x + g->x;
  for (int j = 0; j < g->h; j++) {
    int yy = top + j;
    if (yy < 0 || yy >= s.h) continue;
    const uint8_t *src = f.px + g->off + (size_t)j * g->w;
    uint32_t *row = s.row(yy);
    for (int i = 0; i < g->w; i++) {
      int xx = left + i;
      if (xx < 0 || xx >= s.w || !src[i]) continue;
      row[xx] = over(row[xx], c, src[i]);
    }
  }
  return g->adv;
}

// Text with its top-left at (x, y); returns the width drawn.
static inline int draw_text(Surface &s, const font &f, const std::string &t, int x, int y, uint32_t c) {
  const char *p = t.data(), *e = p + t.size();
  int x0 = x;
  while (p < e) x += draw_glyph(s, f, utf8_next(p, e), x, y + f.ascent, c);
  return x - x0;
}

static inline int text_width(const font &f, const std::string &t) {
  const char *p = t.data(), *e = p + t.size();
  int w = 0;
  while (p < e) w += glyph(f, utf8_next(p, e))->adv;
  return w;
}

static inline void hline(Surface &s, int x, int y, int w, uint32_t c) { fill_rect(s, x, y, w, 1, c, true); }

// Anti-aliased polyline segment (Wu-like via distance), width ~1.5 px.
static inline void line(Surface &s, float x0, float y0, float x1, float y1, uint32_t c, float width = 1.5f) {
  int minx = std::max(0, (int)std::floor(std::min(x0, x1) - width)), maxx = std::min(s.w - 1, (int)std::ceil(std::max(x0, x1) + width));
  int miny = std::max(0, (int)std::floor(std::min(y0, y1) - width)), maxy = std::min(s.h - 1, (int)std::ceil(std::max(y0, y1) + width));
  float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
  for (int j = miny; j <= maxy; j++)
    for (int i = minx; i <= maxx; i++) {
      float px = i + 0.5f, py = j + 0.5f, t = l2 > 0 ? ((px - x0) * dx + (py - y0) * dy) / l2 : 0;
      t = std::min(1.0f, std::max(0.0f, t));
      float ex = x0 + t * dx - px, ey = y0 + t * dy - py, d = std::sqrt(ex * ex + ey * ey);
      float cov = std::min(1.0f, std::max(0.0f, width / 2 + 0.5f - d));
      if (cov > 0) s.row(j)[i] = over(s.row(j)[i], c, (int)(cov * 255));
    }
}
