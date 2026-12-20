#!/usr/bin/env python3
"""Scales character sheets down for the Vita: 94 px bodies become 64 px.
   python3 tools/convert_sprites.py <MetalCleats2 root> <out dir> <look> [look ...]
Each cell is scaled on its own so neighbours never bleed into each other."""
import sys, os, json
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_r16 import write_r16
root, out, looks = sys.argv[1], sys.argv[2], sys.argv[3:]
SCALE = 64 / 94
os.makedirs(out, exist_ok=True)
src_dir = os.path.join(root, "assets/characters/sprites")
# Milan's own sheets with the extra climb clip (tools/render_climb.gd) win over the originals.
extra_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sprite_src")
for look in looks:
    d = extra_dir if os.path.exists(os.path.join(extra_dir, look + ".json")) else src_dir
    meta = json.load(open(os.path.join(d, look + ".json")))
    sheet = Image.open(os.path.join(d, look + ".png")).convert("RGBA")
    cw, ch = meta["cell"]
    cols = meta["cols"]
    rows = sheet.height // ch
    nw, nh = round(cw * SCALE), round(ch * SCALE)
    outimg = Image.new("RGBA", (nw * cols, nh * rows), (0, 0, 0, 0))
    for r in range(rows):
        for c in range(cols):
            cell = sheet.crop((c * cw, r * ch, (c + 1) * cw, (r + 1) * ch))
            if cell.getbbox() is None:
                continue
            small = cell.resize((nw, nh), Image.BOX)
            # Crisp edges: alpha is either in or out, like pixel art.
            a = small.getchannel("A").point(lambda v: 255 if v > 110 else 0)
            small.putalpha(a)
            outimg.paste(small, (c * nw, r * nh))
    outimg.save(os.path.join(out, look + ".png"))
    # The ready-to-upload copy the game loads (tools/make_r16.py).
    write_r16(os.path.join(out, look + ".png"))
    m = dict(meta)
    m["cell"] = [nw, nh]
    m["baseline"] = round(meta["baseline"] * SCALE)
    m["ground"] = [round(g * SCALE) for g in meta["ground"]]
    m["body_px"] = 64
    json.dump(m, open(os.path.join(out, look + ".json"), "w"))
    # Plain text for the engine: cell, cols, ground per direction, then clips.
    with open(os.path.join(out, look + ".meta"), "w") as f:
        f.write("%d %d %d\n" % (nw, nh, cols))
        f.write(" ".join(str(g) for g in m["ground"]) + "\n")
        for name, c in meta["clips"].items():
            f.write("%s %d %f %d %s\n" % (name, c["frames"], c["length"], 1 if c["loop"] else 0, " ".join(str(x) for x in c["start"])))
    print(look, outimg.size)
