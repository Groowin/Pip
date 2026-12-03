// Life.h - Pip өсуі (достық деңгейі), күн сайынғы фокус журналы, сандарды сызу.
// Платаға тәуелсіз: компьютерде тексеруге болады.
#pragma once
#include <stdint.h>
#include "Stroke.h"

// ---- күн нөмірі (григориан күнтізбесі, жергілікті күн) ----
static inline int32_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int)doe - 719468;
}

// ---- достық деңгейі ----
#define LV_N 8
static const uint32_t LV_XP[LV_N] = {0, 30, 100, 250, 500, 1000, 2000, 4000};
static inline int lvOf(uint32_t xp) {            // 0..LV_N-1
  int l = 0;
  for (int i = 0; i < LV_N; i++) if (xp >= LV_XP[i]) l = i;
  return l;
}
static inline float lvProgress(uint32_t xp) {    // 0..1 келесі деңгейге дейін
  int l = lvOf(xp);
  if (l + 1 >= LV_N) return 1.0f;
  return (float)(xp - LV_XP[l]) / (float)(LV_XP[l + 1] - LV_XP[l]);
}
static inline uint32_t lvNextXp(uint32_t xp) {
  int l = lvOf(xp);
  return l + 1 < LV_N ? LV_XP[l + 1] : LV_XP[LV_N - 1];
}

// ---- соңғы 7 күндегі фокус минуттары ----
struct DayLog { uint32_t day[7]; uint16_t mins[7]; };
static inline void dayAdd(DayLog &d, uint32_t today, uint16_t m) {
  int i = (int)(today % 7);
  if (d.day[i] != today) { d.day[i] = today; d.mins[i] = 0; }
  uint32_t v = (uint32_t)d.mins[i] + m;
  d.mins[i] = v > 65000 ? 65000 : (uint16_t)v;
}
static inline uint16_t dayGet(const DayLog &d, uint32_t today, int back) {   // back=0 бүгін
  uint32_t t = today - (uint32_t)back;
  int i = (int)(t % 7);
  return d.day[i] == t ? d.mins[i] : 0;
}
// Қатар күндер саны (ең көбі 7). Бүгін әлі фокус болмаса, кешеден санайды.
static inline int dayStreak(const DayLog &d, uint32_t today) {
  int s = 0, start = dayGet(d, today, 0) > 0 ? 0 : 1;
  for (int b = start; b < 7; b++) {
    if (dayGet(d, today, b) > 0) s++; else break;
  }
  return s;
}

// ---- таңбалы бүтін сан (температура): -99..999, ортасы cx,cy. Қайтарады: жалпы ені ----
template <class G>
static inline int strokeInt(G *g, int cx, int cy, int v, int dw, int dh, int th, uint16_t col) {
  bool neg = v < 0;
  if (neg) v = -v;
  if (v > 999) v = 999;
  int digs[3], n = 0;
  do { digs[n++] = v % 10; v /= 10; } while (v > 0 && n < 3);
  int gap = dw / 4, mw = neg ? dw * 3 / 5 : 0;
  int total = n * dw + (n - 1) * gap + (neg ? mw + gap : 0);
  int x = cx - total / 2, y = cy - dh / 2;
  if (neg) {
    StrokePath p; p.pt(0, 0); p.pt(1, 0);
    strokePoly(g, p, x + th / 2, cy, mw - th, 0, th, col);
    x += mw + gap;
  }
  for (int i = n - 1; i >= 0; i--) { strokeDigit(g, digs[i], x, y, dw, dh, th, col); x += dw + gap; }
  return total;
}

// ---- бүтін санды жұмсақ сызықты цифрлармен сызу (ортасы cx,cy) ----
template <class G>
static inline int strokeNumber(G *g, int cx, int cy, int value, int dw, int dh, int th, uint16_t col) {
  if (value < 0) value = 0;
  if (value > 9999) value = 9999;
  int digs[4], n = 0;
  do { digs[n++] = value % 10; value /= 10; } while (value > 0 && n < 4);
  int gap = dw / 4, total = n * dw + (n - 1) * gap;
  int x = cx - total / 2, y = cy - dh / 2;
  for (int i = n - 1; i >= 0; i--) { strokeDigit(g, digs[i], x, y, dw, dh, th, col); x += dw + gap; }
  return total;
}
