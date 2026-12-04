// Stroke.h - жұқа, жұмсақ ұштары бар сандар (стандартты 5x7 қаріптің орнына).
// Әр сан бірлік тордағы сызықтардан тұрады (x: 0..1 ені, y: 0..1 биіктігі), сызық жуандығы th пиксель.
// Тек g->fillCircle(x, y, r, color) қолданады, сондықтан компьютерде де тексеруге болады.
#pragma once
#include <stdint.h>
#include <math.h>

struct StrokePath {
  float x[72], y[72];
  int n = 0;
  void clear() { n = 0; }
  void pt(float px, float py) { if (n < 72) { x[n] = px; y[n] = py; n++; } }
  // эллипс доғасы: центр (cx,cy), радиус (rx,ry), бұрыш a0..a1 (радиан, y төмен қарай)
  void arc(float cx, float cy, float rx, float ry, float a0, float a1, int steps) {
    for (int i = 0; i <= steps; i++) {
      float a = a0 + (a1 - a0) * i / steps;
      pt(cx + rx * cosf(a), cy + ry * sinf(a));
    }
  }
  void bez(float x0, float y0, float x1, float y1, float x2, float y2, int steps) {
    for (int i = 0; i <= steps; i++) {
      float t = (float)i / steps, u = 1 - t;
      pt(u * u * x0 + 2 * u * t * x1 + t * t * x2, u * u * y0 + 2 * u * t * y1 + t * t * y2);
    }
  }
  void flip() { for (int i = 0; i < n; i++) { x[i] = 1 - x[i]; y[i] = 1 - y[i]; } }  // 180° бұру (6 -> 9)
};

#define SP_PI 3.14159265f

// RGB565 түсін f (0..1) есе күңгірттейді
static inline uint16_t dim565(uint16_t c, float f) {
  uint16_t r = (uint16_t)(((c >> 11) & 31) * f);
  uint16_t g = (uint16_t)(((c >> 5) & 63) * f);
  uint16_t b = (uint16_t)((c & 31) * f);
  return (r << 11) | (g << 5) | b;
}


// Бір санның сызықтарын path-қа салады. Қайтарады: жол саны (кейбір сандар 2 сызықтан тұрады, 2-ші path2-де).
static inline void strokeBuild(int d, StrokePath &a, StrokePath &b) {
  a.clear(); b.clear();
  switch (d) {
    case 0:
      a.arc(.5f, .30f, .5f, .30f, SP_PI, 2 * SP_PI, 14);
      a.arc(.5f, .70f, .5f, .30f, 0, SP_PI, 14);
      a.pt(0.0f, .30f);
      break;
    case 1: a.pt(.12f, .20f); a.pt(.55f, 0); a.pt(.55f, 1); break;
    case 2:
      a.arc(.5f, .28f, .48f, .28f, 1.05f * SP_PI, 2 * SP_PI + 0.45f, 14);
      a.pt(.02f, 1); a.pt(1, 1);
      break;
    case 3:
      a.arc(.5f, .25f, .44f, .25f, 1.1f * SP_PI, 2.5f * SP_PI, 12);
      a.arc(.5f, .75f, .5f, .25f, 1.5f * SP_PI, 2.9f * SP_PI, 12);
      break;
    case 4: a.pt(.75f, 1); a.pt(.75f, 0); a.pt(0, .68f); a.pt(1, .68f); break;
    case 5:
      a.pt(.92f, 0); a.pt(.12f, 0); a.pt(.05f, .46f);
      a.arc(.5f, .72f, .5f, .28f, 1.2f * SP_PI, 2.8f * SP_PI, 14);
      break;
    case 6:
      a.bez(.9f, .04f, .08f, .12f, 0, .69f, 10);
      b.arc(.5f, .69f, .5f, .31f, SP_PI, 3 * SP_PI, 20);
      break;
    case 7: a.pt(0, 0); a.pt(1, 0); a.pt(.35f, 1); break;
    case 8:
      a.arc(.5f, .26f, .42f, .26f, 0, 2 * SP_PI, 20);
      b.arc(.5f, .74f, .5f, .26f, 0, 2 * SP_PI, 20);
      break;
    case 9:
      a.bez(.9f, .04f, .08f, .12f, 0, .69f, 10);
      b.arc(.5f, .69f, .5f, .31f, SP_PI, 3 * SP_PI, 20);
      a.flip(); b.flip();
      break;
  }
}

template <class G>
static inline void strokePoly(G *g, const StrokePath &p, int x0, int y0, int w, int h, int th, uint16_t col) {
  if (p.n < 1) return;
  int r = th / 2; if (r < 1) r = 1;
  float step = th / 3.0f; if (step < 1.0f) step = 1.0f;
  float px = x0 + p.x[0] * w, py = y0 + p.y[0] * h;
  g->fillCircle((int)(px + .5f), (int)(py + .5f), r, col);
  for (int i = 1; i < p.n; i++) {
    float qx = x0 + p.x[i] * w, qy = y0 + p.y[i] * h;
    float dx = qx - px, dy = qy - py, len = sqrtf(dx * dx + dy * dy);
    int k = (int)(len / step);
    for (int j = 1; j <= k; j++) g->fillCircle((int)(px + dx * j / k + .5f), (int)(py + dy * j / k + .5f), r, col);
    if (k == 0) g->fillCircle((int)(qx + .5f), (int)(qy + .5f), r, col);
    px = qx; py = qy;
  }
}

// Бір сан: сол жоғарғы бұрыш (x,y), ені w, биіктігі h
template <class G>
static inline void strokeDigit(G *g, int d, int x, int y, int w, int h, int th, uint16_t col) {
  if (d < 0 || d > 9) return;
  StrokePath a, b;
  strokeBuild(d, a, b);
  // сызық жуандығының жартысы шеттен шықпауы үшін ішке қарай жылжыту
  int ix = x + th / 2, iy = y + th / 2, iw = w - th, ih = h - th;
  strokePoly(g, a, ix, iy, iw, ih, th, col);
  strokePoly(g, b, ix, iy, iw, ih, th, col);
}

// "HH:MM" жолын (cx, cy) ортасына салады. dw/dh = сан ені/биіктігі, th = жуандық.
// Қайтарады: жалпы ені.
template <class G>
static inline int strokeTime(G *g, int cx, int cy, int dw, int dh, int th, uint16_t col, int hh, int mm) {
  int gap = dw / 4, colonW = th * 2;
  int total = 4 * dw + 2 * gap + gap * 2 + colonW;
  int x = cx - total / 2, y = cy - dh / 2;
  int digits[4] = {hh / 10, hh % 10, mm / 10, mm % 10};
  strokeDigit(g, digits[0], x, y, dw, dh, th, col); x += dw + gap;
  strokeDigit(g, digits[1], x, y, dw, dh, th, col); x += dw + gap;
  int r = th / 2 + 1;
  g->fillCircle(x + colonW / 2, cy - dh / 6, r, col);
  g->fillCircle(x + colonW / 2, cy + dh / 6, r, col);
  x += colonW + gap;
  strokeDigit(g, digits[2], x, y, dw, dh, th, col); x += dw + gap;
  strokeDigit(g, digits[3], x, y, dw, dh, th, col);
  return total;
}
