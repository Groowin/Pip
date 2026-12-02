// EyePet.ino - Waveshare ESP32-S3-Touch-AMOLED-1.75C үшін "цифрлық дос".
//
// Arduino IDE баптаулары (Waveshare мысалдарының README-інен):
//   Board: ESP32S3 Dev Module | Flash Size: 32MB
//   Partition Scheme: 32M Flash (4.8MB APP/22MB FATFS)
//   PSRAM: OPI PSRAM | USB CDC On Boot: Enabled
// Кітапханалар: Waveshare 1.75C репозиторийіндегі examples/arduino/libraries папкасы.
//
// ЭКРАНДЫ БАСУ (қимыл-әрекеттер):
//   ортасын бас ............ сипау (қуанады) | ойын кезінде: ештеңе
//   жоғарғы сол жағы ........ сағатты 4 секунд көрсету
//   жоғарғы оң жағы ........ аты-жөнді көрсету (ENABLE_PC_CONTROL 1 болса: ДК режимін қосу/өшіру)
//   төменгі сол жағы ........ келесі түс тақырыбы
//   төменгі ортасы .......... минимал режимді қосу/өшіру
//   төменгі оң жағы ......... ойынды бастау / ойыннан шығу
// ОЙЫН: платаны еңкейтіп, сақинаны жарқыраған нүктеге жеткіз. 20 секунд.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "Arduino_GFX_Library.h"
#include "pin_config.h"          // XPOWERS_CHIP_AXP2101 осында анықталады, сондықтан XPowersLib-тен бұрын
#include "XPowersLib.h"
#include "SensorQMI8658.hpp"
#include "TouchDrvCSTXXX.hpp"
#include <Preferences.h>
#include "Face.h"

// ================= БАПТАУЛАР =================
#define BRIGHT_NORMAL   120      // экран жарықтығы 0..255 (азырақ = аккумулятор ұзағырақ)
#define BRIGHT_SLEEP     30
#define FRAME_MS         40      // ~25 кадр/с (баяу болса 50-ге өсір)
#define TILT_X_SIGN     1.0f     // көз/ойын бағыты кері болса, -1.0f қой
#define TILT_Y_SIGN     1.0f
#define TILT_GAIN       3.0f     // көздің еңкейтуге сезімталдығы
#define GAME_SPEED    600.0f     // ойындағы сақина жылдамдығы (пиксель/с на 1 g)
#define JOY_DECAY_S     0.05f    // көңіл-күй секундына қанша азаяды (демо үшін 0.6)

// Уақыт: Wi-Fi көрсетілсе, жүктегенде интернеттен алынады да, Wi-Fi өшіріледі.
// Көрсетілмесе, уақыт = соңғы жүктеу уақыты + жұмыс уақыты (қуатты өшірсең, қате болады).
#define WIFI_SSID       ""       // өз Wi-Fi атауың (2.4 GHz). Бос = пайдаланылмайды
#define WIFI_PASS       ""
#define TZ_STRING       "<+05>-5"  // UTC+5 (Орал, Батыс Қазақстан). Басқа аймақ үшін өзгерт

// Компьютерді блютуз арқылы басқару (дыбыс, play/pause). 1 = қосу.
// PcControl.h құрастырудан өткен, бірақ платада тексерілмеген; алдымен 0 күйінде негізгі код жұмыс істесін.
#define ENABLE_PC_CONTROL 0
// ==============================================

#define FW_VERSION  "1.1.0"
#define NAME_MAXW   280          // аты-жөн суретінің ең үлкен ені (пиксель)
#define NAME_MAXH   40           // биіктігі

// Бет салынатын аймақ (экран ортасына симметриялы, сақинаға тимейді)
#define CANVAS_X 81
#define CANVAS_Y 88
#define CANVAS_W 304
#define CANVAS_H 290

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *gfx = new Arduino_CO5300(
  bus, LCD_RESET, 0 /* rotation */, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
Arduino_Canvas *canvas = new Arduino_Canvas(CANVAS_W, CANVAS_H, gfx, CANVAS_X, CANVAS_Y);

#if ENABLE_PC_CONTROL
#include "PcControl.h"
PcControl pc;
#endif

XPowersPMU power;
SensorQMI8658 qmi;
IMUdata acc;
TouchDrvCST92xx touch;
int16_t tx[5], ty[5];
volatile bool touchFlag = false;

Face face;

// ---- аты-жөн: сайт суретке айналдырып жібереді, плата жадында сақтайды ----
Preferences prefs;
uint8_t nameBmp[NAME_MAXH * ((NAME_MAXW + 7) / 8)];   // 1 бит/пиксель, ең үлкен бит бірінші
uint16_t nameW = 0, nameH = 0;      // ені 280-ге дейін жетеді, сондықтан uint8_t жеткіліксіз
uint32_t nameUntil = 0;
String serialLine;

struct Theme { uint8_t ar, ag, ab, br, bg, bb; };
const Theme THEMES[] = {
  {127, 232, 255, 255, 143, 177},  // көгілдір
  {141, 255, 194, 255, 179, 167},  // жалбыз
  {255, 200,  87, 255, 154, 138},  // янтарь
  {255, 158, 203, 255, 194, 214},  // қызғылт
  {195, 166, 255, 255, 158, 203},  // күлгін
  {242, 244, 247, 217, 220, 226},  // ақ
};
const int THEME_N = sizeof(THEMES) / sizeof(THEMES[0]);
int themeIdx = 0;

bool touchOk = false, imuOk = false, pmuOk = false;
float joy = 70;                     // көңіл-күй 0..100
int batPct = -1;                    // -1 = белгісіз
bool charging = false, autoSad = false, autoLow = false, faceDown = false, pcMode = false;
uint32_t lastAct = 0, yawnAt = 0, lastTap = 0, lastShake = 0, lastImu = 0, lastBat = 0;
uint32_t lastFrame = 0, lastLog = 0, frames = 0, lastBrain = 0, lastGame = 0, clockUntil = 0, lastPcSend = 0;
uint8_t curBright = BRIGHT_NORMAL;
float bx = 0, by = 0;               // еңкейту базалық деңгейі (баяу бейімделеді)
bool bSeeded = false;

// ---------- ойын ----------
bool gameOn = false;
float gpx, gpy, gsx, gsy, gbx, gby;
int gscore = 0;
uint32_t gend = 0;

void gameSpawn() {
  gsx = 30 + rand() % (CANVAS_W - 60);
  gsy = 40 + rand() % (CANVAS_H - 80);
}
void gameStart(uint32_t now) {
  gameOn = true; gscore = 0; gend = now + 20000; lastGame = now;
  gpx = CANVAS_W / 2; gpy = CANVAS_H / 2;
  gbx = acc.x; gby = acc.y;          // ойын басындағы ұстау қалпы - нөлдік нүкте
  gameSpawn();
}
void gameEnd(uint32_t now) {
  gameOn = false;
  joy = min(100.0f, joy + gscore * 3.0f);
  face.setMood(gscore >= 6 ? M_HAPPY : M_SAD, 2600, now);
}
void gameStep(uint32_t now) {
  float dt = (now - lastGame) / 1000.0f;
  lastGame = now;
  gpx += (acc.x - gbx) * TILT_X_SIGN * GAME_SPEED * dt;
  gpy += (acc.y - gby) * TILT_Y_SIGN * GAME_SPEED * dt;
  gpx = max(20.0f, min((float)CANVAS_W - 20, gpx));
  gpy = max(20.0f, min((float)CANVAS_H - 20, gpy));
  float ddx = gpx - gsx, ddy = gpy - gsy;
  if (ddx * ddx + ddy * ddy < 28.0f * 28.0f) { gscore++; gameSpawn(); }
  if (now > gend) gameEnd(now);
}
void gameDraw(uint32_t now) {
  canvas->fillScreen(0);
  int pr = 10 + (int)(2.5f * sinf(now / 120.0f));
  canvas->fillCircle((int)gsx, (int)gsy, pr + 6, dim565(face.colAcc, 0.25f));
  canvas->fillCircle((int)gsx, (int)gsy, pr, face.colAcc);
  canvas->fillCircle((int)gpx, (int)gpy, 22, face.colAcc);
  canvas->fillCircle((int)gpx, (int)gpy, 15, 0);
  char b[16];
  snprintf(b, sizeof(b), "%d  %d", gscore, (int)max(0, (int)((gend - now) / 1000) + 1));
  canvas->setTextColor(face.colAcc);
  canvas->setTextSize(4);
  canvas->setCursor(CANVAS_W / 2 - (int)strlen(b) * 12, 6);
  canvas->print(b);
}

// ---------- көңіл-күй сақинасы (экран шетінде) ----------
const int RING_N = 240, RING_R = 214;
int ringOn = -1;
void ringDot(int i, bool lit) {
  float a = (-90.0f + i * 360.0f / RING_N) * 3.14159f / 180.0f;
  gfx->fillCircle(233 + (int)(RING_R * cosf(a)), 233 + (int)(RING_R * sinf(a)), 3,
                  dim565(face.colAcc, lit ? 0.55f : 0.12f));
}
void drawRing(bool force) {
  int on = (int)(RING_N * joy / 100.0f);
  if (!force && on == ringOn) return;
  if (force || ringOn < 0) { for (int i = 0; i < RING_N; i++) ringDot(i, i < on); }
  else { for (int i = min(on, ringOn); i < max(on, ringOn); i++) ringDot(i, i < on); }
  ringOn = on;
}

void applyTheme(int i) {
  themeIdx = i % THEME_N;
  const Theme &t = THEMES[themeIdx];
  face.colAcc = rgb565(t.ar, t.ag, t.ab);
  face.colBlush = rgb565(t.br, t.bg, t.bb);
  drawRing(true);
}

// ---------- уақыт ----------
void initTime() {
  setenv("TZ", TZ_STRING, 1);
  tzset();
  // 1) қор: бағдарлама құрастырылған уақыт
  char mon[4]; int d = 1, y = 2026, hh = 0, mm = 0, ss = 0;
  sscanf(__DATE__, "%3s %d %d", mon, &d, &y);
  sscanf(__TIME__, "%d:%d:%d", &hh, &mm, &ss);
  const char *months = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *p = strstr(months, mon);
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = p ? (int)(p - months) / 3 : 0; t.tm_mday = d;
  t.tm_hour = hh; t.tm_min = mm; t.tm_sec = ss; t.tm_isdst = -1;
  struct timeval tv = {mktime(&t), 0};
  settimeofday(&tv, NULL);
  // 2) интернеттен нақты уақыт (Wi-Fi көрсетілсе)
  if (WIFI_SSID[0]) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) delay(200);
    if (WiFi.status() == WL_CONNECTED) {
      configTzTime(TZ_STRING, "pool.ntp.org", "time.google.com");
      struct tm now_tm;
      if (getLocalTime(&now_tm, 5000)) Serial.println("time synced via NTP");
      else Serial.println("WARN: NTP failed, using build time");
    } else {
      Serial.println("WARN: Wi-Fi failed, using build time");
    }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);               // аккумулятор үнемдеу
  }
}
void drawClock() {
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  char b[8];
  snprintf(b, sizeof(b), "%02d:%02d", t.tm_hour, t.tm_min);
  int my = 233 + 112 - CANVAS_Y;
  canvas->fillRect(30, my - 34, CANVAS_W - 60, 68, 0);
  canvas->setTextColor(face.colAcc);
  canvas->setTextSize(6);
  canvas->setCursor((CANVAS_W - 5 * 36) / 2, my - 24);
  canvas->print(b);
}

// ---------- аты-жөн және Serial командалары ----------
// Командалар (115200, әр команда \n-мен аяқталады):
//   hello            -> "EYEPET <нұсқа>"           (сайт құрылғыны осылай таниды)
//   status           -> күй жолы
//   namebmp W H HEX  -> аты-жөн суретін сақтап, көрсету
//   showname         -> аты-жөнді 4 секунд көрсету
//   clearname        -> аты-жөнді өшіру
//   style R G B E A  -> Studio: түс (0..255), көз пішіні E (0..3), аксессуар A (0..2); "style reset"
//   qr N HEX         -> QR модульдері (N x N, жолдар бойынша биттер), 20 секунд көрсетеді; qrclear
//   set screenoff S  -> экран S секундтан кейін сөнеді (0 = сөнбейді)
//   stats            -> фокус, таймер, стиль, QR күйі
static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}
void loadName() {
  prefs.begin("eyepet", false);
  nameW = prefs.getUShort("nw16", 0);
  nameH = prefs.getUShort("nh16", 0);
  size_t n = ((size_t)(nameW + 7) / 8) * nameH;
  if (!nameW || !nameH || nameW > NAME_MAXW || nameH > NAME_MAXH || n > sizeof(nameBmp) ||
      prefs.getBytesLength("nb") != n) {
    nameW = nameH = 0;
    return;
  }
  prefs.getBytes("nb", nameBmp, n);
}
void drawName() {
  if (!nameW) return;
  int my = 233 + 112 - CANVAS_Y;                       // ауыз тұрған орын
  canvas->fillRect(0, my - 26, CANVAS_W, 52, 0);
  canvas->drawBitmap((CANVAS_W - nameW) / 2, my - nameH / 2, nameBmp, nameW, nameH, face.colAcc);
}
// ---------- баптаулар, QR картасы, фокус, экранды өшіру ----------
#define QR_MAXN 41
uint16_t screenOffS = 60;          // экран өздігінен сөну таймері (секунд), 0 = өшпейді
bool screenOn = true;
uint8_t stR = 127, stG = 232, stB = 255, stE = 0, stA = 0;   // Studio: түс, көз пішіні, аксессуар
bool styleSet = false;
uint8_t qrN = 0, qrBits[(QR_MAXN * QR_MAXN + 7) / 8];        // QR модульдері, жолдар бойынша, ең үлкен бит бірінші
uint32_t qrUntil = 0, focusUntil = 0, focusStart = 0, faceDownAt = 0, focusTotal = 0, focusLast = 0;
bool focusing = false;

void applyStyle() {
  face.colAcc = rgb565(stR, stG, stB);
  face.eyeShape = stE;
  face.accessory = stA;
  drawRing(true);
}
void loadSettings() {
  screenOffS = prefs.getUShort("soff", 60);
  focusTotal = prefs.getUInt("ftot", 0);
  styleSet = prefs.getUChar("ss", 0) == 1;
  if (styleSet) {
    stR = prefs.getUChar("sr", 127); stG = prefs.getUChar("sg", 232); stB = prefs.getUChar("sb", 255);
    stE = prefs.getUChar("se", 0) % 4; stA = prefs.getUChar("sa", 0) % 3;
  }
  qrN = prefs.getUChar("qn", 0);
  size_t nb = ((size_t)qrN * qrN + 7) / 8;
  if (qrN < 1 || qrN > QR_MAXN || prefs.getBytesLength("qb") != nb) qrN = 0;
  else prefs.getBytes("qb", qrBits, nb);
}
void screenSleep() {
  if (!screenOn) return;
  screenOn = false;
  gfx->displayOff();
}
void screenWake(uint32_t now) {
  lastAct = now;
  if (screenOn) return;
  screenOn = true;
  gfx->displayOn();
  gfx->setBrightness(curBright);
}
void drawQr() {
  int tot = qrN + 8;                                  // 4 модуль бос жиек (қажет)
  int s = min(CANVAS_W, CANVAS_H) / tot;
  if (s < 1) s = 1;
  int size = tot * s, x0 = (CANVAS_W - size) / 2, y0 = (CANVAS_H - size) / 2;
  canvas->fillRect(x0, y0, size, size, 0xFFFF);
  for (int r = 0; r < qrN; r++)
    for (int c = 0; c < qrN; c++) {
      int i = r * qrN + c;
      if (qrBits[i >> 3] & (0x80 >> (i & 7))) canvas->fillRect(x0 + (c + 4) * s, y0 + (r + 4) * s, s, s, 0x0000);
    }
}
void drawFocus() {
  int my = 233 + 112 - CANVAS_Y;
  canvas->fillRect(0, my - 52, CANVAS_W, 104, 0);
  char b[24];
  canvas->setTextColor(face.colAcc);
  snprintf(b, sizeof(b), "+%u min", (unsigned)focusLast);
  canvas->setTextSize(5);
  canvas->setCursor((CANVAS_W - (int)strlen(b) * 30) / 2, my - 38);
  canvas->print(b);
  snprintf(b, sizeof(b), "total %u", (unsigned)focusTotal);
  canvas->setTextSize(2);
  canvas->setCursor((CANVAS_W - (int)strlen(b) * 12) / 2, my + 10);
  canvas->print(b);
}
// Жоғарғы оң жағын басу: аты-жөн -> QR -> жасыру
void cycleCard(uint32_t now) {
  if (qrUntil > now) { qrUntil = 0; return; }
  if (nameUntil > now && qrN) { nameUntil = 0; qrUntil = now + 20000; return; }
  if (nameW) nameUntil = now + 4000;
  else if (qrN) qrUntil = now + 20000;
}

void handleLine(String line, uint32_t now) {
  line.trim();
  if (line == "hello") {
    Serial.println("EYEPET " FW_VERSION);
  } else if (line == "status") {
    Serial.printf("OK status name=%d joy=%.0f bat=%d theme=%d\n", (int)(nameW > 0), joy, batPct, themeIdx);
  } else if (line == "showname") {
    nameUntil = now + 4000;
    Serial.println("OK showname");
  } else if (line == "clearname") {
    prefs.remove("nw16"); prefs.remove("nh16"); prefs.remove("nb");
    nameW = nameH = 0;
    Serial.println("OK clearname");
  } else if (line.startsWith("namebmp ")) {
    int sp1 = line.indexOf(' ', 8), sp2 = sp1 < 0 ? -1 : line.indexOf(' ', sp1 + 1);
    if (sp1 < 0 || sp2 < 0) { Serial.println("ERR format"); return; }
    int w = line.substring(8, sp1).toInt(), h = line.substring(sp1 + 1, sp2).toInt();
    size_t n = ((size_t)(w + 7) / 8) * h;
    if (w < 1 || h < 1 || w > NAME_MAXW || h > NAME_MAXH) { Serial.println("ERR size"); return; }
    if ((size_t)(line.length() - sp2 - 1) != n * 2) { Serial.println("ERR length"); return; }
    for (size_t i = 0; i < n; i++) {
      int hi = hexVal(line[sp2 + 1 + i * 2]), lo = hexVal(line[sp2 + 2 + i * 2]);
      if (hi < 0 || lo < 0) { Serial.println("ERR hex"); return; }
      nameBmp[i] = (uint8_t)((hi << 4) | lo);
    }
    nameW = (uint16_t)w; nameH = (uint16_t)h;
    prefs.putUShort("nw16", nameW);
    prefs.putUShort("nh16", nameH);
    if (prefs.putBytes("nb", nameBmp, n) != n) { Serial.println("ERR save"); return; }
    nameUntil = now + 4000;
    screenWake(now);
    Serial.printf("OK namebmp %d %d\n", w, h);
  } else if (line == "style reset") {
    styleSet = false; stE = stA = 0; prefs.putUChar("ss", 0);
    face.eyeShape = 0; face.accessory = 0;
    applyTheme(0);
    Serial.println("OK style reset");
  } else if (line.startsWith("style ")) {
    int r, g, b, e, a;
    if (sscanf(line.c_str() + 6, "%d %d %d %d %d", &r, &g, &b, &e, &a) != 5 ||
        r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255 || e < 0 || e > 3 || a < 0 || a > 2) {
      Serial.println("ERR style"); return;
    }
    stR = r; stG = g; stB = b; stE = e; stA = a; styleSet = true;
    prefs.putUChar("sr", stR); prefs.putUChar("sg", stG); prefs.putUChar("sb", stB);
    prefs.putUChar("se", stE); prefs.putUChar("sa", stA); prefs.putUChar("ss", 1);
    applyStyle();
    screenWake(now);
    Serial.println("OK style");
  } else if (line.startsWith("qr ")) {
    int sp = line.indexOf(' ', 3);
    if (sp < 0) { Serial.println("ERR format"); return; }
    int n = line.substring(3, sp).toInt();
    if (n < 1 || n > QR_MAXN) { Serial.println("ERR size"); return; }
    size_t nb = ((size_t)n * n + 7) / 8;
    if ((size_t)(line.length() - sp - 1) != nb * 2) { Serial.println("ERR length"); return; }
    for (size_t i = 0; i < nb; i++) {
      int hi = hexVal(line[sp + 1 + i * 2]), lo = hexVal(line[sp + 2 + i * 2]);
      if (hi < 0 || lo < 0) { Serial.println("ERR hex"); return; }
      qrBits[i] = (uint8_t)((hi << 4) | lo);
    }
    qrN = (uint8_t)n;
    prefs.putUChar("qn", qrN);
    if (prefs.putBytes("qb", qrBits, nb) != nb) { Serial.println("ERR save"); return; }
    qrUntil = now + 20000;
    screenWake(now);
    Serial.printf("OK qr %d\n", n);
  } else if (line == "qrclear") {
    prefs.remove("qn"); prefs.remove("qb"); qrN = 0; qrUntil = 0;
    Serial.println("OK qrclear");
  } else if (line.startsWith("set screenoff ")) {
    long v = line.substring(14).toInt();
    if (v < 0 || v > 3600) { Serial.println("ERR range"); return; }
    screenOffS = (uint16_t)v;
    prefs.putUShort("soff", screenOffS);
    Serial.printf("OK set screenoff %ld\n", v);
  } else if (line == "stats") {
    Serial.printf("OK stats focus=%u screenoff=%u qr=%d name=%d style=%d,%d,%d,%d,%d fw=%s\n",
                  (unsigned)focusTotal, (unsigned)screenOffS, (int)qrN, (int)(nameW > 0),
                  styleSet ? stR : 127, styleSet ? stG : 232, styleSet ? stB : 255, (int)stE, (int)stA, FW_VERSION);
  } else if (line.length()) {
    Serial.println("ERR unknown");
  }
}
void readSerial(uint32_t now) {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialLine.length()) { handleLine(serialLine, now); serialLine = ""; }
    } else if (serialLine.length() < 4000) {
      serialLine += c;
    } else {
      serialLine = "";
    }
  }
}

// ---------- оқиғалар ----------
void onTap(uint32_t now) {
  lastAct = now;
  joy = min(100.0f, joy + 15.0f);
  face.setMood(M_HAPPY, 1800, now);
}
void onShake(uint32_t now) {
  lastAct = now;
  face.setMood(M_DIZZY, 2600, now);
}
// Платаны экранымен төмен қойғаннан кейін көтергенде: фокус уақытын есептейміз
void onPickUp(uint32_t now) {
  uint32_t mins = focusing ? (now - focusStart) / 60000UL : 0;
  focusing = false;
  if (mins >= 1) {
    focusLast = mins;
    focusTotal += mins;
    prefs.putUInt("ftot", focusTotal);
    joy = min(100.0f, joy + mins * 0.5f);
    focusUntil = now + 6000;
    face.setMood(M_HAPPY, 6000, now);
  } else {
    face.setMood(M_HAPPY, 1500, now);
  }
}
void togglePc(uint32_t now) {
#if ENABLE_PC_CONTROL
  pcMode = !pcMode;
  face.wink(now);
  Serial.println(pcMode ? "PC mode ON" : "PC mode OFF");
#else
  cycleCard(now);
  face.wink(now);
#endif
}
// Экранның қай жеріне басылғанына қарай әрекет
void onTouch(uint32_t now, int x, int y) {
  lastAct = now;
  if (gameOn) { if (y > 380 && x > 311) gameEnd(now); return; }
  if (y < 110) {
    if (x < 233) clockUntil = now + 4000; else togglePc(now);
    return;
  }
  if (y > 380) {
    if (x < 155) applyTheme(themeIdx + 1);
    else if (x < 311) face.minimal = !face.minimal;
    else gameStart(now);
    return;
  }
#if ENABLE_PC_CONTROL
  if (pcMode) { pc.press(PC_PLAY_PAUSE); return; }
#endif
  onTap(now);
}

// ---------- датчиктер ----------
void readImu(uint32_t now) {
  if (!imuOk || now - lastImu < 20) return;       // ~50 Гц
  lastImu = now;
  if (!qmi.getDataReady()) return;
  if (!qmi.getAccelerometer(acc.x, acc.y, acc.z)) return;

  float mag = sqrtf(acc.x * acc.x + acc.y * acc.y + acc.z * acc.z);   // тыныш тұрғанда ~1.0 g
  if (!gameOn && fabsf(mag - 1.0f) > 1.0f && now - lastShake > 3000) { lastShake = now; onShake(now); }
  if (!gameOn) {
    if (acc.z < -0.7f && !faceDown) {
      faceDown = true; faceDownAt = now; focusing = true; focusStart = now; lastAct = now;
      face.setMood(M_SLEEPY, 0, now);
    } else if (acc.z > -0.4f && faceDown) {
      faceDown = false; screenWake(now); onPickUp(now);
    }
  }
  if (!bSeeded) { bx = acc.x; by = acc.y; bSeeded = true; }
  bx += (acc.x - bx) * 0.01f;
  by += (acc.y - by) * 0.01f;
  float dx = acc.x - bx, dy = acc.y - by;
  bool still = fabsf(dx) < 0.08f && fabsf(dy) < 0.08f;
  if (!still) lastAct = now;                      // қозғалыс = белсенділік (экран сөнбейді)
  face.allowGlance(still && clockUntil < now);
  if (clockUntil > now) face.look(0, 0.8f);
  else if (!still) face.look(dx * TILT_GAIN * TILT_X_SIGN, dy * TILT_GAIN * TILT_Y_SIGN);

#if ENABLE_PC_CONTROL
  if (pcMode && !gameOn && now - lastPcSend > 300) {   // алға/артқа еңкейту = дыбыс деңгейі
    if (dy * TILT_Y_SIGN > 0.35f) { pc.press(PC_VOL_UP); lastPcSend = now; }
    else if (dy * TILT_Y_SIGN < -0.35f) { pc.press(PC_VOL_DOWN); lastPcSend = now; }
  }
#endif
}

void readBattery(uint32_t now) {
  if (!pmuOk || now - lastBat < 10000) return;
  lastBat = now;
  if (power.isBatteryConnect()) batPct = power.getBatteryPercent();
  charging = power.isCharging();
}

// ---------- мінез-құлық ----------
void brain(uint32_t now) {
  float dt = (now - lastBrain) / 1000.0f;
  lastBrain = now;
  joy = max(0.0f, joy - JOY_DECAY_S * dt);
  if (faceDown && screenOn && now - faceDownAt > 3000) screenSleep();          // фокус: экран бетімен төмен болса сөнеді
  else if (!faceDown && screenOn && screenOffS && !gameOn && qrUntil <= now && now - lastAct > screenOffS * 1000UL) screenSleep();
  if (gameOn) return;
  Mood m = face.getMood();

  if (m == M_NORMAL && joy < 25) { face.setMood(M_SAD, 0, now); autoSad = true; }
  if (autoSad && m == M_SAD && joy >= 25) { autoSad = false; face.setMood(M_NORMAL, 0, now); }
  if (m != M_SAD) autoSad = false;

  bool low = (batPct >= 0 && batPct < 20 && !charging);
  if (m == M_NORMAL && low) { face.setMood(M_SLEEPY, 0, now); autoLow = true; }
  if (autoLow && !low) { autoLow = false; face.setMood(M_HAPPY, 2000, now); }

  if (m == M_NORMAL && now > yawnAt && now - lastAct > 8000) {
    face.setMood(M_YAWN, 1800, now);
    yawnAt = now + 14000 + rand() % 8000;
  }
  if (m == M_NORMAL && now - lastAct > 15000) face.setMood(M_SLEEPY, 0, now);

  uint8_t want = (face.getMood() == M_SLEEPY) ? BRIGHT_SLEEP : BRIGHT_NORMAL;
  if (screenOn && want != curBright) { curBright = want; gfx->setBrightness(curBright); }
}

// ---------- іске қосу ----------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("EyePet: start");

  Wire.begin(IIC_SDA, IIC_SCL);

  pinMode(TP_RST, OUTPUT);               // сенсорды қайта қосу (Waveshare мысалындағыдай)
  digitalWrite(TP_RST, LOW);
  delay(30);
  digitalWrite(TP_RST, HIGH);
  delay(50);
  delay(1000);

  if (!canvas->begin()) {                // canvas->begin() экранды да инициализациялайды
    Serial.println("ERROR: canvas->begin() failed (Tools -> PSRAM: OPI PSRAM қосылған ба?)");
  }
  gfx->fillScreen(RGB565_BLACK);
  gfx->setBrightness(curBright);

  touch.setPins(TP_RST, TP_INT);
  touchOk = touch.begin(Wire, 0x5A, IIC_SDA, IIC_SCL);
  if (touchOk) {
    Serial.print("touch model: ");
    Serial.println(touch.getModelName());
    touch.sleep();
    touch.reset();
    touch.setMaxCoordinates(466, 466);
    touch.setMirrorXY(true, true);
    attachInterrupt(TP_INT, []() { touchFlag = true; }, FALLING);
  } else {
    Serial.println("WARN: touch is not online");
  }

  imuOk = qmi.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (imuOk) {
    qmi.configAccelerometer(SensorQMI8658::ACC_RANGE_4G, SensorQMI8658::ACC_ODR_125Hz, SensorQMI8658::LPF_MODE_0);
    qmi.enableAccelerometer();
  } else {
    Serial.println("WARN: QMI8658 (IMU) not found");
  }

  pmuOk = power.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (pmuOk) {
    power.enableBattDetection();
    power.enableBattVoltageMeasure();
  } else {
    Serial.println("WARN: AXP2101 (PMU) not found");
  }

  initTime();
#if ENABLE_PC_CONTROL
  pc.begin("EyePet");
#endif

  uint32_t now = millis();
  lastAct = lastBrain = lastFrame = lastLog = lastGame = now;
  yawnAt = now + 14000;
  randomSeed(esp_random());
  face.begin(now);
  loadName();
  loadSettings();
  if (nameW) nameUntil = now + 3500;       // қосылғанда аты-жөнді көрсету
  if (styleSet) applyStyle(); else applyTheme(0);
}

void loop() {
  uint32_t now = millis();

  if (touchFlag) {
    touchFlag = false;
    if (touchOk && touch.getPoint(tx, ty, touch.getSupportTouchPoint()) && now - lastTap > 350) {
      lastTap = now;
      if (!screenOn) screenWake(now);            // экран сөніп тұрса, бірінші басу тек оятады
      else onTouch(now, tx[0], ty[0]);
    }
  }
  readImu(now);
  readBattery(now);
  readSerial(now);
  brain(now);
  if (!screenOn) { delay(20); return; }         // экран сөніп тұр: сызбаймыз, қуат үнемдейміз
  if (!gameOn) drawRing(false);

  if (now - lastFrame >= FRAME_MS) {
    lastFrame = now;
    if (gameOn) {
      gameStep(now);
      gameDraw(now);
    } else if (qrUntil > now) {
      canvas->fillScreen(0);
      drawQr();
      lastAct = now;                             // QR көрсетіліп тұрғанда экран сөнбейді
    } else {
      face.update(now);
      canvas->fillScreen(0);
      face.draw(canvas, CANVAS_X, CANVAS_Y);
      if (clockUntil > now) drawClock();
      else if (focusUntil > now) drawFocus();
      else if (nameUntil > now) drawName();
#if ENABLE_PC_CONTROL
      if (pcMode) canvas->fillCircle(CANVAS_W / 2, 8, 6, pc.connected ? face.colAcc : dim565(face.colAcc, 0.3f));
#endif
    }
    canvas->flush();
    frames++;
  }

  if (now - lastLog >= 3000) {     // Serial Monitor-ға диагностика (115200)
    Serial.printf("fps=%.1f mood=%d joy=%.0f bat=%d%% chg=%d theme=%d game=%d acc=%.2f,%.2f,%.2f\n",
                  frames * 1000.0f / (now - lastLog), (int)face.getMood(), joy, batPct,
                  (int)charging, themeIdx, (int)gameOn, acc.x, acc.y, acc.z);
    frames = 0;
    lastLog = now;
  }
}
