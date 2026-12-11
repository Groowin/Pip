// VoiceDsp.h - дауыс үшін таза есептеулер (Arduino-ға тәуелсіз, компьютерде сынауға болады).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>

// Стерео (L,R,L,R...) -> моно. mode: 0 сол, 1 оң, 2 екеуінің орташасы
static inline void vdMono(const int16_t *st, int frames, int16_t *out, int mode) {
  for (int i = 0; i < frames; i++) {
    int l = st[i * 2], r = st[i * 2 + 1];
    out[i] = (int16_t)(mode == 0 ? l : (mode == 1 ? r : (l + r) / 2));
  }
}
static inline float vdRms(const int16_t *x, int n) {
  if (n <= 0) return 0;
  double s = 0;
  for (int i = 0; i < n; i++) s += (double)x[i] * x[i];
  return (float)sqrt(s / n);
}
static inline int vdPeak(const int16_t *x, size_t n) {
  int p = 0;
  for (size_t i = 0; i < n; i++) { int a = x[i] < 0 ? -x[i] : x[i]; if (a > p) p = a; }
  return p;
}
// Ең күшті сигналды мақсатқа дейін көтереді (шекті күшейту), тым тыныш болса өзгертпейді. Күшейту х100 санымен қайтады.
static inline int vdNormalize(int16_t *x, size_t n, int target, int maxGain) {
  int pk = vdPeak(x, n);
  if (pk < 60) return 100;
  int g100 = (int)((int64_t)target * 100 / pk);
  if (g100 > maxGain * 100) g100 = maxGain * 100;
  if (g100 < 100) g100 = 100;
  if (g100 == 100) return 100;
  for (size_t i = 0; i < n; i++) {
    int v = (int)((int64_t)x[i] * g100 / 100);
    x[i] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
  }
  return g100;
}

// Энергия бойынша сөйлеуді анықтау. Күйлер: 0 күту, 1 сөйлеп жатыр, 2 аяқталды (1 с тыныштық).
struct VdVad {
  float floor;
  uint8_t calib, state;
  uint32_t speechMs, silMs, waitMs;
  uint16_t endMs;                           // сөз аяқталды деп санайтын тыныштық (мс)
};
static inline void vdInit(VdVad &v) { memset(&v, 0, sizeof(v)); v.endMs = 1000; }
static inline int vdStep(VdVad &v, float rms, int ms) {
  if (v.calib < 10) {                       // алғашқы ~160 мс: орта шуыл деңгейі (ең азын аламыз: сөйлеу ерте басталса да бұзбайды)
    v.floor = v.calib ? (rms < v.floor ? rms : v.floor) : rms;
    v.calib++;
    return v.state;
  }
  float thr = v.floor * 2.5f + 25.0f;      // әлсіз микрофонда да сөйлеуді таниды
  bool loud = rms > thr;
  if (v.state == 0) {
    if (loud) { v.speechMs += ms; if (v.speechMs >= 96) { v.state = 1; v.silMs = 0; } }
    else { v.speechMs = 0; v.waitMs += ms; v.floor = v.floor * 0.97f + rms * 0.03f; }
  } else if (v.state == 1) {
    if (loud) v.silMs = 0;
    else { v.silMs += ms; if (v.silMs >= v.endMs) v.state = 2; }
  }
  return v.state;
}
