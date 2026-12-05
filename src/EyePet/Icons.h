// Icons.h - минимал сызықты иконалар (Glyphs.h-қа қосымша). Әрқайсысы (x, y) сол жоғарғы бұрышқа s x s шаршы ішіне.
#pragma once
#include "Glyphs.h"

template <class G> static inline void icoClock(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o, a, b;
  o.arc(.5f, .5f, .46f, .46f, 0, 2 * SP_PI, 28);
  a.pt(.5f, .5f); a.pt(.5f, .24f);
  b.pt(.5f, .5f); b.pt(.68f, .62f);
  glyphPath(g, o, x, y, s, c); glyphPath(g, a, x, y, s, c); glyphPath(g, b, x, y, s, c);
}
template <class G> static inline void icoFocus(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o, i;
  o.arc(.5f, .5f, .46f, .46f, 0, 2 * SP_PI, 28);
  i.arc(.5f, .5f, .24f, .24f, 0, 2 * SP_PI, 20);
  glyphPath(g, o, x, y, s, c); glyphPath(g, i, x, y, s, c);
  g->fillCircle(x + s / 2, y + s / 2, glyphTh(s) / 2 + 1, c);
}
template <class G> static inline void icoTimer(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o, a, b, h;
  o.arc(.5f, .58f, .38f, .38f, 0, 2 * SP_PI, 26);
  a.pt(.5f, .06f); a.pt(.5f, .2f);
  b.pt(.38f, .06f); b.pt(.62f, .06f);
  h.pt(.5f, .58f); h.pt(.5f, .36f);
  glyphPath(g, o, x, y, s, c); glyphPath(g, a, x, y, s, c); glyphPath(g, b, x, y, s, c); glyphPath(g, h, x, y, s, c);
}
template <class G> static inline void icoBreathe(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o, m, i;
  o.arc(.5f, .5f, .46f, .46f, 0, 2 * SP_PI, 28);
  m.arc(.5f, .5f, .30f, .30f, 0, 2 * SP_PI, 22);
  i.arc(.5f, .5f, .14f, .14f, 0, 2 * SP_PI, 14);
  glyphPath(g, o, x, y, s, c); glyphPath(g, m, x, y, s, c); glyphPath(g, i, x, y, s, c);
}
template <class G> static inline void icoGame(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o, h, v;
  o.arc(.5f, .5f, .48f, .32f, 0, 2 * SP_PI, 30);
  h.pt(.18f, .5f); h.pt(.40f, .5f);
  v.pt(.29f, .38f); v.pt(.29f, .62f);
  glyphPath(g, o, x, y, s, c); glyphPath(g, h, x, y, s, c); glyphPath(g, v, x, y, s, c);
  g->fillCircle(x + s * 66 / 100, y + s * 42 / 100, glyphTh(s) / 2 + 1, c);
  g->fillCircle(x + s * 78 / 100, y + s * 56 / 100, glyphTh(s) / 2 + 1, c);
}
template <class G> static inline void icoBars(G *g, int x, int y, int s, uint16_t c) {
  const float xs[3] = {.2f, .5f, .8f}, ts[3] = {.55f, .12f, .38f};
  for (int k = 0; k < 3; k++) { StrokePath p; p.pt(xs[k], .92f); p.pt(xs[k], ts[k]); glyphPath(g, p, x, y, s, c); }
}
template <class G> static inline void icoQr(G *g, int x, int y, int s, uint16_t c) {
  const float ox[3] = {0, .6f, 0}, oy[3] = {0, 0, .6f};
  for (int k = 0; k < 3; k++) {
    StrokePath p; p.pt(ox[k], oy[k]); p.pt(ox[k] + .4f, oy[k]); p.pt(ox[k] + .4f, oy[k] + .4f); p.pt(ox[k], oy[k] + .4f); p.pt(ox[k], oy[k]);
    glyphPath(g, p, x, y, s, c);
  }
  int d = glyphTh(s) / 2 + 1;
  g->fillCircle(x + s * 72 / 100, y + s * 72 / 100, d, c);
  g->fillCircle(x + s * 90 / 100, y + s * 90 / 100, d, c);
  g->fillCircle(x + s * 90 / 100, y + s * 66 / 100, d, c);
}
template <class G> static inline void icoGear(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o; o.arc(.5f, .5f, .2f, .2f, 0, 2 * SP_PI, 18);
  glyphPath(g, o, x, y, s, c);
  for (int k = 0; k < 6; k++) {
    float a = k * SP_PI / 3 + SP_PI / 6;
    StrokePath r; r.pt(.5f + .3f * cosf(a), .5f + .3f * sinf(a)); r.pt(.5f + .46f * cosf(a), .5f + .46f * sinf(a));
    glyphPath(g, r, x, y, s, c);
  }
}
template <class G> static inline void icoSliders(G *g, int x, int y, int s, uint16_t c) {
  const float ys[3] = {.22f, .5f, .78f}, ks[3] = {.3f, .7f, .45f};
  for (int k = 0; k < 3; k++) {
    StrokePath p; p.pt(.04f, ys[k]); p.pt(.96f, ys[k]); glyphPath(g, p, x, y, s, c);
    g->fillCircle(x + (int)(s * ks[k]), y + (int)(s * ys[k]), s / 9 + 2, c);
  }
}
template <class G> static inline void icoBt(G *g, int x, int y, int s, uint16_t c) {
  StrokePath p;
  p.pt(.25f, .28f); p.pt(.75f, .72f); p.pt(.5f, .94f); p.pt(.5f, .06f); p.pt(.75f, .28f); p.pt(.25f, .72f);
  glyphPath(g, p, x, y, s, c);
}
template <class G> static inline void icoWifi(G *g, int x, int y, int s, uint16_t c) {
  const float rr[3] = {.78f, .52f, .26f};
  for (int k = 0; k < 3; k++) { StrokePath p; p.arc(.5f, .88f, rr[k], rr[k], 1.27f * SP_PI, 1.73f * SP_PI, 12); glyphPath(g, p, x, y, s, c); }
  g->fillCircle(x + s / 2, y + s * 88 / 100, glyphTh(s) / 2 + 1, c);
}
template <class G> static inline void icoSpeaker(G *g, int x, int y, int s, uint16_t c, bool mute) {
  StrokePath p;
  p.pt(.08f, .4f); p.pt(.28f, .4f); p.pt(.52f, .2f); p.pt(.52f, .8f); p.pt(.28f, .6f); p.pt(.08f, .6f); p.pt(.08f, .4f);
  glyphPath(g, p, x, y, s, c);
  if (mute) {
    StrokePath a, b; a.pt(.7f, .38f); a.pt(.95f, .62f); b.pt(.95f, .38f); b.pt(.7f, .62f);
    glyphPath(g, a, x, y, s, c); glyphPath(g, b, x, y, s, c);
  } else {
    StrokePath a, b; a.arc(.52f, .5f, .24f, .24f, -.32f * SP_PI, .32f * SP_PI, 8); b.arc(.52f, .5f, .44f, .44f, -.32f * SP_PI, .32f * SP_PI, 10);
    glyphPath(g, a, x, y, s, c); glyphPath(g, b, x, y, s, c);
  }
}
template <class G> static inline void icoEyes(G *g, int x, int y, int s, uint16_t c) {
  g->fillCircle(x + s * 30 / 100, y + s / 2, s / 7 + 1, c);
  g->fillCircle(x + s * 70 / 100, y + s / 2, s / 7 + 1, c);
}
// батарея: ішіндегі толтыру pct (0..100) бойынша
template <class G> static inline void icoBattery(G *g, int x, int y, int s, uint16_t c, int pct) {
  StrokePath p; p.pt(.04f, .3f); p.pt(.86f, .3f); p.pt(.86f, .7f); p.pt(.04f, .7f); p.pt(.04f, .3f);
  glyphPath(g, p, x, y, s, c);
  StrokePath t; t.pt(.95f, .44f); t.pt(.95f, .56f); glyphPath(g, t, x, y, s, c);
  if (pct > 0) {
    int fw = (int)((s * 66 / 100) * (pct > 100 ? 100 : pct) / 100);
    if (fw > 1) g->fillRoundRect(x + s * 12 / 100, y + s * 38 / 100, fw, s * 24 / 100, 2, c);
  }
}

// 3D куб (3D Pip қолданбасы)
template <class G> static inline void icoCube(G *g, int x, int y, int s, uint16_t c) {
  StrokePath t; t.pt(.5f, .08f); t.pt(.9f, .3f); t.pt(.9f, .72f); t.pt(.5f, .94f); t.pt(.1f, .72f); t.pt(.1f, .3f); t.pt(.5f, .08f);
  glyphPath(g, t, x, y, s, c);
  StrokePath a; a.pt(.1f, .3f); a.pt(.5f, .52f); a.pt(.9f, .3f);
  glyphPath(g, a, x, y, s, c);
  StrokePath b; b.pt(.5f, .52f); b.pt(.5f, .94f);
  glyphPath(g, b, x, y, s, c);
}

// Жүктеу: төмен жебе науаға
template <class G> static inline void icoDownload(G *g, int x, int y, int s, uint16_t c) {
  StrokePath a; a.pt(.5f, .08f); a.pt(.5f, .64f);
  glyphPath(g, a, x, y, s, c);
  StrokePath h; h.pt(.25f, .42f); h.pt(.5f, .68f); h.pt(.75f, .42f);
  glyphPath(g, h, x, y, s, c);
  StrokePath t; t.pt(.12f, .72f); t.pt(.12f, .92f); t.pt(.88f, .92f); t.pt(.88f, .72f);
  glyphPath(g, t, x, y, s, c);
}

// Деңгей өлшегіш: сақина ішінде көпіршік
template <class G> static inline void icoLevel(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o; o.arc(.5f, .5f, .46f, .46f, 0, 2 * SP_PI, 28);
  glyphPath(g, o, x, y, s, c);
  g->fillCircle(x + s * 6 / 10, y + s * 4 / 10, s / 11 + 1, c);
}

// Фонарь: корпус және жарық сәулелері
template <class G> static inline void icoTorch(G *g, int x, int y, int s, uint16_t c) {
  StrokePath h; h.pt(.24f, .10f); h.pt(.76f, .10f); h.pt(.64f, .40f); h.pt(.36f, .40f); h.pt(.24f, .10f);
  glyphPath(g, h, x, y, s, c);
  StrokePath b; b.pt(.36f, .40f); b.pt(.36f, .94f); b.pt(.64f, .94f); b.pt(.64f, .40f);
  glyphPath(g, b, x, y, s, c);
}
template <class G> static inline void icoCalc(G *g, int x, int y, int s, uint16_t c) {
  StrokePath b; b.pt(.16f, .06f); b.pt(.84f, .06f); b.pt(.84f, .94f); b.pt(.16f, .94f); b.pt(.16f, .06f);
  glyphPath(g, b, x, y, s, c);
  StrokePath d; d.pt(.32f, .28f); d.pt(.68f, .28f);
  glyphPath(g, d, x, y, s, c);
  for (int r = 0; r < 2; r++) for (int q = 0; q < 2; q++) g->fillCircle(x + (int)(s * (q ? .66f : .34f)), y + (int)(s * (.56f + r * .22f)), 2, c);
}
template <class G> static inline void icoStopwatch(G *g, int x, int y, int s, uint16_t c) {
  StrokePath o, h, b;
  o.arc(.5f, .56f, .40f, .40f, 0, 2 * SP_PI, 26);
  h.pt(.5f, .56f); h.pt(.72f, .38f);
  b.pt(.40f, .06f); b.pt(.60f, .06f);
  glyphPath(g, o, x, y, s, c); glyphPath(g, h, x, y, s, c); glyphPath(g, b, x, y, s, c);
}
