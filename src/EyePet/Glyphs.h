// Glyphs.h - минимал сызықты белгілер (эмоция мен ауа райына). Бір түсті: тек акцент түсі.
// Әр функция (x, y) сол жоғарғы бұрышқа s x s шаршы ішіне салады. Stroke.h қолданылады.
#pragma once
#include "Stroke.h"

static inline int glyphTh(int s) { int t = s / 9; return t < 2 ? 2 : t; }

template <class G> static inline void glyphPath(G *g, StrokePath &p, int x, int y, int s, uint16_t col) {
  int th = glyphTh(s), m = th / 2 + 1;
  strokePoly(g, p, x + m, y + m, s - 2 * m, s - 2 * m, th, col);
}

template <class G> static inline void glyphZ(G *g, int x, int y, int s, uint16_t col) {
  StrokePath p; p.pt(0, 0); p.pt(1, 0); p.pt(0, 1); p.pt(1, 1);
  glyphPath(g, p, x, y, s, col);
}
template <class G> static inline void glyphExclaim(G *g, int x, int y, int s, uint16_t col) {
  StrokePath p; p.pt(.5f, 0); p.pt(.5f, .6f);
  glyphPath(g, p, x, y, s, col);
  g->fillCircle(x + s / 2, y + s - glyphTh(s), glyphTh(s) * 6 / 10 + 1, col);
}
template <class G> static inline void glyphQuestion(G *g, int x, int y, int s, uint16_t col) {
  StrokePath p;
  p.arc(.5f, .3f, .34f, .28f, 1.05f * SP_PI, 2.4f * SP_PI, 12); p.pt(.5f, .68f);
  glyphPath(g, p, x, y, s, col);
  g->fillCircle(x + s / 2, y + s - glyphTh(s), glyphTh(s) * 6 / 10 + 1, col);
}
template <class G> static inline void glyphHeart(G *g, int x, int y, int s, uint16_t col) {
  StrokePath p;
  for (int i = 0; i <= 36; i++) {
    float t = 2 * SP_PI * i / 36;
    float hx = 16 * powf(sinf(t), 3);
    float hy = 13 * cosf(t) - 5 * cosf(2 * t) - 2 * cosf(3 * t) - cosf(4 * t);
    p.pt(hx / 34.0f + .5f, (12.5f - hy) / 30.0f);
  }
  glyphPath(g, p, x, y, s, col);
}
template <class G> static inline void glyphNote(G *g, int x, int y, int s, uint16_t col) {
  StrokePath a, b, c;
  a.pt(.72f, .1f); a.pt(.72f, .78f);
  b.arc(.5f, .8f, .22f, .14f, 0, 2 * SP_PI, 12);
  c.bez(.72f, .1f, .98f, .3f, .92f, .56f, 8);
  glyphPath(g, a, x, y, s, col); glyphPath(g, b, x, y, s, col); glyphPath(g, c, x, y, s, col);
}
template <class G> static inline void glyphSparkle(G *g, int x, int y, int s, uint16_t col) {
  StrokePath p;
  p.pt(.5f, 0); p.pt(.58f, .42f); p.pt(1, .5f); p.pt(.58f, .58f); p.pt(.5f, 1);
  p.pt(.42f, .58f); p.pt(0, .5f); p.pt(.42f, .42f); p.pt(.5f, 0);
  glyphPath(g, p, x, y, s, col);
}
template <class G> static inline void glyphTear(G *g, int x, int y, int s, uint16_t col) {
  StrokePath p;
  p.pt(.5f, 0); p.pt(.2f, .56f); p.arc(.5f, .68f, .32f, .3f, SP_PI, 0, 14); p.pt(.5f, 0);
  glyphPath(g, p, x, y, s, col);
}
template <class G> static inline void glyphSun(G *g, int x, int y, int s, uint16_t col) {
  StrokePath c; c.arc(.5f, .5f, .22f, .22f, 0, 2 * SP_PI, 16);
  glyphPath(g, c, x, y, s, col);
  for (int k = 0; k < 8; k++) {
    float a = k * SP_PI / 4;
    StrokePath r; r.pt(.5f + .36f * cosf(a), .5f + .36f * sinf(a)); r.pt(.5f + .5f * cosf(a), .5f + .5f * sinf(a));
    glyphPath(g, r, x, y, s, col);
  }
}
template <class G> static inline void glyphMoon(G *g, int x, int y, int s, uint16_t col) {
  // орақ ай: сыртқы шеңбердің C2 ішіне түспеген бөлігі + ішкі шеңбердің C1 ішіндегі бөлігі
  const float c1x = .46f, c1y = .5f, r1 = .46f, c2x = .72f, c2y = .4f, r2 = .38f;
  StrokePath o, i;
  for (int k = 0; k <= 40; k++) {
    float a = 2 * SP_PI * k / 40, px = c1x + r1 * cosf(a), py = c1y + r1 * sinf(a);
    float dx = px - c2x, dy = py - c2y;
    if (dx * dx + dy * dy > r2 * r2) o.pt(px, py);
  }
  for (int k = 0; k <= 40; k++) {
    float a = 2 * SP_PI * k / 40, px = c2x + r2 * cosf(a), py = c2y + r2 * sinf(a);
    float dx = px - c1x, dy = py - c1y;
    if (dx * dx + dy * dy < r1 * r1) i.pt(px, py);
  }
  glyphPath(g, o, x, y, s, col); glyphPath(g, i, x, y, s, col);
}
template <class G> static inline void glyphCloud(G *g, int x, int y, int s, uint16_t col) {
  StrokePath p;
  p.pt(.26f, .84f); p.pt(.78f, .84f);
  p.arc(.78f, .63f, .21f, .21f, .5f * SP_PI, -.5f * SP_PI, 10);
  p.arc(.52f, .42f, .26f, .26f, 0, -SP_PI, 14);
  p.arc(.26f, .63f, .21f, .21f, -.5f * SP_PI, -1.5f * SP_PI, 10);
  glyphPath(g, p, x, y, s, col);
}
template <class G> static inline void glyphFog(G *g, int x, int y, int s, uint16_t col) {
  const float ys[3] = {.25f, .5f, .75f}, x0[3] = {.1f, 0.f, .2f}, x1[3] = {.9f, 1.f, .8f};
  for (int k = 0; k < 3; k++) {
    StrokePath r; r.pt(x0[k], ys[k]); r.pt(x1[k], ys[k]);
    glyphPath(g, r, x, y, s, col);
  }
}
template <class G> static inline void glyphSnow(G *g, int x, int y, int s, uint16_t col) {
  for (int k = 0; k < 3; k++) {
    float a = k * SP_PI / 3;
    StrokePath r; r.pt(.5f + .5f * cosf(a), .5f + .5f * sinf(a)); r.pt(.5f - .5f * cosf(a), .5f - .5f * sinf(a));
    glyphPath(g, r, x, y, s, col);
  }
}
