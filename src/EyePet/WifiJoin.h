// WifiJoin.h - Wi-Fi-ға сенімді қосылу: алдымен желіні іздейді, 3 рет әрекет жасайды, қатенің себебін айтады.
#pragma once
#include <WiFi.h>

static char wifiWhy[40] = "";

static bool wifiJoin(const char *ssid, const char *pass) {
  wifiWhy[0] = 0;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect(false, false);
  vTaskDelay(150 / portTICK_PERIOD_MS);
  int n = WiFi.scanNetworks(false, true);                 // жасырын желілерді қоса іздейді
  int found = -1, ch = 0;
  uint8_t bssid[6] = {0};
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) == ssid) {
      if (found < 0 || WiFi.RSSI(i) > WiFi.RSSI(found)) found = i;   // ең күшті нүкте
    }
  }
  if (found >= 0) { ch = WiFi.channel(found); memcpy(bssid, WiFi.BSSID(found), 6); }
  WiFi.scanDelete();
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
  if (found < 0) strlcpy(wifiWhy, "Желі табылмады", sizeof(wifiWhy));
  else if (st == WL_CONNECT_FAILED) strlcpy(wifiWhy, "Құпия сөз қате", sizeof(wifiWhy));
  else strlcpy(wifiWhy, "Жауап жоқ", sizeof(wifiWhy));
  return false;
}
