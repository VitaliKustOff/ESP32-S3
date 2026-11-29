#pragma once
// The working screen of the rectification controller, portrait 240x320.
// Portable: used by the ESP32 sketch and by the PC emulator (tools/emu.cpp).
#include <stdio.h>
#include "gfx.h"

namespace ui {
using namespace gfx;

struct Vals {
  float stab = 78.30f, col = 78.34f, defl = 78.20f, cube = 91.4f;   // deg C
  float ambT = 22.4f, ambMm = 758.0f, ambHpa = 1010.7f;
  unsigned runSec = 2 * 3600 + 41 * 60 + 15, stageSec = 42 * 60 + 10;
};

static void fmtTime(char *b, size_t n, unsigned s) { snprintf(b, n, "%02u:%02u:%02u", s / 3600, (s / 60) % 60, s % 60); }

static void drawScreen(Canvas &cv, const Vals &v) {
  const uint16_t BG = hex(0x0E1318), PANEL = hex(0x161D25), TEXT = hex(0xEAF0F6), MUTED = hex(0x9FB0C0);
  const uint16_t AMBER = hex(0xFFB020), CYAN = hex(0x5CC8FF), GREEN = hex(0x4ADE80), GREY = hex(0x6B7F94);
  const uint16_t BTN = hex(0x223040), STOP = hex(0xC62828);
  const Stop metal[5] = {{0, 0x2C, 0x39, 0x46}, {.3f, 0x7F, 0x93, 0xA8}, {.5f, 0xC9, 0xD6, 0xE3}, {.75f, 0x6B, 0x7F, 0x94}, {1, 0x27, 0x32, 0x3E}};
  const Xf A = {0.95f, 6.0f, 33.0f};
  char b[40];

  cv.fill(BG);

  // ---- header ----
  cv.roundRect(ID, 6, 3, 48, 17, 4, AMBER);
  cv.text(FONT_B12, 30, 16, "ТЕЛО", hex(0x1A1200), 1, 1);
  fmtTime(b, sizeof b, v.runSec);
  cv.text(FONT_B15, 120, 17, b, TEXT, 1);
  cv.circle(ID, 172, 12, 3.5f, GREEN); cv.text(FONT_R10, 178, 16, "Wi-Fi", MUTED);
  cv.circle(ID, 210, 12, 3.5f, GREEN); cv.text(FONT_R10, 216, 16, "×3", MUTED);

  // ---- stage bar ----
  const float sx[6] = {6, 44, 82, 120, 158, 196}, sw[6] = {35, 35, 35, 35, 35, 38};
  for (int i = 0; i < 6; i++)
    cv.roundRect(ID, sx[i], 25, sw[i], 5, 2, i < 3 ? hex(0x4A5A6B) : (i == 3 ? AMBER : hex(0x26313C)));

  // ---- column drawing (art coordinates 240x236, scaled 0.95) ----
  cv.ellipseGradH(A, 120, 216, 42, 8, metal, 5);
  cv.rectGradH(A, 78, 178, 84, 38, metal, 5);
  // liquid in the cube
  cv.shape(A, 78, 192, 162, 224, [](float x, float y) {
    if (x < 78 || x > 162 || y < 192) return false;
    if (y <= 216) return true;
    float dx = (x - 120) / 42, dy = (y - 216) / 8; return dx * dx + dy * dy <= 1.0f; },
    [](float, float y) { float u = (y - 192) / 32; u = u < 0 ? 0 : (u > 1 ? 1 : u);
      return rgb((uint8_t)(0xE8 + u * (0x9C - 0xE8)), (uint8_t)(0xB2 + u * (0x6A - 0xB2)), (uint8_t)(0x5A + u * (0x22 - 0x5A))); }, 217);
  cv.ellipse(A, 120, 192, 42, 8, hex(0xF0C57A), 230);
  cv.quad(A, 88, 208, 96, 200, 104, 208, 2, hex(0x7F93A8));
  cv.quad(A, 104, 208, 112, 216, 120, 208, 2, hex(0x7F93A8));
  cv.quad(A, 120, 208, 128, 200, 136, 208, 2, hex(0x7F93A8));
  cv.quad(A, 136, 208, 144, 216, 152, 208, 2, hex(0x7F93A8));
  cv.ellipse(A, 120, 178, 42.5f, 8.5f, hex(0x51657A));
  cv.ellipse(A, 120, 178, 41.5f, 7.5f, hex(0xA9BACB));
  cv.ellipse(A, 120, 178, 30, 5, hex(0x7C8FA3));

  cv.rectGradH(A, 106, 62, 28, 116, metal, 5);
  for (int i = 0; i < 4; i++) { const float ys[4] = {84, 110, 140, 166}; cv.rect(A, 106, ys[i] - 0.75f, 28, 1.5f, hex(0x27323E)); }
  cv.ellipse(A, 120, 62, 22, 5, GREY);
  cv.rectGradH(A, 98, 16, 44, 46, metal, 5);
  for (int i = 0; i < 3; i++) { float y0 = 28 + 10 * i; cv.quad(A, 98, y0, 120, y0 + 6, 142, y0, 2, CYAN); }
  cv.ellipse(A, 120, 16, 22.5f, 5.5f, hex(0x51657A));
  cv.ellipse(A, 120, 16, 21.5f, 4.5f, hex(0xA9BACB));

  { const float p[] = {98, 36, 66, 36}; cv.stroke(A, p, 2, 3, CYAN); }
  cv.tri(A, 76, 30, 82, 36, 76, 42, GREY); cv.tri(A, 88, 30, 82, 36, 88, 42, GREY);
  { const float p[] = {142, 46, 152, 46, 152, 112}; cv.stroke(A, p, 3, 3, GREY); }
  cv.tri(A, 146, 74, 152, 80, 146, 86, GREY); cv.tri(A, 158, 74, 152, 80, 158, 86, GREY);
  { const float p[] = {145, 112, 145, 128, 148, 131, 156, 131, 159, 128, 159, 112}; cv.stroke(A, p, 6, 2, GREY); }

  { const float p1[] = {142, 24, 148, 24}, p2[] = {62, 126, 106, 126}, p3[] = {52, 198, 78, 198}, p4[] = {162, 200, 166, 200};
    cv.stroke(A, p1, 2, 1, MUTED); cv.stroke(A, p2, 2, 1, MUTED); cv.stroke(A, p3, 2, 1, MUTED); cv.stroke(A, p4, 2, 1, MUTED); }
  { const float d[4][3] = {{142, 24, 2.5f}, {106, 126, 3}, {78, 198, 3}, {162, 200, 3}};
    for (int i = 0; i < 4; i++) { cv.circle(A, d[i][0], d[i][1], d[i][2] + 1, BG); cv.circle(A, d[i][0], d[i][1], d[i][2], TEXT); } }

  // encoder focus frame around the set point
  cv.roundRect(A, 1, 54, 86, 34, 5, AMBER);
  cv.roundRect(A, 3, 56, 82, 30, 3, BG);

  // labels and values (positions follow the art transform, sizes are the nearest bitmap fonts)
  const int lx = (int)lroundf(A.X(4)), rx = (int)lroundf(A.X(150)), r2 = (int)lroundf(A.X(164)), r3 = (int)lroundf(A.X(168));
  cv.text(FONT_R10, lx, (int)lroundf(A.Y(66)), "СТАБ.", MUTED);
  cv.text(FONT_R10, lx, (int)lroundf(A.Y(114)), "КОЛОННА", MUTED);
  cv.text(FONT_R10, lx, (int)lroundf(A.Y(186)), "КУБ", MUTED);
  cv.text(FONT_R10, rx, (int)lroundf(A.Y(12)), "ДЕФЛЕГМ.", MUTED);
  cv.text(FONT_R10, r2, (int)lroundf(A.Y(142)), "ЭТАП", MUTED);
  cv.text(FONT_R10, r3, (int)lroundf(A.Y(186)), "ТЭН", MUTED);
  cv.text(FONT_R8, (int)lroundf(A.X(83)), (int)lroundf(A.Y(64)), "ЭНК.", AMBER, 2);

  snprintf(b, sizeof b, "%.2f°", v.stab);  cv.text(FONT_B13, lx, (int)lroundf(A.Y(82)), b, TEXT);
  snprintf(b, sizeof b, "%.2f°", v.col);   cv.text(FONT_B17, lx, (int)lroundf(A.Y(132)), b, TEXT);
  float d = v.col - v.stab;
  snprintf(b, sizeof b, "Δ %+.2f", d);     cv.text(FONT_B10, lx, (int)lroundf(A.Y(146)), b, (d < 0.15f && d > -0.15f) ? GREEN : AMBER);
  snprintf(b, sizeof b, "%.1f°", v.cube);  cv.text(FONT_B17, lx, (int)lroundf(A.Y(204)), b, CYAN);
  snprintf(b, sizeof b, "%.2f°", v.defl);  cv.text(FONT_B14, rx, (int)lroundf(A.Y(30)), b, CYAN);
  fmtTime(b, sizeof b, v.stageSec);        cv.text(FONT_B12, r2, (int)lroundf(A.Y(158)), b, TEXT);
  cv.text(FONT_B15, r3, (int)lroundf(A.Y(204)), "выкл", GREY);

  // ---- ambient strip (positions follow the measured text widths, so nothing overlaps) ----
  cv.roundRect(ID, 6, 262, 228, 18, 4, PANEL);
  {
    char t1[24], t2[24], t3[24];
    snprintf(t1, sizeof t1, "%.1f°", v.ambT);
    snprintf(t2, sizeof t2, "%.0f мм рт.ст.", v.ambMm);
    snprintf(t3, sizeof t3, "%.0f гПа", v.ambHpa);
    int x = 11;
    cv.text(FONT_R9, x, 274, "ВОЗДУХ", MUTED, 0, 0);
    x += Canvas::textWidth(FONT_R9, "ВОЗДУХ", 0) + 7;
    cv.text(FONT_B11, x, 275, t1, TEXT);
    x += Canvas::textWidth(FONT_B11, t1, 0) + 9;
    cv.text(FONT_B11, x, 275, t2, AMBER);
    cv.text(FONT_R9, 230, 275, t3, MUTED, 2);
  }

  // ---- buttons ----
  cv.roundRect(ID, 6, 284, 40, 32, 6, BTN);
  { const float l1[] = {18, 294, 34, 294}, l2[] = {18, 300, 34, 300}, l3[] = {18, 306, 34, 306};
    cv.stroke(ID, l1, 2, 2, TEXT); cv.stroke(ID, l2, 2, 2, TEXT); cv.stroke(ID, l3, 2, 2, TEXT); }
  cv.roundRect(ID, 50, 284, 59, 32, 6, BTN);  cv.text(FONT_B12, 79, 304, "Пауза", TEXT, 1);
  cv.roundRect(ID, 113, 284, 59, 32, 6, BTN); cv.text(FONT_B12, 142, 304, "Далее", TEXT, 1);
  cv.roundRect(ID, 176, 284, 58, 32, 6, STOP); cv.text(FONT_B12, 205, 304, "СТОП", hex(0xFFFFFF), 1);
}

}  // namespace ui
