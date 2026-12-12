// EyePet.ino - Waveshare ESP32-S3-Touch-AMOLED-1.75C үшін "цифрлық дос".
//
// Arduino IDE баптаулары (Waveshare мысалдарының README-інен):
//   Board: ESP32S3 Dev Module | Flash Size: 32MB
//   Partition Scheme: 32M Flash (4.8MB APP/22MB FATFS)
//   PSRAM: OPI PSRAM | USB CDC On Boot: Enabled
// Кітапханалар: Waveshare 1.75C репозиторийіндегі examples/arduino/libraries папкасы.
//
// ЫМ-ИШАРА (Nav.ino):
//   свайп ->  Қолданбалар | свайп ↓ Жылдам баптаулар | свайп ↑ Бүгін | свайп <- Баптау
//   Pip-тің сол көзі / оң көзі / ауызы ... әртүрлі реакция (5 рет тез бассаңыз ренжиді)
//   ұзақ басу ....................... құшақтау   |   жоғарғы сол жақ: сағат -> ауа райы, оң жақ: визитка/есеп
// ОЙЫН: платаны еңкейтіп, сақинаны жарқыраған нүктеге жеткіз. 20 секунд.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_task_wdt.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "Arduino_GFX_Library.h"
#include "pin_config.h"          // XPOWERS_CHIP_AXP2101 осында анықталады, сондықтан XPowersLib-тен бұрын
#include "XPowersLib.h"
#include "SensorQMI8658.hpp"
#include "SensorPCF85063.hpp"
#include "TouchDrvCSTXXX.hpp"
#include <Preferences.h>
#include "esp_sntp.h"
#include <stdarg.h>
#include "Face.h"
#include "LinkUtil.h"
#include "Stroke.h"
#include "Glyphs.h"
#include "Life.h"
#include "Sound.h"
#include "Ui.h"
#include "Motion.h"

// ================= БАПТАУЛАР =================
#define BRIGHT_NORMAL   120      // экран жарықтығы 0..255 (азырақ = аккумулятор ұзағырақ)
#define BRIGHT_SLEEP     30
#define FRAME_MS         40      // ~25 кадр/с (баяу болса 50-ге өсір)
#define TILT_X_SIGN     1.0f     // көз/ойын бағыты кері болса, -1.0f қой
#define TILT_Y_SIGN     1.0f
#define TILT_GAIN       3.5f     // көздің еңкейтуге сезімталдығы
#define GAME_SPEED    600.0f     // ойындағы сақина жылдамдығы (пиксель/с на 1 g)
#define JOY_DECAY_S     0.05f    // көңіл-күй секундына қанша азаяды (демо үшін 0.6)

// Уақыт: Wi-Fi көрсетілсе, жүктегенде интернеттен алынады да, Wi-Fi өшіріледі.
// Көрсетілмесе, уақыт = соңғы жүктеу уақыты + жұмыс уақыты (қуатты өшірсең, қате болады).
#define WIFI_SSID       ""       // өз Wi-Fi атауың (2.4 GHz). Бос = пайдаланылмайды
#define WIFI_PASS       ""
#define TZ_STRING       "<+05>-5"  // UTC+5 (Орал, Батыс Қазақстан). Басқа аймақ үшін өзгерт

// Телефонмен BLE байланысы (Android Chrome, бет: link/index.html). 1 = қосу.
#define ENABLE_LINK 1
// ==============================================

#define FW_VERSION  "2.36.1-dev"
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

#if ENABLE_LINK
#include "Link.h"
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
SensorPCF85063 rtc;                 // аппараттық сағат: қуат өшсе де уақыт сақталады
bool rtcOk = false;
float joy = 70;                     // көңіл-күй 0..100
int batPct = -1;                    // -1 = белгісіз
bool usbIn = false, usbPrev = false;     // USB қуаты қосулы (зарядтау тоқтаса да)
uint8_t dockMode = 1;                    // мини дос: зарядта тұрғанда сағат көрсетіп тұрады (NVS "dock")
bool charging = false, autoSad = false, autoLow = false, faceDown = false;
uint32_t lastAct = 0, yawnAt = 0, lastShake = 0, lastImu = 0, lastBat = 0;
uint16_t frameMs = 33;                  // бейімделгіш кадр аралығы (30 кадр/с, ауырласа 40-50)
uint32_t lastFrame = 0, lastLog = 0, frames = 0, lastBrain = 0, lastGame = 0, clockUntil = 0;
uint8_t curBright = BRIGHT_NORMAL;
float bx = 0, by = 0;               // еңкейту базалық деңгейі (баяу бейімделеді)
bool bSeeded = false;
// ауа райы (телефоннан келеді; drawClock қолданады, сондықтан осы жерде)
uint32_t tmrEndAt = 0;             // таймер аяқталатын millis(); 0 = таймер жоқ
void screenWake(uint32_t now);     // алдын ала жариялау (Life блогы қолданады)
extern bool safeMode;              // қатарынан қате болса ауыр функциялар өшеді
#include "MechClock.h"
#include "WifiJoin.h"
#include "ClockFaces.h"
volatile uint8_t vcState = 0;       // дауыс: 0 бос, 1 тыңдау, 2 жіберу/ойлану, 3 жауапты ойнату
volatile bool ntfyBusy = false;   // Wi-Fi сессиясы (ntfy/күнтізбе/бағам) жүріп жатыр (Wi-Fi радиосын бөліспеу үшін)
#include "Setup.h"
#include "Ota.h"
#include "Skills.h"
#include "VoiceDsp.h"
#include "WakeDsp.h"
#include "es7210.h"
void showToast(const char *t, uint32_t now);
uint8_t clockStyle = 0;            // 0 сандар, 1 + күні, 2 + секунд сызығы, 3 механикалық
uint8_t homeMode = 0;              // басты бет: 0 Pip, 1 сағат (NVS "home"); сағат стилі 3..7 толық экранда
uint32_t peekUntil = 0;            // сағат басты бетте Pip-ті көрсету мерзімі (басқанда)
uint32_t clockBrowseUntil = 0;     // «Сағат» қолданбасы: свайппен стиль таңдау
uint32_t clockMsgUntil = 0;        // сағат астындағы қысқа жазу (стиль аты, басты бет)
char clockMsg[32] = "";
bool bigShown = false;             // толық экран канвас көрсетілген (жиектерді тазалау керек)
float tiltXs = 1.0f, tiltYs = 1.0f;   // еңкейту бағыты (Сенсор қолданбасында түзетіледі)
DayLog dayLog;                     // соңғы 7 күндегі фокус минуттары
uint32_t briefUntil = 0;           // таңғы есеп картасы көрінетін мерзім
uint32_t briefDay = 0;             // есеп көрсетілген соңғы күн (NVS-те сақталады)
uint32_t weatherUntil = 0;         // ауа райы картасы көрінетін мерзім
// Pomodoro: жұмыс/демалыс циклдері
bool pomoOn = false;
uint8_t pomoPhase = 0;             // 0 жұмыс, 1 демалыс
uint8_t pomoDone = 0, pomoW = 25, pomoB = 5;
uint32_t pomoEnd = 0, pomoLen = 0; // фаза аяқталатын millis() және ұзақтығы (мс)
uint32_t focusTotal = 0, focusLast = 0;   // фокус минуттары (Life және Pomodoro қолданады)
uint32_t gBest = 0;                // ойындағы ең жақсы нәтиже
uint8_t themeSaved = 0;            // меню арқылы таңдалған түс стилі
uint8_t dndMode = 0;               // Мазаламау: 0 авто (22-07), 1 өшірулі, 2 қосулы
int onbStep = 0;                   // бірінші қосылу шебері
uint8_t rstWhy = 0;                // 0 қуат, 1 жүйелік, 2 қате, 3 кернеу
bool safeMode = false;             // қатарынан қате болса: ауыр функциялар өшеді
uint32_t resetArmUntil = 0, powerArmUntil = 0;
bool torchOn = false;              // фонарь
uint8_t torchMode = 0;             // 0 ақ, 1 жылы, 2 қызыл, 3 SOS
uint32_t torchStartAt = 0;
bool torchDirty = false;
int16_t uiTapX = 0, uiTapY = 0;    // соңғы басу нүктесі (жарқ ету үшін)
uint32_t uiTapAt = 0;
int uiKeyPrev = 0;                // беттер ауысуын анықтау (Nav.ino)
UiPage uiPage = UI_FACE;           // қазіргі бет (Nav.ino басқарады)
uint32_t heartUntil = 0, hintUntil = 0;   // құшақ жүрегі, жиек нұсқаулары
bool wxKnown = false, wxFx = true;
int wxCode = 0, wxTemp = 0;
uint8_t wxKind = 0;                 // 0 ашық, 1 бұлтты, 2 жаңбыр, 3 қар, 4 тұман
uint32_t wxAt = 0;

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
  char tb[12];
  if ((uint32_t)gscore > gBest) {
    gBest = (uint32_t)gscore;
    prefs.putUInt("gbest", gBest);
    snprintf(tb, sizeof(tb), "best %d", gscore);
    if (gscore > 0) soundPlay(SND_FANFARE);
  } else {
    snprintf(tb, sizeof(tb), "%d", gscore);
  }
  showToast(tb, now);
}
void gameStep(uint32_t now) {
  float dt = (now - lastGame) / 1000.0f;
  lastGame = now;
  gpx += (acc.x - gbx) * tiltXs * GAME_SPEED * dt;
  gpy += (acc.y - gby) * tiltYs * GAME_SPEED * dt;
  gpx = max(20.0f, min((float)CANVAS_W - 20, gpx));
  gpy = max(20.0f, min((float)CANVAS_H - 20, gpy));
  float ddx = gpx - gsx, ddy = gpy - gsy;
  if (ddx * ddx + ddy * ddy < 28.0f * 28.0f) { gscore++; soundScore(gscore); gameSpawn(); }
  if (now > gend) gameEnd(now);
}
void gameDraw(uint32_t now) {
  canvas->fillScreen(0);
  int pr = 10 + (int)(2.5f * sinf(now / 120.0f));
  canvas->fillCircle((int)gsx, (int)gsy, pr + 6, dim565(face.colAcc, 0.25f));
  canvas->fillCircle((int)gsx, (int)gsy, pr, face.colAcc);
  canvas->fillCircle((int)gpx, (int)gpy, 22, face.colAcc);
  canvas->fillCircle((int)gpx, (int)gpy, 15, 0);
  strokeNumber(canvas, CANVAS_W / 2, 36, gscore, 22, 40, 4, face.colAcc);
  kzDraw(canvas, KZ_S, CANVAS_W / 2, CANVAS_H - 26, "Шығу: экранды бас", dim565(face.colAcc, 0.35f), KZ_CENTER);
  int left = gend > now ? (int)(gend - now) : 0;                 // қалған уақыт: жұқа сызық
  int bw = (int)(180L * left / 20000L);
  canvas->fillRoundRect(CANVAS_W / 2 - 90, 66, 180, 4, 2, dim565(face.colAcc, 0.2f));
  if (bw > 3) canvas->fillRoundRect(CANVAS_W / 2 - 90, 66, bw, 4, 2, face.colAcc);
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

bool nightTintNow = false, nightColorOn = true;     // түнде көз жылы (янтарь) түске ауысады
void applyTheme(int i) {
  themeIdx = i % THEME_N;
  const Theme &t = THEMES[themeIdx];
  if (nightTintNow) {                                   // 30% тақырып + 70% янтарь, 15% күңгірттеу
    int r = ((t.ar * 30 + 255 * 70) / 100) * 85 / 100, g = ((t.ag * 30 + 140 * 70) / 100) * 85 / 100, b = ((t.ab * 30 + 50 * 70) / 100) * 85 / 100;
    face.colAcc = rgb565((uint8_t)r, (uint8_t)g, (uint8_t)b);
  } else face.colAcc = rgb565(t.ar, t.ag, t.ab);
  face.colBlush = face.colAcc;                         // минимализм: қызару да акцент түсінде (күңгірт)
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
  int my = 233 + 112 - CANVAS_Y;
  canvas->fillRect(30, my - 38, CANVAS_W - 60, 76, 0);
  strokeTime(canvas, CANVAS_W / 2, my, 36, 64, 5, face.colAcc, t.tm_hour, t.tm_min);
  if (clockStyle == 1) {                               // күні: THU 3 DEC
    char d[40];
    snprintf(d, sizeof(d), "%s, %d %s", UI_DOW[t.tm_wday % 7], t.tm_mday, UI_MON[t.tm_mon % 12]);
    canvas->fillRect(30, my - 64, CANVAS_W - 60, 24, 0);
    kzDraw(canvas, KZ_S, CANVAS_W / 2, my - 62, d, dim565(face.colAcc, 0.65f), KZ_CENTER);
  } else if (clockStyle == 2) {                        // секунд сызығы
    int bw = 200, bx0 = (CANVAS_W - bw) / 2, by0 = my - 50;
    canvas->fillRoundRect(bx0, by0, bw, 4, 2, dim565(face.colAcc, 0.2f));
    int fw = bw * (t.tm_sec + 1) / 60;
    canvas->fillRoundRect(bx0, by0, fw, 4, 2, face.colAcc);
  }
  if (wxKnown) {                                       // температура (телефоннан келген соңғы мән)
    char w[12];
    snprintf(w, sizeof(w), "%d°", wxTemp);
    canvas->fillRect(60, 24, CANVAS_W - 120, 34, 0);
    kzDraw(canvas, KZ_M, CANVAS_W / 2, 24, w, face.colAcc, KZ_CENTER);
  }
}

// Механикалық сағат: секунд тілі үздіксіз жүреді (time() секундына синхрондалады)
void drawMechOn(Arduino_Canvas *g, int cx, int cy, int R, uint32_t now) {
  static int lastSec = -1;
  static uint32_t secMs = 0;
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  if (t.tm_sec != lastSec) { lastSec = t.tm_sec; secMs = now; }
  float frac = (now - secMs) / 1000.0f;
  if (frac > 1.0f) frac = 1.0f;
  mechClockDraw(g, cx, cy, R, t.tm_hour, t.tm_min, t.tm_sec + frac, t.tm_mday, now, face.colAcc, UI_WHITE, UI_ORANGE);
}
void drawMech(uint32_t now) { drawMechOn(canvas, CANVAS_W / 2, CANVAS_H / 2 + 2, 138, now); }

// ---------- Link: радио (BLE/Wi-Fi), телефоннан уақыт, ауа райы, хабарлама ----------
#if ENABLE_LINK
Link phoneLink;
#endif
bool bleEnabled = true, wifiEnabled = false;
char tzStr[40] = TZ_STRING;
uint32_t timeSyncAt = 0;            // millis(): соңғы сәтті уақыт синхроны (0 = әлі болмады)
// Wi-Fi: SSID/құпия сөз NVS жадында сақталады (репозиторийде емес). Сәтті болса NTP-мен уақыт алып, Wi-Fi өшеді.
volatile uint8_t wifiState = 0;     // 0 бос, 1 жүріп жатыр, 2 сәтті, 3 қате
uint32_t wifiNextAt = 0;            // 0 = жоспарланбаған
bool timeAuto = true;              // уақытты автоматты түзету: қосылғанда және тәулігіне бір рет (Wi-Fi сақталған болса, Wi-Fi қосулы болмаса да)
uint8_t tsTry = 0;                 // сәтсіз синхроннан кейінгі қайталау саны
// хабарлама белгісі
uint8_t notifN = 0;
uint32_t notifAt = 0;
// экрандағы қысқа жазу (Bluetooth/Wi-Fi ауыстырғанда)
uint32_t toastUntil = 0;
uint32_t callAnimAt = 0;               // Google шақырылған сәт: сағат/бет үстінде тарайтын сақиналар
volatile uint32_t vcPeakRms = 0;       // жазу кезіндегі ең жоғары дыбыс деңгейі (микрофон естіп тұр ма)
char toastTxt[44] = "";

// Жауап: Serial-ға да, телефонға да (BLE) жіберіледі
struct Reply {
  void println(const char *s) {
    Serial.println(s);
#if ENABLE_LINK
    phoneLink.send(String(s));
#endif
  }
  void printf(const char *fmt, ...) {
    char b[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    size_t n = strlen(b);
    while (n && (b[n - 1] == '\n' || b[n - 1] == '\r')) b[--n] = 0;
    println(b);
  }
} reply;

void applyBle(bool on) {
  bleEnabled = on;
#if ENABLE_LINK
  if (on) phoneLink.begin("EyePet"); else phoneLink.end();
#endif
}
void applyTz(int offMin) {
  tzFromOffset(offMin, tzStr, sizeof(tzStr));
  setenv("TZ", tzStr, 1);
  tzset();
}
struct WifiJob { char ssid[33]; char pass[65]; char tz[40]; };
volatile bool sntpDone = false;
void sntpCb(struct timeval *tv) { sntpDone = true; }
void wifiTask(void *arg) {
  WifiJob *j = (WifiJob *)arg;
  uint8_t res = 3;
  if (wifiJoin(j->ssid, j->pass)) {
    // getLocalTime() RTC-дан қалпына келген уақытта бірден "true" береді, сондықтан нақты SNTP жауабын күтеміз
    sntpDone = false;
    sntp_set_time_sync_notification_cb(sntpCb);
    configTzTime(j->tz, "pool.ntp.org", "time.google.com");
    for (int i = 0; i < 100 && !sntpDone; i++) vTaskDelay(pdMS_TO_TICKS(100));
    if (sntpDone) res = 2;
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  delete j;
  wifiState = res;
  vTaskDelete(NULL);
}
// Жақын Wi-Fi желілерін көрсету (телефон нүктесі көрінетінін тексеру үшін)
struct ScanRow { char ssid[33]; int8_t rssi; uint8_t ch; uint8_t open; };
ScanRow scanRows[12];
volatile int scanN = 0;
volatile bool scanReady = false;
void wifiScanTask(void *arg) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);
  vTaskDelay(pdMS_TO_TICKS(150));
  int n = WiFi.scanNetworks(false, true, false, 300);
  int k = 0;
  for (int i = 0; i < n && k < 12; i++) {                       // күші бойынша сұрыпталған; бірдей атаулар қосылмайды
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false;
    for (int j = 0; j < k; j++) if (s == scanRows[j].ssid) dup = true;
    if (dup) continue;
    strlcpy(scanRows[k].ssid, s.c_str(), sizeof(scanRows[k].ssid));
    scanRows[k].rssi = (int8_t)WiFi.RSSI(i); scanRows[k].ch = (uint8_t)WiFi.channel(i); scanRows[k].open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    k++;
  }
  WiFi.scanDelete();
  WiFi.mode(WIFI_OFF);
  scanN = k; scanReady = true;
  wifiState = 0;
  vTaskDelete(NULL);
}
void wifiSyncStart(uint32_t now) {
  if (wifiState == 1 || otaBusy || wsOn || ntfyBusy) return;
  String s = prefs.getString("wss", ""), p = prefs.getString("wsp", "");
  wifiNextAt = now + (wifiEnabled ? 6UL : 24UL) * 3600UL * 1000UL;   // келесі автоматты синхрон
  if (!s.length() || s.length() > 32 || p.length() > 64) { wifiState = 3; return; }
  WifiJob *j = new WifiJob();
  strlcpy(j->ssid, s.c_str(), sizeof(j->ssid));
  strlcpy(j->pass, p.c_str(), sizeof(j->pass));
  strlcpy(j->tz, tzStr, sizeof(j->tz));
  wifiState = 1;
  if (xTaskCreate(wifiTask, "wifisync", 8192, j, 1, NULL) != pdPASS) { delete j; wifiState = 3; }
}
// UTF-8 таңбасын ортасынан қимай көшіреді (қазақ әріптері 2 байт)
void u8cpy(char *dst, const char *src, size_t n) {
  size_t l = strlen(src);
  if (l >= n) { l = n - 1; while (l > 0 && ((uint8_t)src[l] & 0xC0) == 0x80) l--; }
  memcpy(dst, src, l); dst[l] = 0;
}
void showToast(const char *t, uint32_t now) {
  u8cpy(toastTxt, t, sizeof(toastTxt));
  toastUntil = now + 2000;
}
void toggleBle(uint32_t now) {
  prefs.putBool("ble", !bleEnabled);
  applyBle(!bleEnabled);
  showToast(bleEnabled ? "Bluetooth қосулы" : "Bluetooth өшірулі", now);
  face.wink(now);
}
void toggleWifi(uint32_t now) {
  wifiEnabled = !wifiEnabled;
  prefs.putBool("wifi", wifiEnabled);
  wifiNextAt = wifiEnabled ? now : (timeAuto ? now + 24UL * 3600UL * 1000UL : 0);
  showToast(wifiEnabled ? "Wi-Fi қосулы" : "Wi-Fi өшірулі", now);
  face.wink(now);
}

// Жаңбыр/қар бөлшектері (көздің үстінен өтеді)
#define DROP_N 18
struct Drop { int16_t x, y; };
Drop drops[DROP_N];
bool dropsInit = false;
bool wxFxActive(uint32_t now) {
  return wxFx && wxKnown && (wxKind == 2 || wxKind == 3) && now - wxAt < 3UL * 3600UL * 1000UL;
}
void drawFx() {
  if (!dropsInit) {
    for (int i = 0; i < DROP_N; i++) { drops[i].x = rand() % CANVAS_W; drops[i].y = rand() % CANVAS_H; }
    dropsInit = true;
  }
  bool rain = (wxKind == 2);
  uint16_t col = dim565(face.colAcc, rain ? 0.55f : 0.9f);
  for (int i = 0; i < DROP_N; i++) {
    Drop &d = drops[i];
    d.y += rain ? (9 + (i % 5)) : (2 + (i % 3));
    if (d.y > CANVAS_H) { d.y = -(rand() % 40); d.x = 6 + rand() % (CANVAS_W - 12); }
    if (d.y < 0 || d.y > CANVAS_H - 14) continue;               // шекарадан шықпау
    if (rain) canvas->drawLine(d.x, d.y, d.x - 2, d.y + 10, col);
    else {
      int sx = d.x + (int)(4 * sinf((d.y + i * 17) / 14.0f));
      if (sx > 4 && sx < CANVAS_W - 4) canvas->fillCircle(sx, d.y, 2, col);
    }
  }
}
// Минимал белгілер: эмоция (оң жақ жоғары), ауа райы (сол жақ жоғары). Бір түсті.
void drawGlyphs(uint32_t now) {
  uint16_t c = face.colAcc, soft = dim565(face.colAcc, 0.75f);
  switch (face.getMood()) {
    case M_SLEEPY: {
      float p = (now % 3200) / 3200.0f;
      glyphZ(canvas, 236, 40 - (int)(p * 14), 24, dim565(c, 0.9f - 0.7f * p));
      glyphZ(canvas, 264, 22 - (int)(p * 10), 16, dim565(c, 0.9f - 0.7f * p));
      break;
    }
    case M_SURPRISED: glyphExclaim(canvas, 252, 6, 40, c); break;
    case M_SAD: {
      float p = (now % 2600) / 2600.0f;
      glyphTear(canvas, 48, 170 + (int)(p * 34), 22, dim565(c, 1.0f - 0.8f * p));
      break;
    }
    case M_HAPPY: {
      int s = 34 + (int)(3 * sinf(now / 260.0f));
      glyphHeart(canvas, 246, 8, s, soft);
      break;
    }
    case M_DIZZY: {
      bool a = (now / 300) % 2;
      glyphSparkle(canvas, 238, 8, 26, a ? c : soft);
      glyphSparkle(canvas, 272, 36, 16, a ? soft : c);
      break;
    }
    default: break;
  }
  if (wxKnown && wxFx && now - wxAt < 3UL * 3600UL * 1000UL) {
    time_t n = time(nullptr);
    struct tm t;
    localtime_r(&n, &t);
    bool day = t.tm_hour >= 6 && t.tm_hour < 19;
    if (wxKind == 0) { if (day) glyphSun(canvas, 12, 8, 34, soft); else glyphMoon(canvas, 12, 8, 34, soft); }
    else if (wxKind == 2) glyphTear(canvas, 16, 8, 28, soft);
    else if (wxKind == 3) glyphSnow(canvas, 12, 8, 30, soft);
  }
}
// Ауа райы картасы: белгі, температура, қанша минут бұрын жаңартылғаны
void drawWeather(uint32_t now) {
  uint16_t c = face.colAcc, d = dim565(c, 0.35f);
  int cx = CANVAS_W / 2;
  if (!wxKnown) {
    glyphCloud(canvas, cx - 36, 40, 72, d);
    kzDraw(canvas, KZ_M, cx, 140, "Ауа райы жоқ", d, KZ_CENTER);
    kzDraw(canvas, KZ_S, cx, 176, "Link бетін ашыңыз", dim565(c, 0.3f), KZ_CENTER);
    return;
  }
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  bool day = t.tm_hour >= 6 && t.tm_hour < 19;
  int gx = cx - 36, gy = 24, gs = 72;
  switch (wxKind) {
    case 0: if (day) glyphSun(canvas, gx, gy, gs, c); else glyphMoon(canvas, gx, gy, gs, c); break;
    case 2:
      glyphCloud(canvas, gx, gy - 6, gs - 10, c);
      for (int k = 0; k < 3; k++) {                    // жаңбыр тамшылары
        int off = (int)((now / 90 + k * 4) % 12);
        canvas->drawLine(gx + 18 + k * 16, gy + 62 + off - 6, gx + 14 + k * 16, gy + 72 + off - 6, d);
      }
      break;
    case 3: glyphSnow(canvas, gx, gy, gs, c); break;
    case 4: glyphFog(canvas, gx, gy, gs, c); break;
    default: glyphCloud(canvas, gx, gy, gs, c); break;
  }
  int w = strokeInt(canvas, cx - 18, 168, wxTemp, 46, 84, 6, c);
  int ex = cx - 18 + w / 2 + 12;                       // градус белгісі және C
  for (int k = 5; k <= 7; k++) canvas->drawCircle(ex + 6, 134, k, c);
  StrokePath cc;
  cc.arc(.5f, .5f, .5f, .5f, .25f * SP_PI, 1.75f * SP_PI, 16);
  strokePoly(canvas, cc, ex + 22 + 3, 126 + 3, 34, 78, 6, c);
  uint32_t ago = (now - wxAt) / 60000UL;
  char b[28];
  if (ago < 1) snprintf(b, sizeof(b), "жаңа");
  else if (ago < 120) snprintf(b, sizeof(b), "%u мин бұрын", (unsigned)ago);
  else snprintf(b, sizeof(b), "%u сағ бұрын", (unsigned)(ago / 60));
  kzDraw(canvas, KZ_S, cx, 238, b, d, KZ_CENTER);
}
// Таңғы есеп: сәлем, ауа райы мен кеңес, кешегі фокус, қатар күндер
void drawBrief(uint32_t now) {
  uint16_t c = face.colAcc;
  int cx = CANVAS_W / 2;
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  kzDraw(canvas, KZ_L, cx, 10, "Қайырлы таң!", UI_WHITE, KZ_CENTER);
  char b[40];
  snprintf(b, sizeof(b), "%s, %d %s", UI_DOW[t.tm_wday % 7], t.tm_mday, UI_MON[t.tm_mon % 12]);
  kzDraw(canvas, KZ_S, cx, 58, b, dim565(c, 0.7f), KZ_CENTER);
  bool warn = false;
  if (wxKnown) {
    int gx = 36, gy = 92, gs = 56;
    uint16_t gc = c;
    switch (wxKind) {
      case 0: if (t.tm_hour >= 6 && t.tm_hour < 19) glyphSun(canvas, gx, gy, gs, gc); else glyphMoon(canvas, gx, gy, gs, gc); break;
      case 2: glyphCloud(canvas, gx, gy - 4, gs - 6, gc); canvas->drawLine(gx + 14, gy + 48, gx + 11, gy + 56, gc); canvas->drawLine(gx + 28, gy + 48, gx + 25, gy + 56, gc); break;
      case 3: glyphSnow(canvas, gx, gy, gs, gc); break;
      case 4: glyphFog(canvas, gx, gy, gs, gc); break;
      default: glyphCloud(canvas, gx, gy, gs, gc); break;
    }
    int w = strokeInt(canvas, 190, 120, wxTemp, 30, 52, 4, UI_WHITE);
    int ex = 190 + w / 2 + 10;
    for (int k = 3; k <= 4; k++) canvas->drawCircle(ex + 3, 100, k, UI_WHITE);
    const char *adv = "Күн жақсы, жақсы күн!";
    if (wxKind == 2) { adv = "Шатыр ала шық"; warn = true; }
    else if (wxKind == 3) { adv = "Жылы киін, қар жауып тұр"; warn = true; }
    else if (wxTemp <= -15) { adv = "Қатты суық, қалың киін"; warn = true; }
    else if (wxTemp >= 32) { adv = "Ыстық, су ішуді ұмытпа"; warn = true; }
    else if (wxTemp <= 5) adv = "Салқын, жылырақ киін";
    kzDraw(canvas, KZ_M, cx, 170, adv, warn ? UI_ORANGE : c, KZ_CENTER);
  } else {
    kzDraw(canvas, KZ_M, cx, 120, "Ауа райы жоқ", dim565(c, 0.4f), KZ_CENTER);
    kzDraw(canvas, KZ_S, cx, 156, "Link бетін ашыңыз", dim565(c, 0.3f), KZ_CENTER);
  }
  uint32_t today = todayNum();
  int ystd = today ? dayGet(dayLog, today, 1) : 0;
  int st = today ? dayStreak(dayLog, today) : 0;
  canvas->drawFastHLine(40, 214, CANVAS_W - 80, dim565(c, 0.18f));
  snprintf(b, sizeof(b), "Кеше: %d мин", ystd);
  kzDraw(canvas, KZ_S, cx, 226, b, dim565(c, 0.8f), KZ_CENTER);
  if (st > 0) { snprintf(b, sizeof(b), "%d күн қатар", st); kzDraw(canvas, KZ_S, cx, 252, b, dim565(c, 0.55f), KZ_CENTER); }
}
// Күй көрсеткіштері: BT/Wi-Fi нүктелері, хабарлама саны, қысқа жазу
void callRings(Arduino_GFX *g, int cx, int cy, int maxR, uint16_t col, uint32_t now) {   // 3 сақина баяулай тарап өшеді (ease-out)
  if (!callAnimAt || now - callAnimAt > 1500) return;
  for (int k = 0; k < 3; k++) {
    int32_t t = (int32_t)(now - callAnimAt) - k * 220;
    if (t <= 0 || t > 1100) continue;
    float p = t / 1100.0f, e = moEase(p);
    g->drawCircle(cx, cy, 24 + (int)(e * (maxR - 24)), dim565(col, 0.75f * (1.0f - p)));
    g->drawCircle(cx, cy, 25 + (int)(e * (maxR - 24)), dim565(col, 0.4f * (1.0f - p)));
  }
}
void drawHud(uint32_t now) {
#if ENABLE_LINK
  if (bleEnabled) canvas->fillCircle(CANVAS_W / 2 - 10, 8, 4, phoneLink.connected ? face.colAcc : dim565(face.colAcc, 0.3f));
#endif
  if (vcState == 1) canvas->fillCircle(CANVAS_W / 2, 8, 4, UI_ORANGE);       // микрофон қосулы
  if (wifiEnabled) canvas->fillCircle(CANVAS_W / 2 + 10, 8, 4, wifiState == 1 ? face.colAcc : dim565(face.colAcc, 0.3f));
  if (pomoOn) {                                        // Pomodoro: қалған уақыт, жұқа прогресс сызығы, аяқталған сессиялар
    uint32_t rem = pomoEnd > now ? (pomoEnd - now) / 1000UL : 0;
    uint16_t pc = pomoPhase ? dim565(face.colAcc, 0.55f) : face.colAcc;
    strokeTime(canvas, CANVAS_W / 2, 32, 12, 22, 3, pc, (int)(rem / 60) > 99 ? 99 : (int)(rem / 60), (int)(rem % 60));
    int bw = pomoLen ? (int)(100UL * (pomoLen - (pomoEnd > now ? pomoEnd - now : 0)) / pomoLen) : 0;
    canvas->fillRoundRect(CANVAS_W / 2 - 50, 52, 100, 3, 1, dim565(face.colAcc, 0.2f));
    if (bw > 2) canvas->fillRoundRect(CANVAS_W / 2 - 50, 52, bw, 3, 1, pc);
    int dn = pomoDone ? (int)((pomoDone - 1) % 4) + 1 : 0;
    for (int i = 0; i < 4; i++) canvas->fillCircle(CANVAS_W / 2 - 18 + i * 12, 64, 3, i < dn ? pc : dim565(face.colAcc, 0.2f));
  } else if (tmrEndAt) {
    uint32_t rem = (tmrEndAt - now) / 1000UL;
    int hh = rem >= 6000 ? (int)(rem / 3600) : (int)(rem / 60);
    int mm = rem >= 6000 ? (int)((rem % 3600) / 60) : (int)(rem % 60);
    strokeTime(canvas, CANVAS_W / 2, 32, 12, 22, 3, dim565(face.colAcc, 0.8f), hh, mm);
  }
  if (notifN) {
    char b[4];
    snprintf(b, sizeof(b), "%d", (int)notifN);
    canvas->fillCircle(CANVAS_W - 34, CANVAS_H - 46, 17, face.colAcc);
    kzDraw(canvas, KZ_S, CANVAS_W - 34, CANVAS_H - 57, b, 0, KZ_CENTER);
  }
  callRings(canvas, CANVAS_W / 2, CANVAS_H / 2, 130, face.colAcc, now);
  if (toastUntil > now) {
    canvas->fillRect(12, 24, CANVAS_W - 24, 36, 0);
    bool wide = kzWidth(KZ_M, toastTxt) > CANVAS_W - 40;
    kzDraw(canvas, wide ? KZ_S : KZ_M, CANVAS_W / 2, wide ? 30 : 26, toastTxt, face.colAcc, KZ_CENTER);
  }
}

// ---------- Pip API: сырттан келетін карточка (card), toast, mood ----------
uint32_t cardUntil = 0, cardStart = 0;
bool cardActive = false, cardListen = false, cardQuiet = false;   // cardListen: Google тыңдап тұр (тарайтын сақиналар)
char cardTitle[64] = "", cardBody[200] = "";
uint16_t cardCol = 0;
bool cardColor(const String &v, uint16_t &out) {
  String t = v; t.trim(); t.toLowerCase();
  if (t.startsWith("#")) t = t.substring(1);
  static const struct { const char *n; uint8_t r, g, b; } NM[] = {
    {"red", 255, 90, 90}, {"green", 110, 235, 140}, {"blue", 100, 160, 255}, {"orange", 255, 160, 70},
    {"yellow", 255, 220, 90}, {"pink", 255, 130, 200}, {"purple", 180, 130, 255}, {"cyan", 127, 232, 255}, {"white", 240, 240, 240}};
  for (auto &e : NM) if (t == e.n) { out = rgb565(e.r, e.g, e.b); return true; }
  if (t.length() == 6) {
    for (int i = 0; i < 6; i++) if (!isxdigit((unsigned char)t[i])) return false;
    long v2 = strtol(t.c_str(), nullptr, 16);
    out = rgb565((v2 >> 16) & 255, (v2 >> 8) & 255, v2 & 255);
    return true;
  }
  return false;
}
// Мәтінді ені бойынша жолдарға бөледі (UTF-8, сөз бойынша, ұзын сөз символ бойынша)
int cardWrap(const char *src, char (*ln)[72], int maxLn, int maxW) {
  int n = 0;
  char cur[72] = "";
  const char *p = src;
  while (*p && n < maxLn) {
    const char *w = p;
    while (*p && *p != ' ' && *p != '\n') p++;
    char word[72];
    size_t wl = (size_t)(p - w); if (wl > 70) wl = 70;
    memcpy(word, w, wl); word[wl] = 0;
    bool nl = (*p == '\n');
    if (*p) p++;
    char tryb[144];
    snprintf(tryb, sizeof(tryb), cur[0] ? "%s %s" : "%s%s", cur, word);
    if (kzWidth(KZ_S, tryb) <= maxW && strlen(tryb) < 70) {
      strlcpy(cur, tryb, sizeof(cur));
    } else {
      if (cur[0]) { strlcpy(ln[n++], cur, 72); cur[0] = 0; if (n >= maxLn) break; }
      // сөз өзі тым ұзын болса символдап кесеміз
      const char *q = word; char part[72]; size_t pl = 0;
      while (*q && n < maxLn) {
        const char *c0 = q; kzNext(q);
        size_t cl = (size_t)(q - c0);
        memcpy(part + pl, c0, cl); part[pl + cl] = 0;
        if (kzWidth(KZ_S, part) > maxW || pl + cl > 68) { part[pl] = 0; strlcpy(ln[n++], part, 72); pl = 0; q = c0; if (n >= maxLn) break; continue; }
        pl += cl;
      }
      if (pl && n < maxLn) { part[pl] = 0; strlcpy(cur, part, sizeof(cur)); }
    }
    if (nl && cur[0] && n < maxLn) { strlcpy(ln[n++], cur, 72); cur[0] = 0; }
  }
  if (cur[0] && n < maxLn) strlcpy(ln[n++], cur, 72);
  return n;
}
void drawPushCard(uint32_t now) {
  uint16_t c = cardCol ? cardCol : face.colAcc;
  int cx = CANVAS_W / 2;
  char ttl[64];
  u8cpy(ttl, cardTitle, sizeof(ttl));
  bool tw = kzWidth(KZ_M, ttl) > CANVAS_W - 50;
  if (tw && kzWidth(KZ_S, ttl) > CANVAS_W - 40) {      // ұзын тақырып: кішірек қаріп, сыймаса «..» қойып кесеміз
    while (strlen(ttl) > 3 && kzWidth(KZ_S, ttl) > CANVAS_W - 70) {
      size_t n = strlen(ttl);
      do { n--; } while (n > 0 && ((uint8_t)ttl[n] & 0xC0) == 0x80);   // соңғы UTF-8 таңбасын алып тастау
      ttl[n] = 0;
    }
    strlcat(ttl, "..", sizeof(ttl));
  }
  kzDraw(canvas, tw ? KZ_S : KZ_M, cx, tw ? 40 : 34, ttl, c, KZ_CENTER);
  canvas->fillRoundRect(cx - 24, 78, 48, 3, 1, c);
  static char ln[6][72];
  int n = cardWrap(cardBody, ln, 6, CANVAS_W - 56);
  if (cardListen) {                                    // Google тыңдап тұр: үш сақина кезекпен тарап тұрады
    for (int k = 0; k < 3; k++) {
      uint32_t ph = (now + (uint32_t)k * 600) % 1800;
      float p = ph / 1800.0f, e = moEase(p);
      canvas->drawCircle(cx, 148, 14 + (int)(e * 48), dim565(c, 0.8f * (1.0f - p)));
      canvas->drawCircle(cx, 148, 15 + (int)(e * 48), dim565(c, 0.4f * (1.0f - p)));
    }
    canvas->fillCircle(cx, 148, 12 + (int)(2.5f * sinf(now / 180.0f)), c);
  }
  int y0 = cardListen ? 238 : 100 + (6 - n) * 6;
  int totalCh = 0;
  for (int i = 0; i < n; i++) for (const char *q = ln[i]; *q;) { kzNext(q); totalCh++; }
  uint32_t tt = cardUntil - cardStart, e0 = now - cardStart;
  uint32_t per = totalCh ? (uint32_t)((tt * 40UL / 100UL) / totalCh) : 34; if (per > 34) per = 34; if (per < 8) per = 8;
  int vis = e0 > 250 ? (int)((e0 - 250) / per) : 0;     // жазылып шығу: әр таңба кезекпен
  for (int i = 0; i < n; i++) {
    char part[72]; size_t pl = 0; int take = 0;
    const char *q = ln[i];
    while (*q && take < vis) { const char *c0 = q; kzNext(q); size_t cl = (size_t)(q - c0); memcpy(part + pl, c0, cl); pl += cl; take++; }
    part[pl] = 0;
    vis -= take;
    int x0 = cx - kzWidth(KZ_S, ln[i]) / 2;            // қатар енін толық мәтінмен есептейміз: жазғанда секірмейді
    if (pl) kzDraw(canvas, KZ_S, x0, y0 + i * 26, part, 0xFFFF, KZ_LEFT);
    if (*q) break;                                     // қатар әлі жазылып жатыр: келесілері кейін
  }
  uint32_t tot = cardUntil - cardStart, el = now - cardStart;
  int bw = tot ? (int)(140UL * (tot > el ? tot - el : 0) / tot) : 0;
  canvas->fillRoundRect(cx - 70, CANVAS_H - 22, 140, 3, 1, dim565(c, 0.2f));
  if (bw > 2) canvas->fillRoundRect(cx - 70, CANVAS_H - 22, bw, 3, 1, c);
  if (el < 260) moFade((uint16_t *)canvas->getFramebuffer(), (size_t)CANVAS_W * CANVAS_H, moEase(el / 260.0f));   // карточка жұмсақ пайда болады
}
void pushCard(const char *title, const char *body, uint16_t col, int sec, uint32_t now) {
  cardListen = false;
  u8cpy(cardTitle, title, sizeof(cardTitle));
  u8cpy(cardBody, body, sizeof(cardBody));
  cardCol = col;
  if (sec < 2) sec = 10;
  if (sec > 120) sec = 120;
  uiCloseOverlays();
  if (uiPage != UI_FACE) uiClose(now);
  cardStart = now; cardUntil = now + (uint32_t)sec * 1000UL; cardActive = true;
  screenWake(now);
  if (!cardQuiet) soundPlay(SND_NOTIF);                 // Google тыңдап тұрғанда Pip дыбыс шығармайды: телефон микрофоны естіп алады
  cardQuiet = false;
}
bool moodByName(const String &n, Mood &m) {
  static const char *N[M_COUNT] = {"normal", "happy", "sleepy", "surprised", "sad", "dizzy", "yawn", "angry", "curious", "love", "think", "laugh", "scared"};
  for (int i = 0; i < M_COUNT; i++) if (n == N[i]) { m = (Mood)i; return true; }
  return false;
}

// ---------- ntfy.sh push: Wi-Fi арқылы хабарлама (карточка) ----------
// Pip құпия арнаны (topic) мезгіл-мезгіл тексеріп, жаңа хабарларды карточка етіп шығарады.
// Жіберу: curl -d "мәтін" -H "Title: тақырып" ntfy.sh/<арна>  (немесе телефондағы ntfy қосымшасы)
extern bool screenOn;
char ntfyTopic[72] = "";
uint32_t ntfyNextAt = 0, ntfySince = 0, ntfyLastOk = 0;
volatile uint8_t ntfyQn = 0;
volatile int8_t ntfyErr = 0;                   // 0 жоқ, 1 Wi-Fi, 2 сервер
struct NtfyMsg { char title[48]; char body[160]; uint8_t prio; };
NtfyMsg ntfyQ[3];
bool isNight();
// JSON жолындағы "кілт":"мән" бойынша мәтінді алады (\n, \", \uXXXX дұрыс ашылады)
bool ntfyJsonStr(const char *line, const char *key, char *out, size_t n) {
  char pat[24]; snprintf(pat, sizeof(pat), "\"%s\":\"", key);
  const char *p = strstr(line, pat);
  if (!p) return false;
  p += strlen(pat);
  size_t o = 0;
  while (*p && *p != '"' && o + 4 < n) {
    if (*p == '\\' && p[1]) {
      p++;
      if (*p == 'n') out[o++] = ' ';
      else if (*p == 't') out[o++] = ' ';
      else if (*p == 'u' && p[1] && p[2] && p[3] && p[4]) {
        char hx[5] = {p[1], p[2], p[3], p[4], 0};
        uint32_t cp = strtoul(hx, nullptr, 16);
        p += 4;
        if (cp >= 0xD800 && cp < 0xDC00 && p[1] == '\\' && p[2] == 'u') {            // суррогат жұбы
          char hx2[5] = {p[3], p[4], p[5], p[6], 0};
          uint32_t lo = strtoul(hx2, nullptr, 16);
          cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); p += 6;
        }
        if (cp < 0x80) out[o++] = (char)cp;
        else if (cp < 0x800) { out[o++] = (char)(0xC0 | (cp >> 6)); out[o++] = (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out[o++] = (char)(0xE0 | (cp >> 12)); out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[o++] = (char)(0x80 | (cp & 0x3F)); }
      } else out[o++] = *p;                                                            // \" \\ \/
      p++;
    } else out[o++] = *p++;
  }
  out[o] = 0;
  return true;
}
// ---------- Wi-Fi сессиясы: ntfy + күнтізбе + бағам бір қосылуда ----------
#define NETJ_NTFY 1
#define NETJ_CAL  2
#define NETJ_RATE 4
IcsParser icsP;                                         // ICS талдағышы (тек желі тапсырмасы жазады)
char icsUrl[320] = "";                                  // Google "iCal форматындағы құпия мекенжай"
volatile bool calNew = false, rateNew = false;
volatile int8_t calErr = 0, rateErr = 0;                // 0 жоқ, 2 сервер, 3 деректі оқи алмады
bool ratesOn = false, rateOnce = false, rateShow = false, calShow = false;
uint32_t calNextAt = 0, rateNextAt = 0, calAt = 0, rateAt = 0, calMornDay = 0;
CalEv calEv[CAL_KEEP];
uint8_t calN = 0;
float rateU = 0, rateE = 0, rateR = 0;
float rateTmp[3];
class IcsSink : public Stream {
 public:
  uint32_t total = 0, t0 = 0;
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *b, size_t n) override {
    if (total + n > 3000000UL || millis() - t0 > 50000UL) return 0;      // тым үлкен/баяу болса тоқтатамыз
    icsP.feed(b, n);
    total += n;
    return n;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
};
void netDoNtfy() {
  ntfyErr = 0;
  {
    WiFiClientSecure cl;
    cl.setInsecure();                                    // ашық арна; құпиясы - арна аты
    HTTPClient http;
    http.setTimeout(8000);
    char url[200];
    snprintf(url, sizeof(url), "https://ntfy.sh/%s/json?poll=1&since=%lu", ntfyTopic, (unsigned long)ntfySince);
    if (http.begin(cl, url)) {
      int code = http.GET();
      if (code == 200) {
        int sz = http.getSize();
        String body = (sz > 20000) ? String("") : http.getString();        // chunked болса да дұрыс ашады; тым үлкен жауапты алмаймыз
        static char line[700];
        uint32_t lastT = 0;
        uint8_t got = 0;
        int pos = 0, bl = (int)body.length();
        while (pos < bl && got < 3) {
          int e = body.indexOf('\n', pos);
          if (e < 0) e = bl;
          size_t ll = (size_t)(e - pos); if (ll > sizeof(line) - 1) ll = sizeof(line) - 1;
          memcpy(line, body.c_str() + pos, ll); line[ll] = 0;
          pos = e + 1;
          if (!strstr(line, "\"event\":\"message\"")) continue;
          NtfyMsg &m = ntfyQ[got];
          m.title[0] = 0; m.body[0] = 0; m.prio = 3;
          ntfyJsonStr(line, "title", m.title, sizeof(m.title));
          ntfyJsonStr(line, "message", m.body, sizeof(m.body));
          const char *pp = strstr(line, "\"priority\":"); if (pp) m.prio = (uint8_t)atoi(pp + 11);
          const char *tp = strstr(line, "\"time\":"); if (tp) { uint32_t tv = (uint32_t)strtoul(tp + 7, nullptr, 10); if (tv > lastT) lastT = tv; }
          if (!m.title[0]) strlcpy(m.title, "Хабарлама", sizeof(m.title));
          got++;
        }
        if (lastT) { ntfySince = lastT + 1; prefs.putUInt("nfs", ntfySince); }
        ntfyQn = got;
        ntfyLastOk = millis() ? millis() : 1;
      } else ntfyErr = 2;
      http.end();
    } else ntfyErr = 2;
  }
}
void netDoCal() {
  calErr = 0;
  if (!icsUrl[0]) return;
  WiFiClientSecure cl;
  cl.setInsecure();                                      // құпия мекенжай: сілтемені білген адам оқи алады
  HTTPClient http;
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(cl, icsUrl)) { calErr = 2; return; }
  int code = http.GET();
  if (code == 200) {
    icsP.begin((uint32_t)time(nullptr));
    IcsSink sk;
    sk.t0 = millis();
    int w = http.writeToStream(&sk);
    if (w < 0) calErr = 3;                               // үзілді немесе тым үлкен: ескі деректі қалдырамыз
    else { icsP.finish(); calNew = true; }
  } else calErr = 2;
  http.end();
}
void netDoRates() {
  rateErr = 0;
  WiFiClientSecure cl;
  cl.setInsecure();
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(cl, "https://open.er-api.com/v6/latest/USD")) { rateErr = 2; return; }
  int code = http.GET();
  if (code == 200 && http.getSize() <= 20000) {
    String body = http.getString();
    float u, e, r;
    if (body.length() < 20000 && skParseRates(body.c_str(), u, e, r)) { rateTmp[0] = u; rateTmp[1] = e; rateTmp[2] = r; rateNew = true; }
    else rateErr = 3;
  } else rateErr = 2;
  http.end();
}
// ---------- Дауыс: микрофон (ES7210) -> сервер (Gemini) -> жауап + дыбыс ----------
#define NETJ_VOICE 8
#define VC_MAXS 160000UL                // жазу: 10 с (16 кГц)
#define VC_BUFS 320000UL                // буфер: жазуға да, 20 с жауапқа да
int16_t *vcBuf = nullptr;               // PSRAM
volatile bool vcStop = false, vcRecDone = false, vcNetDone = false, vcSpeech = false, vcDrop = false;
volatile uint32_t vcSamples = 0, vcLevel = 0, vcPlayN = 0;
volatile int8_t vcErr = 0;
uint8_t vcMode = 0;                     // 0 батырма, 1 қолсыз тыңдау (сервер «Пип» деп айтылғанын тексереді), 2 мәтін, 3 микрофон сынағы
bool vcSendStarted = false, vcTts = true, vcListen = false;
uint8_t vcMicCh = 2, vcGain = 10;        // арна: 0 сол, 1 оң, 2 екеуі; күшейту: 0..14 (х3 дБ)
uint32_t vcT0 = 0, vcLastEnd = 0, vcLastSend = 0, vcDbgSeen = 0;
uint8_t vcEnrollSeen = 0, vcBadSeen = 0;
char vcUrl[160] = "", vcKey[72] = "", vcAskText[160] = "", vcText[320] = "", vcCmds[304] = "", vcErrMsg[64] = "";
float vcTest[2];
int vcTestPk = 0;
int8_t vcPending = -1;                  // фондық тыңдау тоқтаған соң бастау керек режим
// Шақыру сөзі (құрылғыдағы DTW): жеке дауысқа жаттықтырылады
int16_t wkTpl[WK_TPL][WK_MAXF * WK_NC];
uint8_t wkLen[WK_TPL], wkN = 0, wkMode = 0;       // wkMode: 0 өшірулі, 1 тек зарядта, 2 әрдайым
float wkThr = 0, wkScale = 1.0f;
#define WK_SLACK 1.3f                  // тірі сөйлеу жаттықтыру жазбасынан әрдайым алысырақ: шекке қор
volatile bool wkHit = false;
volatile uint8_t wkEnrollGot = 0, wkEnrollBad = 0;
volatile uint32_t wkEvalN = 0;
volatile float wkLastD = 0;
bool wkDebug = false, pkeyOn = false;
// Серверден бинарлық жауапты талдайды: PIPV | ver | flags | u16 мәтін | u16 команда | u32 pcm | мәтін | команда | pcm
class VcSink : public Stream {
 public:
  uint8_t hdr[14];
  uint8_t hn = 0;
  uint32_t tl = 0, cl = 0, pl = 0, pos = 0;
  bool ok = false;
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *b, size_t n) override {
    size_t i = 0;
    while (i < n) {
      if (hn < 14) {
        hdr[hn++] = b[i++];
        if (hn == 14) {
          if (memcmp(hdr, "PIPV", 4) != 0) return 0;
          tl = hdr[6] | (hdr[7] << 8); cl = hdr[8] | (hdr[9] << 8);
          pl = hdr[10] | (hdr[11] << 8) | (hdr[12] << 16) | ((uint32_t)hdr[13] << 24);
          vcText[0] = 0; vcCmds[0] = 0; vcPlayN = 0;
          ok = true;
        }
        continue;
      }
      uint32_t end, off;
      uint8_t *dst; uint32_t cap;
      if (pos < tl) { end = tl; off = pos; dst = (uint8_t *)vcText; cap = sizeof(vcText) - 1; }
      else if (pos < tl + cl) { end = tl + cl; off = pos - tl; dst = (uint8_t *)vcCmds; cap = sizeof(vcCmds) - 1; }
      else if (pos < tl + cl + pl) { end = tl + cl + pl; off = pos - tl - cl; dst = (uint8_t *)vcBuf; cap = VC_BUFS * 2; }
      else return n;                                       // артық байттар
      size_t m = n - i; if (m > end - pos) m = end - pos;
      if (off < cap) { size_t c = m; if (off + c > cap) c = cap - off; memcpy(dst + off, b + i, c); }
      pos += m; i += m;
    }
    return n;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void finish() {
    if (tl < sizeof(vcText)) vcText[tl] = 0; else vcText[sizeof(vcText) - 1] = 0;
    if (cl < sizeof(vcCmds)) vcCmds[cl] = 0; else vcCmds[sizeof(vcCmds) - 1] = 0;
    uint32_t got = pos > tl + cl ? pos - tl - cl : 0;
    if (got > pl) got = pl;
    if (got > VC_BUFS * 2) got = VC_BUFS * 2;
    vcPlayN = got / 2;
  }
};
void netDoVoice() {
  vcErr = 0; vcErrMsg[0] = 0;
  bool tls = strncmp(vcUrl, "https://", 8) == 0;
  WiFiClientSecure sec;
  WiFiClient plain;
  if (tls) sec.setInsecure();                                      // кілт серверде тексеріледі; https ұсынылады
  HTTPClient http;
  http.setTimeout(25000);
  http.setConnectTimeout(8000);
  bool began = tls ? http.begin(sec, vcUrl) : http.begin(plain, vcUrl);
  if (!began) { vcErr = 2; strlcpy(vcErrMsg, "сілтеме қате", sizeof(vcErrMsg)); vcNetDone = true; return; }
  http.addHeader("Content-Type", "application/octet-stream");
  http.addHeader("X-Pip-Key", vcKey);
  http.addHeader("X-Pip-Mode", vcMode == 2 ? "text" : "audio");
  http.addHeader("X-Pip-Gate", vcMode == 1 ? "1" : "0");
  http.addHeader("X-Pip-Tts", vcTts ? "1" : "0");
  http.addHeader("X-Pip-Tz", String((int)prefs.getShort("tzoff", 300)));
  int code = (vcMode == 2) ? http.POST((uint8_t *)vcAskText, strlen(vcAskText)) : http.POST((uint8_t *)vcBuf, (size_t)vcSamples * 2);
  if (code == 200) {
    VcSink sk;
    int w = http.writeToStream(&sk);
    if (w < 0 || !sk.ok) { vcErr = 3; strlcpy(vcErrMsg, "жауап қате", sizeof(vcErrMsg)); }
    else sk.finish();
  } else if (code > 0) {
    String b = http.getString();
    vcErr = 2;
    snprintf(vcErrMsg, sizeof(vcErrMsg), "%d", code);
    if (b.length()) { strlcat(vcErrMsg, " ", sizeof(vcErrMsg)); u8cpy(vcErrMsg + strlen(vcErrMsg), b.c_str(), sizeof(vcErrMsg) - strlen(vcErrMsg)); }
  } else { vcErr = 4; strlcpy(vcErrMsg, "серверге қосылмады", sizeof(vcErrMsg)); }
  http.end();
  vcNetDone = true;
}
void netTask(void *arg) {
  uint32_t jobs = (uint32_t)(uintptr_t)arg;
  String s = prefs.getString("wss", ""), p = prefs.getString("wsp", "");
  if (!s.length() || !wifiJoin(s.c_str(), p.c_str())) {
    ntfyErr = 1; calErr = 1; rateErr = 1;
    if (jobs & NETJ_VOICE) { vcErr = 1; strlcpy(vcErrMsg, "Wi-Fi қосылмады", sizeof(vcErrMsg)); vcNetDone = true; }
  } else {
    if (jobs & NETJ_NTFY) netDoNtfy();
    if (jobs & NETJ_CAL) netDoCal();
    if (jobs & NETJ_RATE) netDoRates();
    if (jobs & NETJ_VOICE) netDoVoice();
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  ntfyBusy = false;
  vTaskDelete(NULL);
}
void netTick(uint32_t now) {
  if (!wifiEnabled || !timeSyncAt || ntfyBusy || wifiState == 1 || otaBusy || wsOn || safeMode) return;
  if (uiPage == UI_UPDATE || uiPage == UI_WIFISETUP) return;
  bool act = screenOn || charging;
  uint32_t mask = 0;
  if (ntfyTopic[0] && !ntfyQn && (int32_t)(now - ntfyNextAt) >= 0) {
    mask |= NETJ_NTFY;
    ntfyNextAt = now + (act ? 120000UL : 600000UL);                       // экран қосулы/зарядта 2 мин, әйтпесе 10 мин (батарея)
    if (!ntfySince) { ntfySince = (uint32_t)time(nullptr); prefs.putUInt("nfs", ntfySince); }
  }
  if (icsUrl[0] && (int32_t)(now - calNextAt) >= 0) { mask |= NETJ_CAL; calNextAt = now + (act ? 1800000UL : 10800000UL); }
  if ((ratesOn || rateOnce) && (int32_t)(now - rateNextAt) >= 0) { mask |= NETJ_RATE; rateOnce = false; rateNextAt = now + 6UL * 3600000UL; }
  if (!mask) return;
  ntfyBusy = true;
  if (xTaskCreate(netTask, "net", 12288, (void *)(uintptr_t)mask, 1, NULL) != pdPASS) ntfyBusy = false;
}
// Келген хабарларды көрсету. Түнде карточка шықпайды: тек хабарлама санағышы өседі.
void ntfyDeliver(uint32_t now) {
  if (!ntfyQn || cardUntil > now || vcState) return;
  uint8_t n = ntfyQn;
  NtfyMsg &m = ntfyQ[0];
  if (isNight() && m.prio < 4) {
    notifN = (uint8_t)min(99, (int)notifN + (int)n); notifAt = now;
  } else {
    uint16_t col = m.prio >= 4 ? UI_ORANGE : 0;
    pushCard(m.title, m.body, col, 15, now);
    face.setMood(M_SURPRISED, 1500, now);
    if (n > 1) { notifN = (uint8_t)min(99, (int)notifN + (int)n - 1); notifAt = now; }
  }
  reply.println("EVT ntfy");
  ntfyQn = 0;
}
// ---------- Life: достық деңгейі, фокус журналы, таймер, оятқыш, тыныс ----------
uint32_t bondXp = 0, bondSavedXp = 0, bondSaveAt = 0, lastBondTap = 0, lastLifeTick = 0, lastCenterTap = 0;
uint32_t lastBonusDay = 0;
uint32_t statsUntil = 0;
// таймер / оятқыш
bool alarmOn = false;
uint8_t alarmH = 7, alarmM = 0;
int32_t alarmFiredKey = -1;
// қадам санағыш (акселерометр, ~50 Гц)
uint32_t stepsToday = 0, stepsDay = 0, stepsSavedAt = 0, stepLastPeak = 0;
uint8_t stepStreak = 0;
float stepLp = 1.0f;
bool stepAbove = false;
uint32_t stepDayKey() {
  if (!timeSyncAt) return 0;
  time_t n = time(nullptr); struct tm t; localtime_r(&n, &t);
  return (uint32_t)((t.tm_year - 100) * 400 + t.tm_yday + 1);
}
void stepsSave() { prefs.putUInt("stp", stepsToday); prefs.putUInt("stpd", stepsDay); }
void stepsFeed(float mag, uint32_t now) {
  stepLp += (mag - stepLp) * 0.08f;                       // баяу орташа (ауырлық күші)
  float d = mag - stepLp;
  if (!stepAbove && d > 0.16f) {
    stepAbove = true;
    uint32_t gap = now - stepLastPeak;
    stepLastPeak = now;
    if (gap >= 260 && gap <= 1000) {
      if (stepStreak < 255) stepStreak++;
      if (stepStreak == 4) stepsToday += 4; else if (stepStreak > 4) stepsToday++;
    } else stepStreak = 0;
  } else if (stepAbove && d < 0.06f) stepAbove = false;
  if (stepsToday && now - stepsSavedAt > 60000UL) { stepsSavedAt = now; stepsSave(); }
}
bool ringing = false;
uint32_t ringUntil = 0;
// тыныс режимі 4-7-8
bool breatheOn = false;
uint32_t breatheStart = 0;
#define BREATHE_CYCLES 4

uint32_t todayNum() {                  // жергілікті күн нөмірі; 0 = уақыт расталмаған
  if (!timeSyncAt) return 0;
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  return (uint32_t)daysFromCivil(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}
void bondAdd(uint32_t pts, uint32_t now) {
  int before = lvOf(bondXp);
  bondXp += pts;
  if (lvOf(bondXp) > before) {                         // деңгей көтерілді
    char b[12];
    snprintf(b, sizeof(b), "LV %d", lvOf(bondXp) + 1);
    showToast(b, now);
    toastUntil = now + 3500;
    face.setMood(M_HAPPY, 4000, now);
    soundPlay(SND_UP);
    prefs.putUInt("bxp", bondXp);
    bondSavedXp = bondXp;
    bondSaveAt = now;
  }
}
void bondSaveTick(uint32_t now) {
  if (bondXp != bondSavedXp && now - bondSaveAt > 30000) {
    prefs.putUInt("bxp", bondXp);
    bondSavedXp = bondXp;
    bondSaveAt = now;
  }
}
void saveDayLog() { prefs.putBytes("dlog", &dayLog, sizeof(dayLog)); }
void startRingSnd(uint32_t now, int snd) {
  soundPlay(snd);
  uiPage = UI_FACE;
  ringing = true;
  ringUntil = now + 60000;
  breatheOn = false;
  statsUntil = 0;
  screenWake(now);
  face.setMood(M_SURPRISED, 60000, now);
}
void startRing(uint32_t now) { startRingSnd(now, SND_ALARM); }
void stopRing(uint32_t now) {
  soundStop();
  ringing = false;
  face.setMood(M_HAPPY, 1500, now);
}
void breatheStartNow(uint32_t now) {
  breatheOn = true;
  breatheStart = now;
  screenWake(now);
}
// ---------- Қамқорлық: су, қозғалыс еске салғышы, «сағындым» ----------
bool remindOn = true;                       // set remind 0/1 (NVS: "rem")
uint32_t nextWaterAt = 0, nextStandAt = 0;  // millis(); 0 = әлі бапталмаған
uint32_t lastStepSeen = 0, lastMoveAt = 0;  // қадам өзгерген соңғы сәт
uint32_t lastSeenSaved = 0;                 // соңғы белсенділік (epoch) NVS-ке жазылған мезет
bool greetChecked = false;                  // жүктелген соң «сағындым» бір рет тексеріледі
bool isNight();
void missYou(uint32_t now, uint32_t hoursAway) {
  screenWake(now);
  face.setMood(M_LOVE, 4500, now);
  soundPlay(SND_HUG);
  showToast(hoursAway >= 24 ? "Сағындым!" : "Қайттың!", now);
  bondAdd(hoursAway >= 24 ? 6 : 3, now);
}
void remindTick(uint32_t now, const struct tm &t) {
  if (!remindOn) return;
  if (stepsToday != lastStepSeen) { lastStepSeen = stepsToday; lastMoveAt = now; }
  bool day = t.tm_hour >= 9 && t.tm_hour < 21 && !isNight();
  if (!nextWaterAt) { nextWaterAt = now + 90UL * 60000UL; nextStandAt = now + 60UL * 60000UL; lastMoveAt = now; }
  bool busy = pomoOn || gameOn || ringing || faceDown || breatheOn;
  if (!day || busy) return;
  if ((int32_t)(now - nextWaterAt) >= 0) {
    nextWaterAt = now + 90UL * 60000UL;
    screenWake(now);
    face.setMood(M_CURIOUS, 3500, now);
    soundPlay(SND_NOTIF);
    showToast("Су іш!", now);
    bondAdd(1, now);
    reply.println("EVT remind water");
    return;
  }
  // отырып қалды: қолданушы Pip-ті ұстап отыр (соңғы 5 мин ішінде белсенді), бірақ 60 мин қадам жоқ
  if ((int32_t)(now - nextStandAt) >= 0 && now - lastMoveAt >= 60UL * 60000UL) {
    if (now - lastAct < 5UL * 60000UL) {
      nextStandAt = now + 60UL * 60000UL;
      screenWake(now);
      face.setMood(M_HAPPY, 3500, now);
      soundPlay(SND_UP);
      showToast("Қозғал!", now);
      bondAdd(1, now);
      reply.println("EVT remind stand");
    } else nextStandAt = now + 10UL * 60000UL;
  } else if (now - lastMoveAt < 60UL * 60000UL) nextStandAt = now + 60UL * 60000UL - (now - lastMoveAt);
}
// ---------- Скилдар: күнтізбе еске салғышы және бағам карточкасы ----------
extern bool aodOn;
// Жақын оқиғалардың тізімін мәтін етіп жинайды: «14:00 Физика», «Ертең 09:30 ...», «Күні бойы: ...»
int calLines(char *out, size_t n, bool todayOnly, int maxEv) {
  out[0] = 0;
  uint32_t ne = (uint32_t)time(nullptr);
  int32_t today = skLocalDay(ne);
  int cnt = 0;
  for (int i = 0; i < calN && cnt < maxEv; i++) {
    CalEv &c = calEv[i];
    bool isToday = c.allDay || skLocalDay(c.t) == today;
    if (todayOnly && !isToday) continue;
    if (!c.allDay && c.t + 1800 < ne) continue;                    // өтіп кеткен оқиға
    char tt[32]; skCopy(tt, c.title, sizeof(tt));
    char ln[72];
    if (c.allDay) snprintf(ln, sizeof(ln), "Күні бойы: %s", tt);
    else {
      time_t tv = (time_t)c.t; struct tm l; localtime_r(&tv, &l);
      if (isToday) snprintf(ln, sizeof(ln), "%02d:%02d %s", l.tm_hour, l.tm_min, tt);
      else snprintf(ln, sizeof(ln), "Ертең %02d:%02d %s", l.tm_hour, l.tm_min, tt);
    }
    if (cnt) strlcat(out, "\n", n);
    strlcat(out, ln, n);
    cnt++;
  }
  return cnt;
}
void showCal(uint32_t now) {
  char b[200];
  int k = calLines(b, sizeof(b), false, 4);
  if (!k) strlcpy(b, "Жақын 2 күнде оқиға жоқ", sizeof(b));
  pushCard("Күнтізбе", b, 0, 14, now);
}
void showRates(uint32_t now) {
  char b[100];
  snprintf(b, sizeof(b), "USD %.1f тг\nEUR %.1f тг\nRUB %.2f тг", rateU, rateE, rateR);
  pushCard("Бағам", b, 0, 12, now);
}
void calApply(uint32_t now) {
  CalEv old[CAL_KEEP];
  uint8_t on = calN;
  memcpy(old, calEv, sizeof(old));
  uint32_t ne = (uint32_t)time(nullptr);
  uint8_t k = 0;
  for (int i = 0; i < icsP.n && k < CAL_KEEP; i++) {
    CalEv x = icsP.ev[i];
    x.stage = 0;
    for (int j = 0; j < on; j++) if (old[j].t == x.t && old[j].uh == x.uh) x.stage = old[j].stage;
    if (!x.allDay && !x.stage && x.t <= ne) x.stage = 3;           // жүктелгенде басталып кеткен оқиғаға еске салмаймыз
    calEv[k++] = x;
  }
  calN = k;
  calAt = now ? now : 1;
  calNew = false;
  reply.printf("EVT cal %u\n", (unsigned)k);
}
void calTick(uint32_t now) {
  if (calNew) calApply(now);
  if (rateNew) {
    rateU = rateTmp[0]; rateE = rateTmp[1]; rateR = rateTmp[2];
    rateAt = now ? now : 1; rateNew = false;
    reply.println("EVT rates");
    if (rateShow) { rateShow = false; showRates(now); }
  }
  if (calShow && calAt && !calNew && cardUntil <= now) { calShow = false; showCal(now); }
  if (!timeSyncAt || safeMode) return;
  uint32_t ne = (uint32_t)time(nullptr);
  bool busy = cardUntil > now || gameOn || ringing || breatheOn || vcState;
  for (int i = 0; i < calN; i++) {
    CalEv &c = calEv[i];
    if (c.allDay || c.stage == 3) continue;
    int32_t dt = (int32_t)(c.t - ne);
    if (dt <= -300) { c.stage = 3; continue; }
    char t2[40]; skCopy(t2, c.title, sizeof(t2));
    if (dt <= 0 && !(c.stage & 2)) {                                // басталды
      if ((gameOn || ringing || breatheOn) && dt > -120) continue;
      c.stage = 3;
      if (isNight()) { notifN = (uint8_t)min(99, (int)notifN + 1); notifAt = now; continue; }
      char tb[48]; snprintf(tb, sizeof(tb), "Қазір: %s", t2);
      screenWake(now);
      face.setMood(M_SURPRISED, 2500, now);
      soundPlay(SND_NOTIF);
      showToast(tb, now);
      reply.printf("EVT cal now %s\n", t2);
    } else if (dt > 0 && dt <= 900 && !(c.stage & 1)) {              // 15 минут қалды
      if (busy) continue;
      c.stage |= 1;
      if (isNight()) { notifN = (uint8_t)min(99, (int)notifN + 1); notifAt = now; continue; }
      char tb[24]; int mn = (dt + 59) / 60;
      snprintf(tb, sizeof(tb), "%d мин қалды", mn);
      pushCard(tb, t2, 0, 12, now);
      face.setMood(M_CURIOUS, 2500, now);
      reply.printf("EVT cal soon %d %s\n", mn, t2);
    }
  }
  // таңертеңгі карточка: бүгінгі оқиғалар (+ бағам)
  uint32_t today = todayNum();
  if (!today || today == calMornDay || !screenOn || aodOn || uiPage != UI_FACE || briefUntil > now || cardUntil > now || gameOn || ringing || breatheOn) return;
  time_t tv = (time_t)ne; struct tm lt; localtime_r(&tv, &lt);
  if (lt.tm_hour < 5 || lt.tm_hour >= 12) return;
  bool rt = ratesOn && rateU > 0;
  char b[200];
  int k = calLines(b, sizeof(b), true, rt ? 3 : 4);
  if (!k && !rt) return;
  if (rt) { char r[40]; snprintf(r, sizeof(r), "%sUSD %.0f тг", k ? "\n" : "", rateU); strlcat(b, r, sizeof(b)); }
  calMornDay = today;
  prefs.putUInt("calmd", today);
  pushCard(k ? "Бүгін" : "Бағам", b, 0, 14, now);
}
// ---------- Дауыс: басқару ----------
bool vcMicInit() {
  audio_hal_codec_config_t cfg = {
    .adc_input = AUDIO_HAL_ADC_INPUT_ALL,
    .codec_mode = AUDIO_HAL_CODEC_MODE_ENCODE,
    .i2s_iface = {
      .mode = AUDIO_HAL_MODE_SLAVE,
      .fmt = AUDIO_HAL_I2S_NORMAL,
      .samples = AUDIO_HAL_16K_SAMPLES,
      .bits = AUDIO_HAL_BIT_LENGTH_16BITS,
    },
  };
  esp_err_t r = es7210_adc_init(&Wire, &cfg);
  r |= es7210_adc_config_i2s(cfg.codec_mode, &cfg.i2s_iface);
  r |= es7210_adc_set_gain((es7210_input_mics_t)(ES7210_INPUT_MIC1 | ES7210_INPUT_MIC2 | ES7210_INPUT_MIC3 | ES7210_INPUT_MIC4), (es7210_gain_value_t)vcGain);
  r |= es7210_adc_ctrl_state(cfg.codec_mode, AUDIO_HAL_CTRL_START);
  return r == ESP_OK;
}
void vcMicOff() { es7210_adc_ctrl_state(AUDIO_HAL_CODEC_MODE_ENCODE, AUDIO_HAL_CTRL_STOP); }
// Жазу тапсырмасы: I2S-тен оқиды, VAD сөйлеу аяқталуын табады
void voiceRecTask(void *) {
  static int16_t st[512];
  int16_t mono[256];
  VdVad vad;
  vdInit(vad);
  uint32_t pos = 0;
  uint8_t mode = vcMode;
  uint64_t eL = 0, eR = 0;
  uint32_t nT = 0;
  int pk = 0;
  bool ok = true;
  vcSpeech = false; vcLevel = 0;
  if (mode >= 4) vad.endMs = 350;                                                     // шақыру сөзі: қысқа тыныштық сөз аяқталды дегенді білдіреді
  bool discard = false;
  for (int d = 0; d < 22 && !vcStop; d++) sndI2s.readBytes((char *)st, sizeof(st));    // алғашқы ~350 мс: шырылдау мен ADC тұрақтануы
  while (!vcStop) {
    size_t got = sndI2s.readBytes((char *)st, sizeof(st));
    if (got < sizeof(st)) { ok = false; break; }
    int fr = (int)(got / 4);
    if (mode == 3) {                                                                  // сынақ: сол/оң арна қуаты
      for (int i = 0; i < fr; i++) {
        int l = st[i * 2], r = st[i * 2 + 1];
        eL += (int64_t)l * l; eR += (int64_t)r * r;
        if (abs(l) > pk) pk = abs(l);
        if (abs(r) > pk) pk = abs(r);
      }
      nT += fr;
      if (nT >= 24000) break;
      continue;
    }
    vdMono(st, fr, mono, vcMicCh);
    float rms = vdRms(mono, fr);
    vcLevel = (uint32_t)rms;
    if (vcLevel > vcPeakRms) vcPeakRms = vcLevel;
    int s = vdStep(vad, rms, fr * 1000 / 16000);
    vcSpeech = s >= 1;
    if (mode >= 4) {                                                                  // 4: шақыру сөзін күту, 5: жаттықтыру
      bool over = pos + fr > 25600;                                                   // 1,6 с-тан ұзын сөйлеу шақыру сөзі емес
      if (!over) { memcpy(vcBuf + pos, mono, (size_t)fr * 2); pos += fr; }
      else if (s == 1) discard = true;
      if (s == 0 && pos >= 8000) { memmove(vcBuf, vcBuf + pos - 4800, 9600); pos = 4800; }   // 300 мс алдын ала жазба
      if (s == 2 || (over && s == 1 && !discard)) {
        static int16_t fv[WK_MAXF * WK_NC];
        int nfr = (discard || over) ? 0 : wkFeatures(vcBuf, (int)pos, fv);
        if (mode == 4) {
          if (nfr > 0 && wkN) {
            float m = 1e9f, lim = wkThr * wkScale * WK_SLACK;
            int close = 0, need = wkN >= 4 ? 2 : 1;          // кемі 2 үлгіге жақын болса ғана: кездейсоқ басқа сөз шақырмайды
            for (int t = 0; t < wkN; t++) { float d = wkDtw(fv, nfr, wkTpl[t], wkLen[t]); if (d < m) m = d; if (d < lim) close++; }
            wkLastD = m; wkEvalN++;
            if (close >= need) { wkHit = true; break; }
          }
        } else {
          if (nfr > 0 && wkEnrollGot < WK_TPL) { memcpy(wkTpl[wkEnrollGot], fv, (size_t)nfr * WK_NC * 2); wkLen[wkEnrollGot] = (uint8_t)nfr; wkEnrollGot++; }
          else wkEnrollBad++;
          if (wkEnrollGot >= WK_TPL) break;
        }
        pos = 0; discard = false;
        vad.state = 0; vad.speechMs = 0; vad.silMs = 0; vad.waitMs = 0;
      } else if (s == 2) { pos = 0; discard = false; vad.state = 0; vad.speechMs = 0; vad.silMs = 0; }
      continue;
    }
    if (pos + fr > VC_MAXS) break;                                                    // ең көбі 10 секунд
    memcpy(vcBuf + pos, mono, (size_t)fr * 2);
    pos += fr;
    if (s == 0 && mode == 1 && pos >= 8000) { memmove(vcBuf, vcBuf + pos - 4800, 9600); pos = 4800; }   // қолсыз режим: 300 мс алдын ала жазба
    if (s == 2) break;
    if (s == 0 && mode != 1 && vad.waitMs > 6000) break;                               // ешкім сөйлемеді
  }
  if (mode < 4 && vad.state == 2 && pos > 12000) pos -= 11200;                                     // соңғы тыныштықты қыс
  if (mode == 3) {
    vcTest[0] = nT ? sqrtf((float)((double)eL / nT)) : 0;
    vcTest[1] = nT ? sqrtf((float)((double)eR / nT)) : 0;
    vcTestPk = pk;
  }
  vcSamples = pos;
  if (!ok) vcErr = 5;
  vcRecDone = true;
  vTaskDelete(NULL);
}
// код: 0 жақсы, 1 сілтеме жоқ, 2 Wi-Fi, 3 жад, 4 бос емес, 5 микрофон
const char *voiceErrText(int r) {
  switch (r) {
    case 1: return "дауыс сервері бапталмаған (Link → Дауыс)";
    case 2: return "Wi-Fi бапталмаған не өшірулі";
    case 3: return "жад жетпейді";
    case 4: return "микрофон бос емес, кейін қайтала";
    case 5: return "микрофон қосылмады";
    default: return "қате";
  }
}
int voiceStart(uint32_t now, uint8_t mode) {
  if (vcState) {                                         // фондық тыңдауды үзіп, жаңа режимді кейін бастаймыз
    if (vcState == 1 && (vcMode == 1 || vcMode == 4) && mode != 1 && mode != 4) { vcPending = (int8_t)mode; vcStop = true; return 0; }
    return 4;
  }
  if (mode < 3 && !vcUrl[0]) return 1;
  if (mode < 3 && (!wifiEnabled || !prefs.getString("wss", "").length())) return 2;
  if (!vcBuf) vcBuf = (int16_t *)ps_malloc((size_t)VC_BUFS * 2);
  if (!vcBuf) return 3;
  vcMode = mode; vcSendStarted = false; vcNetDone = false; vcDrop = false; vcErr = 0; vcSamples = 0; vcPlayN = 0;
  vcSpeech = false; vcRecDone = false; vcStop = false; vcT0 = now;
  wkHit = false; vcPeakRms = 0;
  if (mode == 5) { wkEnrollGot = 0; wkEnrollBad = 0; wkN = 0; }
  if (mode != 1 && mode != 4) {
    uiCloseOverlays();
    if (uiPage != UI_FACE) uiClose(now);
    cardUntil = 0;
    screenWake(now);
    lastAct = now;
  }
  if (mode == 2) { vcState = 2; face.setMood(M_THINK, 20000, now); return 0; }
  if (mode != 1 && mode != 4) soundPlay(SND_PIP);
  if (!vcMicInit()) { vcMicOff(); return 5; }
  vcState = 1;
  if (xTaskCreate(voiceRecTask, "vrec", 6144, NULL, 2, NULL) != pdPASS) { vcState = 0; vcMicOff(); return 3; }
  if (mode != 1 && mode != 4) face.setMood(M_CURIOUS, 15000, now);
  return 0;
}
int voiceBegin(uint32_t now, uint8_t mode) {
  int r = voiceStart(now, mode);
  if (r == 1) showToast("Дауыс бапталмаған", now);
  else if (r == 2) showToast("Дауысқа Wi-Fi керек", now);
  else if (r == 3) showToast("Жад жетпейді", now);
  else if (r == 5) showToast("Микрофон қосылмады", now);
  return r;
}
bool voiceBusyUi() { return vcState >= 2 || (vcState == 1 && vcMode != 4 && (vcMode != 1 || vcSpeech)); }
void voiceTouch(uint32_t now) {                         // басу/батырма: тыңдауды аяқтау, ойлануды елемеу, ойнатуды тоқтату
  lastAct = now;
  if (vcState == 1) vcStop = true;
  else if (vcState == 2) vcDrop = true;
  else if (vcState == 3) soundStop();
}
void voiceFail(const char *msg, uint32_t now) {
  char b[80];
  snprintf(b, sizeof(b), "Дауыс: %s", msg);
  showToast(b, now);
  face.setMood(M_SAD, 2500, now);
  reply.printf("EVT voice err %s\n", msg);
  vcState = 0; vcLastEnd = now;
}
bool vcCmdOk(const char *c) {                    // серверден келген командаларға қатаң ақ тізім
  if (!strncmp(c, "timer ", 6)) { for (const char *p = c + 6; *p; p++) if (*p < '0' || *p > '9') return false; return true; }
  if (!strncmp(c, "mood ", 5)) { for (const char *p = c + 5; *p; p++) if (!(*p >= 'a' && *p <= 'z') && *p != ' ' && !(*p >= '0' && *p <= '9')) return false; return true; }
  return !strcmp(c, "cal") || !strcmp(c, "rates");
}
void voiceDone(uint32_t now) {
  for (char *p = vcText; *p; p++) if ((uint8_t)*p < 0x20) *p = ' ';
  if (!vcText[0] && !vcCmds[0]) { vcState = 0; vcLastEnd = now; return; }       // «Пип»-ке арналмаған сөйлеу: үнсіз өтеді
  bool showsOwn = false;
  char *sp = nullptr;
  for (char *c = strtok_r(vcCmds, "\n", &sp); c; c = strtok_r(nullptr, "\n", &sp)) {
    if (!vcCmdOk(c)) continue;
    if (!strcmp(c, "cal") || !strcmp(c, "rates")) showsOwn = true;
    handleLine(String(c), now);
  }
  if (vcText[0]) {
    int sec = (int)strlen(vcText) / 10 + 6; if (sec > 30) sec = 30;
    if (!showsOwn) pushCard("Pip", vcText, 0, sec, now);
    face.setMood(M_HAPPY, 3000, now);
    reply.printf("EVT voice reply %s\n", vcText);
  }
  vcLastEnd = now;
  if (vcPlayN && vcTts && soundPcm(vcBuf, vcPlayN)) vcState = 3; else vcState = 0;
}
void drawVoice(uint32_t now) {
  uint16_t c = face.colAcc;
  int cx = CANVAS_W / 2, cy = 120;
  canvas->fillScreen(0);
  if (vcState == 1) {
    float lv = vcLevel / 3000.0f; if (lv > 1) lv = 1;
    canvas->fillCircle(cx, cy, 36 + (int)(lv * 44), dim565(c, 0.22f));
    canvas->fillCircle(cx, cy, 30, c);
    canvas->drawCircle(cx, cy, 92 + (int)((now / 50) % 8), dim565(c, 0.3f));
    if (vcMode == 5) { char b[40]; snprintf(b, sizeof(b), "Сөзді айт: %d/%d", (int)wkEnrollGot, WK_TPL); kzDraw(canvas, KZ_M, cx, 220, b, UI_WHITE, KZ_CENTER); if (now - vcT0 > 4000 && vcPeakRms < 60) kzDraw(canvas, KZ_S, cx, 250, "Дыбыс жоқ: микрофон", UI_ORANGE, KZ_CENTER); }
    else kzDraw(canvas, KZ_M, cx, 220, vcSpeech ? "Тыңдап тұрмын" : "Айта бер", UI_WHITE, KZ_CENTER);
  } else {
    for (int k = 0; k < 3; k++) {
      float a = now / 260.0f + k * 2.0944f;
      canvas->fillCircle(cx + (int)(cosf(a) * 42), cy + (int)(sinf(a) * 42), k == 0 ? 10 : 7, k == 0 ? c : dim565(c, 0.5f));
    }
    kzDraw(canvas, KZ_M, cx, 220, "Ойланып жатырмын", UI_WHITE, KZ_CENTER);
  }
}
// Телефондағы Google көмекшісін шақыру (Bluetooth пернесі) немесе Pip серверіне сөйлесу
bool assistTry(uint32_t now) {                       // дауыс/шақыру сөзі: үнсіз, сәтсіз болса тек тост
  phoneLink.voiceKey();
  bool ok = phoneLink.conns > 0;                         // қосылым бар болса, перне жіберілді (жазылым белгісі сенімсіз)
  face.setMood(ok ? M_CURIOUS : M_SAD, 2500, now);
  if (ok) { cardQuiet = true; pushCard("Google", "Қазір сөйле\nҚайта шақыру: бас", 0, 60, now); cardListen = true; }   // басты бетке қайтпай, тыңдау экраны
  else showToast("Телефон жұптасқан жоқ", now);
  reply.printf("EVT phone %d\n", (int)ok);
  return ok;
}
void assistGo(uint32_t now) {
  if (pkeyOn) {
    if (assistTry(now)) return;
    // Жұптасу көмекшісі: нақты қай жерде тұрғанын айтады
    char b[200];                                      // карточка мәтіні ≤ 199 байт (қазақ әрпі = 2 байт)
    snprintf(b, sizeof(b), "Баптау → Bluetooth → «EyePet» → Жұптасу. Содан кейін Google-ды қайта бас.");
    pushCard("Телефонмен жұптас", b, face.colAcc, 20, now);
    return;
  }
  if (vcUrl[0]) { voiceBegin(now, 0); return; }
  showToast("Дауыс бапталмаған", now);
}
void wakeLoad() {
  wkN = prefs.getUChar("wkn", 0);
  if (wkN > WK_TPL) wkN = 0;
  if (wkN) {
    bool ok = prefs.getBytes("wkl", wkLen, wkN) == wkN;
    for (int i = 0; ok && i < wkN; i++) { char k[6]; snprintf(k, sizeof(k), "wk%d", i); ok = wkLen[i] <= WK_MAXF && prefs.getBytes(k, wkTpl[i], (size_t)wkLen[i] * WK_NC * 2) == (size_t)wkLen[i] * WK_NC * 2; }
    if (!ok) wkN = 0;
  }
  wkThr = prefs.getFloat("wkt", 0);
}
void wakeClear() {
  for (int i = 0; i < WK_TPL; i++) { char k[6]; snprintf(k, sizeof(k), "wk%d", i); prefs.remove(k); }
  prefs.remove("wkl"); prefs.putUChar("wkn", 0);
  wkN = 0; wkThr = 0;
}
void wakeFinishEnroll(uint32_t now) {
  int n = wkEnrollGot;
  if (n < 3) { showToast(vcPeakRms < 150 ? "Микрофон естімейді" : "Сөз анық емес: қайта айт", now); reply.printf("EVT wake enroll fail peak=%u\n", (unsigned)vcPeakRms); wakeLoad(); return; }
  float ratio = 1;
  int w = wkWorstTemplate(wkTpl, wkLen, n, &ratio);
  if (n > 3 && ratio > 1.8f) {                                  // басқаларынан тым алыс жазбаны тастаймыз
    for (int i = w; i < n - 1; i++) { memcpy(wkTpl[i], wkTpl[i + 1], sizeof(wkTpl[i])); wkLen[i] = wkLen[i + 1]; }
    n--;
  }
  wkThr = wkAutoThreshold(wkTpl, wkLen, n);
  bool ok = true;
  for (int i = 0; i < n; i++) { char k[6]; snprintf(k, sizeof(k), "wk%d", i); ok &= prefs.putBytes(k, wkTpl[i], (size_t)wkLen[i] * WK_NC * 2) > 0; }
  ok &= prefs.putBytes("wkl", wkLen, n) > 0;
  prefs.putUChar("wkn", ok ? n : 0); prefs.putFloat("wkt", wkThr);
  wkN = ok ? n : 0;
  if (wkMode == 0 && ok) { wkMode = 2; prefs.putUChar("wkm", 2); }   // бірден жұмыс істесін: әрдайым тыңдайды (зарядта ғана — Эдит қолданбасынан)
  char b[48]; snprintf(b, sizeof(b), ok ? "Сөз үйренілді (%d үлгі)" : "Жадқа сақталмады", n);
  showToast(b, now);
  face.setMood(ok ? M_HAPPY : M_SAD, 3000, now);
  reply.printf("EVT wake enrolled n=%d thr=%.2f ok=%d\n", n, wkThr, (int)ok);
}
void voiceTick(uint32_t now) {
  if (vcState == 0) {
    if (vcPending >= 0) { int8_t m = vcPending; vcPending = -1; voiceBegin(now, (uint8_t)m); return; }
    bool wakeOk = wkMode && wkN && (wkMode == 2 || charging || usbIn) && !gameOn && !ringing && !breatheOn && !otaBusy;
    if (wakeOk) { if (now - vcLastEnd >= 6000 && now > 20000) voiceStart(now, 4); return; }
    if (!vcListen || !vcUrl[0] || !wifiEnabled || !(charging || usbIn) || !screenOn || aodOn || uiPage != UI_FACE || gameOn || ringing || breatheOn || cardUntil > now || isNight() || ntfyBusy) return;
    if (now - vcLastEnd < 6000 || now < 20000) return;
    voiceStart(now, 1);
    return;
  }
  if (vcState == 1) {
    if (vcMode == 4) {
      if (!(wkMode && wkN && (wkMode == 2 || charging || usbIn)) || gameOn || ringing) vcStop = true;
      if (wkDebug && wkEvalN != vcDbgSeen) { vcDbgSeen = wkEvalN; { char tb[40]; snprintf(tb, sizeof(tb), "Эдит? %.2f / %.2f", wkLastD, wkThr * wkScale * WK_SLACK); showToast(tb, now); } reply.printf("EVT wake d=%.2f thr=%.2f n=%d\n", wkLastD, wkThr * wkScale * WK_SLACK, (int)wkN); }
    } else if (vcMode == 5) {
      lastAct = now;
      if (wkEnrollGot != vcEnrollSeen) { vcEnrollSeen = wkEnrollGot; soundPlay(SND_TAP); }
      if (wkEnrollBad != vcBadSeen) { vcBadSeen = wkEnrollBad; showToast("Қайтала: тым қысқа немесе ұзын", now); }
    } else if (vcMode != 1) lastAct = now;
    else if (!vcListen || !(charging || usbIn) || !screenOn || aodOn || uiPage != UI_FACE || isNight()) vcStop = true;
    if (!vcRecDone) return;
    vcRecDone = false;
    vcMicOff();
    if (vcMode == 4) {
      vcState = 0; vcLastEnd = now;
      if (wkHit) { wkHit = false; reply.printf("EVT wake hit d=%.2f\n", wkLastD); if (pkeyOn) assistTry(now); else assistGo(now); }
      return;
    }
    if (vcMode == 5) { vcState = 0; vcLastEnd = now; wakeFinishEnroll(now); return; }
    if (vcMode == 3) {
      reply.printf("OK mictest L=%.0f R=%.0f peak=%d gain=%d ch=%d\n", vcTest[0], vcTest[1], vcTestPk, (int)vcGain, (int)vcMicCh);
      showToast("Микрофон сынағы дайын", now);
      vcState = 0; return;
    }
    if (vcErr == 5) { voiceFail("микрофон оқылмады", now); return; }
    bool talk = vcSpeech && vcSamples >= 4800;
    if (!talk || (vcMode == 1 && now - vcLastSend < 15000)) {
      if (vcMode != 1) showToast("Дауыс естілмеді", now);
      vcState = 0; vcLastEnd = now; return;
    }
    vdNormalize(vcBuf, vcSamples, 12000, 8);
    vcState = 2; vcT0 = now; vcSendStarted = false;
    if (vcMode != 1) face.setMood(M_THINK, 20000, now);
    return;
  }
  if (vcState == 2) {
    if (vcMode != 1) lastAct = now;
    if (!vcSendStarted) {
      if (!ntfyBusy && !otaBusy && wifiState != 1 && !wsOn) {
        vcSendStarted = true; vcNetDone = false; vcLastSend = now;
        ntfyBusy = true;
        if (xTaskCreate(netTask, "net", 12288, (void *)(uintptr_t)NETJ_VOICE, 1, NULL) != pdPASS) { ntfyBusy = false; voiceFail("жад жетпейді", now); }
      } else if (now - vcT0 > 25000) voiceFail("желі бос емес", now);
      return;
    }
    if (!vcNetDone || ntfyBusy) return;
    vcNetDone = false;
    if (vcDrop) { vcState = 0; vcLastEnd = now; face.setMood(M_NORMAL, 100, now); return; }
    if (vcErr) { voiceFail(vcErrMsg, now); return; }
    voiceDone(now);
    return;
  }
  if (vcState == 3 && !sndPcmBusy) { vcState = 0; vcLastEnd = now; }
}
void lifeTick(uint32_t now) {
  if (now - lastLifeTick < 1000) return;
  lastLifeTick = now;
  bondSaveTick(now);
  ntfyDeliver(now);
  netTick(now);
  calTick(now);
  if (cardActive && (int32_t)(now - cardUntil) >= 0) { cardActive = false; reply.println("EVT card done"); }
  if (ringing) lastAct = now;                          // дабыл кезінде экран сөнбейді
  if (ringing && now > ringUntil) stopRing(now);
  if (tmrEndAt && (int32_t)(now - tmrEndAt) >= 0) {
    tmrEndAt = 0;
    startRing(now);
    reply.println("EVT timer");
  }
  if (pomoOn && (int32_t)(now - pomoEnd) >= 0) {
    if (pomoPhase == 0) {                              // жұмыс сессиясы аяқталды: толық сессия ғана есептеледі
      focusLast = pomoW;
      focusTotal += pomoW;
      prefs.putUInt("ftot", focusTotal);
      uint32_t today = todayNum();
      if (today) { dayAdd(dayLog, today, pomoW); saveDayLog(); }
      bondAdd(pomoW * 2UL, now);
      pomoDone++;
      pomoPhase = 1;
      uint32_t br = (pomoDone % 4 == 0) ? 15UL : pomoB;   // әр 4-сессиядан кейін ұзақ демалыс
      pomoLen = br * 60000UL;
      reply.println("EVT pomo break");
    } else {
      pomoPhase = 0;
      pomoLen = pomoW * 60000UL;
      reply.println("EVT pomo work");
    }
    pomoEnd = now + pomoLen;
    startRingSnd(now, pomoPhase ? SND_BREAK : SND_WORK);
    ringUntil = now + 8000;                            // Pomodoro дабылы қысқа
  }
  if (breatheOn && now - breatheStart >= 19000UL * BREATHE_CYCLES) {
    breatheOn = false;
    bondAdd(5, now);
    face.setMood(M_HAPPY, 3000, now);
  }
  uint32_t today = todayNum();
  if (!today) return;
  {
    time_t nn = time(nullptr); struct tm tt; localtime_r(&nn, &tt);
    if (!greetChecked && nn > 1700000000L) {         // жүктелген соң: ұзақ жоқтан кейін «сағындым»
      greetChecked = true;
      uint32_t last = prefs.getUInt("lseen", 0);
      if (last > 1700000000UL && (uint32_t)nn > last && (uint32_t)nn - last > 6UL * 3600UL)
        missYou(now, ((uint32_t)nn - last) / 3600UL);
    }
    if (now - lastSeenSaved > 600000UL || !lastSeenSaved) {       // 10 минутта бір рет белсенділік белгісі
      lastSeenSaved = now ? now : 1;
      if (now - lastAct < 600000UL) prefs.putUInt("lseen", (uint32_t)nn);
    }
    remindTick(now, tt);
  }
  if (today != lastBonusDay) {                         // күн сайынғы бонус
    lastBonusDay = today;
    prefs.putUInt("bday", today);
    int st = dayStreak(dayLog, today);
    bondAdd(10 + (st > 7 ? 7 : st), now);
  }
  if (alarmOn) {
    time_t n = time(nullptr);
    struct tm t;
    localtime_r(&n, &t);
    int32_t key = (int32_t)today * 1440 + t.tm_hour * 60 + t.tm_min;
    if (t.tm_hour == alarmH && t.tm_min == alarmM && key != alarmFiredKey) {
      alarmFiredKey = key;
      startRing(now);
      reply.println("EVT alarm");
    }
  }
}
bool isNight() {                                       // 22:00-07:00 (Авто), тек уақыт расталғанда
  if (dndMode == 1) return false;
  if (dndMode == 2) return true;
  static uint32_t chk = 0;
  static bool v = false;
  uint32_t n = millis();
  if (n - chk > 5000 || !chk) {
    chk = n;
    if (timeSyncAt) {
      time_t tt = time(nullptr);
      struct tm tm;
      localtime_r(&tt, &tm);
      v = tm.tm_hour >= 22 || tm.tm_hour < 7;
    } else v = false;
  }
  return v;
}
// Өсу және статистика картасы
void drawStats(uint32_t now) {
  (void)now;
  uint16_t c = face.colAcc, d = dim565(c, 0.35f);
  int lv = lvOf(bondXp) + 1;
  kzDraw(canvas, KZ_M, 28, 26, "LV", d, KZ_LEFT);
  strokeNumber(canvas, CANVAS_W / 2 + 14, 40, lv, 28, 48, 5, c);
  canvas->fillRoundRect(52, 78, 200, 8, 4, d);
  int w = (int)(200 * lvProgress(bondXp));
  if (w > 7) canvas->fillRoundRect(52, 78, w, 8, 4, c);
  uint32_t today = todayNum();
  if (!today) {
    kzDraw(canvas, KZ_S, CANVAS_W / 2, 140, "Фокус күндерін көру үшін", d, KZ_CENTER);
    kzDraw(canvas, KZ_S, CANVAS_W / 2, 164, "уақытты синхрондаңыз (Link)", d, KZ_CENTER);
    return;
  }
  uint16_t mx = 30;
  for (int b = 0; b < 7; b++) { uint16_t m = dayGet(dayLog, today, b); if (m > mx) mx = m; }
  for (int i = 0; i < 7; i++) {                        // сол жақтан оңға: ең ескі -> бүгін
    int back = 6 - i;
    uint16_t m = dayGet(dayLog, today, back);
    int h = m ? 6 + (int)(64.0f * m / mx) : 3;
    int x = 46 + i * 32;
    canvas->fillRoundRect(x, 196 - h, 20, h, 4, back == 0 ? c : d);
  }
  strokeNumber(canvas, 84, 232, dayGet(dayLog, today, 0), 16, 30, 3, c);
  kzDraw(canvas, KZ_S, 84, 252, "мин", d, KZ_CENTER);
  glyphSparkle(canvas, 176, 218, 28, c);
  strokeNumber(canvas, 232, 232, dayStreak(dayLog, today), 16, 30, 3, c);
  kzDraw(canvas, KZ_S, 232, 252, "күн қатар", d, KZ_CENTER);
}
// Тыныс режимі: 4 сек дем алу, 7 сек ұстау, 8 сек шығару
void drawBreathe(uint32_t now) {
  uint16_t c = face.colAcc, d = dim565(c, 0.2f);
  uint32_t el = now - breatheStart;
  uint32_t t = el % 19000UL;
  int cyc = (int)(el / 19000UL);
  float r;
  const char *lbl;
  if (t < 4000) { r = 28 + 82.0f * t / 4000.0f; lbl = "Дем алыңыз"; }
  else if (t < 11000) { r = 110; lbl = "Ұстаңыз"; }
  else { r = 110 - 82.0f * (t - 11000) / 8000.0f; lbl = "Шығарыңыз"; }
  int cx = CANVAS_W / 2, cy = CANVAS_H / 2 - 6;
  canvas->fillCircle(cx, cy, (int)r, d);
  for (int k = 0; k < 3; k++) canvas->drawCircle(cx, cy, (int)r - k, c);
  kzDraw(canvas, KZ_M, cx, CANVAS_H - 42, lbl, dim565(c, 0.75f), KZ_CENTER);
  for (int i = 0; i < BREATHE_CYCLES; i++)
    canvas->fillCircle(cx - 18 + i * 12, 16, 4, i <= cyc ? c : d);
}
// Оятқыш/таймер дабылы: жиек жыпылықтайды
void drawAlert(uint32_t now) {
  if ((now / 500) % 2) {
    for (int k = 0; k < 4; k++) canvas->drawRoundRect(k, k, CANVAS_W - 2 * k, CANVAS_H - 2 * k, 40, UI_ORANGE);
  }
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
//   (төмендегілер BLE арқылы телефоннан да келеді, жауап BLE-ге де жіберіледі)
//   time EPOCH OFFSETMIN -> UTC секунд және UTC-ден ығысу (минут); сағатты орнатады
//   radio            -> ble/wifi күйі
//   set ble 0|1      -> Bluetooth қосу/өшіру (жадта сақталады); set wifi 0|1 -> Wi-Fi уақыт синхроны
//   wifiset HEXSSID HEXPASS -> Wi-Fi деректері (UTF-8 HEX, бос құпия сөз "-"); wififorget; wifisync
//   weather WMOCODE TEMP -> ауа райы (жаңбыр/қар бөлшектері, сағат кезінде температура); set wxfx 0|1
//   set aod 0|1|2    -> түнгі сағат (экран күңгірт сағат көрсетеді): 0 өшірулі, 1 әрқашан, 2 тек зарядта
//   notif N          -> хабарлама саны (0..99), артса, Pip таңғалады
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
uint16_t screenOffS = 15;          // экран өздігінен сөну таймері (секунд), 0 = өшпейді
bool screenOn = true;
uint8_t aodMode = 2;               // түнгі сағат: 0 өшірулі, 1 әрқашан, 2 тек зарядталып тұрғанда
bool aodOn = false;
int aodMin = -1;                   // соңғы салынған минут
#define AOD_BRIGHT 10              // AMOLED-та өте күңгірт: қуат аз кетеді
uint8_t stR = 127, stG = 232, stB = 255, stE = 0, stA = 0;   // Studio: түс, көз пішіні, аксессуар
bool styleSet = false;
uint8_t qrN = 0, qrBits[(QR_MAXN * QR_MAXN + 7) / 8];        // QR модульдері, жолдар бойынша, ең үлкен бит бірінші
uint32_t qrUntil = 0, focusUntil = 0, focusStart = 0, faceDownAt = 0;
bool focusing = false;

void applyStyle() {
  face.colAcc = rgb565(stR, stG, stB);
  face.colBlush = face.colAcc;
  face.eyeShape = stE;
  face.accessory = stA;
  drawRing(true);
}
void loadSettings() {
  screenOffS = prefs.getUShort("soff", 15);
  aodMode = prefs.getUChar("aod", 2) % 3;
  dndMode = prefs.getUChar("dnd", 0) % 3;
  bondXp = bondSavedXp = prefs.getUInt("bxp", 0);
  lastBonusDay = prefs.getUInt("bday", 0);
  memset(&dayLog, 0, sizeof(dayLog));
  if (prefs.getBytesLength("dlog") == sizeof(dayLog)) prefs.getBytes("dlog", &dayLog, sizeof(dayLog));
  stepsToday = prefs.getUInt("stp", 0); stepsDay = prefs.getUInt("stpd", 0);
  alarmOn = prefs.getBool("alon", false);
  alarmH = prefs.getUChar("alh", 7) % 24;
  alarmM = prefs.getUChar("alm", 0) % 60;
  stA = prefs.getUChar("sa", 0) % 7;
  focusTotal = prefs.getUInt("ftot", 0);
  clockStyle = prefs.getUChar("clk", 0) % 8;
  homeMode = prefs.getUChar("home", 0) % 2;
  dockMode = prefs.getUChar("dock", 1) % 2;
  { pkeyOn = prefs.getBool("pkey", true); phoneLink.hidWanted = pkeyOn; wkMode = prefs.getUChar("wkm", 0); wkScale = prefs.getFloat("wks", 1.0f); wakeLoad(); }
  { String vu = prefs.getString("vurl", ""), vk = prefs.getString("vkey", ""); strlcpy(vcUrl, vu.c_str(), sizeof(vcUrl)); strlcpy(vcKey, vk.c_str(), sizeof(vcKey)); vcTts = prefs.getBool("vtts", true); vcListen = prefs.getBool("vlis", false); vcMicCh = prefs.getUChar("mch", 2); vcGain = prefs.getUChar("mgn", 10); }
  { String ic = prefs.getString("ics", ""); strlcpy(icsUrl, ic.c_str(), sizeof(icsUrl)); ratesOn = prefs.getBool("rts", false); calMornDay = prefs.getUInt("calmd", 0); }
  { String nt = prefs.getString("nft", ""); strlcpy(ntfyTopic, nt.c_str(), sizeof(ntfyTopic)); ntfySince = prefs.getUInt("nfs", 0); }
  tiltXs = prefs.getUChar("tsx", 1) ? 1.0f : -1.0f;
  tiltYs = prefs.getUChar("tsy", 1) ? 1.0f : -1.0f;
  themeSaved = prefs.getUChar("th", 5) % THEME_N;      // әдепкі: ақ
  gBest = prefs.getUInt("gbest", 0);
  soundSetVolume(prefs.getUChar("vol", 25));
  styleSet = prefs.getUChar("ss", 0) == 1;
  if (styleSet) {
    stR = prefs.getUChar("sr", 127); stG = prefs.getUChar("sg", 232); stB = prefs.getUChar("sb", 255);
    stE = prefs.getUChar("se", 0) % 4;
  }
  bleEnabled = prefs.getBool("ble", true);
  wifiEnabled = prefs.getBool("wifi", false);
  timeAuto = prefs.getBool("tauto", true);
  wxFx = prefs.getBool("wxfx", true);
  nightColorOn = prefs.getBool("ntc", true);
  remindOn = prefs.getBool("rem", true);
  briefDay = prefs.getUInt("brief", 0);
  if (prefs.getUChar("tzset", 0) == 1) applyTz(prefs.getShort("tzoff", 300));
  qrN = prefs.getUChar("qn", 0);
  size_t nb = ((size_t)qrN * qrN + 7) / 8;
  if (qrN < 1 || qrN > QR_MAXN || prefs.getBytesLength("qb") != nb) qrN = 0;
  else prefs.getBytes("qb", qrBits, nb);
}
bool aodWanted() {
  if (!timeSyncAt) return false;                       // уақыт расталмаса, қате сағат көрсетпейміз
  return aodMode == 1 || (aodMode == 2 && charging);
}
void aodEnter() {
  aodOn = true;
  aodMin = -1;
  gfx->fillScreen(0);                                  // сақина мен барлығын тазалау
  gfx->setBrightness(AOD_BRIGHT);
}
void aodTick() {
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  int key = t.tm_hour * 60 + t.tm_min;
  if (key == aodMin) return;
  aodMin = key;
  int sx = ((key * 7) % 13) - 6, sy = ((key * 5) % 11) - 5;   // пиксельдік жылжу: экран күймеуі үшін
  if (bigShown) { gfx->fillScreen(RGB565_BLACK); bigShown = false; }
  canvas->fillScreen(0);
  strokeTime(canvas, CANVAS_W / 2 + sx, CANVAS_H / 2 + sy, 56, 104, 8, dim565(face.colAcc, 0.5f), t.tm_hour, t.tm_min);
  canvas->flush();
}
void screenSleep() {
  aodOn = false;
  if (!screenOn) return;
  screenOn = false;
  gfx->displayOff();
}
void screenWake(uint32_t now) {
  lastAct = now;
  if (aodOn) {                                         // түнгі сағаттан ояну
    aodOn = false;
    gfx->setBrightness(curBright);
    drawRing(true);
    return;
  }
  if (screenOn) return;
  screenOn = true;
  hintUntil = now + 3500;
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
  snprintf(b, sizeof(b), "+%u мин", (unsigned)focusLast);
  kzDraw(canvas, KZ_L, CANVAS_W / 2, my - 46, b, face.colAcc, KZ_CENTER);
  snprintf(b, sizeof(b), "барлығы %u мин", (unsigned)focusTotal);
  kzDraw(canvas, KZ_S, CANVAS_W / 2, my + 8, b, dim565(face.colAcc, 0.6f), KZ_CENTER);
}
// Жоғарғы оң жағын басу: аты-жөн -> QR -> жасыру
void cycleCard(uint32_t now) {
  if (statsUntil > now) { statsUntil = 0; return; }
  if (qrUntil > now) { qrUntil = 0; statsUntil = now + 12000; return; }
  if (nameUntil > now) {
    nameUntil = 0;
    if (qrN) qrUntil = now + 20000; else statsUntil = now + 12000;
    return;
  }
  if (nameW) nameUntil = now + 4000;
  else if (qrN) qrUntil = now + 20000;
  else statsUntil = now + 12000;
}

void pomoStart(int w, int b, uint32_t now) {
  pomoW = (uint8_t)w; pomoB = (uint8_t)b;
  pomoOn = true; pomoPhase = 0; pomoDone = 0;
  pomoLen = pomoW * 60000UL;
  pomoEnd = now + pomoLen;
  tmrEndAt = 0; breatheOn = false;
  face.setMood(M_HAPPY, 1500, now);
  soundPlay(SND_WORK);
}
// Барлық баптауларды телефонға жібереді (Link беті осыдан синхрондалады). Меню арқылы өзгерткенде де шақырылады.
void emitState() {
  reply.printf("OK state clk=%d vol=%d aod=%d soff=%u acc=%d th=%d ble=%d wifi=%d wxfx=%d min=%d pomo=%d rem=%d home=%d dock=%d rts=%d ics=%d hid=%d",
               (int)clockStyle, (int)sndVol, (int)aodMode, (unsigned)screenOffS, (int)stA, themeIdx,
               (int)bleEnabled, (int)wifiEnabled, (int)wxFx, (int)face.minimal, (int)pomoOn, (int)remindOn, (int)homeMode, (int)dockMode, (int)ratesOn, (int)(icsUrl[0] != 0), (int)phoneLink.hidReady());
}

void handleLine(String line, uint32_t now) {
  line.trim();
  if (line == "hello") {
    reply.println("EYEPET " FW_VERSION);
  } else if (line == "status") {
    reply.printf("OK status name=%d joy=%.0f bat=%d theme=%d\n", (int)(nameW > 0), joy, batPct, themeIdx);
  } else if (line == "showname") {
    nameUntil = now + 4000;
    reply.println("OK showname");
  } else if (line == "clearname") {
    prefs.remove("nw16"); prefs.remove("nh16"); prefs.remove("nb");
    nameW = nameH = 0;
    reply.println("OK clearname");
  } else if (line.startsWith("namebmp ")) {
    int sp1 = line.indexOf(' ', 8), sp2 = sp1 < 0 ? -1 : line.indexOf(' ', sp1 + 1);
    if (sp1 < 0 || sp2 < 0) { reply.println("ERR format"); return; }
    int w = line.substring(8, sp1).toInt(), h = line.substring(sp1 + 1, sp2).toInt();
    size_t n = ((size_t)(w + 7) / 8) * h;
    if (w < 1 || h < 1 || w > NAME_MAXW || h > NAME_MAXH) { reply.println("ERR size"); return; }
    if ((size_t)(line.length() - sp2 - 1) != n * 2) { reply.println("ERR length"); return; }
    for (size_t i = 0; i < n; i++) {
      int hi = hexVal(line[sp2 + 1 + i * 2]), lo = hexVal(line[sp2 + 2 + i * 2]);
      if (hi < 0 || lo < 0) { reply.println("ERR hex"); return; }
      nameBmp[i] = (uint8_t)((hi << 4) | lo);
    }
    nameW = (uint16_t)w; nameH = (uint16_t)h;
    prefs.putUShort("nw16", nameW);
    prefs.putUShort("nh16", nameH);
    if (prefs.putBytes("nb", nameBmp, n) != n) { reply.println("ERR save"); return; }
    nameUntil = now + 4000;
    screenWake(now);
    reply.printf("OK namebmp %d %d\n", w, h);
  } else if (line == "style reset") {
    styleSet = false; stE = stA = 0; prefs.putUChar("ss", 0);
    face.eyeShape = 0; face.accessory = 0;
    applyTheme(0);
    reply.println("OK style reset");
  } else if (line.startsWith("style ")) {
    int r, g, b, e, a;
    if (sscanf(line.c_str() + 6, "%d %d %d %d %d", &r, &g, &b, &e, &a) != 5 ||
        r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255 || e < 0 || e > 3 || a < 0 || a > 6) {
      reply.println("ERR style"); return;
    }
    stR = r; stG = g; stB = b; stE = e; stA = a; styleSet = true;
    prefs.putUChar("sr", stR); prefs.putUChar("sg", stG); prefs.putUChar("sb", stB);
    prefs.putUChar("se", stE); prefs.putUChar("sa", stA); prefs.putUChar("ss", 1);
    applyStyle();
    screenWake(now);
    reply.println("OK style");
  } else if (line.startsWith("qr ")) {
    int sp = line.indexOf(' ', 3);
    if (sp < 0) { reply.println("ERR format"); return; }
    int n = line.substring(3, sp).toInt();
    if (n < 1 || n > QR_MAXN) { reply.println("ERR size"); return; }
    size_t nb = ((size_t)n * n + 7) / 8;
    if ((size_t)(line.length() - sp - 1) != nb * 2) { reply.println("ERR length"); return; }
    for (size_t i = 0; i < nb; i++) {
      int hi = hexVal(line[sp + 1 + i * 2]), lo = hexVal(line[sp + 2 + i * 2]);
      if (hi < 0 || lo < 0) { reply.println("ERR hex"); return; }
      qrBits[i] = (uint8_t)((hi << 4) | lo);
    }
    qrN = (uint8_t)n;
    prefs.putUChar("qn", qrN);
    if (prefs.putBytes("qb", qrBits, nb) != nb) { reply.println("ERR save"); return; }
    qrUntil = now + 20000;
    screenWake(now);
    reply.printf("OK qr %d\n", n);
  } else if (line == "qrclear") {
    prefs.remove("qn"); prefs.remove("qb"); qrN = 0; qrUntil = 0;
    reply.println("OK qrclear");
  } else if (line.startsWith("set screenoff ")) {
    long v = line.substring(14).toInt();
    if (v < 0 || v > 3600) { reply.println("ERR range"); return; }
    screenOffS = (uint16_t)v;
    prefs.putUShort("soff", screenOffS);
    reply.printf("OK set screenoff %ld\n", v);
  } else if (line.startsWith("time ")) {
    int sp = line.indexOf(' ', 5);
    if (sp < 0) { reply.println("ERR format"); return; }
    long ep = line.substring(5, sp).toInt();
    int off = line.substring(sp + 1).toInt();
    if (ep < 1700000000L || off < -720 || off > 840) { reply.println("ERR time"); return; }
    struct timeval tv = {(time_t)ep, 0};
    settimeofday(&tv, NULL);
    applyTz(off);
    prefs.putShort("tzoff", (int16_t)off);
    prefs.putUChar("tzset", 1);
    timeSyncAt = now;
    rtcWriteNow();
    reply.println("OK time");
  } else if (line == "radio") {
#if ENABLE_LINK
    int conn = (int)phoneLink.connected;
#else
    int conn = 0;
#endif
    reply.printf("OK radio ble=%d wifi=%d conn=%d wcreds=%d wstate=%d synced=%d tz=%s\n",
                 (int)bleEnabled, (int)wifiEnabled, conn, (int)(prefs.getString("wss", "").length() > 0),
                 (int)wifiState, (int)(timeSyncAt != 0), tzStr);
  } else if (line == "set ble 0" || line == "set ble 1") {
    bool on = line.endsWith("1");
    prefs.putBool("ble", on);
    reply.println(on ? "OK ble 1" : "OK ble 0");
    if (!on) delay(200);                                  // жауап кетіп үлгеруі үшін, содан кейін ажыратады
    applyBle(on);
  } else if (line == "set wifi 0" || line == "set wifi 1") {
    wifiEnabled = line.endsWith("1");
    prefs.putBool("wifi", wifiEnabled);
    wifiNextAt = wifiEnabled ? now : (timeAuto ? now + 24UL * 3600UL * 1000UL : 0);
    reply.println(wifiEnabled ? "OK wifi 1" : "OK wifi 0");
  } else if (line.startsWith("wifiset ")) {
    int sp = line.indexOf(' ', 8);
    if (sp < 0) { reply.println("ERR format"); return; }
    uint8_t sb[40], pb[72];
    int sn = hexDecode(line.c_str() + 8, sp - 8, sb, 32);
    int pn = hexDecode(line.c_str() + sp + 1, line.length() - sp - 1, pb, 64);
    if (sn < 1 || pn < 0) { reply.println("ERR wifiset"); return; }
    sb[sn] = 0; pb[pn] = 0;
    prefs.putString("wss", (const char *)sb);
    prefs.putString("wsp", (const char *)pb);
    reply.println("OK wifiset");
  } else if (line == "wififorget") {
    prefs.remove("wss"); prefs.remove("wsp");
    reply.println("OK wififorget");
  } else if (line == "wifisync") {
    if (!prefs.getString("wss", "").length()) { reply.println("ERR no wifi creds"); return; }
    wifiSyncStart(now);
    reply.println("OK wifisync start");
  } else if (line.startsWith("weather ")) {
    int code, t;
    if (sscanf(line.c_str() + 8, "%d %d", &code, &t) != 2 || code < 0 || code > 99 || t < -99 || t > 99) {
      reply.println("ERR weather"); return;
    }
    wxCode = code; wxTemp = t; wxKind = wxKindFromCode(code); wxKnown = true; wxAt = now;
    reply.println("OK weather");
  } else if (line == "life") {
    uint32_t today = todayNum();
    char days[40] = "";
    for (int i = 0; i < 7; i++) {
      char q[8];
      snprintf(q, sizeof(q), "%s%u", i ? "," : "", today ? (unsigned)dayGet(dayLog, today, 6 - i) : 0u);
      strlcat(days, q, sizeof(days));
    }
    reply.printf("OK life lv=%d xp=%u next=%u today=%u streak=%d days=%s timer=%u alarm=%d,%d,%d best=%u\n",
                 lvOf(bondXp) + 1, (unsigned)bondXp, (unsigned)lvNextXp(bondXp),
                 today ? (unsigned)dayGet(dayLog, today, 0) : 0u, today ? dayStreak(dayLog, today) : 0, days,
                 tmrEndAt ? (unsigned)((tmrEndAt - now) / 1000UL) : 0u, (int)alarmOn, (int)alarmH, (int)alarmM, (unsigned)gBest);
  } else if (line.startsWith("timer ")) {
    long sec = line.substring(6).toInt();
    if (sec < 0 || sec > 86400) { reply.println("ERR timer"); return; }
    tmrEndAt = sec ? now + (uint32_t)sec * 1000UL : 0;
    reply.println(sec ? "OK timer set" : "OK timer off");
  } else if (line.startsWith("alarm ")) {
    if (line == "alarm off") { alarmOn = false; prefs.putBool("alon", false); reply.println("OK alarm off"); return; }
    int h, m;
    if (sscanf(line.c_str() + 6, "%d %d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) { reply.println("ERR alarm"); return; }
    alarmOn = true; alarmH = (uint8_t)h; alarmM = (uint8_t)m; alarmFiredKey = -1;
    prefs.putBool("alon", true); prefs.putUChar("alh", alarmH); prefs.putUChar("alm", alarmM);
    reply.println(timeSyncAt ? "OK alarm set" : "OK alarm set (sync time first)");
  } else if (line == "breathe") {
    breatheStartNow(now);
    reply.println("OK breathe");
  } else if (line == "pomo" || line.startsWith("pomo ")) {
    if (line == "pomo stop") {
      pomoOn = false;
      reply.println("OK pomo off");
    } else if (line.startsWith("pomo start")) {
      int w = 25, b = 5;
      if (line.length() > 10) sscanf(line.c_str() + 10, "%d %d", &w, &b);
      if (w < 1 || w > 180 || b < 1 || b > 60) { reply.println("ERR pomo"); return; }
      pomoStart(w, b, now);
      reply.println("OK pomo start");
    } else if (line == "pomo") {
      reply.printf("OK pomo on=%d phase=%d left=%u done=%d w=%d b=%d\n", (int)pomoOn, (int)pomoPhase,
                   pomoOn && pomoEnd > now ? (unsigned)((pomoEnd - now) / 1000UL) : 0u, (int)pomoDone, (int)pomoW, (int)pomoB);
    } else {
      reply.println("ERR pomo");
    }
  } else if (line == "vol" || line.startsWith("vol ")) {
    if (line.length() > 4) {
      int v = line.substring(4).toInt();
      if (v < 0 || v > 100) { reply.println("ERR vol"); return; }
      soundSetVolume(v);
      prefs.putUChar("vol", (uint8_t)v);
      soundPlay(SND_TAP);
    }
    reply.printf("OK vol %d snd=%d\n", (int)sndVol, (int)sndReady);
  } else if (line.startsWith("snd ")) {
    int id = line.substring(4).toInt();
    if (id < 0 || id >= SND_N) { reply.println("ERR snd"); return; }
    if (id == SND_ALARM || id == SND_TIMER) { startRingSnd(now, id); ringUntil = now + 6000; }
    else soundPlay(id);
    reply.printf("OK snd %d\n", id);
  } else if (line == "api") {
    reply.printf("OK api 1 fw=%s caps=card,toast,mood,snd,timer,notif,remind,state,ntfy,home,dock,cal,rates,voice,wake,phonekey,autotime,wifiscan\n", FW_VERSION);
  } else if (line.startsWith("toast ")) {
    String t = line.substring(6); t.trim();
    if (!t.length()) { reply.println("ERR toast"); return; }
    screenWake(now);
    showToast(t.c_str(), now);
    toastUntil = now + 3500;
    face.setMood(M_CURIOUS, 2500, now);
    soundPlay(SND_NOTIF);
    reply.println("OK toast");
  } else if (line.startsWith("mood ")) {
    String a = line.substring(5); a.trim();
    int sp = a.indexOf(' ');
    int sec = 4;
    if (sp > 0) { sec = a.substring(sp + 1).toInt(); a = a.substring(0, sp); }
    a.toLowerCase();
    Mood m;
    if (!moodByName(a, m)) { reply.println("ERR mood"); return; }
    if (sec < 1) sec = 1; if (sec > 60) sec = 60;
    screenWake(now);
    face.setMood(m, (uint32_t)sec * 1000UL, now);
    reply.printf("OK mood %s\n", a.c_str());
  } else if (line.startsWith("card ")) {
    String a = line.substring(5);
    String f[4]; int k = 0, from = 0;
    for (int i = 0; i <= (int)a.length() && k < 4; i++) {
      if (i == (int)a.length() || (a[i] == '|' && k < 3)) { f[k++] = a.substring(from, i); from = i + 1; }
    }
    f[0].trim(); f[1].trim();
    if (!f[0].length()) { reply.println("ERR card"); return; }
    uint16_t cc = 0;
    pushCard(f[0].c_str(), f[1].c_str(), (k > 2 && cardColor(f[2], cc)) ? cc : 0, (k > 3) ? f[3].toInt() : 10, now);
    reply.println("OK card");
  } else if (line.startsWith("set ntfy ")) {
    String t = line.substring(9); t.trim();
    if (t == "off") { ntfyTopic[0] = 0; prefs.putString("nft", ""); ntfySince = 0; reply.println("OK set ntfy off"); return; }
    bool okc = t.length() >= 8 && t.length() <= 64;
    for (unsigned i = 0; okc && i < t.length(); i++) { char c = t[i]; if (!isalnum((unsigned char)c) && c != '_' && c != '-') okc = false; }
    if (!okc) { reply.println("ERR ntfy: 8-64 таңба, a-z 0-9 _ -"); return; }
    strlcpy(ntfyTopic, t.c_str(), sizeof(ntfyTopic));
    prefs.putString("nft", t);
    ntfySince = 0; ntfyNextAt = 0;
    reply.println("OK set ntfy on");
  } else if (line == "ntfy") {
    reply.printf("OK ntfy on=%d busy=%d err=%d since=%u\n", (int)(ntfyTopic[0] != 0), (int)ntfyBusy, (int)ntfyErr, (unsigned)ntfySince);
  } else if (line.startsWith("set ical ")) {
    String t = line.substring(9); t.trim();
    if (t == "off") { icsUrl[0] = 0; prefs.putString("ics", ""); calN = 0; calAt = 0; reply.println("OK set ical off"); return; }
    if (t.startsWith("webcal://")) t = "https://" + t.substring(9);
    bool okc = t.startsWith("https://") && t.length() >= 20 && t.length() < sizeof(icsUrl);
    for (unsigned i = 0; okc && i < t.length(); i++) { unsigned char c = (unsigned char)t[i]; if (c < 0x21 || c > 0x7e) okc = false; }
    if (!okc) { reply.println("ERR ical: https:// сілтемесі керек (Google: «iCal форматындағы құпия мекенжай»)"); return; }
    strlcpy(icsUrl, t.c_str(), sizeof(icsUrl));
    prefs.putString("ics", t);
    calN = 0; calAt = 0; calNextAt = 0;
    reply.println("OK set ical on");
  } else if (line == "cal") {
    if (!icsUrl[0]) { reply.println("ERR cal: алдымен set ical <сілтеме>"); return; }
    if (!calAt) {
      if (!wifiEnabled) { reply.println("ERR cal: Wi-Fi өшірулі"); return; }
      calShow = true; calNextAt = 0;
      reply.printf("OK cal fetching err=%d busy=%d\n", (int)calErr, (int)ntfyBusy);
      return;
    }
    showCal(now);
    reply.printf("OK cal n=%u age=%lu err=%d\n", (unsigned)calN, (unsigned long)((now - calAt) / 1000), (int)calErr);
    for (int i = 0; i < calN; i++) reply.printf("CAL %lu %d %s\n", (unsigned long)calEv[i].t, (int)calEv[i].allDay, calEv[i].title);
  } else if (line.startsWith("set rates ")) {
    ratesOn = line.substring(10).toInt() ? true : false;
    prefs.putBool("rts", ratesOn);
    rateNextAt = 0;
    reply.printf("OK set rates %d\n", (int)ratesOn);
  } else if (line == "rates") {
    if (rateAt) { showRates(now); reply.printf("OK rates usd=%.2f eur=%.2f rub=%.3f age=%lu\n", rateU, rateE, rateR, (unsigned long)((now - rateAt) / 1000)); return; }
    if (!wifiEnabled) { reply.println("ERR rates: Wi-Fi өшірулі"); return; }
    rateOnce = true; rateShow = true; rateNextAt = 0;
    reply.printf("OK rates fetching err=%d\n", (int)rateErr);
  } else if (line.startsWith("set phonekey ")) {
    bool on = line.substring(13).toInt() ? true : false;
    prefs.putBool("pkey", on);
    reply.printf("OK set phonekey %d (қайта қосылады; телефонның Bluetooth баптауында EyePet-пен жұптас)\n", (int)on);
    delay(300);
    ESP.restart();
  } else if (line == "phone") {
    bool ok = phoneLink.voiceKey();
    reply.printf("OK phone key=%d conns=%d notify=%d hid=%d\n", (int)ok, (int)phoneLink.conns, (int)phoneLink.hidReady(), (int)pkeyOn);
  } else if (line == "wake") {
    reply.printf("OK wake mode=%d n=%d thr=%.2f scale=%.2f last=%.2f debug=%d busy=%d peak=%u\n", (int)wkMode, (int)wkN, wkThr, wkScale, wkLastD, (int)wkDebug, (int)vcState, (unsigned)vcPeakRms);
  } else if (line == "wake enroll") {
    int r = voiceBegin(now, 5);
    if (!r) showToast("Сөзді 5 рет айт", now);
    if (r) reply.printf("ERR wake: %s\n", voiceErrText(r)); else reply.println("OK wake enroll: сөзді 5 рет айт");
  } else if (line == "wake clear") {
    wakeClear();
    reply.println("OK wake clear");
  } else if (line.startsWith("wake thr ")) {
    float x = line.substring(9).toFloat();
    if (x < 0.3f || x > 4.0f) { reply.println("ERR wake thr: 0.3..4.0 (үлкен = жеңілірек іске қосылады)"); return; }
    wkScale = x; prefs.putFloat("wks", x);
    reply.printf("OK wake thr %.2f\n", x);
  } else if (line.startsWith("wake debug ")) {
    wkDebug = line.substring(11).toInt() ? true : false;
    reply.printf("OK wake debug %d\n", (int)wkDebug);
  } else if (line.startsWith("set wake ")) {
    int m = line.substring(9).toInt(); if (m < 0 || m > 2) m = 0;
    wkMode = (uint8_t)m; prefs.putUChar("wkm", wkMode);
    reply.printf("OK set wake %d\n", m);
  } else if (line.startsWith("set voice ")) {
    String a = line.substring(10); a.trim();
    if (a == "off") { vcUrl[0] = 0; vcKey[0] = 0; vcListen = false; prefs.putString("vurl", ""); prefs.putString("vkey", ""); prefs.putBool("vlis", false); reply.println("OK set voice off"); return; }
    int sp = a.indexOf(' ');
    String u = sp > 0 ? a.substring(0, sp) : String(""), k = sp > 0 ? a.substring(sp + 1) : String("");
    k.trim();
    bool okc = (u.startsWith("https://") || u.startsWith("http://")) && u.length() >= 12 && u.length() < sizeof(vcUrl) && k.length() >= 8 && k.length() < sizeof(vcKey);
    for (unsigned i = 0; okc && i < u.length(); i++) { unsigned char c = (unsigned char)u[i]; if (c < 0x21 || c > 0x7e) okc = false; }
    for (unsigned i = 0; okc && i < k.length(); i++) { char c = k[i]; if (!isalnum((unsigned char)c) && c != '_' && c != '-') okc = false; }
    if (!okc) { reply.println("ERR voice: set voice <https://сервер/v1/voice> <кілт 8-64: a-z 0-9 _ ->"); return; }
    strlcpy(vcUrl, u.c_str(), sizeof(vcUrl)); strlcpy(vcKey, k.c_str(), sizeof(vcKey));
    prefs.putString("vurl", u); prefs.putString("vkey", k);
    reply.println("OK set voice on");
  } else if (line.startsWith("set tts ")) {
    vcTts = line.substring(8).toInt() ? true : false; prefs.putBool("vtts", vcTts);
    reply.printf("OK set tts %d\n", (int)vcTts);
  } else if (line.startsWith("set listen ")) {
    vcListen = line.substring(11).toInt() ? true : false; prefs.putBool("vlis", vcListen);
    reply.printf("OK set listen %d\n", (int)vcListen);
  } else if (line.startsWith("set mic ")) {
    int ch = 2, g = 6;
    if (sscanf(line.c_str() + 8, "%d %d", &ch, &g) < 1 || ch < 0 || ch > 2 || g < 0 || g > 14) { reply.println("ERR mic: set mic <0 сол|1 оң|2 екеуі> [күшейту 0-14]"); return; }
    vcMicCh = (uint8_t)ch; vcGain = (uint8_t)g;
    prefs.putUChar("mch", vcMicCh); prefs.putUChar("mgn", vcGain);
    reply.printf("OK set mic %d %d\n", ch, g);
  } else if (line == "voice") {
    int r = voiceBegin(now, 0);
    if (r) reply.printf("ERR voice: %s\n", voiceErrText(r)); else reply.println("OK voice");
  } else if (line == "voice stop") {
    voiceTouch(now);
    reply.println("OK voice stop");
  } else if (line == "mictest") {
    int r = voiceBegin(now, 3);
    if (r) reply.printf("ERR mictest: %s\n", voiceErrText(r)); else { showToast("Сөйле...", now); reply.println("OK mictest 1.5 с, сөйлеп тұр"); }
  } else if (line.startsWith("ask ")) {
    String t = line.substring(4); t.trim();
    if (!t.length()) { reply.println("ERR ask"); return; }
    u8cpy(vcAskText, t.c_str(), sizeof(vcAskText));
    for (char *p = vcAskText; *p; p++) if ((uint8_t)*p < 0x20) *p = ' ';
    int r = voiceBegin(now, 2);
    if (r) reply.printf("ERR ask: %s\n", voiceErrText(r)); else reply.println("OK ask");
  } else if (line.startsWith("set dock ")) {
    dockMode = line.substring(9).toInt() ? 1 : 0;
    prefs.putUChar("dock", dockMode);
    peekUntil = 0;
    reply.printf("OK set dock %d\n", (int)dockMode);
    emitState();
  } else if (line.startsWith("set home ")) {
    homeMode = line.substring(9).toInt() ? 1 : 0;
    prefs.putUChar("home", homeMode);
    peekUntil = 0;
    if (!homeMode) clockBrowseUntil = clockUntil = 0;
    screenWake(now);
    reply.printf("OK set home %d\n", (int)homeMode);
    emitState();
  } else if (line.startsWith("set remind ")) {
    remindOn = line.substring(11).toInt() != 0;
    prefs.putBool("rem", remindOn);
    nextWaterAt = 0;
    reply.printf("OK set remind %d\n", (int)remindOn);
  } else if (line.startsWith("set nightcolor ")) {
    nightColorOn = line.substring(15).toInt() != 0;
    prefs.putBool("ntc", nightColorOn);
    reply.printf("OK set nightcolor %d\n", (int)nightColorOn);
  } else if (line == "wifiscan") {
    if (wifiState == 1 || otaBusy || wsOn || ntfyBusy) { reply.println("ERR wifiscan: бос емес, кейін қайталаңыз"); return; }
    wifiState = 1;
    if (xTaskCreate(wifiScanTask, "wifiscan", 6144, NULL, 1, NULL) != pdPASS) { wifiState = 0; reply.println("ERR wifiscan: жад жоқ"); return; }
    reply.println("OK wifiscan started");
  } else if (line.startsWith("set autotime ")) {
    timeAuto = line.endsWith("1");
    prefs.putBool("tauto", timeAuto);
    if (timeAuto && !wifiNextAt) wifiNextAt = now + 2000;
    reply.println(timeAuto ? "OK autotime 1" : "OK autotime 0");
  } else if (line.startsWith("set clock ")) {
    int s = line.substring(10).toInt();
    if (s < 0 || s > 7) { reply.println("ERR clock"); return; }
    clockSelect((uint8_t)s, now);
    emitState();
    reply.printf("OK clock %d\n", s);
  } else if (line == "factory") {
    reply.println("OK factory");
    factoryReset();
  } else if (line == "state") {
    emitState();
  } else if (line == "stop") {
    ringing = false; breatheOn = false; tmrEndAt = 0; pomoOn = false;
    reply.println("OK stop");
  } else if (line.startsWith("acc ")) {
    int a = line.substring(4).toInt();
    if (a < 0 || a > 6) { reply.println("ERR acc"); return; }
    stA = (uint8_t)a;
    prefs.putUChar("sa", stA);
    face.accessory = stA;
    reply.println("OK acc");
  } else if (line == "set aod 0" || line == "set aod 1" || line == "set aod 2") {
    aodMode = (uint8_t)(line.charAt(8) - '0');
    prefs.putUChar("aod", aodMode);
    reply.printf("OK aod %d\n", (int)aodMode);
  } else if (line == "set wxfx 0" || line == "set wxfx 1") {
    wxFx = line.endsWith("1");
    prefs.putBool("wxfx", wxFx);
    reply.println(wxFx ? "OK wxfx 1" : "OK wxfx 0");
  } else if (line.startsWith("notif ")) {
    int n = line.substring(6).toInt();
    if (n < 0 || n > 99) { reply.println("ERR notif"); return; }
    if (n > (int)notifN) { screenWake(now); face.setMood(M_SURPRISED, 2200, now); soundPlay(SND_NOTIF); }
    notifN = (uint8_t)n;
    notifAt = now;
    reply.println("OK notif");
  } else if (line == "stats") {
    reply.printf("OK stats focus=%u screenoff=%u qr=%d name=%d style=%d,%d,%d,%d,%d fw=%s\n",
                  (unsigned)focusTotal, (unsigned)screenOffS, (int)qrN, (int)(nameW > 0),
                  styleSet ? stR : 127, styleSet ? stG : 232, styleSet ? stB : 255, (int)stE, (int)stA, FW_VERSION);
  } else if (line.length()) {
    reply.println("ERR unknown");
  }
}
void factoryReset() {
  prefs.clear();
  Serial.println("factory reset");
  delay(300);
  ESP.restart();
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

// BLE-ден келген командаларды орындау және Wi-Fi синхронының нәтижесін хабарлау
void linkTick(uint32_t now) {
#if ENABLE_LINK
  String l;
  while (phoneLink.pop(l)) handleLine(l, now);
#endif
  if (scanReady) {
    scanReady = false;
    for (int i = 0; i < scanN; i++) reply.printf("NET %d %d %d %s\n", (int)scanRows[i].rssi, (int)scanRows[i].ch, (int)scanRows[i].open, scanRows[i].ssid);
    reply.printf("OK wifiscan %d\n", (int)scanN);
  }
  if (wifiState >= 2) {
    if (wifiState == 2) { timeSyncAt = now; rtcWriteNow(); tsTry = 0; reply.println("OK wifisync done"); }
    else {
      reply.printf("ERR wifisync failed %s\n", wifiWhy[0] ? wifiWhy : "?");
      if (tsTry < 4) { tsTry++; wifiNextAt = now + 60000; }               // желі әлі қосылмаған болса, 1 минуттан кейін қайталау
    }
    wifiState = 0;
  }
  if ((wifiEnabled || timeAuto) && wifiState == 0 && wifiNextAt && now >= wifiNextAt) wifiSyncStart(now);
  if (notifN && now - notifAt > 1800000UL) notifN = 0;      // 30 минуттан кейін белгі өздігінен кетеді
}

// ---------- оқиғалар ----------
// Pip-тің әр жерін басқанда әртүрлі реакция: сол көз, оң көз, ауыз/иек; тез-тез бассаңыз ренжиді
uint32_t tapStreakAt = 0;
uint8_t tapStreak = 0;
void faceReact(uint32_t now, int x, int y) {
  lastAct = now;
  if (now - tapStreakAt > 1500) tapStreak = 0;
  tapStreakAt = now;
  if (++tapStreak >= 5) {                          // тым көп басты
    tapStreak = 0;
    if (joy < 40) { face.setMood(M_ANGRY, 2600, now); soundNote(260, 180, 260, 170); showToast("Тоқтаңызшы!", now); }
    else { face.setMood(M_DIZZY, 2400, now); soundNote(330, 200, 240, 170); showToast("Ой! Бәрі жақсы ма?", now); }
    joy = max(0.0f, joy - 10.0f);
    return;
  }
  joy = min(100.0f, joy + 8.0f);
  if (y >= 270) {                                  // ауыз/иек: күлкі
    face.setMood(M_LAUGH, 2000, now);
    soundPip(); soundPip();
  } else if (x < 233) {                            // сол көз: көзін қысады
    face.wink(now);
    face.look(-1.0f, 0.2f);
    soundPlay(SND_MRR);
  } else {                                         // оң көз: таңғалады
    face.look(1.0f, 0.2f);
    face.setMood(M_SURPRISED, 1300, now);
    soundPlay(SND_MEOW);
  }
  if (now - lastBondTap > 4000) { lastBondTap = now; bondAdd(1, now); }
}
// Ұзақ басу: құшақтау
void onLongPress(uint32_t now) {
  if (torchOn) { torchStop(now); return; }
  if (ringing || gameOn || breatheOn || uiPage != UI_FACE) return;
  if (fullClockNow(now) && (clockBrowseUntil > now || homeMode == 1)) { lastAct = now; clockToggleHome(now); return; }   // сағатты ұстап тұр: басты бет ауысады
  lastAct = now;
  heartUntil = now + 2600;
  face.setMood(M_LOVE, 3000, now);
  joy = min(100.0f, joy + 25.0f);
  soundPlay(SND_PURR);
  if (now - lastBondTap > 1500) { lastBondTap = now; bondAdd(2, now); }
}
void onTap(uint32_t now) {
  lastAct = now;
  joy = min(100.0f, joy + 15.0f);
  face.setMood(M_HAPPY, 1800, now);
  soundPip();
  if (now - lastBondTap > 4000) { lastBondTap = now; bondAdd(1, now); }
}
void onShake(uint32_t now) {
  lastAct = now;
  soundPlay(SND_SHAKE);
  face.setMood(rand() % 3 ? M_DIZZY : M_SCARED, 2600, now);
}
// Платаны экранымен төмен қойғаннан кейін көтергенде: фокус уақытын есептейміз
void onPickUp(uint32_t now) {
  uint32_t mins = (focusing && !pomoOn) ? (now - focusStart) / 60000UL : 0;   // Pomodoro кезінде екі рет есептелмейді
  focusing = false;
  if (mins >= 1) {
    focusLast = mins;
    focusTotal += mins;
    prefs.putUInt("ftot", focusTotal);
    uint32_t today = todayNum();
    if (today) { dayAdd(dayLog, today, (uint16_t)(mins > 1440 ? 1440 : mins)); saveDayLog(); }
    bondAdd(mins > 60 ? 120 : mins * 2, now);
    joy = min(100.0f, joy + mins * 0.5f);
    focusUntil = now + 6000;
    face.setMood(M_HAPPY, 6000, now);
  } else {
    face.setMood(M_HAPPY, 1500, now);
  }
}
// Экранның қай жеріне басылғанына қарай әрекет
void onTouch(uint32_t now, int x, int y) {
  lastAct = now;
  if (voiceBusyUi()) { voiceTouch(now); return; }
  if (torchOn) { torchMode = (torchMode + 1) % 4; torchDirty = true; soundPlay(SND_TAP); return; }
  if (ringing) { stopRing(now); return; }
  if (breatheOn) { breatheOn = false; face.setMood(M_HAPPY, 1500, now); return; }
  if (statsUntil > now) { statsUntil = 0; return; }
  if (weatherUntil > now) { weatherUntil = 0; return; }
  if (briefUntil > now) { briefUntil = 0; return; }
  if (cardUntil > now) { if (cardListen) { assistTry(now); return; } cardUntil = 0; return; }   // Google экраны: бассаң қайта шақырады, свайп жабады
  if (qrUntil > now) { qrUntil = 0; return; }
  if (clockBrowseUntil > now) { clockBrowseUntil = 0; soundPlay(SND_TAP); return; }               // «Сағат» қолданбасынан шығу
  if ((homeMode == 1 || dockActive()) && peekUntil <= now && fullClockNow(now)) {                                    // басты бет сағат: бассаң Pip шығады
    peekUntil = now + 12000; soundPlay(SND_TAP); face.setMood(M_HAPPY, 1500, now); return;
  }
  if (clockStyle >= 3 && clockUntil > now && !ringing) { clockUntil = 0; return; }
  if (gameOn) { if (gend - now <= 19200UL) gameEnd(now); return; }       // кез келген жерді бассаң шығады
  if (y < 110) {                                   // жоғарғы бөлік: сол = сағат (қайта бассаңыз ауа райы), оң = визитка/есеп
    soundPlay(SND_TAP);
    if (x < 233) {
      if (clockUntil > now) { clockUntil = 0; weatherUntil = now + 6000; }
      else clockUntil = now + 4000;
    } else cycleCard(now);
    return;
  }
  faceReact(now, x, y);
}

// ---------- датчиктер ----------

// ---------- қозғалыс ым-ишаралары: бас шайқау (жоқ), ия-ия, айналу, еркін құлау ----------
void motionGestures(uint32_t now, float mag) {
  static float hx[25], hy[25]; static uint8_t hi = 0, hn = 0;
  static uint32_t spinS = 0, fallS = 0, lastG = 0;
  hx[hi] = acc.x; hy[hi] = acc.y; hi = (hi + 1) % 25; if (hn < 25) hn++;
  if (gameOn || faceDown || clockUntil > now || clockBrowseUntil > now || ((homeMode == 1 || dockActive()) && peekUntil <= now) || now - lastG < 3000 || face.getMood() != M_NORMAL) { spinS = 0; fallS = 0; return; }
  // еркін құлау / лақтыру: ауырлық күші жоғалады
  if (mag < 0.35f) { if (!fallS) fallS = now; else if (now - fallS > 150) { fallS = 0; lastG = now; lastAct = now; soundPlay(SND_SHAKE); face.setMood(M_SCARED, 2000, now); return; } } else fallS = 0;
  // айналу: гироскоп (экран осі айналасында)
  float gx, gy, gz;
  if (imuOk && qmi.getGyroscope(gx, gy, gz)) {
    if (fabsf(gz) > 240.0f) {
      if (!spinS) spinS = now;
      else if (now - spinS > 1500) { spinS = 0; lastG = now; lastAct = now; soundPlay(SND_SHAKE); face.setMood(M_DIZZY, 2600, now); return; }
      else if (now - spinS > 450) { face.setMood(M_LAUGH, 1800, now); soundPlay(SND_SWIPE); lastG = now - 1200; lastAct = now; }
    } else spinS = 0;
  }
  // бас шайқау / ия: бір ось бойынша 3+ рет бағыт ауысуы, айтарлықтай амплитуда
  if (hn < 25 || fabsf(mag - 1.0f) > 1.0f) return;
  float mnx = 9, mxx = -9, mny = 9, mxy = -9;
  for (int i = 0; i < 25; i++) { mnx = fminf(mnx, hx[i]); mxx = fmaxf(mxx, hx[i]); mny = fminf(mny, hy[i]); mxy = fmaxf(mxy, hy[i]); }
  float ax = mxx - mnx, ay = mxy - mny;
  auto cross = [&](float *h, float mid) { int c = 0; bool a = h[0] > mid; for (int i = 1; i < 25; i++) { bool b = h[(hi + i) % 25] > mid; if (b != a) { c++; a = b; } } return c; };
  float midx = (mxx + mnx) / 2, midy = (mxy + mny) / 2;
  int cxn = cross(hx, midx), cyn = cross(hy, midy);
  if (ax > 0.55f && ax > ay * 2 && cxn >= 4) { lastG = now; lastAct = now; soundPlay(SND_SET); face.setMood(M_SAD, 1800, now); face.look(-1.0f, 0); }          // оңға-солға = «жоқ»
  else if (ay > 0.55f && ay > ax * 2 && cyn >= 4) { lastG = now; lastAct = now; soundPlay(SND_UP); face.setMood(M_HAPPY, 1800, now); }                                // жоғары-төмен = «иә»
}

void readImu(uint32_t now) {
  if (!imuOk || now - lastImu < 20) return;       // ~50 Гц
  lastImu = now;
  if (!qmi.getDataReady()) return;
  if (!qmi.getAccelerometer(acc.x, acc.y, acc.z)) return;

  float mag = sqrtf(acc.x * acc.x + acc.y * acc.y + acc.z * acc.z);   // тыныш тұрғанда ~1.0 g
  if (!gameOn && fabsf(mag - 1.0f) < 1.0f) {                         // қатты шайқау (>1 g) қадам емес
    uint32_t dk = stepDayKey();
    if (dk && dk != stepsDay) { stepsDay = dk; stepsToday = 0; stepStreak = 0; stepsSave(); }   // жаңа күн
    stepsFeed(mag, now);
  }
  if (!gameOn && fabsf(mag - 1.0f) > 1.0f && now - lastShake > 3000) { lastShake = now; onShake(now); }
  else motionGestures(now, mag);
  if (!gameOn) {
    if (acc.z < -0.7f && !faceDown) {
      faceDown = true; faceDownAt = now; focusing = true; focusStart = now; lastAct = now;
      soundPlay(SND_SET);
      face.setMood(M_SLEEPY, 0, now);
    } else if (acc.z > -0.4f && faceDown) {
      faceDown = false; screenWake(now); onPickUp(now); soundPlay(SND_MRR);
    }
  }
  if (!bSeeded) { bx = acc.x; by = acc.y; bSeeded = true; }
  bx += (acc.x - bx) * 0.003f;                    // баяу базалық: еңкейту бірнеше секунд сақталады
  by += (acc.y - by) * 0.003f;
  float dx = acc.x - bx, dy = acc.y - by;
  bool still = fabsf(dx) < 0.08f && fabsf(dy) < 0.08f;
  if (!still) lastAct = now;                      // қозғалыс = белсенділік (экран сөнбейді)
  face.allowGlance(still && clockUntil < now);
  if (clockUntil > now) face.look(0, 0.8f);
  else if (!still) face.look(dx * TILT_GAIN * tiltXs, dy * TILT_GAIN * tiltYs);
  // еңкейту -> эмоция: төмен қараса мұңаяды, оңға-солға қараса қызығады, жоғары қараса таңғалады
  {
    static uint32_t dnS = 0, sdS = 0, upS = 0, lastTm = 0;
    float gx = dx * tiltXs, gy = dy * tiltYs;
    if (!gameOn && clockUntil < now && !faceDown && face.getMood() == M_NORMAL && now - lastTm > 5000) {
      if (gy > 0.30f) { if (!dnS) dnS = now; else if (now - dnS > 1200) { face.setMood(M_SAD, 2200, now); lastTm = now; dnS = 0; } } else dnS = 0;
      if (fabsf(gx) > 0.40f) { if (!sdS) sdS = now; else if (now - sdS > 900) { face.setMood(M_CURIOUS, 1800, now); lastTm = now; sdS = 0; } } else sdS = 0;
      if (gy < -0.35f) { if (!upS) upS = now; else if (now - upS > 700) { face.setMood(M_SURPRISED, 1400, now); lastTm = now; upS = 0; } } else upS = 0;
    }
  }

}

void readBattery(uint32_t now) {
  if (!pmuOk || now - lastBat < 10000) return;
  lastBat = now;
  if (power.isBatteryConnect()) batPct = power.getBatteryPercent();
  charging = power.isCharging();
  usbIn = power.isVbusIn();
  if (usbIn && !usbPrev && dockMode && timeSyncAt) { peekUntil = 0; screenWake(now); }   // зарядқа қойғанда экран оянып, сағат шығады
  usbPrev = usbIn;
}

// ---------- мінез-құлық ----------
void brain(uint32_t now) {
  float dt = (now - lastBrain) / 1000.0f;
  lastBrain = now;
  joy = max(0.0f, joy - JOY_DECAY_S * dt);
  if (faceDown && screenOn && now - faceDownAt > 3000) screenSleep();          // фокус: экран бетімен төмен болса сөнеді
  else if (!faceDown && screenOn && !aodOn && screenOffS && !gameOn && !dockActive() && qrUntil <= now && now - lastAct > screenOffS * 1000UL) {
    if (aodWanted()) aodEnter(); else screenSleep();
  }
  if (aodOn && !aodWanted()) screenSleep();            // зарядтан ажыратылды немесе режим өшірілді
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

  {                                                      // ойлану: Wi-Fi/жаңарту жұмыс істеп жатқанда; қызығу: телефон қосылғанда, хабарлама келгенде
    static bool autoThink = false, pc = false;
    static uint8_t pn = 0;
    bool busy = wifiState == 1 || otaBusy;
    if (face.getMood() == M_NORMAL && busy) { face.setMood(M_THINK, 0, now); autoThink = true; }
    if (autoThink && !busy) { autoThink = false; face.setMood(M_NORMAL, 0, now); }
#if ENABLE_LINK
    bool c = phoneLink.connected;
    if (c && !pc && face.getMood() == M_NORMAL) face.setMood(M_CURIOUS, 2200, now);
    pc = c;
#endif
    if (notifN > pn && face.getMood() == M_NORMAL) face.setMood(M_CURIOUS, 2500, now);
    pn = notifN;
  }
  uint8_t want = (face.getMood() == M_SLEEPY) ? BRIGHT_SLEEP : BRIGHT_NORMAL;
  soundSetNight(isNight());
  { bool nt = nightColorOn && isNight() && !styleSet; if (nt != nightTintNow) { nightTintNow = nt; applyTheme(themeIdx); } }
  if (dockActive() && now - lastAct > 30000) want = 40;      // дос режимі: 30 с белсенділіксіз - күңгірт (AMOLED күймеуі, түнде көз қарықпайды)
  if (isNight()) want = want / 2 < 8 ? 8 : want / 2;      // түнде жұмсақ
  if (screenOn && !aodOn && want != curBright) { curBright = want; gfx->setBrightness(curBright); }
}

// ---------- іске қосу ----------

// Толық экранды сағат беттері (3 механика, 4 деректер, 5 көз, 6 доға, 7 нүкте)
void drawFullClockOn(Arduino_Canvas *g, int W, int H, float sc, uint8_t style, uint32_t now, int ox, int oy) {
  if (style == 3) { drawMechOn(g, W / 2 + ox, H / 2 + oy + (sc > 1.3f ? 0 : 2), (int)lroundf(138 * sc), now); return; }
  static int lastSec = -1;
  static uint32_t secMs = 0;
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  if (t.tm_sec != lastSec) { lastSec = t.tm_sec; secMs = now; }
  float frac = (now - secMs) / 1000.0f; if (frac > 1.0f) frac = 1.0f;
  uint32_t today = todayNum();
  ClockData d = {t.tm_hour, t.tm_min, t.tm_sec, frac, batPct, charging, stepsToday, 6000, today ? (int)dayGet(dayLog, today, 0) : 0, 60};
  d.sc = sc;
  int cx = W / 2 + ox, cy = H / 2 + oy + (sc > 1.3f ? 0 : 2);
  if (style == 4) clockData(g, cx, cy, d, face.colAcc, UI_WHITE, UI_ORANGE);
  else if (style == 5) clockEyes(g, cx, cy, d, face.colAcc, UI_WHITE, UI_ORANGE);
  else if (style == 6) clockArcs(g, cx, cy, d, face.colAcc, UI_WHITE, UI_ORANGE);
  else clockDots(g, cx, cy, d, face.colAcc, UI_WHITE, UI_ORANGE);
}
void drawFullClock(uint32_t now) { drawFullClockOn(canvas, CANVAS_W, CANVAS_H, 1.0f, clockStyle, now, 0, 0); }

// ---------- толық экранды сағат (466x466) ----------
Arduino_Canvas *bigCanvas = nullptr;
bool bigFailed = false;
bool bigEnsure() {
  if (bigCanvas) return true;
  if (bigFailed) return false;
  Arduino_Canvas *c = new Arduino_Canvas(466, 466, gfx, 0, 0);
  if (!c->begin(GFX_SKIP_OUTPUT_BEGIN)) { delete c; bigFailed = true; Serial.println("big canvas: жад жеткіліксіз, сағат кішірек салынады"); return false; }
  bigCanvas = c;
  return true;
}
bool dockActive() { return dockMode && usbIn && timeSyncAt && !gameOn; }
uint8_t fullStyle() { return clockStyle >= 3 ? clockStyle : 4; }     // 0..2 - Pip бетіндегі кішкентай сандар; толық экранға 4 алынады
bool fullClockNow(uint32_t now) {
  if (qrUntil > now || breatheOn || statsUntil > now || briefUntil > now || weatherUntil > now || cardUntil > now || gameOn || torchOn) return false;
  if (clockBrowseUntil > now) return true;
  if (((homeMode == 1 && timeSyncAt) || dockActive()) && peekUntil <= now) return true;   // уақыт белгісіз болса қате сағат көрсетпейміз
  return clockStyle >= 3 && (clockUntil > now || ringing);
}
void clockSay(const char *t, uint32_t now) { u8cpy(clockMsg, t, sizeof(clockMsg)); clockMsgUntil = now + 2500; }
// Сағатты толық экранға салады (жад жетпесе - ескі кіші канвасқа). Қайтарады: true = bigCanvas-қа салынды (оны flush ету керек)
bool drawClockView(uint32_t now) {
  uint8_t st = fullStyle();
  if (!bigEnsure()) { canvas->fillScreen(0); drawFullClockOn(canvas, CANVAS_W, CANVAS_H, 1.0f, st, now, 0, 0); return false; }
  bigCanvas->fillScreen(0);
  int ox = 0, oy = 0;
  if (dockActive()) {                                                      // экран күймеуі үшін сағат әр минутта 1-3 пиксельге жылжиды
    time_t tn = time(nullptr); struct tm tt; localtime_r(&tn, &tt);
    ox = ((tt.tm_min * 5) % 7) - 3; oy = ((tt.tm_min * 3) % 7) - 3;
  }
  drawFullClockOn(bigCanvas, 466, 466, 1.6f, st, now, ox, oy);
  if (usbIn && clockMsgUntil <= now) {                                     // зарядтау күйі
    char cb[24];
    if (charging) snprintf(cb, sizeof(cb), "Зарядта %d%%", batPct < 0 ? 0 : batPct);
    else snprintf(cb, sizeof(cb), batPct >= 95 ? "Зарядталды" : "Қуат қосулы");
    kzDraw(bigCanvas, KZ_S, 233, 396, cb, charging ? CF_RGB(141, 255, 194) : dim565(face.colAcc, 0.7f), KZ_CENTER);
  }
  if (clockMsgUntil > now) kzDraw(bigCanvas, KZ_S, 233, 388, clockMsg, dim565(face.colAcc, 0.8f), KZ_CENTER);
  callRings(bigCanvas, 233, 233, 215, UI_ORANGE, now);
  if (toastUntil > now) kzDraw(bigCanvas, KZ_M, 233, 70, toastTxt, UI_ORANGE, KZ_CENTER);                    // еске салғыш/хабар сағатта да көрінеді
  if (notifN) {                                                                                           // хабарлама белгісі
    char nb[4]; snprintf(nb, sizeof(nb), "%d", (int)notifN);
    bigCanvas->fillCircle(233, 36, 15, UI_ORANGE);
    kzDraw(bigCanvas, KZ_S, 233, 25, nb, 0, KZ_CENTER);
  }
  if (clockBrowseUntil > now || clockMsgUntil > now) {                        // стиль нүктелері (3..7)
    for (int i = 0; i < 5; i++) bigCanvas->fillCircle(233 - 32 + i * 16, 424, (i + 3) == st ? 4 : 3, (i + 3) == st ? face.colAcc : dim565(face.colAcc, 0.3f));
  }
  return true;
}
// Сағат стилін таңдау: толық экран стилі (3..7) басты бетте тұрақты қалады, 0..2 - Pip бетіндегі кішкентай сандар
void clockSelect(uint8_t s, uint32_t now) {
  clockStyle = s % 8;
  prefs.putUChar("clk", clockStyle);
  homeMode = clockStyle >= 3 ? 1 : 0;
  prefs.putUChar("home", homeMode);
  peekUntil = 0;
  if (homeMode) { clockBrowseUntil = clockUntil = 0; clockSay(UI_CLK[clockStyle], now); }
  else { clockBrowseUntil = 0; clockUntil = now + 3500; }
}
void clockToggleHome(uint32_t now) {
  homeMode = homeMode ? 0 : 1;
  prefs.putUChar("home", homeMode);
  soundPlay(SND_SET);
  if (homeMode) { peekUntil = 0; clockSay("Басты бет: сағат", now); }
  else { clockBrowseUntil = clockUntil = 0; showToast("Басты бет: Pip", now); }
  emitState();
}

// ---------- аппараттық сағат (RTC): уақыт UTC күйінде сақталады ----------
static int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2; int era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t)era * 146097 + (int64_t)doe - 719468;
}
void rtcWriteNow() {
  if (!rtcOk) return;
  time_t n = time(nullptr);
  if (n < 1700000000L) return;
  struct tm u; gmtime_r(&n, &u);
  rtc.setDateTime(RTC_DateTime((uint16_t)(u.tm_year + 1900), (uint8_t)(u.tm_mon + 1), (uint8_t)u.tm_mday, (uint8_t)u.tm_hour, (uint8_t)u.tm_min, (uint8_t)u.tm_sec, (uint8_t)u.tm_wday));
}
void rtcRestore(uint32_t now) {
  rtcOk = rtc.begin(Wire, IIC_SDA, IIC_SCL);
  if (!rtcOk) { Serial.println("WARN: RTC not found"); return; }
  RTC_DateTime d = rtc.getDateTime();
  if (d.getYear() < 2025 || d.getYear() > 2099 || d.getMonth() < 1 || d.getMonth() > 12 || d.getDay() < 1 || d.getDay() > 31) return;   // әлі орнатылмаған
  int64_t ep = daysFromCivil(d.getYear(), d.getMonth(), d.getDay()) * 86400LL + d.getHour() * 3600 + d.getMinute() * 60 + d.getSecond();
  if (ep < 1700000000LL) return;
  struct timeval tv = {(time_t)ep, 0};
  settimeofday(&tv, NULL);
  timeSyncAt = now ? now : 1;                       // уақыт белгілі: сағат, оятқыш, қадам күні жұмыс істейді
  Serial.println("RTC: time restored");
}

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
    qmi.configGyroscope(SensorQMI8658::GYR_RANGE_512DPS, SensorQMI8658::GYR_ODR_112_1Hz, SensorQMI8658::LPF_MODE_0);
    qmi.enableGyroscope();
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

  if (!soundBegin()) Serial.println("WARN: sound init failed");
  initTime();

  uint32_t now = millis();
  lastAct = lastBrain = lastFrame = lastLog = lastGame = now;
  yawnAt = now + 14000;
  hintUntil = now + 9000;
  randomSeed(esp_random());
  face.begin(now);
  loadName();
  rtcRestore(millis());
  loadSettings();
  {                                          // қайта қосылу себебі және қатарынан қате болса қауіпсіз режим
    esp_reset_reason_t rr = esp_reset_reason();
    rstWhy = (rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT) ? 2 : (rr == ESP_RST_BROWNOUT ? 3 : (rr == ESP_RST_SW ? 1 : 0));
    uint8_t bc = prefs.getUChar("bc", 0) + 1;
    prefs.putUChar("bc", bc);
    safeMode = rstWhy >= 2 && bc >= 3;
    if (safeMode) showToast("Қауіпсіз режим", now);
  }
  // бірінші қосылу шебері өшірілді: әдепкі мәндер (ақ түс, дыбыс 25, экран 15 с) бірден дайын; баптау — Баптау бетінде
  if (!prefs.getBool("onb", false)) prefs.putBool("onb", true);
  if (nameW) nameUntil = now + 3500;       // қосылғанда аты-жөнді көрсету
  if (styleSet) applyStyle(); else applyTheme(themeSaved);
  face.accessory = stA;
  if (bleEnabled) applyBle(true);
  if (wifiEnabled || (timeAuto && prefs.getString("wss", "").length())) wifiNextAt = now + 4000;   // қосылғанда уақытты автоматты түзету
  soundPlay(SND_BOOT);
  esp_task_wdt_config_t wc = {.timeout_ms = 20000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&wc) != ESP_OK) esp_task_wdt_init(&wc);
  esp_task_wdt_add(NULL);                    // loop қатып қалса, 20 секундтан кейін өзі қайта қосылады
}

// Фонарь: толық экран жарығы. 0 ақ, 1 жылы, 2 қызыл (түнде көзді алмайды), 3 SOS
void torchPaint(uint32_t now) {
  static const char SOS[] = "10101000111011101110111000101010000000";   // бір бірлік 200 мс
  static int lastKey = -1;
  bool on = true;
  if (torchMode == 3) on = SOS[((now - torchStartAt) / 200) % (sizeof(SOS) - 1)] == '1';
  int key = torchMode * 2 + (on ? 1 : 0);
  if (!torchDirty && key == lastKey) return;
  torchDirty = false;
  lastKey = key;
  uint16_t col = 0;
  if (on) col = torchMode == 1 ? gfx->color565(255, 184, 100) : (torchMode == 2 ? gfx->color565(255, 24, 12) : gfx->color565(255, 255, 255));
  gfx->fillScreen(col);
}

// Күн сайын таңертең бір рет: бет көрінгенде есепті шығарады
void briefCheck(uint32_t now) {
  if (safeMode || briefUntil > now || !screenOn || aodOn || gameOn || ringing || uiPage != UI_FACE) return;
  if (qrUntil > now || statsUntil > now || weatherUntil > now || cardUntil > now || breatheOn) return;
  uint32_t today = todayNum();
  if (!today || today == briefDay) return;
  time_t n = time(nullptr);
  struct tm t;
  localtime_r(&n, &t);
  if (t.tm_hour < 5 || t.tm_hour >= 12) return;
  briefDay = today;
  prefs.putUInt("brief", today);
  briefUntil = now + 9000;
  soundPlay(SND_UP);
}
// ---------- BOOT батырмасы: қысқа = сағат (қайта бассаң жабылады), ұзақ = экранды өшіру ----------
void powerOff() {
  screenSleep();
  delay(120);
  power.shutdown();                                    // батареямен жұмыс істесе, толық өшеді (PWR батырмасымен қосылады)
  delay(500);
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);         // USB қосулы болса: терең ұйқы, BOOT батырмасымен оянады
  esp_deep_sleep_start();
}
// Батырмалар. BOOT (GPIO0): 1 басу = сағат, 2 басу = Pip-ті сипау, ұстау = экранды өшіру/қосу.
// PWR (AXP2101): 1 басу = қосымшалар, 2 басу = фонарь, ұзақ ұстау (~6 с) = аппараттық өшіру (өзгертілмеген).
void clickFeed(uint8_t &cn, uint32_t &cat, uint32_t now) { cn++; cat = now; }
uint8_t clickTake(uint8_t &cn, uint32_t cat, uint32_t now) {       // 300 мс ішінде келесі басу болмаса, басу санын қайтарады
  if (cn && now - cat >= 300) { uint8_t k = cn; cn = 0; return k; }
  return 0;
}
bool faceIdle(uint32_t now) { (void)now; return screenOn && !aodOn && uiPage == UI_FACE && !torchOn && !gameOn && !ringing; }
void petPip(uint32_t now) {
  screenWake(now);
  lastAct = now;
  clockUntil = clockBrowseUntil = 0;
  peekUntil = now + 12000;                                  // сағат басты бетте Pip шығады
  heartUntil = now + 2600;
  face.setMood(M_LOVE, 3000, now);
  joy = min(100.0f, joy + 25.0f);
  soundPlay(SND_PURR);
  if (now - lastBondTap > 1500) { lastBondTap = now; bondAdd(2, now); }
}
void bootSingle(uint32_t now) {
  lastAct = now;
  if (torchOn) { torchStop(now); return; }
  if (!screenOn || aodOn) { screenWake(now); clockUntil = now + 5000; soundPlay(SND_TAP); return; }
  if (uiPage != UI_FACE) { uiClose(now); return; }
  if (homeMode == 1 || dockActive()) { peekUntil = peekUntil > now ? 0 : now + 12000; clockBrowseUntil = 0; }   // басты бет сағат: Pip ↔ сағат
  else if (clockUntil > now) clockUntil = 0; else clockUntil = now + 5000;                     // бет сағатты көрсетеді / жасырады
  soundPlay(SND_TAP);
}
void pwrSingle(uint32_t now) {
  lastAct = now;
  if (torchOn) { torchStop(now); return; }
  if (ringing) { stopRing(now); return; }
  if (gameOn) { if (gend - now <= 19200UL) gameEnd(now); return; }
  if (!screenOn || aodOn) screenWake(now);
  if (uiPage == UI_LAUNCH) uiClose(now); else uiOpen(UI_LAUNCH, now);
}
void pwrDouble(uint32_t now) {
  lastAct = now;
  if (torchOn) { torchStop(now); return; }
  if (ringing) { stopRing(now); return; }
  screenWake(now);
  if (gameOn) return;
  uiCloseOverlays();
  if (uiPage != UI_FACE) uiClose(now);
  torchStart(now);
}
void buttonTick(uint32_t now) {
  static bool init = false, down = false, longDone = false;
  static uint32_t t0 = 0, pwrPoll = 0;
  static uint8_t bcn = 0, pcn = 0;
  static uint32_t bcAt = 0, pcAt = 0;
  if (!init) {
    pinMode(0, INPUT_PULLUP);
    if (pmuOk) { power.clearIrqStatus(); power.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ); }
    init = true;
  }
  // BOOT
  bool p = digitalRead(0) == LOW;
  if (p && !down) { down = true; longDone = false; t0 = now; }
  else if (p && down && !longDone && now - t0 >= 1500) {          // ұзақ: экранды өшіру
    longDone = true;
    bcn = 0;
    if (screenOn || aodOn) { clockUntil = 0; screenSleep(); } else screenWake(now);
  } else if (!p && down) {
    down = false;
    if (!longDone && now - t0 >= 40) {                            // дірілді сүзу
      lastAct = now;
      if (faceIdle(now)) clickFeed(bcn, bcAt, now); else { bcn = 0; bootSingle(now); }
    }
  }
  uint8_t k = clickTake(bcn, bcAt, now);
  if (k && voiceBusyUi()) { voiceTouch(now); k = 0; }
  if (k == 1) bootSingle(now); else if (k == 2) petPip(now); else if (k >= 3) assistGo(now);       // 3 рет басу: Google (телефон) немесе Pip-пен сөйлесу
  // PWR (AXP2101 қысқа басу үзілісі)
  if (pmuOk && now - pwrPoll >= 40) {
    pwrPoll = now;
    power.getIrqStatus();
    bool sp = power.isPekeyShortPressIrq();
    power.clearIrqStatus();
    if (sp) { lastAct = now; if (faceIdle(now)) clickFeed(pcn, pcAt, now); else { pcn = 0; pwrSingle(now); } }
  }
  k = clickTake(pcn, pcAt, now);
  if (k && voiceBusyUi()) { voiceTouch(now); k = 0; }
  if (k == 1) pwrSingle(now); else if (k >= 2) pwrDouble(now);
}

void loop() {
  uint32_t now = millis();
  esp_task_wdt_reset();
  static bool bcCleared = false;
  if (!bcCleared && now > 30000) { bcCleared = true; prefs.putUChar("bc", 0); }    // 30 с тұрақты жұмыс істеді
  {                                          // экран сөнгенде процессор баяу: аккумулятор үнемделеді
    static int cpuMhz = 240;
    int wantMhz = (screenOn || aodOn || otaBusy || wifiState == 1 || wsOn || ringing || phoneLink.active() || vcState) ? 240 : (bleEnabled ? 160 : 80);   // BLE жарнамасы үшін 160 МГц
    if (wantMhz != cpuMhz) { setCpuFrequencyMhz(wantMhz); cpuMhz = wantMhz; }
  }

  if (torchOn) {                                 // фонарь: экран жарық, басу = түс ауыстыру, ұзақ басу/сырғыту = шығу
    gestUpdate(now);
    buttonTick(now);
    readSerial(now);
    linkTick(now);
    readBattery(now);
    lastAct = now;
    if (now - torchStartAt > 600000UL) torchStop(now);
    if (torchOn) torchPaint(now);
    delay(8);
    return;
  }

  gestUpdate(now);                               // басу, свайп, ұзақ басу (Nav.ino)
  buttonTick(now);
  voiceTick(now);
  { static bool hidWas = false; bool hr = phoneLink.hidReady();                 // телефон пернетақта ретінде қосылғанда/ажыраған кезде хабарлаймыз
    if (hr != hidWas) { hidWas = hr; if (hr) showToast("Google дайын", now); emitState(); } }
  uiTimeout(now);
  readImu(now);
  readBattery(now);
  readSerial(now);
  linkTick(now);
  lifeTick(now);
  brain(now);
  briefCheck(now);
  otaTick(now);
  wsTick(now);
  if (wsOn && uiPage != UI_WIFISETUP && wsState != 2) wsStop();      // бетті тастаса, баптау нүктесі жабылады
#if ENABLE_LINK
  {                                                                  // Bluetooth жарнамасы өшіп қалмасын
    static uint32_t advChk = 0;
    if (bleEnabled && phoneLink.advNeeded() && !wsOn && !otaBusy && now - advChk > 20000) { advChk = now; BLEDevice::startAdvertising(); }
  }
#endif
  if (!screenOn) { delay(20); return; }         // экран сөніп тұр: сызбаймыз, қуат үнемдейміз
  if (aodOn) { aodTick(); delay(40); return; }  // түнгі сағат: минутына бір рет қана сызамыз
  if (!gameOn) drawRing(false);

  if (now - lastFrame >= frameMs) {
    {                                            // кадр қарқынын өлшеу: ұстай алмаса, баяулатып тұрақтандырамыз (қалтырауға қарағанда ұнтақ)
      static uint32_t prevF = 0, sum = 0; static uint8_t cnt = 0;
      if (prevF && now - prevF < 200) { sum += now - prevF; if (++cnt == 45) { uint32_t avg = sum / 45; if (avg > frameMs + 9 && frameMs < 50) frameMs += 6; sum = 0; cnt = 0; } }
      prevF = now;
    }
    lastFrame = now;
    bool bigDraw = false, bigSkip = false;
    if (!gameOn && uiKey() != uiKeyPrev) uiTransition(now);
    if (gameOn) {
      gameStep(now);
      gameDraw(now);
    } else if (uiPage != UI_FACE) {
      uiDraw(now);
    } else if (voiceBusyUi() && vcState != 3) {
      drawVoice(now);
      lastAct = now;
    } else if (cardUntil > now) {
      canvas->fillScreen(0);
      drawPushCard(now);
      lastAct = now;
    } else if (fullClockNow(now)) {
      static uint32_t bigLastAt = 0;
      if (fullStyle() != 3 && bigShown && now - bigLastAt < 100 && clockMsgUntil <= now) bigSkip = true;   // секундты ғана жаңартатын беттер: ~10 к/с (батарея)
      else { bigLastAt = now; bigDraw = drawClockView(now); }
      if (clockBrowseUntil > now || clockUntil > now || ringing) lastAct = now;   // басты бет сағаты экранды ұстап тұрмайды: ұйқы/AOD әдеттегідей
    } else if (qrUntil > now) {
      canvas->fillScreen(0);
      drawQr();
      lastAct = now;                             // QR көрсетіліп тұрғанда экран сөнбейді
    } else if (breatheOn) {
      canvas->fillScreen(0);
      drawBreathe(now);
      lastAct = now;
    } else if (statsUntil > now) {
      canvas->fillScreen(0);
      drawStats(now);
      lastAct = now;
    } else if (briefUntil > now) {
      canvas->fillScreen(0);
      drawBrief(now);
      lastAct = now;
    } else if (weatherUntil > now) {
      canvas->fillScreen(0);
      drawWeather(now);
      lastAct = now;
    } else {
      face.update(now);
      canvas->fillScreen(0);
      face.draw(canvas, CANVAS_X, CANVAS_Y);
      if (ringing) clockUntil = now + 800;                 // дабыл кезінде сағат көрсетіледі
      if (clockUntil > now) drawClock();
      else if (focusUntil > now) drawFocus();
      else if (nameUntil > now) drawName();
      if (wxFxActive(now)) drawFx();
      if (clockUntil <= now) drawGlyphs(now);
      drawHud(now);
      drawHints(now);
      if (heartUntil > now) {                              // құшақ: соғып тұрған жүрек
        int hs = 38 + (int)(5 * sinf((float)(now % 700) / 700.0f * 6.2832f));
        glyphHeart(canvas, CANVAS_W / 2 - hs / 2, 12, hs, face.colAcc);
      }
      if (ringing) drawAlert(now);
    }
    if (!bigDraw && !bigSkip && uiTapAt && now - uiTapAt < 320) {                  // басқанда жарқ ететін жұмсақ толқын
      float t = (now - uiTapAt) / 320.0f;
      uint16_t rc = dim565(UI_WHITE, 0.55f * (1.0f - t));
      int rr = 8 + (int)(t * 34);
      canvas->drawCircle(uiTapX, uiTapY, rr, rc);
      canvas->drawCircle(uiTapX, uiTapY, rr + 1, dim565(rc, 0.5f));
    }
    if (bigSkip) {
    } else if (bigDraw) {
      bigCanvas->flush();
      bigShown = true;
    } else {
      if (bigShown) { gfx->fillScreen(RGB565_BLACK); bigShown = false; }      // толық экран сағаттан шықты: жиектерді тазалау
      canvas->flush();
    }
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
