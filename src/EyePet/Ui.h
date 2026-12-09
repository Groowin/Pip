// Ui.h - плиткалы беттер (Қолданбалар, Жылдам баптаулар, Бүгін, Баптаулар, Жүйе, таңдау).
// Платаға тәуелсіз: тек canvas әдістері қолданылады, сондықтан компьютерде суретін көруге болады.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "Icons.h"
#include "AppIcons.h"
#include "Life.h"
#include "Text.h"
#include "Skills.h"

#ifndef UI_W
#define UI_W 304
#define UI_H 290
#endif

enum UiPage : uint8_t { UI_FACE, UI_LAUNCH, UI_QUICK, UI_TODAY, UI_SETTINGS, UI_SYSTEM, UI_PICK_TIMER, UI_PICK_POMO, UI_UPDATE, UI_ONB, UI_WIFISETUP, UI_SENSOR, UI_CALC, UI_SW, UI_STEPS, UI_ALARM, UI_CAL };

// Әрекет кодтары (uiHit қайтарады)
enum {
  UA_NONE = 0, UA_BACK = 99,
  UA_APP0 = 10,      // 10..19: қолданба плиткалары
  UA_Q0 = 30,        // 30..35: жылдам баптау плиткалары
  UA_VOL = 40,       // дыбыс сырғытпасы (val = 0..100)
  UA_S0 = 50,        // 50..54: баптау жолдары
  UA_TH0 = 60,       // 60..65: түс таңдау
  UA_T_WX = 70, UA_T_LV = 71,
  UA_P0 = 80,        // 80..85: таңдау плиткалары
  UA_PSTOP = 90,
  UA_UPD = 91, UA_RESET = 92, UA_ONB_NEXT = 93,
  UA_OV0 = 94,       // 94..96: шебердегі дыбыс деңгейі
  UA_TSX = 97, UA_TSY = 98,
  UA_CALC0 = 100,    // 100..118: калькулятор пернелері
  UA_SW_GO = 120, UA_SW_RST = 121,
  UA_AL_HU = 122, UA_AL_HD = 123, UA_AL_MU = 124, UA_AL_MD = 125, UA_AL_TG = 126, UA_POWER = 127, UA_CAL_PREV = 128, UA_CAL_NEXT = 129
};

enum { APP_ASSIST, APP_WAKE, APP_CAL, APP_TORCH, APP_CALC, APP_STEPS, APP_ALARM, APP_SW, APP_CLOCK, APP_WEATHER, APP_FOCUS, APP_TIMER, APP_BREATHE, APP_GAME, APP_STATS, APP_CARD, APP_SYSTEM, APP_SENSOR, APP_SETTINGS, APP_WIFI, APP_UPDATE, APP_N };
static const char *const UI_APP_NAME[APP_N] = {"Google", "Эдит", "Күнтізбе", "Фонарь", "Есептеуіш", "Қадам", "Оятқыш", "Хроно", "Сағат", "Ауа райы", "Фокус", "Таймер", "Тыныс", "Ойын", "Есеп", "Визитка", "Жүйе", "Сенсор", "Баптау", "Wi-Fi", "Жаңарту"};
static const char *const UI_DOW[7] = {"Жексенбі", "Дүйсенбі", "Сейсенбі", "Сәрсенбі", "Бейсенбі", "Жұма", "Сенбі"};
static const char *const UI_MON[12] = {"қаңтар", "ақпан", "наурыз", "сәуір", "мамыр", "маусым", "шілде", "тамыз", "қыркүйек", "қазан", "қараша", "желтоқсан"};
static const char *const UI_ACC[7] = {"Жоқ", "Көзілдірік", "Қас", "Қалпақ", "Құлаққап", "Антенна", "Бант"};
static const char *const UI_CLK[8] = {"Сандар", "Күнімен", "Секундпен", "Механика", "Деректер", "Көз", "Доға", "Нүкте"};
static const char *const UI_AOD[3] = {"Өшірулі", "Әрқашан", "Зарядта"};
static const uint16_t UI_SOFF_VAL[5] = {15, 30, 60, 120, 0};
static const char *const UI_SOFF_TXT[5] = {"15 с", "30 с", "1 мин", "2 мин", "Өшпейді"};
static const uint16_t UI_TMR_MIN[6] = {1, 5, 10, 15, 25, 45};
static const uint8_t UI_POMO_W[6] = {25, 50, 15, 90, 45, 30};
static const uint8_t UI_POMO_B[6] = {5, 10, 3, 15, 10, 5};

static inline int uiSoffIdx(uint16_t v) { for (int i = 0; i < 5; i++) if (UI_SOFF_VAL[i] == v) return i; return 2; }

// Қосымша акцент түстері: көгілдір (тема) = ерекшелік, ақ = негізгі сандар, қызғылт сары = назар аудару керек нәрсе
#define UI_RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define UI_ORANGE UI_RGB(255, 159, 67)
#define UI_WHITE UI_RGB(240, 244, 247)

// Беттер сызуға қажет барлық күй (ino әр кадрда толтырады)
struct UiCtx {
  uint16_t c = 0xFFFF;                 // акцент түсі
  uint16_t theme[6] = {0};             // түс стильдерінің акценттері
  int themeIdx = 0, nTheme = 6;
  int launchPage = 0;
  bool ble = false, bleConn = false, wifi = false, wifiBusy = false, wifiOk = false;
  uint8_t vol = 55, aod = 2, clk = 0, acc = 0;
  uint16_t soff = 60;
  bool minimal = false;
  int bat = -1; bool chg = false;
  int lv = 1; float lvp = 0;
  int todayMin = 0, streak = 0, notif = 0;
  bool timeOk = false; int hh = 0, mm = 0, ss = 0, wday = 0, mday = 1, mon = 0;
  bool wxKnown = false; uint8_t wxKind = 0; int wxTemp = 0;
  bool okTouch = true, okImu = true, okPmu = true, okSnd = true;
  uint32_t heapKb = 0, upMin = 0; const char *ver = "";
  bool tmrOn = false, pomoOn = false;
  float ax = 0, ay = 0, az = 1; bool tsxp = true, tsyp = true;
  uint8_t wsSt = 0, wifiSt = 0; char wsPin[12] = "";
  uint8_t onbStep = 0, dnd = 0, rstWhy = 0; bool safe = false, resetArm = false, powerArm = false;
  int year = 2026; int8_t calOff = 0; uint32_t calMask = 0;     // күнтізбе: жыл, көрінетін ай ығысуы, оқиғасы бар күндер
  uint32_t nowMs = 0; uint32_t steps = 0; bool alOn = false; uint8_t alH = 7, alM = 0; uint8_t otaSt = 0, otaPct = 0; int fwBuild = 0, newBuild = 0; const char *otaErr = "";
};

// ---- геометрия ----
static inline void uiGrid(int pageTop, int tileH, int i, int *x, int *y, int *w, int *h) {
  int col = i % 3, row = i / 3;
  *w = 88; *h = tileH;
  *x = 12 + col * 96;
  *y = pageTop + row * (tileH + 8);
}
#define UI_LAUNCH_TOP 40
#define UI_LAUNCH_H 96
#define UI_QUICK_TOP 36
#define UI_QUICK_H 84
#define UI_PICK_TOP 44
#define UI_PICK_H 74
#define UI_ROW_TOP 34
#define UI_ROW_H 34
#define UI_SLIDER_Y 240
#define UI_SLIDER_X0 56
#define UI_SLIDER_X1 250

template <class G> static inline void uiTile(G *g, int x, int y, int w, int h, uint16_t c, bool on) {
  g->fillRoundRect(x, y, w, h, 18, dim565(c, on ? 0.20f : 0.07f));
  g->drawRoundRect(x, y, w, h, 18, dim565(c, on ? 0.60f : 0.20f));
}
template <class G> static inline void uiTitle(G *g, const UiCtx &u, const char *t) {
  kzDraw(g, KZ_S, UI_W / 2, 10, t, dim565(u.c, 0.55f), KZ_CENTER);
}
template <class G> static inline void uiChevron(G *g, int x, int y, uint16_t col) {   // оңға қарайтын жебе "›"
  StrokePath p; p.pt(0, 0); p.pt(1, .5f); p.pt(0, 1);
  strokePoly(g, p, x, y, 7, 12, 2, col);
}

// ---- Қолданбалар ----
template <class G> static inline void uiIcon(G *g, int app, int x, int y, int s, uint16_t c) {
  switch (app) {
    case APP_CLOCK: icoClock(g, x, y, s, c); break;
    case APP_WEATHER: glyphCloud(g, x, y, s, c); break;
    case APP_FOCUS: icoFocus(g, x, y, s, c); break;
    case APP_TIMER: icoTimer(g, x, y, s, c); break;
    case APP_BREATHE: icoBreathe(g, x, y, s, c); break;
    case APP_GAME: icoGame(g, x, y, s, c); break;
    case APP_STATS: icoBars(g, x, y, s, c); break;
    case APP_CARD: icoQr(g, x, y, s, c); break;
    case APP_SYSTEM: icoGear(g, x, y, s, c); break;
    case APP_UPDATE: icoDownload(g, x, y, s, c); break;
    case APP_WIFI: icoWifi(g, x, y, s, c); break;
    case APP_SENSOR: icoLevel(g, x, y, s, c); break;
    case APP_TORCH: icoTorch(g, x, y, s, c); break;
    case APP_CALC: icoCalc(g, x, y, s, c); break;
    case APP_SW: icoStopwatch(g, x, y, s, c); break;
    default: icoSliders(g, x, y, s, c); break;
  }
}
// Дайын сурет (RGB565) кадр буферіне көшіріледі
template <class G> static inline void uiBlit(G *g, int x, int y, const uint16_t *src, int w, int h) {
  uint16_t *fb = g->getFramebuffer(); int W = g->width(), H = g->height();
  for (int r = 0; r < h; r++) {
    int yy = y + r; if (yy < 0 || yy >= H) continue;
    int x0 = x < 0 ? -x : 0, x1 = x + w > W ? W - x : w;
    if (x1 > x0) memcpy(fb + (size_t)yy * W + x + x0, src + r * w + x0, (size_t)(x1 - x0) * 2);
  }
}
static const uint16_t *const UI_APP_ICON[APP_N] = {
  APPICON_ASSIST, APPICON_WAKE, APPICON_CAL, APPICON_TORCH, APPICON_CALC, APPICON_STEPS, APPICON_ALARM, APPICON_SW, APPICON_CLOCK, APPICON_WEATHER, APPICON_FOCUS, APPICON_TIMER, APPICON_BREATHE,
  APPICON_GAME, APPICON_STATS, APPICON_CARD, APPICON_SYSTEM, APPICON_SENSOR, APPICON_SETTINGS, APPICON_WIFI, APPICON_UPDATE};
template <class G> static inline void uiDrawLauncher(G *g, const UiCtx &u) {
  uiTitle(g, u, "Қолданбалар");
  int base = u.launchPage * 6;
  for (int i = 0; i < 6; i++) {
    int app = base + i;
    if (app >= APP_N) break;
    int x, y, w, h; uiGrid(UI_LAUNCH_TOP, UI_LAUNCH_H, i, &x, &y, &w, &h);
    bool on = (app == APP_FOCUS && u.pomoOn) || (app == APP_TIMER && u.tmrOn);
    const int S = APPICON_S, sx = x + (w - S) / 2, sy = y + 6;
    uiBlit(g, sx, sy, UI_APP_ICON[app], S, S);
    if (on) { g->drawRoundRect(sx - 2, sy - 2, S + 4, S + 4, 20, UI_ORANGE); g->drawRoundRect(sx - 3, sy - 3, S + 6, S + 6, 21, dim565(UI_ORANGE, 0.5f)); }
    kzDraw(g, KZ_S, x + w / 2, y + 71, UI_APP_NAME[app], on ? UI_ORANGE : dim565(UI_WHITE, 0.72f), KZ_CENTER);
  }
  const int nPg = (APP_N + 5) / 6;
  for (int p = 0; p < nPg; p++) g->fillCircle(UI_W / 2 - (nPg - 1) * 8 + p * 16, 270, p == u.launchPage ? 4 : 3, p == u.launchPage ? u.c : dim565(u.c, 0.25f));
}

// ---- Қадам санағыш ----
#define UI_STEP_GOAL 6000
template <class G> static inline void uiDrawSteps(G *g, const UiCtx &u) {
  uiTitle(g, u, "Қадам");
  const int cx = UI_W / 2, cy = 140, R = 94;
  float p = u.steps >= UI_STEP_GOAL ? 1.0f : (float)u.steps / UI_STEP_GOAL;
  for (int a = 0; a < 360; a += 2) {
    float rad = (a - 90) * 3.14159265f / 180.0f;
    int x = cx + (int)(R * cosf(rad)), y = cy + (int)(R * sinf(rad));
    g->fillCircle(x, y, 4, a <= p * 360.0f ? UI_RGB(190, 255, 80) : dim565(UI_WHITE, 0.12f));
  }
  char t[16]; snprintf(t, sizeof t, "%u", (unsigned)u.steps);
  kzDraw(g, KZ_L, cx, cy - 34, t, UI_WHITE, KZ_CENTER);
  char s[40]; snprintf(s, sizeof s, "мақсат %d", UI_STEP_GOAL);
  kzDraw(g, KZ_S, cx, cy + 22, s, dim565(UI_WHITE, 0.55f), KZ_CENTER);
  char k[24]; snprintf(k, sizeof k, "%.1f км", u.steps * 0.00072f);
  kzDraw(g, KZ_S, cx, cy + 46, k, dim565(UI_RGB(190, 255, 80), 0.9f), KZ_CENTER);
  kzDraw(g, KZ_S, cx, 262, "Pip жүргенде санайды", dim565(UI_WHITE, 0.35f), KZ_CENTER);
}

// ---- Оятқыш ----
template <class G> static inline void uiArrow(G *g, int cx, int cy, bool up, uint16_t col) {
  StrokePath p; if (up) { p.pt(0, 1); p.pt(.5f, 0); p.pt(1, 1); } else { p.pt(0, 0); p.pt(.5f, 1); p.pt(1, 0); }
  strokePoly(g, p, cx - 12, cy - 6, 24, 12, 3, col);
}
// ---- Күнтізбе: ай торы, бүгін белгіленген, жақын оқиғалар нүкте ----
static int8_t uiCalOff = 0;
template <class G> static inline void uiDrawCal(G *g, const UiCtx &u) {
  static const char *const MN[12] = {"Қаңтар", "Ақпан", "Наурыз", "Сәуір", "Мамыр", "Маусым", "Шілде", "Тамыз", "Қыркүйек", "Қазан", "Қараша", "Желтоқсан"};
  static const char *const WD[7] = {"Дс", "Сс", "Ср", "Бс", "Жм", "Сб", "Жс"};
  int idx = u.year * 12 + u.mon + u.calOff, vy = idx / 12, vm = idx % 12;
  int32_t first = skDays(vy, vm + 1, 1), dim = skDays(vm == 11 ? vy + 1 : vy, vm == 11 ? 1 : vm + 2, 1) - first;
  int dow = (int)((first + 3) % 7);                       // 0 = дүйсенбі
  uint16_t ac = dim565(UI_WHITE, 0.55f);
  char h[40]; snprintf(h, sizeof(h), "%s %d", MN[vm], vy);
  kzDraw(g, KZ_M, UI_W / 2, 14, h, UI_WHITE, KZ_CENTER);
  { StrokePath p; p.pt(1, 0); p.pt(0, .5f); p.pt(1, 1); strokePoly(g, p, 30, 20, 8, 14, 2, ac); }
  { StrokePath p; p.pt(0, 0); p.pt(1, .5f); p.pt(0, 1); strokePoly(g, p, 266, 20, 8, 14, 2, ac); }
  const int X0 = 22, CW = 37, Y0 = 84, RH = 29;
  for (int c = 0; c < 7; c++) kzDraw(g, KZ_S, X0 + c * CW + CW / 2, 56, WD[c], c >= 5 ? dim565(UI_ORANGE, 0.8f) : dim565(UI_WHITE, 0.5f), KZ_CENTER);
  bool curMonth = u.calOff == 0 && u.timeOk;
  for (int d = 1; d <= dim; d++) {
    int cell = dow + d - 1, c = cell % 7, r = cell / 7;
    int cx = X0 + c * CW + CW / 2, cy = Y0 + r * RH + RH / 2;
    bool today = curMonth && d == u.mday;
    char n[4]; snprintf(n, sizeof(n), "%d", d);
    if (today) g->fillCircle(cx, cy - 1, 13, u.c);
    kzDraw(g, KZ_S, cx, cy - 9, n, today ? UI_RGB(8, 12, 14) : (c >= 5 ? dim565(UI_ORANGE, 0.85f) : UI_WHITE), KZ_CENTER);
    if (u.calMask & (1UL << d)) g->fillCircle(cx, cy + 11, 2, today ? UI_RGB(8, 12, 14) : UI_ORANGE);
  }
  if (!u.timeOk) kzDraw(g, KZ_S, UI_W / 2, 270, "Уақыт белгісіз: телефонмен қос", UI_ORANGE, KZ_CENTER);
}
template <class G> static inline void uiDrawAlarm(G *g, const UiCtx &u) {
  uiTitle(g, u, "Оятқыш");
  uint16_t dc = u.alOn ? UI_WHITE : dim565(UI_WHITE, 0.6f), ac = dim565(UI_WHITE, 0.55f);
  uiArrow(g, 90, 60, true, ac); uiArrow(g, 214, 60, true, ac);
  uiArrow(g, 90, 166, false, ac); uiArrow(g, 214, 166, false, ac);
  char h[4], m[4]; snprintf(h, 4, "%02d", u.alH); snprintf(m, 4, "%02d", u.alM);
  kzDraw(g, KZ_L, 90, 84, h, dc, KZ_CENTER);
  kzDraw(g, KZ_L, 214, 84, m, dc, KZ_CENTER);
  g->fillCircle(UI_W / 2, 98, 3, dc); g->fillCircle(UI_W / 2, 118, 3, dc);
  g->fillRoundRect(40, 192, 224, 56, 28, u.alOn ? UI_RGB(255, 112, 84) : dim565(UI_WHITE, 0.12f));
  kzDraw(g, KZ_M, UI_W / 2, 192 + 11, u.alOn ? "Қосулы" : "Өшірулі", u.alOn ? UI_RGB(8, 12, 14) : dim565(UI_WHITE, 0.8f), KZ_CENTER);
  if (!u.timeOk) kzDraw(g, KZ_S, UI_W / 2, 258, "Уақыт белгісіз: телефонмен қос", UI_ORANGE, KZ_CENTER);
}

// ---- Калькулятор (iPhone стилі) ----
struct UiCalcSt { double acc, val; char buf[16]; bool ent; char op; bool err; };
static UiCalcSt uiCalc = {0, 0, "", false, 0, false};
static const char UI_CALC_KEYS[19] = {'C', 'n', '%', '/', '7', '8', '9', '*', '4', '5', '6', '-', '1', '2', '3', '+', '0', '.', '='};
static inline void calcClear() { uiCalc.acc = 0; uiCalc.val = 0; uiCalc.buf[0] = 0; uiCalc.ent = false; uiCalc.op = 0; uiCalc.err = false; }
static inline double calcCur() { return uiCalc.ent ? atof(uiCalc.buf) : uiCalc.val; }
static inline double calcApply(double a, char op, double b, bool *err) {
  switch (op) {
    case '+': return a + b;
    case '-': return a - b;
    case '*': return a * b;
    case '/': if (b == 0) { *err = true; return 0; } return a / b;
  }
  return b;
}
static inline void calcKey(char c) {
  UiCalcSt &k = uiCalc;
  if (k.err && c != 'C') return;
  int n = (int)strlen(k.buf);
  if ((c >= '0' && c <= '9') || c == '.') {
    if (!k.ent) { k.buf[0] = 0; n = 0; k.ent = true; }
    if (c == '.') { if (strchr(k.buf, '.')) return; if (n == 0) { strcpy(k.buf, "0."); return; } }
    else if (n == 1 && k.buf[0] == '0') { k.buf[0] = c; return; }
    if (n < 9) { k.buf[n] = c; k.buf[n + 1] = 0; }
    return;
  }
  if (c == 'C') { calcClear(); return; }
  if (c == 'n') { double x = -calcCur(); if (k.ent) { if (k.buf[0] == '-') memmove(k.buf, k.buf + 1, n); else if (n < 9) { memmove(k.buf + 1, k.buf, n + 1); k.buf[0] = '-'; } } else k.val = x; return; }
  if (c == '%') { double x = calcCur() / 100.0; k.val = x; k.ent = false; return; }
  if (c == '=') {
    if (!k.op) return;
    double x = calcCur(); bool e = false;
    k.val = calcApply(k.acc, k.op, x, &e); k.err = e; k.op = 0; k.ent = false; return;
  }
  // + - * /
  double x = calcCur();
  if (k.op && k.ent) { bool e = false; x = calcApply(k.acc, k.op, x, &e); k.err = e; }
  k.acc = x; k.val = x; k.op = c; k.ent = false;
}
static inline void calcText(char *out, int n) {
  if (uiCalc.err) { snprintf(out, n, "Қате"); return; }
  if (uiCalc.ent) { snprintf(out, n, "%s", uiCalc.buf[0] ? uiCalc.buf : "0"); return; }
  double v = uiCalc.val;
  if (fabs(v) >= 1e9 || (v != 0 && fabs(v) < 1e-6)) snprintf(out, n, "%.3e", v);
  else {
    snprintf(out, n, "%.8f", v);
    int l = (int)strlen(out);
    while (l > 0 && out[l - 1] == '0') out[--l] = 0;
    if (l > 0 && out[l - 1] == '.') out[--l] = 0;
    if (l > 9 && strchr(out, '.')) { char *d = strchr(out, '.'); int keep = 9 - (int)(d - out) - 1; if (keep < 0) keep = 0; snprintf(out, n, "%.*f", keep, v); }
  }
  if (!strcmp(out, "-0")) strcpy(out, "0");
}

// ---- Секундомер (интернетсіз, Bluetooth-сыз) ----
struct UiSwSt { bool run; uint32_t t0, acc; };
static UiSwSt uiSw = {false, 0, 0};
static inline uint32_t swElapsed(uint32_t now) { return uiSw.acc + (uiSw.run ? now - uiSw.t0 : 0); }
static inline void swToggle(uint32_t now) { if (uiSw.run) { uiSw.acc += now - uiSw.t0; uiSw.run = false; } else { uiSw.t0 = now; uiSw.run = true; } }
static inline void swReset() { uiSw.run = false; uiSw.acc = 0; }
template <class G> static inline void uiDrawSw(G *g, const UiCtx &u) {
  uiTitle(g, u, "Секундомер");
  uint32_t e = swElapsed(u.nowMs);
  char t[16]; uint32_t cs = (e / 10) % 100, sec = (e / 1000) % 60, mn = (e / 60000) % 100;
  snprintf(t, sizeof t, "%02u:%02u.%02u", (unsigned)mn, (unsigned)sec, (unsigned)cs);
  kzDraw(g, KZ_L, UI_W / 2, 66, t, uiSw.run ? UI_WHITE : dim565(UI_WHITE, 0.8f), KZ_CENTER);
  g->fillRoundRect(40, 150, 224, 56, 28, uiSw.run ? UI_ORANGE : UI_RGB(141, 255, 194));
  kzDraw(g, KZ_M, UI_W / 2, 150 + 11, uiSw.run ? "Тоқтату" : (e ? "Жалғастыру" : "Бастау"), UI_RGB(8, 12, 14), KZ_CENTER);
  g->fillRoundRect(40, 216, 224, 44, 22, dim565(UI_WHITE, uiSw.run || !e ? 0.07f : 0.20f));
  kzDraw(g, KZ_S, UI_W / 2, 216 + 11, "Нөлге қайтару", dim565(UI_WHITE, uiSw.run || !e ? 0.35f : 0.9f), KZ_CENTER);
}
#define UI_CALC_X 11
#define UI_CALC_Y 72
#define UI_CALC_W 66
#define UI_CALC_H 36
#define UI_CALC_G 6
static inline void uiCalcRect(int i, int *x, int *y, int *w, int *h) {
  int row, col, span = 1;
  if (i < 16) { row = i / 4; col = i % 4; } else { row = 4; col = i == 16 ? 0 : (i == 17 ? 2 : 3); if (i == 16) span = 2; }
  *x = UI_CALC_X + col * (UI_CALC_W + UI_CALC_G);
  *y = UI_CALC_Y + row * (UI_CALC_H + UI_CALC_G);
  *w = UI_CALC_W * span + UI_CALC_G * (span - 1);
  *h = UI_CALC_H;
}
template <class G> static inline void uiCalcBar(G *g, int cx, int cy, int w, int h, uint16_t c) { g->fillRoundRect(cx - w / 2, cy - h / 2, w, h, h / 2, c); }
template <class G> static inline void uiCalcSym(G *g, char k, int cx, int cy, uint16_t c) {
  switch (k) {
    case '+': uiCalcBar(g, cx, cy, 16, 3, c); uiCalcBar(g, cx, cy, 3, 16, c); break;
    case '-': uiCalcBar(g, cx, cy, 16, 3, c); break;
    case '*': for (int t = -5; t <= 5; t++) { g->fillCircle(cx + t, cy + t, 1, c); g->fillCircle(cx + t, cy - t, 1, c); } break;
    case '/': uiCalcBar(g, cx, cy, 16, 3, c); g->fillCircle(cx, cy - 7, 2, c); g->fillCircle(cx, cy + 7, 2, c); break;
    case '=': uiCalcBar(g, cx, cy - 4, 16, 3, c); uiCalcBar(g, cx, cy + 4, 16, 3, c); break;
    case 'n': uiCalcBar(g, cx, cy - 5, 11, 2, c); uiCalcBar(g, cx, cy - 5, 2, 11, c); uiCalcBar(g, cx, cy + 7, 11, 2, c); break;
    case '%': g->fillCircle(cx - 5, cy - 5, 3, c); g->fillCircle(cx + 5, cy + 5, 3, c); for (int t = -6; t <= 6; t++) g->fillCircle(cx + t, cy - t, 1, c); break;
  }
}
template <class G> static inline void uiDrawCalc(G *g, const UiCtx &u) {
  (void)u;
  char t[24]; calcText(t, sizeof t);
  const KzFontT &f = kzWidth(KZ_L, t) <= 276 ? KZ_L : KZ_M;
  kzDraw(g, f, UI_W - 14, f.n == KZ_L.n && kzWidth(KZ_L, t) <= 276 ? 20 : 28, t, UI_WHITE, KZ_RIGHT);
  for (int i = 0; i < 19; i++) {
    int x, y, w, h; uiCalcRect(i, &x, &y, &w, &h);
    char k = UI_CALC_KEYS[i];
    bool isOp = k == '+' || k == '-' || k == '*' || k == '/' || k == '=';
    bool fn = k == 'C' || k == 'n' || k == '%';
    bool act = isOp && k != '=' && uiCalc.op == k && !uiCalc.ent;
    uint16_t bg = act ? UI_WHITE : (isOp ? UI_ORANGE : (fn ? dim565(UI_WHITE, 0.30f) : dim565(UI_WHITE, 0.13f)));
    uint16_t fg = act ? UI_ORANGE : (isOp ? UI_WHITE : UI_WHITE);
    g->fillRoundRect(x, y, w, h, h / 2, bg);
    int cx = x + w / 2, cy = y + h / 2;
    if (k >= '0' && k <= '9') { char d[2] = {k, 0}; if (k == '0') kzDraw(g, KZ_M, x + 24, cy - 14, d, fg, KZ_CENTER); else kzDraw(g, KZ_M, cx, cy - 14, d, fg, KZ_CENTER); }
    else if (k == '.') g->fillCircle(cx, cy + 6, 3, fg);
    else if (k == 'C') kzDraw(g, KZ_M, cx, cy - 14, "C", fg, KZ_CENTER);
    else uiCalcSym(g, k, cx, cy, fg);
  }
}

// ---- Жылдам баптаулар ----
template <class G> static inline void uiDrawQuick(G *g, const UiCtx &u) {
  g->fillRoundRect(UI_W / 2 - 22, 6, 44, 4, 2, dim565(u.c, 0.3f));            // тұтқа
  char v[6][16];
  bool on[6] = {u.ble, u.wifi, u.vol > 0, u.aod != 0, true, u.minimal};
  snprintf(v[0], 16, "%s", !u.ble ? "Өшірулі" : (u.bleConn ? "Қосылды" : "Қосулы"));
  snprintf(v[1], 16, "%s", !u.wifi ? "Өшірулі" : (u.wifiBusy ? "Іздеуде" : (u.wifiOk ? "Қосылды" : "Қосулы")));
  if (u.vol > 0) snprintf(v[2], 16, "%d%%", u.vol); else snprintf(v[2], 16, "Өшірулі");
  snprintf(v[3], 16, "%s", UI_AOD[u.aod % 3]);
  snprintf(v[4], 16, "%s", UI_SOFF_TXT[uiSoffIdx(u.soff)]);
  snprintf(v[5], 16, "%s", u.minimal ? "Қосулы" : "Өшірулі");
  static const char *const name[6] = {"Bluetooth", "Wi-Fi", "Дыбыс", "Түнгі", "Экран", "Минимал"};
  for (int i = 0; i < 6; i++) {
    int x, y, w, h; uiGrid(UI_QUICK_TOP, UI_QUICK_H, i, &x, &y, &w, &h);
    uiTile(g, x, y, w, h, u.c, on[i]);
    uint16_t ic = on[i] ? u.c : dim565(u.c, 0.55f);
    int ix = x + 31, iy = y + 6;
    switch (i) {
      case 0: icoBt(g, ix, iy, 26, ic); break;
      case 1: icoWifi(g, ix, iy, 26, ic); break;
      case 2: icoSpeaker(g, ix - 2, iy, 26, ic, u.vol == 0); break;
      case 3: glyphMoon(g, ix, iy, 26, ic); break;
      case 4: icoClock(g, ix, iy, 26, ic); break;
      default: icoEyes(g, ix, iy, 26, ic); break;
    }
    kzDraw(g, KZ_S, x + w / 2, y + 35, name[i], on[i] ? u.c : dim565(u.c, 0.75f), KZ_CENTER);
    kzDraw(g, KZ_S, x + w / 2, y + 57, v[i], dim565(u.c, 0.5f), KZ_CENTER);
  }
  // дыбыс сырғытпасы
  icoSpeaker(g, 18, UI_SLIDER_Y - 11, 26, dim565(u.c, 0.7f), u.vol == 0);
  g->fillRoundRect(UI_SLIDER_X0, UI_SLIDER_Y - 3, UI_SLIDER_X1 - UI_SLIDER_X0, 6, 3, dim565(u.c, 0.2f));
  int kx = UI_SLIDER_X0 + (UI_SLIDER_X1 - UI_SLIDER_X0) * u.vol / 100;
  if (kx > UI_SLIDER_X0 + 3) g->fillRoundRect(UI_SLIDER_X0, UI_SLIDER_Y - 3, kx - UI_SLIDER_X0, 6, 3, u.c);
  g->fillCircle(kx, UI_SLIDER_Y, 9, u.c);
  g->fillCircle(kx, UI_SLIDER_Y, 4, dim565(u.c, 0.2f));
  char pc[8]; snprintf(pc, sizeof(pc), "%d%%", u.vol);
  kzDraw(g, KZ_S, UI_W - 14, UI_SLIDER_Y - 10, pc, dim565(u.c, 0.7f), KZ_RIGHT);
}

// ---- Бүгін ----
template <class G> static inline void uiDrawToday(G *g, const UiCtx &u) {
  g->fillRoundRect(UI_W / 2 - 22, UI_H - 10, 44, 4, 2, dim565(u.c, 0.3f));
  if (u.timeOk) {
    strokeTime(g, UI_W / 2, 40, 30, 50, 4, UI_WHITE, u.hh, u.mm);
    char d[40]; snprintf(d, sizeof(d), "%s, %d %s", UI_DOW[u.wday % 7], u.mday, UI_MON[u.mon % 12]);
    kzDraw(g, KZ_S, UI_W / 2, 76, d, dim565(u.c, 0.7f), KZ_CENTER);
  } else {
    kzDraw(g, KZ_M, UI_W / 2, 24, "Уақыт жоқ", dim565(u.c, 0.6f), KZ_CENTER);
    kzDraw(g, KZ_S, UI_W / 2, 58, "Link бетін ашыңыз", dim565(u.c, 0.4f), KZ_CENTER);
  }
  char val[6][20];
  const char *unit[6] = {"", "", "", "мин", "күн", ""};
  if (u.wxKnown) snprintf(val[0], 20, "%d°", u.wxTemp); else snprintf(val[0], 20, "—");
  if (u.bat >= 0) snprintf(val[1], 20, "%d%%", u.bat); else snprintf(val[1], 20, "—");
  snprintf(val[2], 20, "LV %d", u.lv);
  snprintf(val[3], 20, "%d", u.todayMin);
  snprintf(val[4], 20, "%d", u.streak);
  snprintf(val[5], 20, "%d", u.notif);
  for (int i = 0; i < 6; i++) {
    int x = 12 + (i % 3) * 96, y = 104 + (i / 3) * 88, w = 88, h = 80;
    bool on = (i == 3 && u.todayMin > 0) || (i == 5 && u.notif > 0) || (i == 1 && u.chg);
    bool warn = (i == 5 && u.notif > 0) || (i == 1 && u.bat >= 0 && u.bat < 20 && !u.chg);
    uiTile(g, x, y, w, h, warn ? UI_ORANGE : u.c, on);
    uint16_t ic = warn ? UI_ORANGE : u.c;
    int ix = x + 29, iy = y + 8;
    switch (i) {
      case 0: if (u.wxKnown) {
          bool day = u.hh >= 6 && u.hh < 19;
          if (u.wxKind == 0) { if (day) glyphSun(g, ix, iy, 30, ic); else glyphMoon(g, ix, iy, 30, ic); }
          else if (u.wxKind == 3) glyphSnow(g, ix, iy, 30, ic);
          else if (u.wxKind == 4) glyphFog(g, ix, iy, 30, ic);
          else glyphCloud(g, ix, iy, 30, ic);
        } else glyphCloud(g, ix, iy, 30, dim565(ic, 0.4f)); break;
      case 1: icoBattery(g, ix - 2, iy, 34, ic, u.bat); break;
      case 2: glyphHeart(g, ix, iy, 30, ic); break;
      case 3: icoFocus(g, ix, iy, 30, ic); break;
      case 4: glyphSparkle(g, ix, iy, 30, ic); break;
      default: glyphExclaim(g, ix, iy, 30, u.notif > 0 ? ic : dim565(ic, 0.4f)); break;
    }
    uint16_t vc = i == 5 && u.notif == 0 ? dim565(u.c, 0.5f) : (warn ? UI_ORANGE : UI_WHITE);
    if (unit[i][0]) {                                // сан үлкен, өлшем бірлігі кішкентай
      int wn = kzWidth(KZ_M, val[i]), wu = kzWidth(KZ_S, unit[i]), sx = x + (w - (wn + 4 + wu)) / 2;
      kzDraw(g, KZ_M, sx, y + 40, val[i], vc, KZ_LEFT);
      kzDraw(g, KZ_S, sx + wn + 4, y + 49, unit[i], dim565(u.c, 0.6f), KZ_LEFT);
    } else kzDraw(g, KZ_M, x + w / 2, y + 40, val[i], vc, KZ_CENTER);
    if (i == 2) {                                    // деңгей прогресі
      g->fillRoundRect(x + 18, y + h - 7, w - 36, 3, 1, dim565(u.c, 0.2f));
      int pw = (int)((w - 36) * u.lvp);
      if (pw > 2) g->fillRoundRect(x + 18, y + h - 7, pw, 3, 1, u.c);
    }
  }
}

// ---- Баптаулар ----
template <class G> static inline void uiDrawSettings(G *g, const UiCtx &u) {
  uiTitle(g, u, "Баптау");
  static const char *const lab[7] = {"Түс стилі", "Сағат", "Аксессуар", "Экран сөну", "Түнгі сағат", "Мазаламау", "Өшіру"};
  static const char *const dndT[3] = {"Авто", "Өшірулі", "Қосулы"};
  const char *val[7] = {"", UI_CLK[u.clk % 8], UI_ACC[u.acc % 7], UI_SOFF_TXT[uiSoffIdx(u.soff)], UI_AOD[u.aod % 3], dndT[u.dnd % 3], u.powerArm ? "Растау үшін бас" : ""};
  for (int i = 0; i < 7; i++) {
    int y = UI_ROW_TOP + i * UI_ROW_H;
    if (i) g->drawFastHLine(18, y - 1, UI_W - 36, dim565(u.c, 0.15f));
    kzDraw(g, KZ_M, 20, y + 1, lab[i], i == 6 ? UI_ORANGE : dim565(u.c, 0.85f), KZ_LEFT);
    if (i == 0) {
      for (int k = 0; k < u.nTheme && k < 6; k++) {
        int cx = UI_W - 20 - (u.nTheme - 1 - k) * 22 - 8, cy = y + UI_ROW_H / 2 - 1;
        g->fillCircle(cx, cy, 8, u.theme[k]);
        if (k == u.themeIdx) { for (int r = 12; r <= 13; r++) g->drawCircle(cx, cy, r, u.theme[k]); }
      }
    } else if (i == 6) {
      kzDraw(g, KZ_S, UI_W - 20, y + 9, val[i], UI_ORANGE, KZ_RIGHT);
    } else {
      kzDraw(g, KZ_S, UI_W - 40, y + 9, val[i], dim565(u.c, 0.6f), KZ_RIGHT);
      uiChevron(g, UI_W - 28, y + 10, dim565(u.c, 0.4f));
    }
  }
}

template <class G> static inline void uiDrawSystem(G *g, const UiCtx &u) {
  uiTitle(g, u, "Жүйе");
  struct Row { const char *l; bool ok; char v[24]; } r[12];
  int n = 0;
  auto add = [&](const char *l, bool ok, const char *v) { r[n].l = l; r[n].ok = ok; snprintf(r[n].v, 24, "%s", v); n++; };
  add("Сенсорлы экран", u.okTouch, u.okTouch ? "дұрыс" : "қате");
  add("Қозғалыс сенсоры", u.okImu, u.okImu ? "дұрыс" : "қате");
  add("Қуат (PMU)", u.okPmu, u.okPmu ? "дұрыс" : "қате");
  add("Динамик", u.okSnd, u.okSnd ? "дұрыс" : "қате");
  add("Bluetooth", true, !u.ble ? "өшірулі" : (u.bleConn ? "қосылды" : "күтуде"));
  add("Wi-Fi", true, !u.wifi ? "өшірулі" : (u.wifiOk ? "қосылды" : (u.wifiBusy ? "іздеуде" : "қосулы")));
  add("Уақыт", u.timeOk, u.timeOk ? "синхрон" : "жоқ");
  char b[24];
  snprintf(b, sizeof(b), "%u КБ", (unsigned)u.heapKb); add("Бос жад", u.heapKb > 40, b);
  snprintf(b, sizeof(b), "%u сағ %u мин", (unsigned)(u.upMin / 60), (unsigned)(u.upMin % 60)); add("Жұмыс уақыты", true, b);
  {
    static const char *const W[4] = {"қуат", "жүйелік", "қате", "кернеу"};
    snprintf(b, sizeof(b), "%s", u.safe ? "қауіпсіз" : W[u.rstWhy % 4]);
    add("Соңғы старт", u.rstWhy < 2, b);
  }
  if (u.resetArm) add("Бәрі өшеді. Растау?", false, "бас");
  else add("Нұсқа", true, u.ver);
  for (int i = 0; i < n; i++) {
    int y = 32 + i * 23;
    uint16_t col = r[i].ok ? dim565(u.c, 0.8f) : UI_ORANGE;
    if (r[i].ok) g->fillCircle(20, y + 10, 3, dim565(u.c, 0.5f));
    else { StrokePath a, c2; a.pt(0, 0); a.pt(1, 1); c2.pt(1, 0); c2.pt(0, 1); strokePoly(g, a, 15, y + 5, 10, 10, 2, UI_ORANGE); strokePoly(g, c2, 15, y + 5, 10, 10, 2, UI_ORANGE); }
    kzDraw(g, KZ_S, 34, y + 1, r[i].l, col, KZ_LEFT);
    kzDraw(g, KZ_S, UI_W - 16, y + 1, r[i].v, r[i].ok ? dim565(u.c, 0.55f) : UI_ORANGE, KZ_RIGHT);
  }
}

// ---- Таймер/Pomodoro таңдау ----
template <class G> static inline void uiDrawPicker(G *g, const UiCtx &u, bool pomo) {
  uiTitle(g, u, pomo ? "Фокус" : "Таймер");
  for (int i = 0; i < 6; i++) {
    int x, y, w, h; uiGrid(UI_PICK_TOP, UI_PICK_H, i, &x, &y, &w, &h);
    uiTile(g, x, y, w, h, u.c, false);
    char a[16], b[24];
    if (pomo) { snprintf(a, sizeof(a), "%d", UI_POMO_W[i]); snprintf(b, sizeof(b), "демал. %d", UI_POMO_B[i]); }
    else { snprintf(a, sizeof(a), "%d", UI_TMR_MIN[i]); snprintf(b, sizeof(b), "мин"); }
    strokeNumber(g, x + w / 2, y + 28, atoi(a), 14, 26, 3, UI_WHITE);
    kzDraw(g, KZ_S, x + w / 2, y + 48, b, dim565(u.c, 0.6f), KZ_CENTER);
  }
  bool running = pomo ? u.pomoOn : u.tmrOn;
  if (running) {
    uiTile(g, 12, 212, 280, 44, UI_ORANGE, true);
    kzDraw(g, KZ_M, UI_W / 2, 218, "Тоқтату", UI_ORANGE, KZ_CENTER);
  } else {
    kzDraw(g, KZ_S, UI_W / 2, 224, pomo ? "жұмыс · демалыс, минут" : "минут", dim565(u.c, 0.35f), KZ_CENTER);
  }
}

// ---- Жаңарту беті ----
template <class G> static inline void uiDrawUpdate(G *g, const UiCtx &u) {
  uiTitle(g, u, "Жаңарту");
  int cx = UI_W / 2;
  char b[40];
  snprintf(b, sizeof(b), "Нұсқа %s · жинақ %d", u.ver, u.fwBuild);
  kzDraw(g, KZ_S, cx, 36, b, dim565(u.c, 0.5f), KZ_CENTER);
  uint16_t col = u.c;
  const char *head = "", *sub = "", *btn = nullptr;
  switch (u.otaSt) {
    case 0: head = "Тексеру"; sub = "Жаңа нұсқа бар ма?"; btn = "Тексеру"; break;
    case 1: head = "Тексерілуде"; sub = "Wi-Fi арқылы"; break;
    case 2: head = "Жаңа нұсқа жоқ"; sub = "Ең соңғы прошивка"; btn = "Қайта тексеру"; break;
    case 3: head = "Жаңа нұсқа бар"; snprintf(b, sizeof(b), "жинақ %d қолжетімді", u.newBuild); sub = b; btn = "Жаңарту"; col = UI_ORANGE; break;
    case 4: head = "Жүктелуде"; sub = "Өшірмеңіз"; col = UI_ORANGE; break;
    case 5: head = "Дайын"; sub = "Қайта қосылады..."; break;
    default: head = "Қате"; sub = u.otaErr; btn = "Қайта тексеру"; col = UI_ORANGE; break;
  }
  if (u.otaSt == 4) {
    strokeNumber(g, cx, 100, u.otaPct, 22, 42, 4, UI_WHITE);
    g->fillRoundRect(40, 142, 224, 6, 3, dim565(u.c, 0.2f));
    int bw = 224 * u.otaPct / 100;
    if (bw > 4) g->fillRoundRect(40, 142, bw, 6, 3, UI_ORANGE);
    kzDraw(g, KZ_M, cx, 170, head, col, KZ_CENTER);
    kzDraw(g, KZ_S, cx, 204, sub, dim565(u.c, 0.55f), KZ_CENTER);
    return;
  }
  kzDraw(g, KZ_M, cx, 88, head, UI_WHITE, KZ_CENTER);
  kzDraw(g, KZ_S, cx, 130, sub, dim565(col, 0.8f), KZ_CENTER);
  if (btn) {
    uiTile(g, 40, 168, 224, 56, col, true);
    kzDraw(g, KZ_M, cx, 182, btn, col, KZ_CENTER);
  }
}

// ---- Сенсор тексеру: көпіршік еңкейткен жағына қарай жылжиды. Бағыт кері болса, төмендегі түймемен түзетіледі ----
template <class G> static inline void uiDrawSensor(G *g, const UiCtx &u) {
  uiTitle(g, u, "Сенсор");
  int cx = UI_W / 2, cy = 124, R = 78;
  for (int k = 0; k < 2; k++) for (int i = 0; i < 120; i++) { float a = 6.2831853f * i / 120; g->fillCircle(cx + (int)(cosf(a) * (R - k)), cy + (int)(sinf(a) * (R - k)), 0, dim565(u.c, 0.4f)); }
  g->drawFastHLine(cx - R, cy, 2 * R, dim565(u.c, 0.15f));
  g->drawFastVLine(cx, cy - R, 2 * R, dim565(u.c, 0.15f));
  float bx = u.ax * (u.tsxp ? 1 : -1) * R, by = u.ay * (u.tsyp ? 1 : -1) * R;
  float bl = sqrtf(bx * bx + by * by), lim = R - 12;
  if (bl > lim) { bx *= lim / bl; by *= lim / bl; }
  g->fillCircle(cx + (int)bx, cy + (int)by, 12, u.c);
  g->fillCircle(cx + (int)bx, cy + (int)by, 6, 0);
  char b[40];
  snprintf(b, sizeof(b), "x %.2f   y %.2f   z %.2f", u.ax, u.ay, u.az);
  kzDraw(g, KZ_S, cx, 184, b, dim565(u.c, 0.7f), KZ_CENTER);
  kzDraw(g, KZ_S, cx, 204, "Көпіршік еңкейген жаққа барады", dim565(u.c, 0.4f), KZ_CENTER);
  uiTile(g, 12, 226, 136, 44, u.c, false);
  kzDraw(g, KZ_S, 80, 238, u.tsxp ? "X бағыты: +" : "X бағыты: -", u.c, KZ_CENTER);
  uiTile(g, 156, 226, 136, 44, u.c, false);
  kzDraw(g, KZ_S, 224, 238, u.tsyp ? "Y бағыты: +" : "Y бағыты: -", u.c, KZ_CENTER);
}

// ---- Wi-Fi баптау беті (Pip өз нүктесін ашады) ----
template <class G> static inline void uiDrawWifiSetup(G *g, const UiCtx &u) {
  uiTitle(g, u, "Wi-Fi баптау");
  int cx = UI_W / 2;
  kzDraw(g, KZ_S, cx, 36, "1. Телефонда Wi-Fi тізімінен:", dim565(u.c, 0.6f), KZ_CENTER);
  kzDraw(g, KZ_M, cx, 60, "Pip-Setup", u.c, KZ_CENTER);
  char b[40];
  snprintf(b, sizeof(b), "Құпиясөз: %s", u.wsPin);
  kzDraw(g, KZ_S, cx, 96, b, UI_WHITE, KZ_CENTER);
  kzDraw(g, KZ_S, cx, 132, "2. Браузерде ашыңыз:", dim565(u.c, 0.6f), KZ_CENTER);
  kzDraw(g, KZ_M, cx, 156, "192.168.4.1", u.c, KZ_CENTER);
  const char *st; uint16_t col = u.c;
  if (u.wsSt == 2 || u.wsSt == 3) {
    if (u.wifiSt == 2) st = "Қосылды";
    else if (u.wifiSt == 3) { st = "Қосылмады: құпиясөз?"; col = UI_ORANGE; }
    else st = "Желіге қосылуда...";
  } else if (u.wsSt == 1) st = "Телефон қосылды";
  else { st = "Телефонды күтуде..."; col = dim565(u.c, 0.5f); }
  uiTile(g, 24, 206, 256, 46, col, u.wsSt != 0);
  kzDraw(g, KZ_S, cx, 220, st, col, KZ_CENTER);
}

// ---- Бірінші қосылу шеберi ----
template <class G> static inline void uiDrawOnb(G *g, const UiCtx &u) {
  int cx = UI_W / 2, st = u.onbStep;
  for (int i = 0; i < 5; i++) g->fillCircle(cx - 24 + i * 12, 276, 3, i <= st ? u.c : dim565(u.c, 0.2f));
  const char *btn = "Келесі";
  char b[40];
  switch (st) {
    case 0:
      kzDraw(g, KZ_L, cx, 62, "Сәлем!", UI_WHITE, KZ_CENTER);
      kzDraw(g, KZ_M, cx, 126, "Мен Pip.", u.c, KZ_CENTER);
      kzDraw(g, KZ_S, cx, 168, "Бірнеше қадамда таныса отырайық", dim565(u.c, 0.6f), KZ_CENTER);
      btn = "Бастау";
      break;
    case 1:
      kzDraw(g, KZ_M, cx, 18, "Түс таңдаңыз", UI_WHITE, KZ_CENTER);
      for (int k = 0; k < u.nTheme && k < 6; k++) {
        int tx = 56 + (k % 3) * 96, ty = 96 + (k / 3) * 64;
        g->fillCircle(tx, ty, 16, u.theme[k]);
        if (k == u.themeIdx) for (int r = 21; r <= 22; r++) g->drawCircle(tx, ty, r, u.theme[k]);
      }
      break;
    case 2: {
      kzDraw(g, KZ_M, cx, 18, "Дыбыс деңгейі", UI_WHITE, KZ_CENTER);
      static const char *const L[3] = {"Тыныш", "Орташа", "Қатты"};
      static const int V[3] = {25, 55, 85};
      int sel = u.vol < 40 ? 0 : (u.vol < 70 ? 1 : 2);
      for (int i = 0; i < 3; i++) {
        uiTile(g, 12 + i * 96, 90, 88, 80, u.c, i == sel);
        kzDraw(g, KZ_S, 12 + i * 96 + 44, 112, L[i], i == sel ? UI_WHITE : dim565(u.c, 0.8f), KZ_CENTER);
        snprintf(b, sizeof(b), "%d%%", V[i]);
        kzDraw(g, KZ_S, 12 + i * 96 + 44, 138, b, dim565(u.c, 0.55f), KZ_CENTER);
      }
      kzDraw(g, KZ_S, cx, 184, "Басып тыңдап көріңіз", dim565(u.c, 0.4f), KZ_CENTER);
      break;
    }
    case 3: {
      kzDraw(g, KZ_M, cx, 18, "Телефон", UI_WHITE, KZ_CENTER);
      kzDraw(g, KZ_S, cx, 66, "Link бетін телефонда ашыңыз:", dim565(u.c, 0.7f), KZ_CENTER);
      kzDraw(g, KZ_S, cx, 92, "groowin.github.io/Pip/link", UI_WHITE, KZ_CENTER);
      bool bo = u.bleConn, to = u.timeOk;
      g->fillCircle(40, 142, 4, bo ? u.c : UI_ORANGE);
      kzDraw(g, KZ_S, 56, 133, "Bluetooth", dim565(u.c, 0.8f), KZ_LEFT);
      kzDraw(g, KZ_S, UI_W - 32, 133, bo ? "қосылды" : "күтуде", bo ? dim565(u.c, 0.6f) : UI_ORANGE, KZ_RIGHT);
      g->fillCircle(40, 172, 4, to ? u.c : UI_ORANGE);
      kzDraw(g, KZ_S, 56, 163, "Уақыт", dim565(u.c, 0.8f), KZ_LEFT);
      kzDraw(g, KZ_S, UI_W - 32, 163, to ? "синхрон" : "жоқ", to ? dim565(u.c, 0.6f) : UI_ORANGE, KZ_RIGHT);
      if (!(bo && to)) btn = "Өткізу";
      break;
    }
    default:
      kzDraw(g, KZ_L, cx, 52, "Дайын!", UI_WHITE, KZ_CENTER);
      kzDraw(g, KZ_S, cx, 118, "Оңға сырғыту: қолданбалар", dim565(u.c, 0.8f), KZ_CENTER);
      kzDraw(g, KZ_S, cx, 144, "Төмен: жылдам баптаулар", dim565(u.c, 0.8f), KZ_CENTER);
      kzDraw(g, KZ_S, cx, 170, "Жоғары: бүгін · Солға: баптау", dim565(u.c, 0.8f), KZ_CENTER);
      btn = "Бастау";
      break;
  }
  uiTile(g, 40, 208, 224, 50, u.c, true);
  kzDraw(g, KZ_M, cx, 220, btn, u.c, KZ_CENTER);
}

// ---- Басуды анықтау. Қайтарады: әрекет коды (val - сырғыты мәні) ----
static inline int uiHit(int page, const UiCtx &u, int x, int y, int *val) {
  *val = 0;
  if (y < 26 && page != UI_QUICK && page != UI_TODAY) return UA_BACK;
  auto in = [&](int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; };
  switch (page) {
    case UI_LAUNCH:
      for (int i = 0; i < 6; i++) {
        int app = u.launchPage * 6 + i; if (app >= APP_N) break;
        int tx, ty, tw, th; uiGrid(UI_LAUNCH_TOP, UI_LAUNCH_H, i, &tx, &ty, &tw, &th);
        if (in(tx, ty, tw, th)) return UA_APP0 + app;
      }
      break;
    case UI_QUICK:
      for (int i = 0; i < 6; i++) {
        int tx, ty, tw, th; uiGrid(UI_QUICK_TOP, UI_QUICK_H, i, &tx, &ty, &tw, &th);
        if (in(tx, ty, tw, th)) return UA_Q0 + i;
      }
      if (in(0, UI_SLIDER_Y - 22, UI_W, 44)) {
        int v = (x - UI_SLIDER_X0) * 100 / (UI_SLIDER_X1 - UI_SLIDER_X0);
        *val = v < 0 ? 0 : (v > 100 ? 100 : v);
        return UA_VOL;
      }
      break;
    case UI_TODAY:
      if (in(12, 104, 88, 80)) return UA_T_WX;
      if (in(204, 104, 88, 80)) return UA_T_LV;
      break;
    case UI_SETTINGS:
      for (int i = 0; i < 7; i++) {
        int ry = UI_ROW_TOP + i * UI_ROW_H;
        if (!in(0, ry, UI_W, UI_ROW_H)) continue;
        if (i == 0) {
          for (int k = 0; k < u.nTheme && k < 6; k++) {
            int cx = UI_W - 20 - (u.nTheme - 1 - k) * 22 - 8;
            if (x >= cx - 11 && x <= cx + 11) return UA_TH0 + k;
          }
          return UA_NONE;
        }
        return i == 6 ? UA_POWER : UA_S0 + i;
      }
      break;
    case UI_UPDATE:
      if (in(40, 168, 224, 56)) return UA_UPD;
      break;
    case UI_SYSTEM:
      if (in(0, 32 + 10 * 23 - 2, UI_W, 26)) return UA_RESET;
      break;
    case UI_CAL:
      if (in(0, 6, 90, 44)) return UA_CAL_PREV;
      if (in(214, 6, 90, 44)) return UA_CAL_NEXT;
      break;
    case UI_ALARM:
      if (in(30, 36, 120, 56)) return UA_AL_HU;
      if (in(154, 36, 120, 56)) return UA_AL_MU;
      if (in(30, 140, 120, 56)) return UA_AL_HD;
      if (in(154, 140, 120, 56)) return UA_AL_MD;
      if (in(40, 192, 224, 56)) return UA_AL_TG;
      break;
    case UI_SW:
      if (in(40, 150, 224, 56)) return UA_SW_GO;
      if (in(40, 216, 224, 44)) return UA_SW_RST;
      break;
    case UI_CALC:
      for (int i = 0; i < 19; i++) { int tx, ty, tw, th; uiCalcRect(i, &tx, &ty, &tw, &th); if (in(tx - 2, ty - 2, tw + 4, th + 4)) return UA_CALC0 + i; }
      break;
    case UI_SENSOR:
      if (in(12, 226, 136, 44)) return UA_TSX;
      if (in(156, 226, 136, 44)) return UA_TSY;
      break;
    case UI_ONB:
      if (in(40, 208, 224, 50)) return UA_ONB_NEXT;
      if (u.onbStep == 1) for (int k = 0; k < 6; k++) {
        int tx = 56 + (k % 3) * 96, ty = 96 + (k / 3) * 64;
        if ((x - tx) * (x - tx) + (y - ty) * (y - ty) <= 28 * 28) return UA_TH0 + k;
      }
      if (u.onbStep == 2) for (int i = 0; i < 3; i++) if (in(12 + i * 96, 90, 88, 80)) return UA_OV0 + i;
      break;
    case UI_PICK_TIMER:
    case UI_PICK_POMO:
      for (int i = 0; i < 6; i++) {
        int tx, ty, tw, th; uiGrid(UI_PICK_TOP, UI_PICK_H, i, &tx, &ty, &tw, &th);
        if (in(tx, ty, tw, th)) return UA_P0 + i;
      }
      if ((page == UI_PICK_POMO ? u.pomoOn : u.tmrOn) && in(12, 212, 280, 44)) return UA_PSTOP;
      break;
    default: break;
  }
  return UA_NONE;
}
