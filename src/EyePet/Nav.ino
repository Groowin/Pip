// Nav.ino - ым-ишара (басу, свайп, ұзақ басу), беттер арасындағы навигация және меню әрекеттері.
// Свайптар:  ->  Қолданбалар,  ↓  Жылдам баптаулар,  ↑  Бүгін,  <-  Баптау.  Кері қайту: қарама-қарсы свайп немесе жоғарғы жиекті басу.

enum { DIR_RIGHT = 0, DIR_LEFT = 1, DIR_DOWN = 2, DIR_UP = 3 };

struct Gest {
  bool down = false, longDone = false, ignore = false, slider = false;
  int x0 = 0, y0 = 0, x = 0, y = 0;
  uint32_t t0 = 0, seen = 0, poll = 0;
} gs;
int launchPage = 0;
int8_t uiSwVx = 0, uiSwVy = 0;
uint32_t uiSwAt = 0;
uint32_t appBackAt = 0;                              // соңғы қолданба тізімнен ашылған уақыт: свайппен тізімге қайтамыз
static uint16_t *trA = nullptr, *trB = nullptr;
uint32_t uiLastAct = 0;
uint8_t volBeforeMute = 55;

// ---------- беттер ----------
void uiCloseOverlays() {
  qrUntil = statsUntil = weatherUntil = clockUntil = briefUntil = cardUntil = clockBrowseUntil = 0;
  breatheOn = false;
}
void uiOpen(UiPage p, uint32_t now) {
  uiCloseOverlays();
  if (p == UI_LAUNCH && uiPage != UI_LAUNCH) launchPage = 0;
  uiPage = p;
  uiLastAct = now;
  soundPlay(SND_TAP);
}
void uiClose(uint32_t now) {
  uiPage = UI_FACE;
  lastAct = now;
}
void uiTimeout(uint32_t now) {
  if (uiPage == UI_ONB) { uiLastAct = now; return; }
  if (uiPage == UI_WIFISETUP && (wsOn || wifiState == 1)) { uiLastAct = now; return; }
  if (uiPage == UI_UPDATE && otaState == OTA_DOWN) { uiLastAct = now; return; }
  if (uiPage != UI_FACE && now - uiLastAct > 25000UL) uiClose(now);
}

void uiFill(UiCtx &u, uint32_t now) {
  u.c = face.colAcc;
  u.nowMs = now; u.steps = stepsToday; u.alOn = alarmOn; u.alH = alarmH; u.alM = alarmM;
  for (int i = 0; i < THEME_N && i < 6; i++) u.theme[i] = rgb565(THEMES[i].ar, THEMES[i].ag, THEMES[i].ab);
  u.nTheme = THEME_N > 6 ? 6 : THEME_N;
  u.themeIdx = themeIdx;
  u.launchPage = launchPage;
  u.ble = bleEnabled;
#if ENABLE_LINK
  u.bleConn = phoneLink.connected;
#endif
  u.wifi = wifiEnabled;
  u.wifiBusy = wifiState == 1;
  u.wifiOk = false;
  u.vol = sndVol; u.aod = aodMode; u.clk = clockStyle; u.acc = stA; u.soff = screenOffS;
  u.minimal = face.minimal;
  u.bat = batPct; u.chg = charging;
  u.lv = lvOf(bondXp) + 1; u.lvp = lvProgress(bondXp);
  uint32_t today = todayNum();
  u.todayMin = today ? dayGet(dayLog, today, 0) : 0;
  u.streak = today ? dayStreak(dayLog, today) : 0;
  u.notif = notifN;
  u.timeOk = timeSyncAt != 0;
  if (u.timeOk) {
    time_t n = time(nullptr);
    struct tm t;
    localtime_r(&n, &t);
    u.hh = t.tm_hour; u.mm = t.tm_min; u.ss = t.tm_sec; u.wday = t.tm_wday; u.mday = t.tm_mday; u.mon = t.tm_mon; u.year = t.tm_year + 1900;
  }
  u.calOff = uiCalOff;
  if (uiPage == UI_CAL && u.timeOk) {                    // көрінетін айдағы оқиғасы бар күндер
    int idx = u.year * 12 + u.mon + u.calOff, vy = idx / 12, vm = idx % 12 + 1;
    for (int i = 0; i < calN; i++) {
      int y, m, d, H, M, S; skLocalOf(calEv[i].t, y, m, d, H, M, S);
      if (y == vy && m == vm && d < 32) u.calMask |= 1UL << d;
    }
  }
  u.wxKnown = wxKnown; u.wxKind = wxKind; u.wxTemp = wxTemp;
  u.okTouch = touchOk; u.okImu = imuOk; u.okPmu = pmuOk; u.okSnd = sndReady;
  u.heapKb = ESP.getFreeHeap() / 1024;
  u.upMin = now / 60000UL;
  u.ver = FW_VERSION;
  u.ax = acc.x; u.ay = acc.y; u.az = acc.z; u.tsxp = tiltXs > 0; u.tsyp = tiltYs > 0;
  u.wsSt = wsOn ? wsState : (wsState == 2 ? 3 : 0); u.wifiSt = wifiState; strlcpy(u.wsPin, wsPin, sizeof(u.wsPin));
  u.onbStep = onbStep; u.dnd = dndMode; u.rstWhy = rstWhy; u.safe = safeMode; u.resetArm = now < resetArmUntil; u.powerArm = now < powerArmUntil;
  u.fwBuild = FW_BUILD; u.newBuild = otaNewBuild; u.otaPct = otaPct; u.otaErr = otaErr;
  u.otaSt = otaState == OTA_IDLE ? 0 : (otaState == OTA_CHECK ? 1 : (otaState == OTA_UPTODATE ? 2 : (otaState == OTA_AVAIL ? 3 : (otaState == OTA_DOWN ? 4 : (otaState == OTA_DONE ? 5 : 6)))));
  u.tmrOn = tmrEndAt != 0;
  u.pomoOn = pomoOn;
}

void uiDraw(uint32_t now) {
  UiCtx u;
  uiFill(u, now);
  canvas->fillScreen(0);
  switch (uiPage) {
    case UI_LAUNCH: uiDrawLauncher(canvas, u); break;
    case UI_QUICK: uiDrawQuick(canvas, u); break;
    case UI_TODAY: uiDrawToday(canvas, u); break;
    case UI_SETTINGS: uiDrawSettings(canvas, u); break;
    case UI_SYSTEM: uiDrawSystem(canvas, u); break;
    case UI_PICK_TIMER: uiDrawPicker(canvas, u, false); break;
    case UI_PICK_POMO: uiDrawPicker(canvas, u, true); break;
    case UI_UPDATE: uiDrawUpdate(canvas, u); break;
    case UI_ONB: uiDrawOnb(canvas, u); break;
    case UI_WIFISETUP: uiDrawWifiSetup(canvas, u); break;
    case UI_SENSOR: uiDrawSensor(canvas, u); break;
    case UI_CALC: uiDrawCalc(canvas, u); break;
    case UI_SW: uiDrawSw(canvas, u); break;
    case UI_STEPS: uiDrawSteps(canvas, u); break;
    case UI_ALARM: uiDrawAlarm(canvas, u); break;
    case UI_CAL: uiDrawCal(canvas, u); break;
    default: break;
  }
}

// Жиектердегі кішкентай жебелер: свайп бар екенін ескертеді (қосылғанда және оянғанда бірнеше секунд)
void drawHints(uint32_t now) {
  if (hintUntil <= now || gameOn || ringing) return;
  float k = 0.25f + 0.2f * (0.5f + 0.5f * sinf((float)(now % 1400) / 1400.0f * 6.2832f));
  uint16_t c = dim565(face.colAcc, k);
  StrokePath r, l, d, up;
  r.pt(0, 0); r.pt(1, .5f); r.pt(0, 1);
  l.pt(1, 0); l.pt(0, .5f); l.pt(1, 1);
  d.pt(0, 0); d.pt(.5f, 1); d.pt(1, 0);
  up.pt(0, 1); up.pt(.5f, 0); up.pt(1, 1);
  strokePoly(canvas, r, 6, CANVAS_H / 2 - 7, 8, 14, 2, c);
  strokePoly(canvas, l, CANVAS_W - 14, CANVAS_H / 2 - 7, 8, 14, 2, c);
  strokePoly(canvas, up, CANVAS_W / 2 - 7, CANVAS_H - 12, 14, 8, 2, c);
  if (!pomoOn && !tmrEndAt) strokePoly(canvas, d, CANVAS_W / 2 - 7, 22, 14, 8, 2, c);
}

// ---------- баптауларды өзгерту (меню және команда үшін ортақ) ----------
void setVolume(int v, bool save) {
  soundSetVolume(v);
  if (v > 0) volBeforeMute = (uint8_t)v;
  if (save) prefs.putUChar("vol", sndVol);
}
void cycleScreenOff() {
  int i = (uiSoffIdx(screenOffS) + 1) % 5;
  screenOffS = UI_SOFF_VAL[i];
  prefs.putUShort("soff", screenOffS);
}
void cycleAod() {
  aodMode = (aodMode + 1) % 3;
  prefs.putUChar("aod", aodMode);
}
void setAccessory(int a) {
  stA = (uint8_t)(a % 7);
  face.accessory = stA;
  prefs.putUChar("sa", stA);
}
void pickTheme(int k) {
  styleSet = false;
  prefs.putUChar("ss", 0);
  prefs.putUChar("th", (uint8_t)k);
  themeSaved = (uint8_t)k;
  applyTheme(k);
}

// ---------- меню ішінде басу ----------
void menuTap(uint32_t now, int cx, int cy) {
  UiCtx u;
  uiFill(u, now);
  int val = 0;
  int a = uiHit(uiPage, u, cx, cy, &val);
  uiLastAct = now;
  uiTapX = cx; uiTapY = cy; uiTapAt = now;
  if (a == UA_NONE) return;
  if (a == UA_BACK) { if (uiPage == UI_ONB) return; if (uiPage == UI_UPDATE && otaState == OTA_DOWN) return; if (uiPage == UI_SYSTEM || uiPage == UI_SENSOR || uiPage == UI_CALC || uiPage == UI_SW || uiPage == UI_STEPS || uiPage == UI_ALARM || uiPage == UI_CAL || uiPage == UI_UPDATE || uiPage == UI_WIFISETUP || uiPage == UI_PICK_TIMER || uiPage == UI_PICK_POMO) uiPage = UI_LAUNCH; else uiClose(now); soundPlay(SND_TAP); return; }
  bool st = false;                                   // баптау өзгерді: телефонға хабарлаймыз
  if (a >= UA_APP0 && a < UA_APP0 + APP_N) {
    int app = a - UA_APP0;
    soundPlay(SND_TAP);
    appBackAt = now;
    switch (app) {
      case APP_ASSIST: uiClose(now); assistGo(now); break;
      case APP_WAKE:
        if (!wkN) { uiClose(now); int r = voiceBegin(now, 5); if (r) showToast("Микрофон бос емес", now); else showToast("«Эдит» деп 5 рет айт", now); }
        else {
          wkMode = (wkMode + 1) % 3; prefs.putUChar("wkm", wkMode);
          showToast(wkMode == 0 ? "Эдит: өшірулі" : (wkMode == 1 ? "Эдит: зарядта тыңдайды" : "Эдит: әрдайым тыңдайды"), now);
        }
        break;
      case APP_CLOCK: uiClose(now); peekUntil = 0; clockUntil = 0; clockBrowseUntil = now + 20000; clockSay(homeMode ? "Свайп: стиль" : "Ұстап тұр: басты бет", now); break;
      case APP_WEATHER: uiClose(now); weatherUntil = now + 6000; break;
      case APP_FOCUS: uiPage = UI_PICK_POMO; break;
      case APP_TIMER: uiPage = UI_PICK_TIMER; break;
      case APP_BREATHE: uiClose(now); breatheStartNow(now); break;
      case APP_GAME: uiClose(now); gameStart(now); break;
      case APP_STATS: uiClose(now); statsUntil = now + 12000; break;
      case APP_CARD: uiClose(now); if (nameW) nameUntil = now + 5000; else if (qrN) qrUntil = now + 20000; else showToast("Визитка жоқ (Studio)", now); break;
      case APP_SYSTEM: uiPage = UI_SYSTEM; break;
      case APP_WIFI:
        if (otaBusy || wifiState == 1) { showToast("Бос емес, күтіңіз", now); break; }
        if (wsStart(now)) uiPage = UI_WIFISETUP; else showToast("Wi-Fi іске қосылмады", now);
        break;
      case APP_TORCH: uiClose(now); torchStart(now); break;
      case APP_SENSOR: uiPage = UI_SENSOR; break;
      case APP_CALC: calcClear(); uiPage = UI_CALC; break;
      case APP_SW: uiPage = UI_SW; break;
      case APP_STEPS: uiPage = UI_STEPS; break;
      case APP_ALARM: uiPage = UI_ALARM; break;
      case APP_CAL: uiCalOff = 0; uiPage = UI_CAL; break;
      case APP_UPDATE: uiPage = UI_UPDATE; if (otaState != OTA_AVAIL) otaCheck(now); break;
      default: uiPage = UI_SETTINGS; break;
    }
    return;
  }
  if (a >= UA_AL_HU && a <= UA_AL_TG) {
    if (a == UA_AL_HU) alarmH = (alarmH + 1) % 24;
    else if (a == UA_AL_HD) alarmH = (alarmH + 23) % 24;
    else if (a == UA_AL_MU) alarmM = (alarmM + 5) % 60 - (alarmM + 5) % 5;
    else if (a == UA_AL_MD) alarmM = alarmM >= 5 ? ((alarmM - 1) / 5) * 5 : 55;
    else alarmOn = !alarmOn;
    if (a != UA_AL_TG) alarmOn = true;
    alarmFiredKey = -1;
    prefs.putBool("alon", alarmOn); prefs.putUChar("alh", alarmH); prefs.putUChar("alm", alarmM);
    soundPlay(a == UA_AL_TG ? (alarmOn ? SND_UP : SND_SET) : SND_TAP);
    return;
  }
  if (a == UA_CAL_PREV || a == UA_CAL_NEXT) { uiCalOff = (int8_t)constrain(uiCalOff + (a == UA_CAL_NEXT ? 1 : -1), -12, 12); soundPlay(SND_TAP); return; }
  if (a == UA_SW_GO) { swToggle(now); soundPlay(SND_TAP); return; }
  if (a == UA_SW_RST) { if (!uiSw.run) swReset(); soundPlay(SND_TAP); return; }
  if (a >= UA_CALC0 && a < UA_CALC0 + 19) { calcKey(UI_CALC_KEYS[a - UA_CALC0]); soundPlay(SND_TAP); return; }
  if (a == UA_TSX || a == UA_TSY) {
    if (a == UA_TSX) { tiltXs = -tiltXs; prefs.putUChar("tsx", tiltXs > 0 ? 1 : 0); }
    else { tiltYs = -tiltYs; prefs.putUChar("tsy", tiltYs > 0 ? 1 : 0); }
    soundPlay(SND_TAP);
    return;
  }
  if (a == UA_POWER) {
    soundPlay(SND_TAP);
    if (now < powerArmUntil) powerOff(); else powerArmUntil = now + 4000;
    return;
  }
  if (a == UA_RESET) {
    soundPlay(SND_TAP);
    if (now < resetArmUntil) factoryReset(); else resetArmUntil = now + 4000;
    return;
  }
  if (a == UA_ONB_NEXT) {
    soundPlay(SND_TAP);
    if (++onbStep > 4) { onbStep = 0; prefs.putBool("onb", true); uiClose(now); soundPlay(SND_UP); }
    return;
  }
  if (a >= UA_OV0 && a < UA_OV0 + 3) {
    static const uint8_t V[3] = {25, 55, 85};
    setVolume(V[a - UA_OV0], true);
    soundPlay(SND_PIP);
    return;
  }
  if (a == UA_UPD) {
    soundPlay(SND_TAP);
    if (otaState == OTA_AVAIL) otaInstall(now); else otaCheck(now);
    return;
  }
  if (a >= UA_Q0 && a < UA_Q0 + 6) {
    switch (a - UA_Q0) {
      case 0: toggleBle(now); break;
      case 1: toggleWifi(now); break;
      case 2: setVolume(sndVol > 0 ? 0 : (volBeforeMute ? volBeforeMute : 55), true); soundPlay(SND_TAP); break;
      case 3: cycleAod(); break;
      case 4: cycleScreenOff(); break;
      default: face.minimal = !face.minimal; break;
    }
    st = true;
  } else if (a == UA_VOL) {
    setVolume(val, true); soundPlay(SND_TAP); st = true;
  } else if (a >= UA_TH0 && a < UA_TH0 + 6) {
    pickTheme(a - UA_TH0); soundPlay(SND_TAP); st = true;
  } else if (a >= UA_S0 && a < UA_S0 + 6) {
    switch (a - UA_S0) {
      case 1: clockSelect((clockStyle + 1) % 8, now); uiClose(now); break;
      case 2: setAccessory(stA + 1); break;
      case 3: cycleScreenOff(); break;
      case 4: cycleAod(); break;
      case 5: dndMode = (dndMode + 1) % 3; prefs.putUChar("dnd", dndMode); break;
      default: break;
    }
    soundPlay(SND_TAP);
    st = true;
  } else if (a == UA_T_WX) {
    uiClose(now); weatherUntil = now + 6000;
  } else if (a == UA_T_LV) {
    uiClose(now); statsUntil = now + 12000;
  } else if (a >= UA_P0 && a < UA_P0 + 6) {
    int i = a - UA_P0;
    char b[28];
    if (uiPage == UI_PICK_POMO) {
      pomoStart(UI_POMO_W[i], UI_POMO_B[i], now);
      snprintf(b, sizeof(b), "Фокус: %d мин", UI_POMO_W[i]);
    } else {
      tmrEndAt = now + (uint32_t)UI_TMR_MIN[i] * 60000UL;
      snprintf(b, sizeof(b), "Таймер: %d мин", UI_TMR_MIN[i]);
      soundPlay(SND_WORK);
    }
    uiClose(now);
    showToast(b, now);
  } else if (a == UA_PSTOP) {
    if (uiPage == UI_PICK_POMO) pomoOn = false; else tmrEndAt = 0;
    uiClose(now);
    showToast("Тоқтатылды", now);
  }
  if (st) emitState();
}

// ---------- свайп ----------
void openByDir(int dir, uint32_t now) {
  switch (dir) {
    case DIR_RIGHT: uiOpen(UI_LAUNCH, now); break;
    case DIR_DOWN: uiOpen(UI_QUICK, now); break;
    case DIR_UP: uiOpen(UI_TODAY, now); break;
    default: uiOpen(UI_SETTINGS, now); break;
  }
}
int backDir(UiPage p) {
  switch (p) {
    case UI_LAUNCH: return DIR_LEFT;
    case UI_QUICK: return DIR_UP;
    case UI_TODAY: return DIR_DOWN;
    default: return DIR_RIGHT;                       // Баптау, Жүйе, таңдау беттері
  }
}
bool appBack(uint32_t now, int dir) {               // қолданбадан солға/оңға свайп = қолданбалар тізіміне қайту
  if ((dir == DIR_LEFT || dir == DIR_RIGHT) && appBackAt && now - appBackAt < 180000UL) { appBackAt = 0; uiPage = UI_LAUNCH; uiLastAct = now; soundPlay(SND_TAP); return true; }
  return false;
}
void onSwipe(uint32_t now, int dir) {
  lastAct = now;
  if (voiceBusyUi()) { voiceTouch(now); return; }
  uiSwVx = dir == DIR_RIGHT ? 1 : (dir == DIR_LEFT ? -1 : 0);   // бет саусақпен бірге жылжиды
  uiSwVy = dir == DIR_DOWN ? 1 : (dir == DIR_UP ? -1 : 0);
  uiSwAt = now;
  if (torchOn) { torchStop(now); appBack(now, dir); return; }
  if (ringing) { stopRing(now); return; }
  if (gameOn) { if (gend - now <= 19200UL) { gameEnd(now); appBack(now, dir); } return; }   // сырғытып та шығуға болады
  if (uiPage == UI_FACE) {
    if (qrUntil > now || statsUntil > now || weatherUntil > now || cardUntil > now || breatheOn) { uiCloseOverlays(); appBack(now, dir); return; }
    appBackAt = 0;
    openByDir(dir, now);
    return;
  }
  uiLastAct = now;
  if (uiPage == UI_ONB) return;
  if (uiPage == UI_LAUNCH) {                         // беттер аралығы: ← келесі бет, → алдыңғы бет
    if (dir == DIR_LEFT) { if (launchPage < (APP_N - 1) / 6) { launchPage++; soundPlay(SND_TAP); } else uiClose(now); }
    else if (dir == DIR_RIGHT) { if (launchPage > 0) { launchPage--; soundPlay(SND_TAP); } }
    else openByDir(dir, now);
    return;
  }
  if (dir == backDir(uiPage) || (backDir(uiPage) == DIR_RIGHT && dir == DIR_LEFT)) {   // қолданбада солға да, оңға да свайп = артқа
    if (uiPage == UI_UPDATE && otaState == OTA_DOWN) return;
    if (uiPage == UI_SYSTEM || uiPage == UI_SENSOR || uiPage == UI_CALC || uiPage == UI_SW || uiPage == UI_STEPS || uiPage == UI_ALARM || uiPage == UI_CAL || uiPage == UI_UPDATE || uiPage == UI_WIFISETUP || uiPage == UI_PICK_TIMER || uiPage == UI_PICK_POMO) { uiPage = UI_LAUNCH; soundPlay(SND_TAP); }
    else uiClose(now);
    return;
  }
  openByDir(dir, now);
}

// ---------- сенсорды оқу: басу / свайп / ұзақ басу ----------
void gestUpdate(uint32_t now) {
  if (!touchOk) return;
  if (!touchFlag && !gs.down) return;
  if (now - gs.poll < 12) return;
  gs.poll = now;
  touchFlag = false;
  uint8_t n = touch.getPoint(tx, ty, touch.getSupportTouchPoint());
  if (n > 0) {
    gs.seen = now; gs.x = tx[0]; gs.y = ty[0];
    if (!gs.down) {                                  // жаңа басу
      gs.down = true; gs.longDone = false; gs.slider = false;
      gs.x0 = gs.x; gs.y0 = gs.y; gs.t0 = now;
      gs.ignore = !screenOn || aodOn;                // экран сөніп тұрса, басу тек оятады
      if (gs.ignore) screenWake(now);
      lastAct = now; uiLastAct = now;
      if (!gs.ignore && uiPage == UI_QUICK) {        // дыбыс сырғытпасынан бастаса, сүйреуге болады
        int cy = gs.y0 - CANVAS_Y;
        if (cy > UI_SLIDER_Y - 22 && cy < UI_SLIDER_Y + 22) gs.slider = true;
      }
    }
    if (gs.ignore) return;
    if (gs.slider) {                                 // сырғыты: саусақ жүрген сайын деңгей өзгереді
      int v = (gs.x - CANVAS_X - UI_SLIDER_X0) * 100 / (UI_SLIDER_X1 - UI_SLIDER_X0);
      setVolume(v < 0 ? 0 : (v > 100 ? 100 : v), false);
      uiLastAct = now;
      return;
    }
    if (!gs.longDone && now - gs.t0 >= 650 && abs(gs.x - gs.x0) < 24 && abs(gs.y - gs.y0) < 24) {
      gs.longDone = true;
      onLongPress(now);
    }
  } else if (gs.down && now - gs.seen > 70) {      // саусақ көтерілді
    gs.down = false;
    if (gs.ignore) return;
    if (gs.slider) {
      gs.slider = false;
      prefs.putUChar("vol", sndVol);
      soundPlay(SND_TAP);
      emitState();
      return;
    }
    if (gs.longDone) return;
    int dx = gs.x - gs.x0, dy = gs.y - gs.y0, adx = abs(dx), ady = abs(dy);
    uint32_t dur = now - gs.t0;
    if (adx >= 48 || ady >= 48) {
      if (dur > 1200) return;
      if (adx > ady * 6 / 5) onSwipe(now, dx > 0 ? DIR_RIGHT : DIR_LEFT);
      else if (ady > adx * 6 / 5) onSwipe(now, dy > 0 ? DIR_DOWN : DIR_UP);
    } else if (adx < 38 && ady < 38 && dur < 1200) {
      lastAct = now;
      if (uiPage != UI_FACE && !ringing) {
        int cx = gs.x0 - CANVAS_X, cy = gs.y0 - CANVAS_Y;
        if (cx >= 0 && cy >= 0 && cx < CANVAS_W && cy < CANVAS_H) menuTap(now, cx, cy);
        else uiLastAct = now;
      } else onTouch(now, gs.x0, gs.y0);
    }
  }
}


// ---------- беттер арасындағы жұмсақ ауысу (Apple стилі: баяулай тоқтайтын сырғу) ----------
int uiKey() { return (int)uiPage * 8 + (uiPage == UI_LAUNCH ? launchPage : (uiPage == UI_ONB ? onbStep : 0)); }

// rect-ті (ox,oy) ығыстырумен фреймбуфердің ішіне көшіру (қиылған)
void trBlit(uint16_t *dst, const uint16_t *src, int ox, int oy) {
  int x0 = ox < 0 ? 0 : ox, x1 = ox + CANVAS_W > CANVAS_W ? CANVAS_W : ox + CANVAS_W;
  if (x1 <= x0) return;
  for (int y = 0; y < CANVAS_H; y++) {
    int dy = y + oy;
    if (dy < 0 || dy >= CANVAS_H) continue;
    memcpy(dst + dy * CANVAS_W + x0, src + y * CANVAS_W + (x0 - ox), (size_t)(x1 - x0) * 2);
  }
}

void uiTransition(uint32_t now) {
  int key = uiKey(), prev = uiKeyPrev;
  uiKeyPrev = key;
  if (safeMode) return;                           // қауіпсіз режим: ауысусыз
  soundPlay(SND_SWIPE);
  size_t n = (size_t)CANVAS_W * CANVAS_H;
  if (bigShown) { gfx->fillScreen(RGB565_BLACK); bigShown = false; memset(canvas->getFramebuffer(), 0, n * 2); }   // толық экран сағаттан ауысу: қара фоннан
  if (!trA) trA = (uint16_t *)heap_caps_malloc(n * 2, MALLOC_CAP_SPIRAM);
  if (!trB) trB = (uint16_t *)heap_caps_malloc(n * 2, MALLOC_CAP_SPIRAM);
  if (!trA || !trB) return;                       // жад жоқ: ауысусыз
  uint16_t *fb = (uint16_t *)canvas->getFramebuffer();
  memcpy(trA, fb, n * 2);
  const int STEPS = MO_STEPS;
  if (uiPage == UI_FACE) {                        // бетке оралу
    for (int s = 1; s <= 4; s++) {                // ескі бет баяу сөнеді
      int f256 = (int)(256.0f * (1.0f - (float)s / 4));
      for (size_t i = 0; i < n; i++) fb[i] = moDim(trA[i], f256);
      canvas->flush();
    }
    if (!fullClockNow(now)) {                     // Pip қайта келеді: кішкентайдан үлкейіп, жарықтанып
      face.update(now);
      canvas->fillScreen(0);
      face.draw(canvas, CANVAS_X, CANVAS_Y);
      memcpy(trB, fb, n * 2);
      for (int s = 1; s <= MO_STEPS; s++) {
        float e = moEase((float)s / MO_STEPS);
        moZoom(fb, trB, CANVAS_W, CANVAS_H, 0.78f + 0.22f * e, e);
        canvas->flush();
      }
      memcpy(fb, trB, n * 2);
    }
    return;
  }
  uiDraw(now);
  memcpy(trB, fb, n * 2);
  int vx = 0, vy = 0;
  if (now - uiSwAt < 400) { vx = uiSwVx; vy = uiSwVy; }
  if (!vx && !vy) vx = key > prev ? -1 : 1;       // терең бет оңнан кіреді, артқа - солдан
  for (int s = 1; s <= STEPS; s++) {
    float t = (float)s / STEPS, e = moEase(t);   // бірыңғай қозғалыс заңы (Motion.h)
    int ax = (int)(vx * CANVAS_W * e), ay = (int)(vy * CANVAS_H * e);
    memset(fb, 0, n * 2);
    trBlit(fb, trA, ax, ay);
    trBlit(fb, trB, ax - vx * CANVAS_W, ay - vy * CANVAS_H);
    canvas->flush();
  }
  memcpy(fb, trB, n * 2);
}

// ---------- Фонарь ----------
void torchStart(uint32_t now) {
  torchOn = true; torchMode = 0; torchDirty = true; torchStartAt = now;
  gfx->setBrightness(255);
  soundPlay(SND_UP);
}
void torchStop(uint32_t now) {
  torchOn = false;
  gfx->setBrightness(curBright);
  gfx->fillScreen(RGB565_BLACK);
  uiPage = UI_FACE;
  lastAct = now;
  gs.down = true; gs.ignore = true; gs.seen = now;
  drawRing(true);
  soundPlay(SND_TAP);
}
