// LinkUtil.h - Arduino-ға тәуелсіз кішкентай функциялар (компьютерде тексеруге болады).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

// UTC-ден ығысу (минут) -> POSIX TZ жолы. Мысалы: +300 -> "<+05>-5", +330 -> "<+0530>-5:30", -210 -> "<-0330>3:30".
static inline void tzFromOffset(int offMin, char *out, size_t n) {
  int a = offMin < 0 ? -offMin : offMin;
  int h = a / 60, m = a % 60;
  char sg = offMin < 0 ? '-' : '+';
  char lbl[16];
  if (m) snprintf(lbl, sizeof(lbl), "<%c%02d%02d>", sg, h, m);
  else   snprintf(lbl, sizeof(lbl), "<%c%02d>", sg, h);
  if (offMin == 0)      snprintf(out, n, "%s0", lbl);
  else if (m == 0)      snprintf(out, n, "%s%s%d", lbl, offMin > 0 ? "-" : "", h);
  else                  snprintf(out, n, "%s%s%d:%02d", lbl, offMin > 0 ? "-" : "", h, m);
}

// WMO ауа райы коды (Open-Meteo) -> 0 ашық, 1 бұлтты, 2 жаңбыр, 3 қар, 4 тұман
static inline uint8_t wxKindFromCode(int c) {
  if (c == 0 || c == 1) return 0;
  if (c == 2 || c == 3) return 1;
  if (c == 45 || c == 48) return 4;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return 3;
  if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82) || (c >= 95 && c <= 99)) return 2;
  return 1;
}

// HEX жол -> байттар. Қайтарады: жазылған байт саны, қате болса -1. "-" бос мәнді білдіреді.
static inline int hexDecode(const char *s, size_t len, uint8_t *out, size_t cap) {
  if (len == 1 && s[0] == '-') return 0;
  if (len % 2) return -1;
  size_t n = len / 2;
  if (n > cap) return -1;
  for (size_t i = 0; i < n; i++) {
    int v[2];
    for (int k = 0; k < 2; k++) {
      char c = s[i * 2 + k];
      if (c >= '0' && c <= '9') v[k] = c - '0';
      else if (c >= 'A' && c <= 'F') v[k] = c - 'A' + 10;
      else if (c >= 'a' && c <= 'f') v[k] = c - 'a' + 10;
      else return -1;
    }
    out[i] = (uint8_t)((v[0] << 4) | v[1]);
  }
  return (int)n;
}
