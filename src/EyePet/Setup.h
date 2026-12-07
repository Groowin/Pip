// Setup.h - Wi-Fi баптау порталы (Bluetooth-сыз). Pip өз Wi-Fi нүктесін ашады (Pip-Setup, құпиясөзі экранда),
// телефон браузері 192.168.4.1 бетін көрсетеді, сол жерде үй Wi-Fi таңдалып құпиясөз енгізіледі. Android да, iPhone да жұмыс істейді.
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>

extern bool wifiEnabled;
extern uint32_t wifiNextAt;
void applyTz(int offMin);

static WebServer wsrv(80);
static DNSServer wdns;
static bool wsOn = false;
static uint8_t wsState = 0;                 // 0 күту, 1 телефон қосылды, 2 сақталды
static char wsPin[12] = "";
static uint32_t wsStartAt = 0, wsSavedAt = 0;
static String wsNets[14];
static int wsNetN = 0;

static String wsEsc(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '"') o += "&quot;"; else o += c;
  }
  return o;
}

static void wsRoot() {
  String h = F("<!doctype html><html lang=kk><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>Pip Wi-Fi</title><style>body{background:#000;color:#f0f4f7;font:17px -apple-system,Roboto,sans-serif;margin:0;padding:24px}"
               "h1{font-size:24px;font-weight:600;margin:8px 0 4px}p{color:#7fe8ff;margin:0 0 22px}label{display:block;color:#8aa;margin:16px 0 6px;font-size:14px}"
               "select,input{width:100%;box-sizing:border-box;background:#0b1418;color:#f0f4f7;border:1px solid #1c3a44;border-radius:14px;padding:14px;font-size:17px}"
               "button{width:100%;margin-top:26px;background:#7fe8ff;color:#001418;border:0;border-radius:14px;padding:16px;font-size:18px;font-weight:600}</style></head><body>"
               "<h1>Pip · Wi-Fi</h1><p>Үйдегі желіні таңдаңыз</p><form method=post action=/save>"
               "<label>Желі</label><select name=ssid id=s onchange=\"o.style.display=this.value==''?'block':'none'\">");
  for (int i = 0; i < wsNetN; i++) h += "<option>" + wsEsc(wsNets[i]) + "</option>";
  h += F("<option value=''>Басқа желі…</option></select><input name=ssid2 id=o placeholder='Желі атауы' style='display:none;margin-top:8px'>"
         "<label>Құпиясөз</label><input name=pass type=password autocomplete=off><input type=hidden name=tz id=tz>"
         "<button>Сақтау</button></form><script>document.getElementById('tz').value=-new Date().getTimezoneOffset();"
         "if(!document.getElementById('s').options.length||document.getElementById('s').value==''){document.getElementById('o').style.display='block'}</script></body></html>");
  wsrv.send(200, "text/html; charset=utf-8", h);
}

static void wsSave() {
  String ssid = wsrv.arg("ssid");
  if (!ssid.length()) ssid = wsrv.arg("ssid2");
  String pass = wsrv.arg("pass");
  int tz = wsrv.arg("tz").toInt();
  if (!ssid.length() || ssid.length() > 32 || pass.length() > 64) {
    wsrv.send(400, "text/html; charset=utf-8", F("<meta name=viewport content='width=device-width'><body style='background:#000;color:#ff9f43;font:18px sans-serif;padding:24px'>Желі атауын тексеріңіз. <a href=/ style=color:#7fe8ff>Артқа</a>"));
    return;
  }
  prefs.putString("wss", ssid);
  prefs.putString("wsp", pass);
  if (tz >= -720 && tz <= 840) { prefs.putShort("tzoff", (int16_t)tz); prefs.putUChar("tzset", 1); applyTz(tz); }
  wifiEnabled = true;
  prefs.putBool("wifi", true);
  wsState = 2;
  wsSavedAt = millis();
  wsrv.send(200, "text/html; charset=utf-8", F("<meta name=viewport content='width=device-width'><body style='background:#000;color:#f0f4f7;font:20px sans-serif;padding:32px'><b style=color:#7fe8ff>Сақталды</b><br><br>Pip желіге қосылып жатыр. Бұл терезені жабуға болады."));
}

static void wsStop() {
  if (!wsOn) return;
  wsOn = false;
  wsrv.stop();
  wdns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
}

static bool wsStart(uint32_t now) {
  if (ntfyBusy) return false;                         // ntfy тексеруі Wi-Fi-ды қолданып тұр
  if (wsOn) return true;
  snprintf(wsPin, sizeof(wsPin), "%08lu", (unsigned long)(esp_random() % 100000000UL));
  WiFi.mode(WIFI_AP_STA);
  WiFi.disconnect();
  wsNetN = 0;
  int n = WiFi.scanNetworks(false, false, false, 250);       // жақын желілер (күші бойынша сұрыпталған)
  for (int i = 0; i < n && wsNetN < 14; i++) {
    String s = WiFi.SSID(i);
    if (!s.length()) continue;
    bool dup = false;
    for (int k = 0; k < wsNetN; k++) if (wsNets[k] == s) dup = true;
    if (!dup) wsNets[wsNetN++] = s;
  }
  WiFi.scanDelete();
  if (!WiFi.softAP("Pip-Setup", wsPin, 6, 0, 1)) { WiFi.mode(WIFI_OFF); return false; }
  wdns.start(53, "*", WiFi.softAPIP());
  wsrv.on("/", HTTP_GET, wsRoot);
  wsrv.on("/save", HTTP_POST, wsSave);
  wsrv.onNotFound([]() { wsrv.sendHeader("Location", "http://192.168.4.1/"); wsrv.send(302, "text/plain", ""); });
  wsrv.begin();
  wsOn = true; wsState = 0; wsStartAt = now;
  return true;
}

static void wsTick(uint32_t now) {
  if (!wsOn) return;
  wdns.processNextRequest();
  wsrv.handleClient();
  if (wsState == 0 && WiFi.softAPgetStationNum() > 0) wsState = 1;
  if (wsState == 1 && WiFi.softAPgetStationNum() == 0) wsState = 0;
  if (wsState == 2 && now - wsSavedAt > 2500) { wsStop(); wifiNextAt = now + 300; return; }     // сақтап, бірден желіге қосылу
  if (now - wsStartAt > 300000UL) wsStop();                                                         // 5 минут: өзі жабылады
}
