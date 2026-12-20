#!/usr/bin/env python3
"""Converts the textures a level uses to small PNGs for the Vita.
   python3 tools/convert_textures.py <MetalCleats2 root> <list .tex> <out dir>
Tiling surfaces become 128x128, club art and car skins at most 512 / 128."""
import sys, os, hashlib
from PIL import Image
root, lst, out = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs(out, exist_ok=True)
EXPOSURE = 1.25
for line in open(lst):
    p = line.strip()
    if not p:
        continue
    src = os.path.join(root, p.replace("res://", ""))
    im = Image.open(src).convert("RGBA")
    if "club_atlas" in p:
        size = 512
    elif "/textures/" in p or "/props/" in p:
        size = 128
    else:
        size = 128
    w, h = im.size
    s = min(1.0, size / max(w, h))
    im = im.resize((max(8, int(w * s)), max(8, int(h * s))), Image.LANCZOS)
    # The original's sun is much brighter than 1.0 with tone mapping on top;
    # fixed function colours stop at 1.0, so the exposure goes into the texture.
    if "club_atlas" not in p:
        r, g, b, a = im.split()
        lut = [min(255, int(255 * ((v / 255.0) ** 0.85) * EXPOSURE)) for v in range(256)]
        im = Image.merge("RGBA", (r.point(lut), g.point(lut), b.point(lut), a))
    name = p.replace("res://", "").replace("/", "_").rsplit(".", 1)[0] + ".png"
    im.save(os.path.join(out, name))
    print(name, im.size)
