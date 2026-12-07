// ClockFaces.h - толық экранды сағат беттері: Деректер, Көз, Доға, Нүкте. Платаға тәуелсіз (fillCircle, kzDraw, strokeTime).
// Барлық өлшем `d.sc` коэффициентімен масштабталады: 1.0 = 304x290 канвас (радиус 138), 1.6 = 466 толық экран.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include "Stroke.h"
#include "Text.h"

struct ClockData { int hh, mm, ss; float sec; int bat; bool chg; uint32_t steps, stepGoal; int focusMin, focusGoal; float sc = 1.0f; };

#define CF_RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define CF_Z(v) ((int)lroundf((v) * d.sc))

// масштабқа сай қаріп: үлкен экранда M, кішкентай/қалыпты өлшемде S
static inline const KzFontT &cfFont(float sc) { return sc >= 1.3f ? KZ_M : KZ_S; }

// қалың доға: центр, радиус, қалыңдық, бастапқы және соңғы бұрыш (градус, 0 = жоғары, сағат тілі бойынша)
template <class G> static inline void cfArc(G *g, int cx, int cy, int r, int th, float a0, float a1, uint16_t col) {
  if (a1 <= a0) return;
  float step = 165.0f / (r < 20 ? 20 : r);                 // қадам радиусқа сай: нүктелер үзілмейді
  if (step > 2.0f) step = 2.0f;
  for (float a = a0; a <= a1; a += step) {
    float rad = (a - 90.0f) * 3.14159265f / 180.0f;
    g->fillCircle(cx + (int)lroundf(r * cosf(rad)), cy + (int)lroundf(r * sinf(rad)), th / 2, col);
  }
}
static inline uint16_t cfDim(uint16_t c, float f) { return dim565(c, f); }

// 1) Деректер: қадам, уақыт, батарея/қадам/фокус сақиналары
template <class G> static inline void clockData(G *g, int cx, int cy, const ClockData &d, uint16_t acc, uint16_t white, uint16_t orange) {
  const KzFontT &F = cfFont(d.sc);
  cfArc(g, cx, cy, CF_Z(138), CF_Z(4), 0, 360, cfDim(white, 0.10f));
  cfArc(g, cx, cy, CF_Z(138), CF_Z(4), 0, (float)(d.mm * 60 + d.ss) / 3600.0f * 360.0f, orange);
  char t[16]; snprintf(t, sizeof t, "%u", (unsigned)d.steps);
  kzDraw(g, F, cx, cy - CF_Z(108), t, cfDim(white, 0.85f), KZ_CENTER);
  strokeTime(g, cx, cy - CF_Z(36), CF_Z(30), CF_Z(54), CF_Z(5), white, d.hh, d.mm);
  const uint16_t cols[3] = {acc, CF_RGB(190, 255, 80), CF_RGB(195, 166, 255)};
  float pr[3] = {d.bat / 100.0f, d.stepGoal ? (float)d.steps / d.stepGoal : 0, d.focusGoal ? (float)d.focusMin / d.focusGoal : 0};
  char v[3][8]; snprintf(v[0], 8, "%d", d.bat); snprintf(v[1], 8, d.steps >= 1000 ? "%.1fk" : "%u", d.steps >= 1000 ? d.steps / 1000.0f : (float)d.steps);
  snprintf(v[2], 8, "%d", d.focusMin);
  if (d.steps < 1000) snprintf(v[1], 8, "%u", (unsigned)d.steps);
  for (int i = 0; i < 3; i++) {
    int x = cx + (i - 1) * CF_Z(76), y = cy + CF_Z(62);
    if (pr[i] > 1) pr[i] = 1;
    cfArc(g, x, y, CF_Z(28), CF_Z(6), 0, 360, cfDim(cols[i], 0.18f));
    cfArc(g, x, y, CF_Z(28), CF_Z(6), 0, pr[i] * 360.0f, (i == 0 && d.chg) ? CF_RGB(141, 255, 194) : cols[i]);
    kzDraw(g, F, x, y - CF_Z(11), v[i], white, KZ_CENTER);
  }
}

// 2) Көз: екі көз сағат тілінің бағытына қарайды, айналасында сандар
template <class G> static inline void clockEyes(G *g, int cx, int cy, const ClockData &d, uint16_t acc, uint16_t white, uint16_t orange) {
  (void)white;
  const KzFontT &F = cfFont(d.sc);
  cfArc(g, cx, cy, CF_Z(138), CF_Z(3), 0, 360, cfDim(acc, 0.14f));
  for (int h = 1; h <= 12; h++) {
    float rad = (h * 30 - 90) * 3.14159265f / 180.0f;
    char t[4]; snprintf(t, 4, "%d", h);
    kzDraw(g, F, cx + (int)(CF_Z(116) * cosf(rad)), cy + (int)(CF_Z(116) * sinf(rad)) - CF_Z(10), t, acc, KZ_CENTER);
  }
  float ma = (d.mm * 6.0f - 90.0f) * 3.14159265f / 180.0f;                    // минут: қызғылт сары нүкте
  g->fillCircle(cx + (int)(CF_Z(139) * cosf(ma)), cy + (int)(CF_Z(139) * sinf(ma)), CF_Z(6), orange);
  float ha = (((d.hh % 12) + d.mm / 60.0f) * 30.0f - 90.0f) * 3.14159265f / 180.0f;
  int px = (int)(CF_Z(15) * cosf(ha)), py = (int)(CF_Z(15) * sinf(ha));
  for (int s = -1; s <= 1; s += 2) {
    int ex = cx + s * CF_Z(50), ey = cy - CF_Z(4);
    g->fillCircle(ex, ey, CF_Z(44), acc);
    g->fillCircle(ex, ey, CF_Z(39), cfDim(acc, 0.85f));
    g->fillCircle(ex + px, ey + py, CF_Z(19), 0);
    g->fillCircle(ex + px - CF_Z(6), ey + py - CF_Z(7), CF_Z(5), CF_RGB(255, 255, 255));
    g->fillCircle(ex - CF_Z(18), ey - CF_Z(24), CF_Z(4), CF_RGB(255, 255, 255));
  }
  for (float a = -50; a <= 50; a += 4.0f / d.sc) {                              // күлімсіреу
    float r2 = a * 3.14159265f / 180.0f;
    g->fillCircle(cx + (int)(CF_Z(20) * sinf(r2)), cy + CF_Z(76) - (int)(CF_Z(14) * (1 - cosf(r2)) * 2), CF_Z(2), acc);
  }
}

// 3) Доға: сағат пен минут екі жарқыраған доға
template <class G> static inline void clockArcs(G *g, int cx, int cy, const ClockData &d, uint16_t acc, uint16_t white, uint16_t orange) {
  cfArc(g, cx, cy, CF_Z(130), CF_Z(12), 0, 360, cfDim(acc, 0.12f));
  cfArc(g, cx, cy, CF_Z(108), CF_Z(12), 0, 360, cfDim(orange, 0.12f));
  float hf = ((d.hh % 12) + d.mm / 60.0f) / 12.0f * 360.0f;
  cfArc(g, cx, cy, CF_Z(130), CF_Z(12), 0, hf < 4 ? 4 : hf, acc);
  cfArc(g, cx, cy, CF_Z(108), CF_Z(12), 0, d.mm * 6.0f < 4 ? 4 : d.mm * 6.0f, orange);
  strokeTime(g, cx, cy, CF_Z(28), CF_Z(50), CF_Z(3) < 3 ? 3 : CF_Z(3), white, d.hh, d.mm);
  float sa = (d.ss + d.sec) * 6.0f;                                              // секунд нүктесі
  g->fillCircle(cx + (int)(CF_Z(86) * cosf((sa - 90) * 3.14159265f / 180.0f)), cy + (int)(CF_Z(86) * sinf((sa - 90) * 3.14159265f / 180.0f)), CF_Z(4), white);
}

// 4) Нүкте: 5x7 нүктелі сандар және нүктелі шеңбер
static const uint8_t CF_FONT[10][5] = {
  {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10},
  {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}};
template <class G> static inline void cfDotDigit(G *g, int dgt, int x, int y, int p, uint16_t col) {
  for (int c = 0; c < 5; c++) for (int r = 0; r < 7; r++)
    if (CF_FONT[dgt][c] & (1 << r)) g->fillCircle(x + c * p + p / 2, y + r * p + p / 2, p * 2 / 5 < 1 ? 1 : p * 2 / 5, col);
}
template <class G> static inline void clockDots(G *g, int cx, int cy, const ClockData &d, uint16_t acc, uint16_t white, uint16_t orange) {
  (void)white;
  for (int i = 0; i < 60; i++) {
    float rad = (i * 6 - 90) * 3.14159265f / 180.0f;
    bool big = i % 5 == 0;
    bool on = i == d.ss;
    g->fillCircle(cx + (int)(CF_Z(136) * cosf(rad)), cy + (int)(CF_Z(136) * sinf(rad)), on ? CF_Z(6) : (big ? CF_Z(4) : CF_Z(2)), on ? orange : (big ? acc : cfDim(acc, 0.45f)));
  }
  const int p = CF_Z(9);
  int w = 5 * p, gp = p + CF_Z(3), cw = p + CF_Z(2);
  int total = 4 * w + 2 * gp + 2 * cw + 0;
  int x = cx - total / 2, y = cy - 7 * p / 2;
  cfDotDigit(g, d.hh / 10, x, y, p, acc); x += w + gp;
  cfDotDigit(g, d.hh % 10, x, y, p, acc); x += w + gp / 2;
  g->fillCircle(x + cw / 2, y + 2 * p + p / 2, CF_Z(4), acc); g->fillCircle(x + cw / 2, y + 4 * p + p / 2, CF_Z(4), acc);
  x += cw + gp / 2;
  cfDotDigit(g, d.mm / 10, x, y, p, acc); x += w + gp;
  cfDotDigit(g, d.mm % 10, x, y, p, acc);
}
