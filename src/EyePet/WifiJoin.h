// WifiJoin.h - Wi-Fi-ға сенімді қосылу: алдымен желіні іздейді, 3 рет әрекет жасайды, қатенің себебін айтады.
#pragma once
#include <WiFi.h>

static char wifiWhy[64] = "";

static bool wifiJoin(const char *ssid, const char *pass) {
  wifiWhy[0] = 0;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
  vTaskDelay(150 / portTICK_PERIOD_MS);
  int found = -1, ch = 0, seen = 0;
  uint8_t bssid[6] = {0};
  String want = String(ssid); want.trim();
  for (int tryN = 0; tryN < 3 && found < 0; tryN++) {      // бірінші іздеу кейде жалғыз өтеді: 3 рет қайталаймыз
    int n = WiFi.scanNetworks(false, true, false, 300);     // жасырын желілерді қоса, әр арнада 300 мс
    seen = n > 0 ? n : 0;
    for (int i = 0; i < n; i++) {
      String s = WiFi.SSID(i); s.trim();
      if (s.equalsIgnoreCase(want) && (found < 0 || WiFi.RSSI(i) > WiFi.RSSI(found))) found = i;   // ең күшті нүкте
    }
    if (found >= 0) { ch = WiFi.channel(found); memcpy(bssid, WiFi.BSSID(found), 6); }
    WiFi.scanDelete();
    if (found < 0) vTaskDelay(800 / portTICK_PERIOD_MS);
  }
  int st = 0;
  for (int a = 0; a < 3; a++) {
    if (found >= 0) WiFi.begin(ssid, pass, ch, bssid); else WiFi.begin(ssid, pass);
    uint32_t t0 = millis();
    while (millis() - t0 < 10000) {
      st = WiFi.status();
      if (st == WL_CONNECTED) return true;
      if (st == WL_CONNECT_FAILED) break;                  // құпия сөз қате
      vTaskDelay(200 / portTICK_PERIOD_MS);
    }
    WiFi.disconnect(false, false);
    vTaskDelay(300 / portTICK_PERIOD_MS);
    if (st == WL_CONNECT_FAILED && a >= 1) break;
  }
  if (found < 0) snprintf(wifiWhy, sizeof(wifiWhy), "Желі көрінбейді: 2.4 ГГц? (%d)", seen);
  else if (st == WL_CONNECT_FAILED) strlcpy(wifiWhy, "Құпия сөз қате", sizeof(wifiWhy));
  else strlcpy(wifiWhy, "Жауап жоқ", sizeof(wifiWhy));
  return false;
}
