// Ota.h - Wi-Fi арқылы прошивканы жаңарту (кабельсіз). Жаңа нұсқа GitHub Pages-тегі firmware/ ішінен алынады.
// Екі қолданба бөлімі (ota_0/ota_1) бар, сондықтан жүктеу сәтсіз болса, ескі прошивка жұмысын жалғастырады.
#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>

extern volatile uint8_t wifiState;

#ifndef FW_BUILD
#define FW_BUILD 0               // CI әр жинауда github.run_number береді
#endif
#define OTA_BASE "https://groowin.github.io/Pip/firmware/"

enum { OTA_IDLE, OTA_CHECK, OTA_UPTODATE, OTA_AVAIL, OTA_DOWN, OTA_DONE, OTA_ERR };
static volatile uint8_t otaState = OTA_IDLE;
static volatile uint8_t otaPct = 0;
static volatile int otaNewBuild = 0;
static char otaErr[24] = "";
static volatile bool otaBusy = false;
static uint32_t otaRestartAt = 0;

static bool otaWifiUp() {
  String s = prefs.getString("wss", ""), p = prefs.getString("wsp", "");
  if (!s.length()) { strlcpy(otaErr, "Wi-Fi бапталмаған", sizeof(otaErr)); return false; }
  WiFi.mode(WIFI_STA);
  WiFi.begin(s.c_str(), p.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 14000) vTaskDelay(200 / portTICK_PERIOD_MS);
  if (WiFi.status() != WL_CONNECTED) { strlcpy(otaErr, "Wi-Fi қосылмады", sizeof(otaErr)); return false; }
  return true;
}
static void otaWifiDown() { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }

static void otaCheckTask(void *) {
  int nb = -1;
  if (otaWifiUp()) {
    WiFiClientSecure cl;
    cl.setInsecure();                              // тек ашық firmware файлы; тұтастық Update.end(true) арқылы тексеріледі
    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(10000);
    if (http.begin(cl, String(OTA_BASE) + "manifest.json")) {
      int code = http.GET();
      if (code == 200) {
        String body = http.getString();
        int k = body.indexOf("\"build\"");
        if (k >= 0) { k = body.indexOf(':', k); if (k >= 0) nb = body.substring(k + 1).toInt(); }
        if (nb < 0) strlcpy(otaErr, "Манифест қате", sizeof(otaErr));
      } else strlcpy(otaErr, "Сервер жауап бермеді", sizeof(otaErr));
      http.end();
    } else strlcpy(otaErr, "Байланыс қатесі", sizeof(otaErr));
  }
  otaWifiDown();
  if (nb < 0) otaState = OTA_ERR;
  else { otaNewBuild = nb; otaState = nb > FW_BUILD ? OTA_AVAIL : OTA_UPTODATE; }
  otaBusy = false;
  vTaskDelete(NULL);
}

static void otaInstallTask(void *) {
  bool ok = false;
  if (otaWifiUp()) {
    WiFiClientSecure cl;
    cl.setInsecure();
    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(15000);
    if (http.begin(cl, String(OTA_BASE) + "EyePet.bin")) {
      int code = http.GET();
      int len = http.getSize();
      if (code == 200 && len > 100000) {
        if (Update.begin((size_t)len)) {
          Update.onProgress([](size_t done, size_t total) { otaPct = total ? (uint8_t)(100ULL * done / total) : 0; });
          size_t w = Update.writeStream(*http.getStreamPtr());
          if (w == (size_t)len && Update.end(true)) ok = true;
          else { strlcpy(otaErr, "Жүктеу үзілді", sizeof(otaErr)); Update.abort(); }
        } else strlcpy(otaErr, "Орын жетпейді", sizeof(otaErr));
      } else strlcpy(otaErr, "Файл табылмады", sizeof(otaErr));
      http.end();
    } else strlcpy(otaErr, "Байланыс қатесі", sizeof(otaErr));
  }
  otaWifiDown();
  otaState = ok ? OTA_DONE : OTA_ERR;
  otaBusy = false;
  vTaskDelete(NULL);
}

static void otaCheck(uint32_t now) {
  if (otaBusy || otaState == OTA_DOWN || wsOn || wifiState == 1) return;
  otaBusy = true; otaState = OTA_CHECK; otaErr[0] = 0;
  if (xTaskCreate(otaCheckTask, "otachk", 10240, NULL, 1, NULL) != pdPASS) { otaBusy = false; otaState = OTA_ERR; strlcpy(otaErr, "Жад жетпейді", sizeof(otaErr)); }
}
static void otaInstall(uint32_t now) {
  if (otaBusy || otaState != OTA_AVAIL) return;
  if (batPct >= 0 && batPct < 30 && !charging) { otaState = OTA_ERR; strlcpy(otaErr, "Заряд аз (30%+)", sizeof(otaErr)); return; }
  otaBusy = true; otaState = OTA_DOWN; otaPct = 0; otaErr[0] = 0;
  if (xTaskCreate(otaInstallTask, "otaup", 12288, NULL, 1, NULL) != pdPASS) { otaBusy = false; otaState = OTA_ERR; strlcpy(otaErr, "Жад жетпейді", sizeof(otaErr)); }
}
static void otaTick(uint32_t now) {
  if (otaState == OTA_DOWN) lastAct = now;           // жүктеу кезінде экран сөнбейді
  if (otaState == OTA_DONE) {
    if (!otaRestartAt) otaRestartAt = now + 1800;
    else if (now >= otaRestartAt) ESP.restart();
  }
}
