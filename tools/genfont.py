#!/usr/bin/env python3
"""Inter қарпінен қазақша/латынша антиалиасты (8 бит) қаріп кестесін жасайды -> src/EyePet/KzFont.h
Іске қосу: python3 tools/genfont.py   (Inter-Medium.otf жолын FONT орнатады)"""
from PIL import Image, ImageDraw, ImageFont
import sys, os
FONT = os.environ.get("FONT", "/usr/share/fonts/opentype/inter/Inter-Medium.otf")
SIZES = {"S": 17, "M": 26, "L": 40}
chars = " 0123456789.,:;!?-+%°/()'\"…·"
chars += "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
chars += "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя"
chars += "ӘәҒғҚқҢңӨөҰұҮүҺһІі"
cps = sorted(set(ord(c) for c in chars))
out = ["// KzFont.h - tools/genfont.py жасаған. Қолмен өзгертпеңіз.", "#pragma once", "#include <stdint.h>",
       "struct KzGlyph { uint16_t cp; uint8_t w, h; int8_t xo, yo; uint8_t adv; uint32_t off; };",
       "struct KzFontT { const KzGlyph *g; uint16_t n; const uint8_t *bm; uint8_t asc, lh; };"]
for name, px in SIZES.items():
    f = ImageFont.truetype(FONT, px)
    asc, desc = f.getmetrics()
    glyphs, data = [], bytearray()
    for cp in cps:
        ch = chr(cp)
        adv = int(round(f.getlength(ch)))
        if ch == " ":
            glyphs.append((cp, 0, 0, 0, 0, adv, len(data))); continue
        x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
        w, h = x1 - x0, y1 - y0
        if w <= 0 or h <= 0:
            glyphs.append((cp, 0, 0, 0, 0, adv, len(data))); continue
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255, anchor="ls")
        glyphs.append((cp, w, h, x0, y0, adv, len(data)))   # yo: базалық сызықтан жоғарғы жиекке (теріс = жоғары)
        data += im.tobytes()
    out.append(f"static const KzGlyph KZG_{name}[] = {{")
    for g in glyphs: out.append("  {%d,%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const uint8_t KZB_{name}[] = {{")
    for i in range(0, len(data), 32): out.append("  " + ",".join(str(b) for b in data[i:i+32]) + ",")
    out.append("};")
    out.append(f"static const KzFontT KZ_{name} = {{KZG_{name}, {len(glyphs)}, KZB_{name}, {asc}, {asc+desc}}};")
    print(name, px, "glyphs", len(glyphs), "bytes", len(data), file=sys.stderr)
open("src/EyePet/KzFont.h", "w").write("\n".join(out) + "\n")
