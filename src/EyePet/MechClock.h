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

template <class G> static inline void mcGear(G *g, int cx, int cy, int r, int teeth, float rot, uint16_t col, uint16_t dim) {
  for (int k = 0; k < 2; k++) {                                   // жұқа сақина (2 px)
    int rr = r - k;
    int steps = 6 * r / 2 + 16;
    for (int i = 0; i < steps; i++) {
      float a = 2 * SP_PI * i / steps;
      g->fillCircle(cx + (int)lroundf(cosf(a) * rr), cy + (int)lroundf(sinf(a) * rr), 0, col);
    }
  }
  for (int j = 0; j < teeth; j++) {                               // тістер
    float a = rot + 2 * SP_PI * j / teeth;
    mcTaper(g, cx + cosf(a) * r, cy + sinf(a) * r, cx + cosf(a) * (r + 5), cy + sinf(a) * (r + 5), 2.2f, 1.4f, col);
  }
  for (int j = 0; j < 3; j++) {                                   // спицалар
    float a = rot + 2 * SP_PI * j / 3;
    mcTaper(g, cx, cy, cx + cosf(a) * (r - 3), cy + sinf(a) * (r - 3), 1.2f, 1.2f, dim);
  }
  g->fillCircle(cx, cy, 3, col);
  g->fillCircle(cx, cy, 1, 0);
}

// hh,mm: жергілікті уақыт; sec: ағымдағы секунд + бөлшек (0..60); acc: акцент түсі; orange: секунд тілі; white: тілдер
template <class G>
static inline void mechClockDraw(G *g, int cx, int cy, int R, int hh, int mm, float sec, int day, uint32_t now,
                                 uint16_t acc, uint16_t white, uint16_t orange) {
  uint16_t dimA = dim565(acc, 0.35f), faint = dim565(acc, 0.18f);
  // сыртқы жиек
  for (int k = 0; k < 2; k++) {
    int steps = 220;
    for (int i = 0; i < steps; i++) {
      float a = 2 * SP_PI * i / steps;
      g->fillCircle(cx + (int)lroundf(cosf(a) * (R - k)), cy + (int)lroundf(sinf(a) * (R - k)), 0, dimA);
    }
  }
  // минут сызықтары мен сағат батондары
  for (int i = 0; i < 60; i++) {
    float a = 2 * SP_PI * i / 60 - SP_PI / 2, c = cosf(a), s = sinf(a);
    if (i % 5 == 0) {
      if (i == 0) continue;                                      // 12-де қызғылт сары белгі
      mcTaper(g, cx + c * (R - 24), cy + s * (R - 24), cx + c * (R - 8), cy + s * (R - 8), 2.6f, 2.6f, white);
    } else {
      mcTaper(g, cx + c * (R - 13), cy + s * (R - 13), cx + c * (R - 8), cy + s * (R - 8), 0.6f, 0.6f, dimA);
    }
  }
  g->fillTriangle(cx, cy - R + 8, cx - 7, cy - R + 25, cx + 7, cy - R + 25, orange);   // 12 белгісі
  // күн терезесі (3 сағат тұсында)
  int wx = cx + R - 70, wy = cy - 12;
  g->fillRoundRect(wx, wy, 44, 24, 6, faint);
  g->drawRoundRect(wx, wy, 44, 24, 6, dimA);
  strokeNumber(g, wx + 22, wy + 12, day, 8, 13, 2, white);
  // тістегершіктер (6 сағат тұсында): бір-біріне іліседі, қарама-қарсы айналады
  float th = now / 2200.0f;
  int gax = cx - 24, gay = cy + 66, ra = 22, na = 12;
  int gbx = cx + 26, gby = cy + 73, rb = 14, nb = 8;
  float dxg = gbx - gax, dyg = gby - gay, ang = atan2f(dyg, dxg);
  mcGear(g, gax, gay, ra, na, th, acc, dimA);
  // B тістегершік: іліскен тіс аралығына түсу үшін жартылай қадам ығысу
  float thB = ang + SP_PI - (th - ang) * (float)na / nb + SP_PI / nb;
  mcGear(g, gbx, gby, rb, nb, thB, acc, dimA);
  // сағат және минут тілі (дофин пішіні)
  float am = 2 * SP_PI * (mm + sec / 60.0f) / 60.0f - SP_PI / 2;
  float ah = 2 * SP_PI * ((hh % 12) + mm / 60.0f) / 12.0f - SP_PI / 2;
  float lh = R * 0.50f, lm = R * 0.80f;
  mcTaper(g, cx - cosf(ah) * 10, cy - sinf(ah) * 10, cx + cosf(ah) * lh, cy + sinf(ah) * lh, 5.5f, 1.6f, white);
  mcTaper(g, cx + cosf(ah) * lh * 0.25f, cy + sinf(ah) * lh * 0.25f, cx + cosf(ah) * lh * 0.82f, cy + sinf(ah) * lh * 0.82f, 1.8f, 1.0f, acc);
  mcTaper(g, cx - cosf(am) * 12, cy - sinf(am) * 12, cx + cosf(am) * lm, cy + sinf(am) * lm, 4.2f, 1.2f, white);
  mcTaper(g, cx + cosf(am) * lm * 0.25f, cy + sinf(am) * lm * 0.25f, cx + cosf(am) * lm * 0.88f, cy + sinf(am) * lm * 0.88f, 1.4f, 0.8f, acc);
  // секунд тілі: ұзын жұқа тіл + қарсы салмақ
  float as = 2 * SP_PI * sec / 60.0f - SP_PI / 2, cs = cosf(as), ss = sinf(as);
  mcTaper(g, cx - cs * 26, cy - ss * 26, cx + cs * (R - 6), cy + ss * (R - 6), 1.2f, 0.6f, orange);
  g->fillCircle((int)(cx - cs * 26), (int)(cy - ss * 26), 4, orange);
  // орталық қалпақша
  g->fillCircle(cx, cy, 7, white);
  g->fillCircle(cx, cy, 4, 0);
  g->fillCircle(cx, cy, 2, orange);
}
