// Text.h - қазақша мәтін (UTF-8) KzFont.h қарпімен, антиалиас. Платаға тәуелсіз: компьютерде тексеруге болады.
#pragma once
#include <stdint.h>
#include <string.h>
#include "KzFont.h"

enum { KZ_LEFT = 0, KZ_CENTER = 1, KZ_RIGHT = 2 };

// UTF-8 жолынан келесі кодты алады, көрсеткішті жылжытады
static inline uint32_t kzNext(const char *&s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F);
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) { uint32_t r = ((c & 0x0F) << 12) | (((uint8_t)s[0] & 0x3F) << 6) | ((uint8_t)s[1] & 0x3F); s += 2; return r; }
  return '?';
}
static inline const KzGlyph *kzFind(const KzFontT &f, uint32_t cp) {
  int lo = 0, hi = (int)f.n - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (f.g[mid].cp == cp) return &f.g[mid];
    if (f.g[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
  }
  return nullptr;
}
static inline int kzWidth(const KzFontT &f, const char *s) {
  int w = 0;
  while (*s) { const KzGlyph *g = kzFind(f, kzNext(s)); if (!g) g = kzFind(f, '?'); if (g) w += g->adv; }
  return w;
}
static inline uint16_t kzBlend(uint16_t d, uint16_t s, uint8_t a) {
  uint32_t a5 = a >> 3;
  uint32_t sv = (s | ((uint32_t)s << 16)) & 0x07E0F81F, dv = (d | ((uint32_t)d << 16)) & 0x07E0F81F;
  uint32_t r = (((sv - dv) * a5 >> 5) + dv) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}
// Мәтінді сызады. x - туралау нүктесі, y - жолдың жоғарғы жиегі. Қайтарады: ені.
template <class G>
static inline int kzDraw(G *cv, const KzFontT &f, int x, int y, const char *s, uint16_t col, int align = KZ_LEFT) {
  int tw = kzWidth(f, s);
  int px = align == KZ_CENTER ? x - tw / 2 : (align == KZ_RIGHT ? x - tw : x);
  uint16_t *fb = cv->getFramebuffer();
  int W = cv->width(), H = cv->height();
  int base = y + f.asc;
  while (*s) {
    const KzGlyph *g = kzFind(f, kzNext(s));
    if (!g) g = kzFind(f, '?');
    if (!g) continue;
    if (g->w) {
      const uint8_t *bm = f.bm + g->off;
      for (int j = 0; j < g->h; j++) {
        int yy = base + g->yo + j;
        if (yy < 0 || yy >= H) continue;
        for (int i = 0; i < g->w; i++) {
          uint8_t a = bm[j * g->w + i];
          if (!a) continue;
          int xx = px + g->xo + i;
          if (xx < 0 || xx >= W) continue;
          uint16_t &d = fb[yy * W + xx];
          d = a > 250 ? col : kzBlend(d, col, a);
        }
      }
    }
    px += g->adv;
  }
  return tw;
}
