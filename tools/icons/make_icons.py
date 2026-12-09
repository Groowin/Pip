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
USE = 18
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

# --- Қосымша белгішелер (сурет парағында жоқ): көмекші (микрофон + төрт түсті нүкте) және шақыру сөзі (дыбыс толқыны)
from PIL import ImageDraw, ImageFilter
def tile(base, glow):
    N = 480
    im = Image.new("RGB", (N, N), (0, 0, 0))
    m = Image.new("L", (N, N), 0)
    ImageDraw.Draw(m).rounded_rectangle((18, 18, N - 18, N - 18), 104, fill=255)
    g = Image.new("RGB", (N, N))
    gd = ImageDraw.Draw(g)
    for y in range(N):
        k = y / N
        gd.line((0, y, N, y), fill=tuple(int(base[i] * (1 - k) + glow[i] * 0.35 * k) for i in range(3)))
    im.paste(g, mask=m)
    ed = Image.new("L", (N, N), 0)
    ImageDraw.Draw(ed).rounded_rectangle((18, 18, N - 18, N - 18), 104, outline=255, width=7)
    im.paste(Image.new("RGB", (N, N), glow), mask=ed.point(lambda v: int(v * 0.55)))
    return im
def to565(im):
    t = im.resize((S, S), Image.LANCZOS)
    p = np.asarray(t).astype(int)
    return (((p[..., 0] >> 3) << 11) | ((p[..., 1] >> 2) << 5) | (p[..., 2] >> 3)).flatten()
def icon_assist():
    im = tile((18, 22, 34), (120, 160, 255)); d = ImageDraw.Draw(im)
    d.rounded_rectangle((200, 120, 280, 280), 40, fill=(245, 247, 250))
    d.arc((158, 190, 322, 354), 20, 160, fill=(245, 247, 250), width=16)
    d.line((240, 340, 240, 380), fill=(245, 247, 250), width=16)
    d.line((200, 382, 280, 382), fill=(245, 247, 250), width=16)
    for i, c in enumerate([(66, 133, 244), (234, 67, 53), (251, 188, 5), (52, 168, 83)]):
        x = 156 + i * 56; d.ellipse((x - 20, 62, x + 20, 102), fill=c)
    return im
def icon_wake():
    im = tile((30, 14, 40), (200, 110, 255)); d = ImageDraw.Draw(im)
    hs = [60, 120, 190, 250, 190, 120, 60]; cols = [(255, 120, 200), (230, 120, 240), (190, 130, 255), (150, 160, 255), (190, 130, 255), (230, 120, 240), (255, 120, 200)]
    for i, h in enumerate(hs):
        x = 96 + i * 48; d.rounded_rectangle((x - 14, 240 - h // 2, x + 14, 240 + h // 2), 14, fill=cols[i])
    return im
def icon_cal():
    im = tile((20, 22, 30), (255, 120, 90)); d = ImageDraw.Draw(im)
    d.rounded_rectangle((96, 110, 384, 370), 36, fill=(245, 247, 250))
    d.rounded_rectangle((96, 110, 384, 190), 36, fill=(255, 92, 76)); d.rectangle((96, 150, 384, 190), fill=(255, 92, 76))
    d.rounded_rectangle((152, 84, 176, 140), 12, fill=(60, 60, 70)); d.rounded_rectangle((304, 84, 328, 140), 12, fill=(60, 60, 70))
    for r in range(3):
        for c in range(4):
            x = 138 + c * 66; y = 222 + r * 46
            if r == 1 and c == 2: d.ellipse((x - 22, y - 22, x + 22, y + 22), fill=(255, 92, 76))
            else: d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=(150, 156, 168))
    return im
for nm, fn in (("ASSIST", icon_assist), ("WAKE", icon_wake), ("CAL", icon_cal)):
    flat = to565(fn())
    out.append("static const uint16_t APPICON_%s[%d] = {" % (nm, S * S))
    for i in range(0, len(flat), 24): out.append("  " + ",".join("0x%04X" % q for q in flat[i:i + 24]) + ",")
    out.append("};")
open(os.path.join(ROOT, "src", "EyePet", "AppIcons.h"), "w").write("\n".join(out) + "\n")
print("OK", len(cols), len(rows), os.path.getsize(os.path.join(ROOT, "src", "EyePet", "AppIcons.h")) // 1024, "KB")
