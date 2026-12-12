// Motion.h - бүкіл интерфейс үшін бір қозғалыс заңы: баяулап тоқтайтын (ease-out cubic), 9 кадрлық ауысу.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define MO_STEPS 9                                         // ауысу кадрларының саны
static inline float moEase(float t) {                      // 0..1 -> 0..1, соңына қарай баяулайды
  if (t <= 0) return 0;
  if (t >= 1) return 1;
  float u = 1.0f - t;
  return 1.0f - u * u * u;
}
// RGB565 түсін f/256 есе күңгірттейді (бүтін сандармен, жылдам)
static inline uint16_t moDim(uint16_t p, int f256) {
  if (!p) return 0;
  int r = (((p >> 11) & 31) * f256) >> 8, g = (((p >> 5) & 63) * f256) >> 8, b = ((p & 31) * f256) >> 8;
  return (uint16_t)((r << 11) | (g << 5) | b);
}
// Бүкіл кадрды f (0..1) есе күңгірттейді: карточка/бет жұмсақ пайда болуы үшін
static inline void moFade(uint16_t *fb, size_t n, float f) {
  if (f >= 0.995f) return;
  int f256 = (int)(f * 256.0f); if (f256 < 0) f256 = 0;
  for (size_t i = 0; i < n; i++) fb[i] = moDim(fb[i], f256);
}
// src кадрын орталықтан sc есе кішірейтіп/үлкейтіп, f есе күңгірттеп dst-ке салады (жақын көрші)
static inline void moZoom(uint16_t *dst, const uint16_t *src, int w, int h, float sc, float f) {
  memset(dst, 0, (size_t)w * h * 2);
  int ow = (int)(w * sc), oh = (int)(h * sc);
  if (ow < 2 || oh < 2) return;
  int x0 = (w - ow) / 2, y0 = (h - oh) / 2, f256 = (int)(f * 256.0f);
  if (f256 > 256) f256 = 256;
  for (int y = 0; y < oh; y++) {
    int sy = y * h / oh;
    const uint16_t *sr = src + (size_t)sy * w;
    uint16_t *dr = dst + (size_t)(y0 + y) * w + x0;
    for (int x = 0; x < ow; x++) dr[x] = moDim(sr[x * w / ow], f256);
  }
}
