// Pip3D.h - 3D Pip (Blender-де жасалған, сүйекті анимациясы бар модель), a3d бағдарламалық рендері.
// Модель: tools/model/make_pip.py -> .glb -> a3d_export.py -> pip_a3d.h. Рендер тікелей экранға (canvas-сыз).
// Басқару: сүйреу = айналдыру, бір басу = келесі анимация, ұзақ басу = шығу.
#pragma once
#include <a3d.h>
#include <esp_heap_caps.h>
#include "pip_a3d.h"

#define P3D_TILE_ROWS 40          // жұп болуы міндетті (CO5300 жұп терезе сұрайды)
#define P3D_LONG_MS 700
#define P3D_SLOP 12
#define P3D_IDLE_EXIT_MS 90000

static a3d::Viewer p3dViewer;
static a3d::Display p3dDisplay;
static a3d::FreeRtosExecutor p3dExec(2);
static SemaphoreHandle_t p3dLock = nullptr;
static bool p3dOn = false;
static const char *p3dErr = "3D іске қосылмады";
static int p3dClip = 0;             // Idle басталады
static float p3dYaw0 = 0, p3dPitch0 = 0;
static bool p3dDown = false, p3dFired = false;
static int p3dX0, p3dY0, p3dLx, p3dLy, p3dMoved;
static uint32_t p3dT0, p3dLastUs = 0, p3dLastTouch = 0;
static const uint8_t P3D_ORDER[4] = {1, 0, 3, 2};   // Idle, Happy, Spin, Sleep (a3d клиптері әліпби бойынша)

static void p3dSend(void *, const uint16_t *src, int x, int y, int w, int h) {
  gfx->draw16bitBeRGBBitmap(x, y, (uint16_t *)src, w, h);
}
static void p3dFill(void *, uint16_t c) { gfx->fillScreen(c); }
static void p3dLockBus(void *) { xSemaphoreTake(p3dLock, portMAX_DELAY); }
static void p3dUnlockBus(void *) { xSemaphoreGive(p3dLock); }
static void *p3dFast(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT); }
static void p3dFastFree(void *p) { heap_caps_free(p); }
static void *p3dBig(size_t n) {
  void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : malloc(n);
}
static uint64_t p3dNowUs(void *) { return (uint64_t)esp_timer_get_time(); }

static void p3dPickClip(int k) {
  p3dClip = ((k % 4) + 4) % 4;
  if (p3dViewer.clipCount() > 0) {
    p3dViewer.selectClip(P3D_ORDER[p3dClip]);
    p3dViewer.setPlaying(true);
  }
}

// Қайтарады: false = іске қосылмады (жад жетпесе т.б.)
static bool pip3dStart(uint32_t now) {
  if (p3dOn) return true;
  if (safeMode) { p3dErr = "Қауіпсіз режим"; return false; }
  if (!p3dLock) p3dLock = xSemaphoreCreateMutex();
  p3dDisplay.width = gfx->width();
  p3dDisplay.height = gfx->height();
  p3dDisplay.name = "co5300_qspi";
  p3dDisplay.sendTile = p3dSend;
  p3dDisplay.fill = p3dFill;
  p3dDisplay.lockBus = p3dLockBus;
  p3dDisplay.unlockBus = p3dUnlockBus;
  p3dDisplay.round = true;
  p3dDisplay.swapBytes = true;
  a3d::ViewerConfig cfg;
  cfg.background = 0;                       // таза қара: AMOLED-та пиксель сөніп тұрады
  p3dViewer.setExecutor(p3dExec);
  p3dViewer.setClock(p3dNowUs, nullptr);
  p3dViewer.setAllocator(p3dFast, p3dFastFree);
  p3dViewer.setLargeAllocator(p3dBig, p3dFastFree);
  bool began = false;
  static const int rowsTry[3] = {P3D_TILE_ROWS, 20, 10};      // жад аз болса, кішірек плиткамен қайталаймыз
  for (int k = 0; k < 3 && !began; k++) {
    cfg.tileHeight = rowsTry[k];
    began = p3dViewer.begin(p3dDisplay, cfg);
    if (!began) Serial.printf("a3d begin(%d rows): %s, free internal %u\n", rowsTry[k], p3dViewer.error(), (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  }
  if (!began) { p3dErr = "3D: жад жетпейді"; return false; }
  if (!p3dViewer.openAsset(pip_a3d, pip_a3d_len)) {
    Serial.printf("a3d open: %s\n", p3dViewer.error());
    p3dViewer.end();
    p3dErr = "3D: модель қате";
    return false;
  }
  p3dViewer.frameModel(1.35f);
  p3dYaw0 = p3dViewer.yaw();
  p3dPitch0 = p3dViewer.pitch();
  p3dPickClip(0);
  p3dDown = false; p3dFired = false; p3dLastUs = 0; p3dLastTouch = now;
  p3dOn = true;
  return true;
}

static void pip3dStop() {
  if (!p3dOn) return;
  p3dOn = false;
  p3dViewer.end();          // end() алдымен close() шақырады
}

// Бір кадр. false қайтарса: шығу керек.
static bool pip3dTick(uint32_t now) {
  if (!p3dOn) return false;
  bool exitNow = false;
  if (touchOk) {
    int16_t px[5], py[5];
    uint8_t n = touch.getPoint(px, py, 1);
    if (n > 0) {
      p3dLastTouch = now;
      if (!p3dDown) {
        p3dDown = true; p3dFired = false;
        p3dX0 = p3dLx = px[0]; p3dY0 = p3dLy = py[0]; p3dT0 = now; p3dMoved = 0;
      } else {
        p3dViewer.drag(px[0] - p3dLx, py[0] - p3dLy);
        int m = max(abs(px[0] - p3dX0), abs(py[0] - p3dY0));
        if (m > p3dMoved) p3dMoved = m;
        p3dLx = px[0]; p3dLy = py[0];
      }
      if (!p3dFired && p3dMoved < P3D_SLOP && now - p3dT0 >= P3D_LONG_MS) { p3dFired = true; exitNow = true; }
    } else if (p3dDown) {
      p3dDown = false;
      if (!p3dFired && p3dMoved < P3D_SLOP && now - p3dT0 < 500) { p3dPickClip(p3dClip + 1); soundPlay(SND_TAP); }
    }
  }
  if (now - p3dLastTouch > P3D_IDLE_EXIT_MS) exitNow = true;
  if (!p3dDown) {                                 // қол тартқанда жұмсақ алдыңғы көрініске оралады
    float dy = p3dYaw0 - p3dViewer.yaw(), dp = p3dPitch0 - p3dViewer.pitch();
    p3dViewer.orbit(dy * 0.06f, dp * 0.06f);
  }
  uint64_t t = p3dNowUs(nullptr);
  float dt = p3dLastUs == 0 ? 16.0f : (float)(t - p3dLastUs) / 1000.0f;
  p3dLastUs = t;
  p3dViewer.frame(dt);
  return !exitNow;
}
