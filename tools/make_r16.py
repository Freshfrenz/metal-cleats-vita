#!/usr/bin/env python3
"""Ready-to-upload copies of the sprite sheets: data/sprites/<look>.r16 next to each
<look>.png, in the RGBA5551 format the game uploads (gfx.cpp load_texture). Loading
one is a plain read instead of a PNG decode, which on the Vita took most of the
loading time of a level. Run after any change to data/sprites/*.png.

    python3 tools/make_r16.py [data/sprites]

File: "R16\\0", width and height (32-bit little endian), then width*height 16-bit
little endian pixels: red 5 bits, green 5, blue 5, alpha 1 (alpha >= 128).
"""
import glob
import os
import struct
import sys

from PIL import Image

def write_r16(png):
    """The .r16 next to one sprite sheet PNG."""
    import numpy as np
    im = np.asarray(Image.open(png).convert("RGBA"), dtype=np.uint32)
    h, w = im.shape[:2]
    c5 = lambda v: (v * 31 + 127) // 255
    v = (c5(im[..., 0]) << 11) | (c5(im[..., 1]) << 6) | (c5(im[..., 2]) << 1) | (im[..., 3] >= 128)
    with open(png[:-4] + ".r16", "wb") as f:
        f.write(b"R16\0" + struct.pack("<II", w, h))
        f.write(v.astype("<u2").tobytes())


if __name__ == "__main__":
    folder = sys.argv[1] if len(sys.argv) > 1 else "data/sprites"
    pngs = sorted(glob.glob(os.path.join(folder, "*.png")))
    for png in pngs:
        write_r16(png)
    print("r16:", len(pngs), "sheets")
