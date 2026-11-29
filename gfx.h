#pragma once
// Tiny RGB565 framebuffer renderer: anti-aliased shapes and text. No Arduino includes,
// so the same code runs on the ESP32 and on a PC (emulator).
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "font_data.h"

namespace gfx {

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static inline uint16_t hex(uint32_t c) { return rgb((c >> 16) & 255, (c >> 8) & 255, c & 255); }
static inline void unpack(uint16_t c, int &r, int &g, int &b) {
  r = ((c >> 11) & 31) * 255 / 31; g = ((c >> 5) & 63) * 255 / 63; b = (c & 31) * 255 / 31;
}

// Coordinate transform: screen = origin + scale * art
struct Xf {
  float s, ox, oy;
  float X(float x) const { return ox + s * x; }
  float Y(float y) const { return oy + s * y; }
  float iX(float px) const { return (px - ox) / s; }
  float iY(float py) const { return (py - oy) / s; }
};
static const Xf ID = {1.0f, 0.0f, 0.0f};

struct Stop { float t; uint8_t r, g, b; };
static inline uint16_t gradColor(const Stop *st, int n, float u) {
  if (u <= st[0].t) return rgb(st[0].r, st[0].g, st[0].b);
  for (int i = 1; i < n; i++) {
    if (u <= st[i].t) {
      float k = (u - st[i - 1].t) / (st[i].t - st[i - 1].t);
      return rgb((uint8_t)(st[i - 1].r + k * (st[i].r - st[i - 1].r)),
                 (uint8_t)(st[i - 1].g + k * (st[i].g - st[i - 1].g)),
                 (uint8_t)(st[i - 1].b + k * (st[i].b - st[i - 1].b)));
    }
  }
  return rgb(st[n - 1].r, st[n - 1].g, st[n - 1].b);
}

struct Canvas {
  int w, h;
  uint16_t *fb;

  void put(int x, int y, uint16_t c) { if ((unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h) fb[y * w + x] = c; }
  void blend(int x, int y, uint16_t c, int a) {   // a: 0..255
    if ((unsigned)x >= (unsigned)w || (unsigned)y >= (unsigned)h || a <= 0) return;
    if (a >= 255) { fb[y * w + x] = c; return; }
    int r0, g0, b0, r1, g1, b1;
    unpack(fb[y * w + x], r0, g0, b0); unpack(c, r1, g1, b1);
    fb[y * w + x] = rgb((r0 * (255 - a) + r1 * a) / 255, (g0 * (255 - a) + g1 * a) / 255, (b0 * (255 - a) + b1 * a) / 255);
  }
  void fill(uint16_t c) { for (int i = 0; i < w * h; i++) fb[i] = c; }

  // Generic anti-aliased shape fill (2x2 supersampling). inside(ax,ay) is evaluated in art coordinates.
  template <class Inside, class ColorFn>
  void shape(const Xf &t, float ax0, float ay0, float ax1, float ay1, Inside inside, ColorFn color, int alpha = 255) {
    int sx0 = (int)floorf(t.X(ax0)) - 1, sx1 = (int)ceilf(t.X(ax1)) + 1;
    int sy0 = (int)floorf(t.Y(ay0)) - 1, sy1 = (int)ceilf(t.Y(ay1)) + 1;
    for (int sy = sy0; sy <= sy1; sy++) for (int sx = sx0; sx <= sx1; sx++) {
      int cnt = 0;
      for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++)
        if (inside(t.iX(sx + 0.25f + 0.5f * i), t.iY(sy + 0.25f + 0.5f * j))) cnt++;
      if (!cnt) continue;
      uint16_t c = color(t.iX(sx + 0.5f), t.iY(sy + 0.5f));
      blend(sx, sy, c, alpha * cnt / 4);
    }
  }

  void rect(const Xf &t, float x, float y, float rw, float rh, uint16_t c, int alpha = 255) {
    shape(t, x, y, x + rw, y + rh, [=](float ax, float ay) { return ax >= x && ax < x + rw && ay >= y && ay < y + rh; },
          [=](float, float) { return c; }, alpha);
  }
  void rectGradH(const Xf &t, float x, float y, float rw, float rh, const Stop *st, int n) {
    shape(t, x, y, x + rw, y + rh, [=](float ax, float ay) { return ax >= x && ax < x + rw && ay >= y && ay < y + rh; },
          [=](float ax, float) { return gradColor(st, n, (ax - x) / rw); });
  }
  void roundRect(const Xf &t, float x, float y, float rw, float rh, float r, uint16_t c) {
    shape(t, x, y, x + rw, y + rh, [=](float ax, float ay) {
      if (ax < x || ax >= x + rw || ay < y || ay >= y + rh) return false;
      float cx = ax < x + r ? x + r : (ax > x + rw - r ? x + rw - r : ax);
      float cy = ay < y + r ? y + r : (ay > y + rh - r ? y + rh - r : ay);
      return (ax - cx) * (ax - cx) + (ay - cy) * (ay - cy) <= r * r; }, [=](float, float) { return c; });
  }
  void ellipse(const Xf &t, float cx, float cy, float rx, float ry, uint16_t c, int alpha = 255) {
    shape(t, cx - rx, cy - ry, cx + rx, cy + ry, [=](float ax, float ay) {
      float dx = (ax - cx) / rx, dy = (ay - cy) / ry; return dx * dx + dy * dy <= 1.0f; },
          [=](float, float) { return c; }, alpha);
  }
  void ellipseGradH(const Xf &t, float cx, float cy, float rx, float ry, const Stop *st, int n) {
    shape(t, cx - rx, cy - ry, cx + rx, cy + ry, [=](float ax, float ay) {
      float dx = (ax - cx) / rx, dy = (ay - cy) / ry; return dx * dx + dy * dy <= 1.0f; },
          [=](float ax, float) { return gradColor(st, n, (ax - (cx - rx)) / (2 * rx)); });
  }
  void circle(const Xf &t, float cx, float cy, float r, uint16_t c) { ellipse(t, cx, cy, r, r, c); }

  // Polyline with round caps, width in art units.
  void stroke(const Xf &t, const float *pts, int n, float width, uint16_t c) {
    float x0 = pts[0], x1 = pts[0], y0 = pts[1], y1 = pts[1];
    for (int i = 1; i < n; i++) {
      if (pts[2 * i] < x0) x0 = pts[2 * i]; if (pts[2 * i] > x1) x1 = pts[2 * i];
      if (pts[2 * i + 1] < y0) y0 = pts[2 * i + 1]; if (pts[2 * i + 1] > y1) y1 = pts[2 * i + 1];
    }
    float hw = width * 0.5f;
    shape(t, x0 - hw, y0 - hw, x1 + hw, y1 + hw, [=](float ax, float ay) {
      for (int i = 0; i + 1 < n; i++) {
        float px = pts[2 * i], py = pts[2 * i + 1], qx = pts[2 * i + 2], qy = pts[2 * i + 3];
        float dx = qx - px, dy = qy - py, l2 = dx * dx + dy * dy;
        float u = l2 > 0 ? ((ax - px) * dx + (ay - py) * dy) / l2 : 0;
        u = u < 0 ? 0 : (u > 1 ? 1 : u);
        float ex = px + u * dx - ax, ey = py + u * dy - ay;
        if (ex * ex + ey * ey <= hw * hw) return true;
      }
      return false; }, [=](float, float) { return c; });
  }
  // Quadratic Bezier as a polyline stroke.
  void quad(const Xf &t, float x0, float y0, float cx, float cy, float x1, float y1, float width, uint16_t c) {
    float p[2 * 13];
    for (int i = 0; i <= 12; i++) {
      float u = i / 12.0f, v = 1 - u;
      p[2 * i] = v * v * x0 + 2 * u * v * cx + u * u * x1;
      p[2 * i + 1] = v * v * y0 + 2 * u * v * cy + u * u * y1;
    }
    stroke(t, p, 13, width, c);
  }
  void tri(const Xf &t, float ax, float ay, float bx, float by, float cx, float cy, uint16_t c) {
    float mnx = fminf(ax, fminf(bx, cx)), mxx = fmaxf(ax, fmaxf(bx, cx));
    float mny = fminf(ay, fminf(by, cy)), mxy = fmaxf(ay, fmaxf(by, cy));
    shape(t, mnx, mny, mxx, mxy, [=](float x, float y) {
      float d1 = (x - bx) * (ay - by) - (ax - bx) * (y - by);
      float d2 = (x - cx) * (by - cy) - (bx - cx) * (y - cy);
      float d3 = (x - ax) * (cy - ay) - (cx - ax) * (y - ay);
      bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
      return !(neg && pos); }, [=](float, float) { return c; });
  }

  // ---- text (UTF-8, anti-aliased bitmap fonts) ----
  static const Glyph *findGlyph(const Font &f, uint16_t cp) {
    int lo = 0, hi = f.n - 1;
    while (lo <= hi) {
      int mid = (lo + hi) / 2;
      if (f.g[mid].cp == cp) return &f.g[mid];
      if (f.g[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
    }
    return nullptr;
  }
  static uint16_t nextCp(const char *&s) {
    uint8_t c = (uint8_t)*s++;
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0) { uint8_t d = (uint8_t)*s++; return (uint16_t)(((c & 0x1F) << 6) | (d & 0x3F)); }
    if ((c & 0xF0) == 0xE0) { uint8_t d = (uint8_t)*s++, e = (uint8_t)*s++; return (uint16_t)(((c & 0x0F) << 12) | ((d & 0x3F) << 6) | (e & 0x3F)); }
    return '?';
  }
  static int textWidth(const Font &f, const char *s, int tracking = 0) {
    int w = 0;
    while (*s) { const Glyph *g = findGlyph(f, nextCp(s)); if (g) w += g->adv + tracking; }
    return w > 0 ? w - tracking : 0;
  }
  // align: 0 left, 1 centre, 2 right. y is the baseline.
  void text(const Font &f, int x, int y, const char *s, uint16_t color, int align = 0, int tracking = 0) {
    int tw = textWidth(f, s, tracking);
    if (align == 1) x -= tw / 2; else if (align == 2) x -= tw;
    while (*s) {
      const Glyph *g = findGlyph(f, nextCp(s));
      if (!g) continue;
      for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) {
        int p = j * g->w + i;
        uint8_t byte = f.bits[g->off + p / 2];
        int a4 = (p & 1) ? (byte & 15) : (byte >> 4);
        if (a4) blend(x + g->left + i, y - g->top + j, color, a4 * 17);
      }
      x += g->adv + tracking;
    }
  }
};

}  // namespace gfx
