#!/usr/bin/env python3
"""Bakes the UI font into one texture: every printable ASCII character at a
few pixel sizes, white with a dark outline, so text is sharp on the Vita at
its own 960x544 and never scaled much.
   python3 tools/make_font.py <font.ttf> data/ui/font
Writes font.png and font.txt ("S size ascent cap line outlined" per size, then
"G size code x y w h xoff yoff advance" per glyph)."""
import sys
from PIL import Image, ImageDraw, ImageFont

src, out = sys.argv[1], sys.argv[2]
SIZES = [13, 15, 17, 19, 21, 24, 27, 31, 36, 42, 52]
W = 1024
atlas = Image.new("RGBA", (W, 2048), (0, 0, 0, 0))
lines = []
x = y = 0
row_h = 0
# Two sets: outlined for light text over the world, plain for dark text on light panels.
for outlined, size in [(1, sz) for sz in SIZES] + [(0, sz) for sz in SIZES if sz <= 27]:
    f = ImageFont.truetype(src, size)
    stroke = (1 if size < 20 else 2) if outlined else 0
    asc, desc = f.getmetrics()
    cap = f.getbbox("H")[3] - f.getbbox("H")[1]
    lines.append(f"S {size} {asc} {cap} {asc + desc} {outlined}")
    for code in range(32, 127):
        ch = chr(code)
        adv = f.getlength(ch)
        box = f.getbbox(ch, stroke_width=stroke)
        gw, gh = box[2] - box[0], box[3] - box[1]
        if ch == " " or gw <= 0:
            lines.append(f"G {size} {code} 0 0 0 0 0 0 {adv:.2f}")
            continue
        if x + gw + 2 > W:
            x = 0; y += row_h + 2; row_h = 0
        g = Image.new("RGBA", (gw, gh), (0, 0, 0, 0))
        ImageDraw.Draw(g).text((-box[0], -box[1]), ch, font=f, fill=(255, 255, 255, 255),
                               stroke_width=stroke, stroke_fill=(16, 14, 18, 230))
        atlas.paste(g, (x, y))
        lines.append(f"G {size} {code} {x} {y} {gw} {gh} {box[0]} {box[1]} {adv:.2f}")
        x += gw + 2
        row_h = max(row_h, gh)
y += row_h + 2
h = 1
while h < y: h *= 2
atlas.crop((0, 0, W, h)).save(out + ".png")
open(out + ".txt", "w").write("\n".join(lines) + "\n")
print("font", W, h)
