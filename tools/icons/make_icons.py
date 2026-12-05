#!/usr/bin/env python3
"""sheet.png (5x4 белгіше парағы) -> src/EyePet/AppIcons.h (60x60 RGB565). Қолдану: python3 tools/icons/make_icons.py"""
import sys, os
from PIL import Image
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
im = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "sheet.png")).convert("RGB")
a = np.asarray(im).astype(int)
mask = a.sum(axis=2) > 36                     # қара емес пиксельдер
def runs(v, gap=8):
    idx = np.where(v)[0]; out = []; s = p = idx[0]
    for i in idx[1:]:
        if i - p > gap: out.append((s, p)); s = i
        p = i
    out.append((s, p)); return out
cols = runs(mask.any(axis=0)); rows = runs(mask.any(axis=1))
assert len(cols) == 5 and len(rows) == 4, (cols, rows)
S = 60
# APP тізімі Ui.h-тағы реттен ерекшеленеді: парақ реті -> қолданба аты
NAMES = ["TORCH", "CALC", "SW", "CLOCK", "WEATHER", "FOCUS", "TIMER", "BREATHE", "GAME", "STATS", "CARD", "SYSTEM", "SENSOR", "SETTINGS", "WIFI", "UPDATE", "STEPS", "ALARM", "NOTES", "PAW"]
USE = 16                                       # алғашқы 16 қолданылады, қалғаны болашаққа
out = ["// AppIcons.h - автоматты жасалған (tools/icons/make_icons.py). Өңдеме.", "#pragma once", "#include <stdint.h>", "#define APPICON_S %d" % S, ""]
for k in range(USE):
    r, c = divmod(k, 5)
    x0, x1 = cols[c]; y0, y1 = rows[r]
    t = im.crop((x0, y0, x1 + 1, y1 + 1)).resize((S, S), Image.LANCZOS)
    p = np.asarray(t).astype(int)
    v = ((p[..., 0] >> 3) << 11) | ((p[..., 1] >> 2) << 5) | (p[..., 2] >> 3)
    out.append("static const uint16_t APPICON_%s[%d] = {" % (NAMES[k], S * S))
    flat = v.flatten()
    for i in range(0, len(flat), 24): out.append("  " + ",".join("0x%04X" % q for q in flat[i:i + 24]) + ",")
    out.append("};")
open(os.path.join(ROOT, "src", "EyePet", "AppIcons.h"), "w").write("\n".join(out) + "\n")
print("OK", len(cols), len(rows), os.path.getsize(os.path.join(ROOT, "src", "EyePet", "AppIcons.h")) // 1024, "KB")
