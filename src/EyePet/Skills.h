// Скилдар: күнтізбе (ICS) талдағышы және валюта бағамы. Arduino-ға тәуелсіз: компьютерде де сынауға болады.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>

#define CAL_MAX 16          // талдағыш ішіндегі кандидаттар
#define CAL_KEEP 8          // құрылғыда сақталатын жақын оқиғалар

struct CalEv {
  uint32_t t;               // басталу уақыты (epoch, UTC)
  uint32_t uh;              // UID хэші
  uint8_t allDay;           // 1 = күні бойы
  uint8_t fromRule;         // 1 = қайталанудан есептелген
  uint8_t stage;            // еске салу күйі (негізгі код қолданады)
  char title[40];
};

static inline void skCopy(char *dst, const char *src, size_t n) {          // UTF-8 таңбасын ортасынан қимай көшіру
  size_t l = strlen(src);
  if (l >= n) { l = n - 1; while (l > 0 && ((uint8_t)src[l] & 0xC0) == 0x80) l--; }
  memcpy(dst, src, l); dst[l] = 0;
}
// 1970-01-01-ден бергі күн саны (григориан күнтізбесі)
static inline int32_t skDays(int y, int m, int d) {
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t)doe - 719468;
}
static inline void skCivil(int32_t z, int &y, int &m, int &d) {
  z += 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = (int)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y += m <= 2;
}
static inline int skWday(int32_t day) { int w = (int)((day + 4) % 7); return w < 0 ? w + 7 : w; }   // 0 = жексенбі
static inline int32_t skWeekIdx(int32_t day) { return (day + 3) / 7; }                                // аптасы дүйсенбіден басталады
static inline uint32_t skHash(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }

struct SkDt { int y, m, d, H, M, S; uint8_t utc, dateOnly, ok; };

static inline SkDt skParseDt(const char *v) {                 // 20261208T150000Z | 20261208T150000 | 20261208
  SkDt r; memset(&r, 0, sizeof(r));
  int n = 0; while (v[n] >= '0' && v[n] <= '9') n++;
  if (n < 8) return r;
  char b[5];
  memcpy(b, v, 4); b[4] = 0; r.y = atoi(b);
  memcpy(b, v + 4, 2); b[2] = 0; r.m = atoi(b);
  memcpy(b, v + 6, 2); r.d = atoi(b);
  if (r.m < 1 || r.m > 12 || r.d < 1 || r.d > 31 || r.y < 1970 || r.y > 2100) return r;
  if (v[8] == 'T' && v[9] >= '0' && v[9] <= '9' && v[10] >= '0' && v[11] >= '0') {
    memcpy(b, v + 9, 2); b[2] = 0; r.H = atoi(b);
    memcpy(b, v + 11, 2); r.M = atoi(b);
    if (v[13] >= '0' && v[13] <= '9') { memcpy(b, v + 13, 2); r.S = atoi(b); }
    const char *z = strchr(v, 'Z');
    r.utc = z != nullptr;
  } else r.dateOnly = 1;
  r.ok = 1;
  return r;
}
static inline uint32_t skUtcEpoch(const SkDt &t) { return (uint32_t)((int64_t)skDays(t.y, t.m, t.d) * 86400 + t.H * 3600 + t.M * 60 + t.S); }
static inline uint32_t skLocalEpoch(int y, int m, int d, int H, int M, int S) {
  struct tm tt; memset(&tt, 0, sizeof(tt));
  tt.tm_year = y - 1900; tt.tm_mon = m - 1; tt.tm_mday = d; tt.tm_hour = H; tt.tm_min = M; tt.tm_sec = S; tt.tm_isdst = -1;
  return (uint32_t)mktime(&tt);
}
static inline uint32_t skEpoch(const SkDt &t) { return t.utc ? skUtcEpoch(t) : skLocalEpoch(t.y, t.m, t.d, t.H, t.M, t.S); }
static inline void skLocalOf(uint32_t ep, int &y, int &m, int &d, int &H, int &M, int &S) {
  time_t tt = (time_t)ep; struct tm l; localtime_r(&tt, &l);
  y = l.tm_year + 1900; m = l.tm_mon + 1; d = l.tm_mday; H = l.tm_hour; M = l.tm_min; S = l.tm_sec;
}
static inline int32_t skLocalDay(uint32_t ep) { int y, m, d, H, M, S; skLocalOf(ep, y, m, d, H, M, S); return skDays(y, m, d); }

struct IcsEvent {
  SkDt st, en;
  char title[48];
  uint32_t uh;
  uint8_t freq, iv, wmask, cancelled, hasRule, monthDay, unsup;       // freq: 1 күн, 2 апта, 3 ай, 4 жыл
  int32_t untilDay, countN;
  int32_t exd[8]; uint8_t nex;
  int32_t recDay;                                                     // RECURRENCE-ID күні (өзгертілген оқиға)
  uint8_t hasRec;
};

struct IcsParser {
  uint32_t nowEp, wFrom, wTo;
  CalEv ev[CAL_MAX];
  int n;
  int32_t ovDay[16]; uint32_t ovUid[16]; int nov;
  char lg[420]; size_t ll; bool nl;
  bool inEv, inAlarm;
  IcsEvent e;
  uint32_t parsed;

  void begin(uint32_t now) {
    nowEp = now; wFrom = now - 900; wTo = now + 48UL * 3600;
    n = 0; nov = 0; ll = 0; nl = false; inEv = false; inAlarm = false; parsed = 0;
    memset(&e, 0, sizeof(e));
  }
  void feed(const uint8_t *p, size_t len) {
    for (size_t i = 0; i < len; i++) {
      char c = (char)p[i];
      if (c == '\r') continue;
      if (c == '\n') { nl = true; continue; }
      if (nl) {
        nl = false;
        if (c == ' ' || c == '\t') continue;                 // бүктелген жолдың жалғасы
        flushLine();
      }
      if (ll < sizeof(lg) - 1) lg[ll++] = c;
    }
  }
  int finish() {
    if (ll) flushLine();
    // өзгертілген оқиғалар қайталанатын оқиғаның сол күнгі данасын алмастырады
    int w = 0;
    for (int i = 0; i < n; i++) {
      bool drop = false;
      if (ev[i].fromRule) {
        int32_t dd = skLocalDay(ev[i].t);
        for (int k = 0; k < nov; k++) if (ovUid[k] == ev[i].uh && ovDay[k] == dd) { drop = true; break; }
      }
      if (!drop) ev[w++] = ev[i];
    }
    n = w;
    for (int i = 1; i < n; i++) {                            // ретке келтіру: күні бойы бірінші, содан уақыт бойынша
      CalEv x = ev[i]; int j = i - 1;
      while (j >= 0 && cmp(ev[j], x) > 0) { ev[j + 1] = ev[j]; j--; }
      ev[j + 1] = x;
    }
    return n;
  }
  static int cmp(const CalEv &a, const CalEv &b) {
    if (a.allDay != b.allDay) return a.allDay ? -1 : 1;
    if (a.t != b.t) return a.t < b.t ? -1 : 1;
    return 0;
  }
  void add(uint32_t t, uint8_t allDay, uint8_t fromRule) {
    CalEv x; memset(&x, 0, sizeof(x));
    x.t = t; x.uh = e.uh; x.allDay = allDay; x.fromRule = fromRule;
    skCopy(x.title, e.title, sizeof(x.title));
    for (int i = 0; i < n; i++) if (ev[i].t == x.t && ev[i].uh == x.uh) return;      // қайталанбасын
    if (n < CAL_MAX) { ev[n++] = x; return; }
    int worst = 0;                                                                    // толса - ең кеш оқиғаны ауыстырамыз
    for (int i = 1; i < n; i++) if (cmp(ev[i], ev[worst]) > 0) worst = i;
    if (cmp(x, ev[worst]) < 0) ev[worst] = x;
  }
  static bool upEq(const char *s, const char *key, size_t kl) {
    for (size_t i = 0; i < kl; i++) { char c = s[i]; if (c >= 'a' && c <= 'z') c -= 32; if (c != key[i]) return false; }
    return true;
  }
  void flushLine() {
    lg[ll] = 0; ll = 0;
    char *colon = nullptr; bool q = false;
    for (char *p = lg; *p; p++) { if (*p == '"') q = !q; else if (*p == ':' && !q) { colon = p; break; } }
    if (!colon) return;
    *colon = 0;
    const char *name = lg, *val = colon + 1;
    size_t nl2 = strcspn(name, ";");
    if (nl2 == 5 && upEq(name, "BEGIN", 5)) {
      if (upEq(val, "VEVENT", 6)) { memset(&e, 0, sizeof(e)); e.iv = 1; inEv = true; inAlarm = false; }
      else if (inEv && upEq(val, "VALARM", 6)) inAlarm = true;
      return;
    }
    if (nl2 == 3 && upEq(name, "END", 3)) {
      if (inEv && upEq(val, "VALARM", 6)) inAlarm = false;
      else if (inEv && upEq(val, "VEVENT", 6)) { inEv = false; finishEvent(); }
      return;
    }
    if (!inEv || inAlarm) return;
    if (nl2 == 7 && upEq(name, "DTSTART", 7)) e.st = skParseDt(val);
    else if (nl2 == 5 && upEq(name, "DTEND", 5)) e.en = skParseDt(val);
    else if (nl2 == 7 && upEq(name, "SUMMARY", 7)) unescape(val, e.title, sizeof(e.title));
    else if (nl2 == 3 && upEq(name, "UID", 3)) e.uh = skHash(val);
    else if (nl2 == 6 && upEq(name, "STATUS", 6)) { if (upEq(val, "CANCELLED", 9)) e.cancelled = 1; }
    else if (nl2 == 5 && upEq(name, "RRULE", 5)) parseRule(val);
    else if (nl2 == 6 && upEq(name, "EXDATE", 6)) {
      const char *p = val;
      while (*p && e.nex < 8) {
        SkDt d = skParseDt(p);
        if (d.ok) e.exd[e.nex++] = dayOf(d);
        const char *c = strchr(p, ',');
        if (!c) break;
        p = c + 1;
      }
    } else if (nl2 == 13 && upEq(name, "RECURRENCE-ID", 13)) {
      SkDt d = skParseDt(val);
      if (d.ok) { e.hasRec = 1; e.recDay = dayOf(d); }
    }
  }
  static int32_t dayOf(const SkDt &d) { return d.utc ? skLocalDay(skUtcEpoch(d)) : skDays(d.y, d.m, d.d); }
  static void unescape(const char *s, char *out, size_t n) {
    size_t o = 0;
    while (*s && o + 3 < n) {
      if (*s == '\\' && s[1]) { s++; out[o++] = (*s == 'n' || *s == 'N') ? ' ' : *s; s++; }
      else { uint8_t ch = (uint8_t)*s++; out[o++] = ch < 0x20 ? ' ' : (char)ch; }       // басқару таңбаларын алып тастау (команда енгізуден қорғау)
    }
    out[o] = 0;
    size_t l = strlen(out);
    if (l) {                                                             // кесілген UTF-8 соңын тазалау
      size_t k = l - 1; while (k > 0 && ((uint8_t)out[k] & 0xC0) == 0x80) k--;
      uint8_t lead = (uint8_t)out[k]; size_t need = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
      if (l - k < need) out[k] = 0;
    }
  }
  void parseRule(const char *v) {
    e.hasRule = 1; e.iv = 1; e.countN = 0; e.untilDay = 0x7FFFFFFF; e.wmask = 0; e.monthDay = 0;
    char buf[160]; skCopy(buf, v, sizeof(buf));
    char *sp1 = nullptr;
    for (char *tok = strtok_r(buf, ";", &sp1); tok; tok = strtok_r(nullptr, ";", &sp1)) {
      char *eq = strchr(tok, '='); if (!eq) continue;
      *eq = 0; const char *k = tok, *x = eq + 1;
      if (!strcmp(k, "FREQ")) {
        e.freq = !strcmp(x, "DAILY") ? 1 : !strcmp(x, "WEEKLY") ? 2 : !strcmp(x, "MONTHLY") ? 3 : !strcmp(x, "YEARLY") ? 4 : 0;
        if (!e.freq) e.unsup = 1;
      } else if (!strcmp(k, "INTERVAL")) { int iv = atoi(x); e.iv = (uint8_t)(iv < 1 ? 1 : iv > 99 ? 99 : iv); }
      else if (!strcmp(k, "COUNT")) e.countN = atoi(x);
      else if (!strcmp(k, "UNTIL")) { SkDt d = skParseDt(x); if (d.ok) e.untilDay = dayOf(d); }
      else if (!strcmp(k, "BYMONTHDAY")) { e.monthDay = (uint8_t)atoi(x); if (strchr(x, ',') || atoi(x) < 1) e.unsup = 1; }
      else if (!strcmp(k, "BYDAY")) {
        static const char *D[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
        char b2[64]; skCopy(b2, x, sizeof(b2));
        char *sp2 = nullptr;
        for (char *d = strtok_r(b2, ",", &sp2); d; d = strtok_r(nullptr, ",", &sp2)) {
          size_t l = strlen(d);
          if (l != 2) { e.unsup = 1; continue; }                // «2TU» сияқты реттік күндер қолдау таппайды
          for (int i = 0; i < 7; i++) if (d[0] == D[i][0] && d[1] == D[i][1]) e.wmask |= (uint8_t)(1 << i);
        }
      } else if (!strcmp(k, "BYSETPOS") || !strcmp(k, "BYMONTH") || !strcmp(k, "BYYEARDAY") || !strcmp(k, "BYWEEKNO")) e.unsup = 1;
    }
  }
  // қайталану ережесі осы күнге сәйкес келе ме (COUNT есепсіз)
  bool hitsDay(int32_t nd, int32_t bd, int by, int bm, int bdom) const {
    if (nd < bd) return false;
    int32_t dd = nd - bd;
    switch (e.freq) {
      case 1: return dd % e.iv == 0;
      case 2: {
        uint8_t mask = e.wmask ? e.wmask : (uint8_t)(1 << skWday(bd));
        if (!(mask & (1 << skWday(nd)))) return false;
        return (skWeekIdx(nd) - skWeekIdx(bd)) % e.iv == 0;
      }
      case 3: {
        int y, m, d; skCivil(nd, y, m, d);
        int dom = e.monthDay ? e.monthDay : bdom;
        if (d != dom) return false;
        return ((y - by) * 12 + (m - bm)) % e.iv == 0;
      }
      case 4: {
        int y, m, d; skCivil(nd, y, m, d);
        if (m != bm || d != bdom) return false;
        return (y - by) % e.iv == 0;
      }
    }
    return false;
  }
  void finishEvent() {
    parsed++;
    if (e.cancelled || !e.st.ok) return;
    if (!e.title[0]) skCopy(e.title, "(атаусыз)", sizeof(e.title));
    bool allDay = e.st.dateOnly;
    int32_t today = skLocalDay(nowEp);
    int32_t wFromDay = skLocalDay(wFrom), wToDay = skLocalDay(wTo);
    uint32_t base = allDay ? skLocalEpoch(e.st.y, e.st.m, e.st.d, 0, 0, 0) : skEpoch(e.st);
    int y, m, d, H, M, S;
    skLocalOf(base, y, m, d, H, M, S);
    int32_t bd = skDays(y, m, d);
    if (e.hasRec) { if (nov < 16) { ovDay[nov] = e.recDay; ovUid[nov] = e.uh; nov++; } }
    if (!e.hasRule || e.hasRec) {
      if (allDay) {
        int32_t ed = e.en.ok ? dayOf(e.en) : bd + 1;                 // DTEND әрқашан қоса есептелмейді
        if (ed <= bd) ed = bd + 1;
        if (bd <= today && today < ed) add(base, 1, 0);
        else if (bd > today && bd <= wToDay) add(base, 1, 0);
      } else if (base >= wFrom && base <= wTo) add(base, 0, 0);
      return;
    }
    if (e.unsup) return;
    for (int32_t nd = wFromDay; nd <= wToDay; nd++) {
      if (nd > e.untilDay) break;
      if (!hitsDay(nd, bd, y, m, d)) continue;
      bool ex = false;
      for (int k = 0; k < e.nex; k++) if (e.exd[k] == nd) ex = true;
      if (ex) continue;
      if (e.countN > 0) {                                                // COUNT: басынан осы күнге дейін санаймыз
        int c = 0; int32_t lim = nd - bd; if (lim > 20000) continue;
        for (int32_t k = bd; k <= nd; k++) if (hitsDay(k, bd, y, m, d)) c++;
        if (c > e.countN) continue;
      }
      int ny, nm, nd2; skCivil(nd, ny, nm, nd2);
      uint32_t t = allDay ? skLocalEpoch(ny, nm, nd2, 0, 0, 0) : skLocalEpoch(ny, nm, nd2, H, M, S);
      if (allDay) { if (nd == today) add(t, 1, 1); }
      else if (t >= wFrom && t <= wTo) add(t, 0, 1);
    }
  }
};

// ---------- валюта бағамы: open.er-api.com JSON ----------
static inline bool skJsonNum(const char *js, const char *key, float &out) {
  char pat[16]; snprintf(pat, sizeof(pat), "\"%s\":", key);
  const char *p = strstr(js, pat);
  if (!p) return false;
  p += strlen(pat);
  char *end = nullptr;
  double v = strtod(p, &end);
  if (end == p || !(v > 0)) return false;
  out = (float)v;
  return true;
}
// USD негізінде: 1 USD = KZT, 1 EUR = KZT/EUR, 1 RUB = KZT/RUB
static inline bool skParseRates(const char *js, float &usd, float &eur, float &rub) {
  const char *r = strstr(js, "\"rates\"");
  if (!r) return false;
  float k = 0, e = 0, u = 0;
  if (!skJsonNum(r, "KZT", k) || !skJsonNum(r, "EUR", e) || !skJsonNum(r, "RUB", u)) return false;
  usd = k; eur = k / e; rub = k / u;
  return true;
}
