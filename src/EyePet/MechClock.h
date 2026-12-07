// MechClock.h - механикалық сағат циферблаты: үздіксіз жүретін секунд тілі, айналатын тістегершіктер, күн терезесі.
// Платаға тәуелсіз (g->fillCircle, drawLine, fillTriangle), компьютерде тексеруге болады.
#pragma once
#include <stdint.h>
#include <math.h>
#include "Stroke.h"

// Қалыңдығы біртіндеп өзгеретін сызық: r0 басында, r1 соңында (тіл пішіні)
template <class G> static inline void mcTaper(G *g, float x0, float y0, float x1, float y1, float r0, float r1, uint16_t col) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  int n = (int)(len * 0.8f) + 2;
  for (int i = 0; i <= n; i++) {
    float t = (float)i / n, r = r0 + (r1 - r0) * t;
    g->fillCircle((int)lroundf(x0 + dx * t), (int)lroundf(y0 + dy * t), r < 1 ? 1 : (int)lroundf(r), col);
  }
}

template <class G> static inline void mcGear(G *g, int cx, int cy, int r, int teeth, float rot, uint16_t col, uint16_t dim, float k = 1.0f) {
  for (int kk = 0; kk < 2 + (k > 1.3f ? 1 : 0); kk++) {          // жұқа сақина (2-3 px)
    int rr = r - kk;
    int steps = 6 * r + 16;
    for (int i = 0; i < steps; i++) {
      float a = 2 * SP_PI * i / steps;
      g->fillCircle(cx + (int)lroundf(cosf(a) * rr), cy + (int)lroundf(sinf(a) * rr), 0, col);
    }
  }
  for (int j = 0; j < teeth; j++) {                               // тістер
    float a = rot + 2 * SP_PI * j / teeth;
    mcTaper(g, cx + cosf(a) * r, cy + sinf(a) * r, cx + cosf(a) * (r + 5 * k), cy + sinf(a) * (r + 5 * k), 2.2f * k, 1.4f * k, col);
  }
  for (int j = 0; j < 3; j++) {                                   // спицалар
    float a = rot + 2 * SP_PI * j / 3;
    mcTaper(g, cx, cy, cx + cosf(a) * (r - 3 * k), cy + sinf(a) * (r - 3 * k), 1.2f * k, 1.2f * k, dim);
  }
  g->fillCircle(cx, cy, (int)lroundf(3 * k), col);
  g->fillCircle(cx, cy, (int)lroundf(1 * k), 0);
}

// hh,mm: жергілікті уақыт; sec: ағымдағы секунд + бөлшек (0..60); acc: акцент түсі; orange: секунд тілі; white: тілдер
template <class G>
static inline void mechClockDraw(G *g, int cx, int cy, int R, int hh, int mm, float sec, int day, uint32_t now,
                                 uint16_t acc, uint16_t white, uint16_t orange) {
  const float k = R / 138.0f;                                     // 138 = базалық радиус (304x290 канвас)
  uint16_t dimA = dim565(acc, 0.35f), faint = dim565(acc, 0.18f);
  // сыртқы жиек
  for (int kk = 0; kk < 2 + (k > 1.3f ? 1 : 0); kk++) {
    int steps = (int)(220 * k);
    for (int i = 0; i < steps; i++) {
      float a = 2 * SP_PI * i / steps;
      g->fillCircle(cx + (int)lroundf(cosf(a) * (R - kk)), cy + (int)lroundf(sinf(a) * (R - kk)), 0, dimA);
    }
  }
  // минут сызықтары мен сағат батондары
  for (int i = 0; i < 60; i++) {
    float a = 2 * SP_PI * i / 60 - SP_PI / 2, c = cosf(a), s = sinf(a);
    if (i % 5 == 0) {
      if (i == 0) continue;                                      // 12-де қызғылт сары белгі
      mcTaper(g, cx + c * (R - 24 * k), cy + s * (R - 24 * k), cx + c * (R - 8 * k), cy + s * (R - 8 * k), 2.6f * k, 2.6f * k, white);
    } else {
      mcTaper(g, cx + c * (R - 13 * k), cy + s * (R - 13 * k), cx + c * (R - 8 * k), cy + s * (R - 8 * k), 0.6f * k, 0.6f * k, dimA);
    }
  }
  g->fillTriangle(cx, cy - R + (int)(8 * k), cx - (int)(7 * k), cy - R + (int)(25 * k), cx + (int)(7 * k), cy - R + (int)(25 * k), orange);   // 12 белгісі
  // күн терезесі (3 сағат тұсында)
  int ww = (int)(44 * k), wh = (int)(24 * k);
  int wx = cx + R - (int)(70 * k), wy = cy - (int)(12 * k);
  g->fillRoundRect(wx, wy, ww, wh, (int)(6 * k), faint);
  g->drawRoundRect(wx, wy, ww, wh, (int)(6 * k), dimA);
  strokeNumber(g, wx + ww / 2, wy + wh / 2, day, (int)(8 * k), (int)(13 * k), k > 1.3f ? 3 : 2, white);
  // тістегершіктер (6 сағат тұсында): бір-біріне іліседі, қарама-қарсы айналады
  float th = now / 2200.0f;
  int gax = cx - (int)(24 * k), gay = cy + (int)(66 * k), ra = (int)(22 * k), na = 12;
  int gbx = cx + (int)(26 * k), gby = cy + (int)(73 * k), rb = (int)(14 * k), nb = 8;
  float dxg = gbx - gax, dyg = gby - gay, ang = atan2f(dyg, dxg);
  mcGear(g, gax, gay, ra, na, th, acc, dimA, k);
  // B тістегершік: іліскен тіс аралығына түсу үшін жартылай қадам ығысу
  float thB = ang + SP_PI - (th - ang) * (float)na / nb + SP_PI / nb;
  mcGear(g, gbx, gby, rb, nb, thB, acc, dimA, k);
  // сағат және минут тілі (дофин пішіні)
  float am = 2 * SP_PI * (mm + sec / 60.0f) / 60.0f - SP_PI / 2;
  float ah = 2 * SP_PI * ((hh % 12) + mm / 60.0f) / 12.0f - SP_PI / 2;
  float lh = R * 0.50f, lm = R * 0.80f;
  mcTaper(g, cx - cosf(ah) * 10 * k, cy - sinf(ah) * 10 * k, cx + cosf(ah) * lh, cy + sinf(ah) * lh, 5.5f * k, 1.6f * k, white);
  mcTaper(g, cx + cosf(ah) * lh * 0.25f, cy + sinf(ah) * lh * 0.25f, cx + cosf(ah) * lh * 0.82f, cy + sinf(ah) * lh * 0.82f, 1.8f * k, 1.0f * k, acc);
  mcTaper(g, cx - cosf(am) * 12 * k, cy - sinf(am) * 12 * k, cx + cosf(am) * lm, cy + sinf(am) * lm, 4.2f * k, 1.2f * k, white);
  mcTaper(g, cx + cosf(am) * lm * 0.25f, cy + sinf(am) * lm * 0.25f, cx + cosf(am) * lm * 0.88f, cy + sinf(am) * lm * 0.88f, 1.4f * k, 0.8f * k, acc);
  // секунд тілі: ұзын жұқа тіл + қарсы салмақ
  float as = 2 * SP_PI * sec / 60.0f - SP_PI / 2, cs = cosf(as), ss = sinf(as);
  mcTaper(g, cx - cs * 26 * k, cy - ss * 26 * k, cx + cs * (R - 6 * k), cy + ss * (R - 6 * k), 1.2f * k, 0.6f * k, orange);
  g->fillCircle((int)(cx - cs * 26 * k), (int)(cy - ss * 26 * k), (int)lroundf(4 * k), orange);
  // орталық қалпақша
  g->fillCircle(cx, cy, (int)lroundf(7 * k), white);
  g->fillCircle(cx, cy, (int)lroundf(4 * k), 0);
  g->fillCircle(cx, cy, (int)lroundf(2 * k), orange);
}
