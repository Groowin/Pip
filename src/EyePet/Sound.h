// Sound.h - динамик (ES8311 + I2S + NS4150 күшейткіші). Дыбыс синтезделеді, файл керек емес.
// Бөлек FreeRTOS тапсырмасы ойнайды, сондықтан экран мен сенсор тоқтамайды.
// Дыбыс тембрі: қоңырау тәрізді (негізгі тон + жұмсақ гармоника), жұмсақ басталу және баяу өшу.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "ESP_I2S.h"
#include "es8311.h"

#define SND_SR 16000
#define SND_PIN_MCK 16
#define SND_PIN_BCK 9
#define SND_PIN_WS 45
#define SND_PIN_DO 8
#define SND_PIN_DI 10
#define SND_PIN_PA 46

enum { SND_BOOT, SND_PIP, SND_TAP, SND_UP, SND_ALARM, SND_TIMER, SND_WORK, SND_BREAK, SND_NOTIF, SND_FANFARE, SND_HUG, SND_LIFT, SND_SET, SND_SHAKE, SND_SWIPE, SND_PURR, SND_MEOW, SND_MRR, SND_N };

struct SNote { float f0, f1; uint16_t ms; uint8_t amp; };   // f0 = 0: үзіліс
struct SSeq { const SNote *n; uint8_t cnt; bool loop; };

// Жиіліктер (Гц). Пентатоника: қай-қайсысы бірге естілсе де үйлесімді.
#define N_G4 392.00f
#define N_C5 523.25f
#define N_D5 587.33f
#define N_E5 659.25f
#define N_G5 783.99f
#define N_A5 880.00f
#define N_C6 1046.50f
#define N_D6 1174.66f
#define N_E6 1318.51f
#define N_G6 1567.98f
#define N_A6 1760.00f
static const float SND_PENTA[10] = {N_C5, N_D5, N_E5, N_G5, N_A5, N_C6, N_D6, N_E6, N_G6, N_A6};

static const SNote SQ_BOOT[] = {{N_C5, N_C5, 110, 150}, {N_E5, N_E5, 110, 150}, {N_G5, N_G5, 110, 160}, {N_C6, N_C6, 520, 190}};
static const SNote SQ_PIP[] = {{N_E6, N_A6, 90, 150}};
static const SNote SQ_TAP[] = {{N_C6, N_C6, 28, 120}};                 // нүкте: қысқа, анық шерту
static const SNote SQ_UP[] = {{N_G5, N_G5, 90, 170}, {N_C6, N_C6, 90, 180}, {N_E6, N_E6, 90, 190}, {N_G6, N_G6, 480, 210}};
static const SNote SQ_ALARM[] = {{N_A5, N_A5, 140, 230}, {0, 0, 90, 0}, {N_A5, N_A5, 140, 230}, {0, 0, 90, 0},
                                 {N_A5, N_A5, 140, 230}, {0, 0, 90, 0}, {N_E6, N_E6, 420, 250}, {0, 0, 1000, 0}};
static const SNote SQ_TIMER[] = {{N_C6, N_C6, 170, 220}, {N_G5, N_G5, 170, 200}, {N_C6, N_C6, 170, 220}, {N_G5, N_G5, 330, 200}, {0, 0, 1100, 0}};
static const SNote SQ_WORK[] = {{N_E5, N_E5, 120, 170}, {N_A5, N_A5, 120, 180}, {N_C6, N_C6, 420, 200}};
static const SNote SQ_BREAK[] = {{N_C6, N_C6, 120, 170}, {N_A5, N_A5, 120, 170}, {N_E5, N_E5, 420, 160}};
static const SNote SQ_NOTIF[] = {{N_E6, N_E6, 26, 150}, {0, 0, 55, 0}, {N_E6, N_E6, 26, 150}, {0, 0, 55, 0}, {N_A6, N_A6, 60, 170}};   // нүкте-нүкте-сызық
static const SNote SQ_SWIPE[] = {{N_G5, N_G5, 16, 90}, {0, 0, 30, 0}, {N_C6, N_C6, 16, 80}};
static const SNote SQ_HUG[] = {{N_E5, N_E5, 150, 110}, {N_G5, N_G5, 150, 120}, {N_A5, N_A5, 560, 130}};
// Қозғалысқа сай дыбыстар: көтергенде жоғары қарай, қойғанда төмен қарай, шайқағанда сылдыр
static const SNote SQ_LIFT[] = {{N_C5, N_G5, 70, 100}, {N_G5, N_C6, 110, 130}};
static const SNote SQ_SET[] = {{N_G5, N_C5, 150, 90}};
static const SNote SQ_SHAKE[] = {{N_E6, N_E6, 38, 110}, {N_A6, N_A6, 38, 110}, {N_G6, N_G6, 38, 110}, {N_E6, N_A6, 38, 110}, {N_A6, N_C6, 240, 130}};
static const SNote SQ_FANFARE[] = {{N_C5, N_C5, 100, 170}, {N_E5, N_E5, 100, 170}, {N_G5, N_G5, 100, 180}, {N_C6, N_C6, 100, 190},
                                   {N_G5, N_G5, 80, 170}, {N_C6, N_C6, 80, 190}, {N_E6, N_E6, 560, 220}};

#define SEQ(a, l) {a, (uint8_t)(sizeof(a) / sizeof(a[0])), l}
static const SNote SQ_NONE[] = {{0, 0, 1, 0}};
static const SSeq SND_SEQ[SND_N] = {
  SEQ(SQ_BOOT, false), SEQ(SQ_PIP, false), SEQ(SQ_TAP, false), SEQ(SQ_UP, false), SEQ(SQ_ALARM, true),
  SEQ(SQ_TIMER, true), SEQ(SQ_WORK, false), SEQ(SQ_BREAK, false), SEQ(SQ_NOTIF, false), SEQ(SQ_FANFARE, false), SEQ(SQ_HUG, false), SEQ(SQ_LIFT, false), SEQ(SQ_SET, false), SEQ(SQ_SHAKE, false), SEQ(SQ_SWIPE, false), SEQ(SQ_NONE, false), SEQ(SQ_NONE, false), SEQ(SQ_NONE, false),
};

// Анық «нүкте» дыбыстары: өте жылдам басталу және өшу, тақ гармониктер (шертуге ұқсас)
static const bool SND_CRISP[SND_N] = {false, false, true, false, false, false, false, false, true, false, false, false, false, false, true, false, false, false};

struct SndItem { int8_t id; float f0, f1; uint16_t ms; uint8_t amp; };   // id < 0: бір нота

static I2SClass sndI2s;
static QueueHandle_t sndQ = nullptr;
static volatile bool sndAbort = false, sndNight = false, sndQuiet = false;   // sndQuiet: Мазаламау, тек дабыл мен таймер
static volatile uint8_t sndVol = 25;     // 0..100
static bool sndReady = false;
static const int16_t *sndPcm = nullptr;            // дауыс жауабы (16 кГц моно PCM), PSRAM-да
static volatile uint32_t sndPcmN = 0;
static volatile bool sndPcmBusy = false;

static esp_err_t sndCodecInit() {
  es8311_handle_t h = es8311_create(0, ES8311_ADDRRES_0);
  if (!h) return ESP_FAIL;
  const es8311_clock_config_t clk = {
    .mclk_inverted = false, .sclk_inverted = false, .mclk_from_mclk_pin = true,
    .mclk_frequency = SND_SR * 256, .sample_frequency = SND_SR};
  if (es8311_init(h, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return ESP_FAIL;
  es8311_sample_frequency_config(h, clk.mclk_frequency, clk.sample_frequency);
  es8311_microphone_config(h, false);
  es8311_voice_volume_set(h, 85, NULL);
  return ESP_OK;
}

// Бір нотаны синтездеп, I2S-ке жазады. false қайтарса: тоқтатылды.
static bool sndPlayNote(float f0, float f1, int ms, int amp, bool crisp = false) {
  int n = SND_SR * ms / 1000;
  float v = sndVol / 100.0f;
  float gain = 0.85f * v * sqrtf(v) * (amp / 255.0f) * (sndNight ? 0.75f : 1.0f);
  const int CH = 128;
  int16_t buf[CH * 2];
  float ph = 0;
  int i = 0;
  while (i < n) {
    if (sndAbort) return false;
    int m = n - i < CH ? n - i : CH;
    for (int k = 0; k < m; k++, i++) {
      float t = (float)i / (float)n;
      float s = 0;
      if (f0 > 0) {
        float f = f0 + (f1 - f0) * t;
        ph += 6.2831853f * f / SND_SR;
        if (ph > 6.2831853f) ph -= 6.2831853f;
        int an = crisp ? 12 : 96;
        float att = i < an ? (float)i / an : 1.0f;             // жұмсақ басталу (нүктеде 0,75 мс)
        int tail = n - i;
        float rel = tail < 160 ? tail / 160.0f : 1.0f;         // 10 мс соңы: шертпесіз
        float env = att * rel * expf((crisp ? -7.0f : -2.6f) * t);   // қоңырау тәрізді өшу
        s = crisp ? env * (0.62f * sinf(ph) + 0.26f * sinf(3 * ph) + 0.12f * sinf(5 * ph))
                  : env * (0.78f * sinf(ph) + 0.18f * sinf(2 * ph) + 0.04f * sinf(3 * ph));
      }
      int16_t o = (int16_t)(s * gain * 32000.0f);
      buf[k * 2] = o;
      buf[k * 2 + 1] = o;
    }
    sndI2s.write((uint8_t *)buf, (size_t)m * 4);
  }
  return true;
}


// ---- Мысық дыбыстары: синтез (сэмпл жоқ) ----
// Мырлау: ~25 Гц амплитудалық модуляция, кішкентай динамик естуі үшін 110 Гц тірек және гармоникалар
static bool sndPlayPurr(int ms) {
  int n = SND_SR * ms / 1000;
  float v = sndVol / 100.0f;
  float gain = 0.8f * v * sqrtf(v) * (sndNight ? 0.75f : 1.0f);
  const int CH = 128;
  int16_t buf[CH * 2];
  float ph = 0, mph = 0;
  uint32_t rng = 12345;
  int i = 0;
  while (i < n) {
    if (sndAbort) return false;
    int m = n - i < CH ? n - i : CH;
    for (int k = 0; k < m; k++, i++) {
      float t = (float)i / n;
      float f = 108.0f + 14.0f * sinf(6.2831853f * 0.9f * t * ms / 1000.0f);      // жайлап тербелген тон
      ph += 6.2831853f * f / SND_SR; if (ph > 6.2831853f) ph -= 6.2831853f;
      mph += 6.2831853f * (24.0f + 3.0f * t) / SND_SR; if (mph > 6.2831853f) mph -= 6.2831853f;
      float am = 0.5f + 0.5f * sinf(mph);                                          // "р-р-р" соғысы
      am = am * am;
      rng = rng * 1664525u + 1013904223u;
      float noise = ((int32_t)(rng >> 16) - 32768) / 32768.0f;
      float tone = 0.45f * sinf(ph) + 0.30f * sinf(2 * ph) + 0.22f * sinf(3 * ph) + 0.16f * sinf(5 * ph) + 0.10f * sinf(7 * ph);
      float att = t < 0.18f ? t / 0.18f : (t > 0.75f ? (1.0f - t) / 0.25f : 1.0f);   // жайлап күшею/өшу
      float s = att * am * (tone + 0.22f * noise);
      int16_t o = (int16_t)(s * gain * 22000.0f);
      buf[k * 2] = o; buf[k * 2 + 1] = o;
    }
    sndI2s.write((uint8_t *)buf, (size_t)m * 4);
  }
  return true;
}
// Мияу: тон жоғары-төмен сырғиды, формант (ауыз резонансы) "ми-а-у" бойынша қозғалады
static bool sndPlayMeow() {
  const int ms = 620;
  int n = SND_SR * ms / 1000;
  float v = sndVol / 100.0f;
  float gain = 0.8f * v * sqrtf(v) * (sndNight ? 0.75f : 1.0f);
  const int CH = 128;
  int16_t buf[CH * 2];
  float ph = 0;
  int i = 0;
  while (i < n) {
    if (sndAbort) return false;
    int m = n - i < CH ? n - i : CH;
    for (int k = 0; k < m; k++, i++) {
      float t = (float)i / n;
      float f0 = 430.0f + 330.0f * sinf(3.1415927f * powf(t, 0.7f)) - 120.0f * t;       // көтеріліп, төмен түседі
      float fm = 750.0f + 1250.0f * sinf(3.1415927f * t) * (t < 0.55f ? 1.0f : 0.55f);   // формант: и -> а -> у
      ph += 6.2831853f * f0 / SND_SR; if (ph > 6.2831853f) ph -= 6.2831853f;
      float s = 0;
      int hmax = (int)(5200.0f / f0);
      for (int h = 1; h <= hmax && h <= 14; h++) {
        float fh = f0 * h, d = (fh - fm) / 520.0f;
        s += expf(-d * d) / h * sinf(h * ph) + 0.05f / h * sinf(h * ph);
      }
      float att = t < 0.08f ? t / 0.08f : (t > 0.7f ? (1.0f - t) / 0.3f : 1.0f);
      int16_t o = (int16_t)(s * att * gain * 24000.0f);
      buf[k * 2] = o; buf[k * 2 + 1] = o;
    }
    sndI2s.write((uint8_t *)buf, (size_t)m * 4);
  }
  return true;
}
// Мрр: қысқа, жоғарылай шыққан мысық "трелі"
static bool sndPlayMrr() {
  const int ms = 380;
  int n = SND_SR * ms / 1000;
  float v = sndVol / 100.0f;
  float gain = 0.8f * v * sqrtf(v) * (sndNight ? 0.75f : 1.0f);
  const int CH = 128;
  int16_t buf[CH * 2];
  float ph = 0, mph = 0;
  int i = 0;
  while (i < n) {
    if (sndAbort) return false;
    int m = n - i < CH ? n - i : CH;
    for (int k = 0; k < m; k++, i++) {
      float t = (float)i / n;
      float f = 300.0f + 170.0f * sinf(1.5707963f * t);
      ph += 6.2831853f * f / SND_SR; if (ph > 6.2831853f) ph -= 6.2831853f;
      mph += 6.2831853f * 30.0f / SND_SR; if (mph > 6.2831853f) mph -= 6.2831853f;
      float am = 0.45f + 0.55f * sinf(mph); am = am < 0 ? 0 : am;
      float tone = 0.55f * sinf(ph) + 0.30f * sinf(2 * ph) + 0.18f * sinf(3 * ph) + 0.08f * sinf(4 * ph);
      float att = t < 0.12f ? t / 0.12f : (t > 0.6f ? (1.0f - t) / 0.4f : 1.0f);
      int16_t o = (int16_t)(tone * am * att * gain * 20000.0f);
      buf[k * 2] = o; buf[k * 2 + 1] = o;
    }
    sndI2s.write((uint8_t *)buf, (size_t)m * 4);
  }
  return true;
}

// Дайын PCM (дауыс жауабы) ойнату: моно 16 кГц -> стерео
static void sndPlayPcm() {
  const int16_t *p = sndPcm;
  uint32_t n = sndPcmN;
  float v = sndVol / 100.0f;
  float gain = 1.2f * v * sqrtf(v) * (sndNight ? 0.75f : 1.0f);
  const int CH = 128;
  int16_t buf[CH * 2];
  uint32_t i = 0;
  while (i < n) {
    if (sndAbort) break;
    int m = (n - i < (uint32_t)CH) ? (int)(n - i) : CH;
    for (int k = 0; k < m; k++, i++) {
      int o = (int)(p[i] * gain);
      if (o > 32767) o = 32767; else if (o < -32768) o = -32768;
      buf[k * 2] = (int16_t)o;
      buf[k * 2 + 1] = (int16_t)o;
    }
    sndI2s.write((uint8_t *)buf, (size_t)m * 4);
  }
  sndPcmBusy = false;
}
static void sndTask(void *) {
  SndItem it;
  for (;;) {
    if (xQueueReceive(sndQ, &it, portMAX_DELAY) != pdTRUE) continue;
    sndAbort = false;
    if (sndVol == 0) { if (it.id == 100) sndPcmBusy = false; continue; }
    digitalWrite(SND_PIN_PA, HIGH);
    delay(15);
    if (it.id == 100) {
      sndPlayPcm();
    } else if (it.id < 0) {
      sndPlayNote(it.f0, it.f1, it.ms, it.amp);
    } else if (it.id == SND_PURR) {
      sndPlayPurr(2400);
    } else if (it.id == SND_MRR) {
      sndPlayMrr();
    } else if (it.id == SND_MEOW) {
      sndPlayMeow();
    } else if (it.id < SND_N) {
      const SSeq &sq = SND_SEQ[it.id];
      bool go = true;
      while (go) {
        for (int k = 0; k < sq.cnt && go; k++) go = sndPlayNote(sq.n[k].f0, sq.n[k].f1, sq.n[k].ms, sq.n[k].amp, SND_CRISP[it.id]);
        if (!sq.loop) break;
      }
    }
    int16_t z[256] = {0};
    for (int k = 0; k < 4; k++) sndI2s.write((uint8_t *)z, sizeof(z));   // тыныштық: шуылсыз аяқтау
    if (uxQueueMessagesWaiting(sndQ) == 0) digitalWrite(SND_PIN_PA, LOW);
  }
}

static inline bool soundBegin() {
  pinMode(SND_PIN_PA, OUTPUT);
  digitalWrite(SND_PIN_PA, LOW);
  sndI2s.setPins(SND_PIN_BCK, SND_PIN_WS, SND_PIN_DO, SND_PIN_DI, SND_PIN_MCK);
  if (!sndI2s.begin(I2S_MODE_STD, SND_SR, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) return false;
  if (sndCodecInit() != ESP_OK) return false;
  sndQ = xQueueCreate(6, sizeof(SndItem));
  if (!sndQ) return false;
  if (xTaskCreate(sndTask, "snd", 4096, NULL, 2, NULL) != pdPASS) return false;
  sndReady = true;
  return true;
}
static inline void soundPlay(int id) {
  if (!sndReady || id < 0 || id >= SND_N) return;
  if (sndQuiet && id != SND_ALARM && id != SND_TIMER) return;
  SndItem it = {(int8_t)id, 0, 0, 0, 0};
  xQueueSend(sndQ, &it, 0);
}
static inline void soundNote(float f0, float f1, int ms, int amp) {
  if (!sndReady || sndQuiet) return;
  SndItem it = {-1, f0, f1, (uint16_t)ms, (uint8_t)amp};
  xQueueSend(sndQ, &it, 0);
}
static inline bool soundPcm(const int16_t *p, uint32_t n) {
  if (!sndReady || sndQuiet || !p || !n) return false;
  sndPcm = p; sndPcmN = n; sndPcmBusy = true;
  SndItem it = {100, 0, 0, 0, 0};
  if (xQueueSend(sndQ, &it, 0) != pdTRUE) { sndPcmBusy = false; return false; }
  return true;
}
static inline void soundStop() {
  if (!sndReady) return;
  sndAbort = true;
  xQueueReset(sndQ);
}
// Кездейсоқ пентатоникалық "чирик": Pip-ті басқанда
static inline void soundPip() {
  float f = SND_PENTA[random(0, 10)];
  soundNote(f, f * 1.26f, 90, 150);
}
// Ойында әр ұпайға жоғарылайтын тон
static inline void soundScore(int score) {
  float f = SND_PENTA[score < 0 ? 0 : (score > 9 ? 9 : score)];
  soundNote(f, f, 110, 170);
}
static inline void soundSetVolume(int v) { sndVol = (uint8_t)(v < 0 ? 0 : (v > 100 ? 100 : v)); }
static inline void soundSetNight(bool n) { sndNight = n; sndQuiet = n; }
