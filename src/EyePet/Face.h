// Face.h - кейіпкердің беті: көздер, эмоциялар, жыпылықтау, жарық дақ (glow).
// Платаға тәуелсіз: тек Arduino_GFX-тің сызу функцияларын қолданады.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#ifndef FACE_HOST_TEST
#include "Arduino_GFX_Library.h"
#endif
#include "Stroke.h"

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
// RGB565 түсін f есе күңгірттеу (0..1). AMOLED-та қара = өшіп тұрған пиксель.

enum Mood : uint8_t { M_NORMAL, M_HAPPY, M_SLEEPY, M_SURPRISED, M_SAD, M_DIZZY, M_YAWN, M_ANGRY, M_CURIOUS, M_LOVE, M_THINK, M_LAUGH, M_SCARED, M_COUNT };

// ew/eh: көз өлшемі, lid: қабақ жабуы, tilt: қабақ еңкіштігі, arc: ^ көз,
// pu: қарашық өлшемі, sm: күлкі (+) немесе мұң (-), mo: ауыз ашылуы,
// bl: беттің қызаруы, dz: айналған көз (спираль)
struct FaceParams { float ew, eh, lid, tilt, arc, pu, sm, mo, bl, dz; };

static const FaceParams MOODS[M_COUNT] = {
  {80, 112, 0,   0,   0, .34,  .2,  0,   0,  0},  // NORMAL
  {80, 112, 0,   0,   1, .34,  .95, .35, .7, 0},  // HAPPY
  {80,  96, .55, 0,   0, .30,  0,   0,   0,  0},  // SLEEPY
  {92, 132, 0,   0,   0, .16,  0,   1,   0,  0},  // SURPRISED
  {80, 112, .12, .55, 0, .40, -.8,  0,   0,  0},  // SAD
  {80, 112, 0,   0,   0, .30, -.1,  .2,  0,  1},  // DIZZY
  {80,  90, .5,  0,   0, .30,  0,   1,   0,  0},  // YAWN
  {84, 100, .30, -.50, 0, .30, -.40, 0,  .5, 0},  // ANGRY: қабағы түйілген, мұрны түйілген ренжу
  {88, 122, 0,   0,   0, .46,  .45, 0,   .25, 0}, // CURIOUS: үлкен қарашық, қызығу
  {80, 112, 0,   0,   0, .34,  .95, 0,   1,  0},  // LOVE: жүрек көз
  {70,  86, .18, .12, 0, .30,  0,   0,   0,  0},  // THINK: ойлану
  {80, 112, 0,   0,   1, .34,  .95, .9,  .9, 0},  // LAUGH: ашық ауызбен күлу
  {74, 128, 0,   0,   0, .14, -.50, 0,   0,  0},  // SCARED: қорқу
};
// Қосымша бейне: 0 жоқ, 1 жүрек көз, 2 ойлану нүктелері, 3 тер тамшысы
static const uint8_t MOOD_EM[M_COUNT] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 0, 3};

// RGB565 түсін ақ жаққа f (0..1) араластыру
static inline uint16_t lite565(uint16_t c, float f) {
  int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  r += (int)((31 - r) * f); g += (int)((63 - g) * f); b += (int)((31 - b) * f);
  return (uint16_t)((r << 11) | (g << 5) | b);
}
static const float SHAPE_W[4] = {1.0f, 1.15f, 1.3f, 0.8f};
static const float SHAPE_H[4] = {1.0f, 0.88f, 0.78f, 1.14f};

class Face {
 public:
  uint16_t colAcc = rgb565(127, 232, 255);    // көздің түсі
  uint16_t colBlush = rgb565(255, 143, 177);  // беттің қызаруы
  bool minimal = false;                       // минимал: қарашықсыз, ауызсыз
  bool glass = true;                          // шыны көз: жарқыраған жиек, қара шыны, жылжитын жарық нүкте
  bool glow = true;                           // көздің айналасындағы жұмсақ жарық
  uint8_t eyeShape = 0;                       // 0 жай, 1 дөңгелек, 2 кең, 3 биік
  uint8_t accessory = 0;                      // 0 жоқ, 1 көзілдірік, 2 қас, 3 шляпа, 4 құлаққап, 5 антенна, 6 бант

  void begin(uint32_t now) {
    cur = tgt = MOODS[M_NORMAL];
    last = now;
    nextBlink = now + 2000;
    nextGlance = now + 2500;
  }
  void setMood(Mood m, uint32_t ms, uint32_t now) {
    mood = m; tgt = MOODS[m]; em = MOOD_EM[m]; until = ms ? now + ms : 0;
  }
  Mood getMood() const { return mood; }
  void look(float x, float y) { tlx = clampf(x); tly = clampf(y); }
  void allowGlance(bool on) { glance = on; }
  void wink(uint32_t now) { winkT = now; }

  void update(uint32_t now) {
    float dt = (now - last) / 1000.0f;
    if (dt > 0.05f) dt = 0.05f;
    last = now;
    if (until && now > until) setMood(M_NORMAL, 0, now);

    if (glance && now > nextGlance) {
      tlx = ((rand() % 2000) / 1000.0f - 1.0f) * 0.8f;
      tly = ((rand() % 2000) / 1000.0f - 1.0f) * 0.5f;
      nextGlance = now + 2000 + rand() % 2500;
    }
    if (blinkT == 0 && now > nextBlink) { blinkT = now; nextBlink = now + 2500 + rand() % 3200; }
    blink = 1.0f;
    if (blinkT) {
      float p = (now - blinkT) / 180.0f;
      if (p >= 1.0f) blinkT = 0; else blink = 1.0f - 0.92f * sinf(p * 3.14159f);
    }
    wk = 1.0f;
    if (winkT) {
      float p = (now - winkT) / 400.0f;
      if (p >= 1.0f) winkT = 0; else wk = 1.0f - 0.92f * sinf(p * 3.14159f);
    }
    float k = 1.0f - expf(-dt * 9.0f);
    float *c = (float *)&cur;
    const float *t = (const float *)&tgt;
    for (int i = 0; i < 10; i++) c[i] += (t[i] - c[i]) * k;
    lx += (tlx - lx) * k * 0.6f;
    ly += (tly - ly) * k * 0.6f;
    timeS = now / 1000.0f;
  }

  // g - сызатын кенеп; (cx0, cy0) - кенептің экрандағы сол жоғарғы бұрышы.
  // Экран ортасы (233,233).
  void draw(Arduino_GFX *g, int16_t cx0, int16_t cy0) {
    const float ox = lx * 8, oy = ly * 10;
    const int ey = 233 - 34 + (int)oy - cy0;
    const uint8_t shp = eyeShape < 4 ? eyeShape : 0;
    shW = SHAPE_W[shp]; shH = SHAPE_H[shp];
    const int off = 90 - (int)((shW - 1.0f) * 40.0f);          // кең көздер сәл жақындайды
    const int lcx = 233 - off + (int)ox - cx0, rcx = 233 + off + (int)ox - cx0;
    drawEye(g, lcx, ey, -1, blink);
    drawEye(g, rcx, ey, +1, blink < wk ? blink : wk);
    if (accessory == 1) {                                        // көзілдірік көпірі
      int half = ((int)(cur.ew * shW) + 22) / 2;
      g->fillRect(lcx + half - 3, ey - 3, (rcx - half + 3) - (lcx + half - 3), 6, dim565(colAcc, 0.7f));
    } else if (accessory == 2) {                                 // қастар
      int ww = (int)(cur.ew * shW), hh = (int)(cur.eh * shH);
      drawBrow(g, lcx, ey, -1, ww, hh);
      drawBrow(g, rcx, ey, +1, ww, hh);
    } else if (accessory >= 3 && accessory <= 6) {
      drawAccessory(g, (lcx + rcx) / 2, ey);
    }
    if (em == 2) {                                               // ойлану: үш нүкте біртіндеп шығады
      int k = (int)(timeS * 2.5f) % 4;
      for (int i = 0; i < 3; i++) if (i < k) g->fillCircle(rcx + 56 + i * 20, ey - 76 - i * 10, 6 + i * 2, colAcc);
    } else if (em == 3) {                                        // қорқу: тер тамшысы
      int tx = rcx + 58, ty = ey - 40 + (int)(3 * sinf(timeS * 9));
      g->fillCircle(tx, ty + 8, 9, dim565(colAcc, 0.85f));
      g->fillTriangle(tx - 8, ty + 4, tx + 8, ty + 4, tx, ty - 16, dim565(colAcc, 0.85f));
    }
    const int mx = 233 + (int)(ox * 0.6f) - cx0, my = 233 + 112 - cy0;
    if (cur.bl > 0.3f && !minimal) {
      uint16_t bc = dim565(colBlush, 0.55f * cur.bl);
      g->fillEllipse(233 - 120 + (int)ox - cx0, 233 + 66 - cy0, 26, 14, bc);
      g->fillEllipse(233 + 120 + (int)ox - cx0, 233 + 66 - cy0, 26, 14, bc);
    }
    float op = (cur.mo - 0.5f) * 2.0f;
    if (op < 0) op = 0;
    if (op > 1) op = 1;
    if (op > 0.25f) {  // дөңгелек ашық ауыз (таңғалу, есінеу)
      int rx = 10 + (int)(cur.mo * 10), ry = (int)(cur.mo * 22);
      g->fillEllipse(mx, my + 10, rx, ry, colAcc);
      g->fillEllipse(mx, my + 10, rx - 4, ry - 4, 0);
    } else if (!minimal) {  // күлкі немесе мұң сызығы
      float cy = cur.sm * 38 + 4;
      for (int i = 0; i <= 28; i++) {
        float t = i / 28.0f, u = 1 - t;
        float px = u * u * -36 + t * t * 36;
        float py = 2 * u * t * cy;
        g->fillCircle(mx + (int)px, my + (int)py, 4, colAcc);
      }
    }
  }

 private:
  FaceParams cur, tgt;
  Mood mood = M_NORMAL;
  uint8_t em = 0;
  uint32_t until = 0, last = 0, nextBlink = 0, nextGlance = 0, blinkT = 0, winkT = 0;
  float lx = 0, ly = 0, tlx = 0, tly = 0, blink = 1, wk = 1, timeS = 0;
  bool glance = true;
  float shW = 1, shH = 1;

  // Минимал сызықты аксессуарлар (пиксель координаталарымен, кенеп 304x290)
  void drawAccessory(Arduino_GFX *g, int mid, int ey) {
    (void)ey;
    uint16_t c = dim565(colAcc, 0.85f);
    const int th = 4;
    StrokePath p;
    if (accessory == 3) {                                        // шляпа: күмбез, жиек, қабырға, помпон
      p.arc(mid, 48, 112, 34, SP_PI, 2 * SP_PI, 24);
      strokePoly(g, p, 0, 0, 1, 1, th, c);
      p.clear(); p.pt(mid - 116, 48); p.pt(mid + 116, 48);
      strokePoly(g, p, 0, 0, 1, 1, th + 2, c);
      for (int k = -2; k <= 2; k++) {
        float fx = k * 40.0f, t = 1.0f - (fx * fx) / (112.0f * 112.0f);
        float top = 48 - 34 * sqrtf(t > 0 ? t : 0);
        p.clear(); p.pt(mid + fx, 48); p.pt(mid + fx, top);
        strokePoly(g, p, 0, 0, 1, 1, 2, dim565(colAcc, 0.5f));
      }
      g->fillCircle(mid, 9, 7, c);
    } else if (accessory == 4) {                                 // құлаққап
      p.arc(mid, 150, 146, 136, 1.12f * SP_PI, 1.88f * SP_PI, 24);
      strokePoly(g, p, 0, 0, 1, 1, th, c);
      g->fillRoundRect(mid - 150, 92, 22, 86, 9, c);
      g->fillRoundRect(mid - 146, 96, 14, 78, 6, 0);
      g->fillRoundRect(mid + 128, 92, 22, 86, 9, c);
      g->fillRoundRect(mid + 132, 96, 14, 78, 6, 0);
    } else if (accessory == 5) {                                 // антенна
      p.pt(mid, 48); p.pt(mid, 20);
      strokePoly(g, p, 0, 0, 1, 1, th, c);
      g->fillCircle(mid, 13, 9, c);
    } else if (accessory == 6) {                                 // бант (сол жақ жоғары)
      const int kx = mid - 68, ky = 30;
      p.pt(kx, ky); p.pt(kx - 26, ky - 14); p.pt(kx - 26, ky + 14); p.pt(kx, ky);
      strokePoly(g, p, 0, 0, 1, 1, th - 1, c);
      p.clear(); p.pt(kx, ky); p.pt(kx + 26, ky - 14); p.pt(kx + 26, ky + 14); p.pt(kx, ky);
      strokePoly(g, p, 0, 0, 1, 1, th - 1, c);
      g->fillCircle(kx, ky, 6, c);
    }
  }
  static float clampf(float v) { return v < -1 ? -1 : (v > 1 ? 1 : v); }

  static void thickLine(Arduino_GFX *g, int x0, int y0, int x1, int y1, int r, uint16_t c) {
    int dx = x1 - x0, dy = y1 - y0;
    int n = (int)(sqrtf((float)(dx * dx + dy * dy)) / 3.0f) + 1;
    for (int i = 0; i <= n; i++) g->fillCircle(x0 + dx * i / n, y0 + dy * i / n, r, c);
  }
  void drawBrow(Arduino_GFX *g, int cx, int cy, int side, int w, int hh) {
    float raise = (cur.eh - 112) * 0.25f + cur.arc * 8 - cur.lid * 14;
    float tilt = cur.tilt * 24;                                  // мұңды: ішкі ұшы жоғары
    int y = cy - hh / 2 - 22 - (int)raise, half = w / 2 + 4;
    if (y < 14) y = 14;                                          // кенептен шығып кетпесін
    int ox = cx + side * half, ix = cx - side * half;
    thickLine(g, ox, y + (int)(tilt * 0.3f), ix, y - (int)tilt, 5, colAcc);
  }
  void drawEye(Arduino_GFX *g, int cx, int cy, int side, float bl) {
    int w = (int)(cur.ew * shW), h = (int)(cur.eh * shH * bl);
    if (h < 6) h = 6;
    if (accessory == 1) {                                        // көзілдірік жақтауы (көздің артында)
      int fw = w + 22, fh = (int)(cur.eh * shH) + 22;
      int fr = (fw < fh ? fw : fh) * 46 / 100;
      g->fillRoundRect(cx - fw / 2, cy - fh / 2, fw, fh, fr, dim565(colAcc, 0.7f));
      g->fillRoundRect(cx - fw / 2 + 5, cy - fh / 2 + 5, fw - 10, fh - 10, fr - 4, 0);
    }
    if (em == 1) {                                               // жүрек көз: соғып тұрады
      float beat = 1.0f + 0.08f * sinf(timeS * 8);
      int s = (int)(w * 0.62f * beat);
      int r = s * 30 / 100;
      g->fillCircle(cx - s / 4, cy - s / 8, r, colBlush);
      g->fillCircle(cx + s / 4, cy - s / 8, r, colBlush);
      g->fillTriangle(cx - s * 49 / 100, cy - s / 16, cx + s * 49 / 100, cy - s / 16, cx, cy + s * 62 / 100, colBlush);
      g->fillEllipse(cx - s * 28 / 100, cy - s * 22 / 100, s * 9 / 100 + 1, s * 6 / 100 + 1, lite565(colBlush, 0.8f));
      return;
    }
    if (cur.dz > 0.5f) {  // айналған көз: спираль
      for (float th = 0; th < 11.0f; th += 0.12f) {
        float r = th * 4.3f, a = th + timeS * 7 * side;
        g->fillCircle(cx + (int)(r * cosf(a)), cy + (int)(r * sinf(a)), 3, colAcc);
      }
      return;
    }
    if (cur.arc > 0.5f) {  // қуанышты ^ көз
      for (int a = 205; a <= 335; a += 5) {
        float rad = a * 3.14159f / 180.0f;
        g->fillCircle(cx + (int)(w * 0.5f * cosf(rad)), cy + 20 + (int)(w * 0.5f * sinf(rad)), 10, colAcc);
      }
      return;
    }
    int rr = (int)((w < h ? w : h) * 0.46f);
    if (glow) {  // жұмсақ жарық: екі күңгірт үлкейтілген қабат
      float f1 = minimal ? 0.16f : 0.10f, f2 = minimal ? 0.32f : 0.22f;
      g->fillRoundRect(cx - w / 2 - 10, cy - h / 2 - 10, w + 20, h + 20, rr + 10, dim565(colAcc, f1));
      g->fillRoundRect(cx - w / 2 - 5, cy - h / 2 - 5, w + 10, h + 10, rr + 5, dim565(colAcc, f2));
    }
    g->fillRoundRect(cx - w / 2, cy - h / 2, w, h, rr, colAcc);
    const int RIM = 8;
    const bool gl = glass && !minimal && h > 2 * RIM + 14 && w > 2 * RIM + 14;
    if (gl) {                                                    // шыны: жиек + қара ішкі бөлік + төмен жағы жарқырайды
      int iw = w - 2 * RIM, ih = h - 2 * RIM, ix = cx - w / 2 + RIM, iy = cy - h / 2 + RIM, ir = rr - RIM > 3 ? rr - RIM : 3;
      g->fillRoundRect(ix, iy, iw, ih, ir, dim565(colAcc, 0.10f));
      g->fillRoundRect(ix + 3, iy + ih * 42 / 100, iw - 6, ih * 58 / 100 - 3, ir > 4 ? ir - 2 : 3, dim565(colAcc, 0.22f));
      g->fillRoundRect(ix + 8, iy + ih * 66 / 100, iw - 16, ih * 34 / 100 - 5, ir > 8 ? ir - 6 : 3, dim565(colAcc, 0.40f));
      int pr = (int)(w * cur.pu * 0.42f); if (pr < 4) pr = 4;
      uint16_t pc = lite565(colAcc, 0.35f);
      g->fillCircle(cx + (int)(lx * 14), cy + (int)(ly * 14) + 6, pr + 3, dim565(colAcc, 0.55f));
      g->fillCircle(cx + (int)(lx * 14), cy + (int)(ly * 14) + 6, pr, pc);
      uint16_t hl = lite565(colAcc, 0.88f);                      // жарық дақ: көзге бекітілген
      g->fillEllipse(cx - w * 20 / 100, cy - h * 30 / 100, w * 11 / 100 + 1, h * 7 / 100 + 1, hl);
      g->fillCircle(cx - w * 20 / 100 + w * 15 / 100 + 3, cy - h * 30 / 100 + 3, 3, hl);
    } else if (!minimal) {
      int prx = (int)(w * cur.pu * 0.9f), pry = (int)(w * cur.pu * 1.08f);
      g->fillEllipse(cx + (int)(lx * 16), cy + (int)(ly * 16) + 4, prx, pry, 0);
    }
    if (cur.lid > 0.02f || cur.tilt > 0.02f) {  // қабақ: қара төртбұрыш
      int x0 = cx - w / 2 - 3, x1 = cx + w / 2 + 3, yt = cy - h / 2 - 12;
      int lb = cy - h / 2 + (int)(h * cur.lid);
      int yl = lb + (side < 0 ? (int)(cur.tilt * h * 0.5f) : 0);
      int yr = lb + (side > 0 ? (int)(cur.tilt * h * 0.5f) : 0);
      g->fillTriangle(x0 - 10, yt, x1 + 10, yt, x1 + 10, yr, 0);
      g->fillTriangle(x0 - 10, yt, x1 + 10, yr, x0 - 10, yl, 0);
    }
  }
};
