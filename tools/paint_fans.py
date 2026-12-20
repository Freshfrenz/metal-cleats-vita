#!/usr/bin/env python3
"""Supporter outfits for the crowds (level 3): everyday clothes instead of kits,
and polo shirts for the club staff walking the corridors of level 4.

    python3 tools/paint_fans.py <Godot project with assets/characters/base>

Uses the painter of the Godot project (tools/paint_outfits.py) and adds two
things it does not have: a scarf round the neck and long sleeves in a second
colour. Writes assets/characters/outfits/fan_*_albedo.png and _normal.png into
that project, ready for tools/render_fans.gd.
"""
import importlib.util
import sys
from pathlib import Path

import numpy as np
from PIL import Image

root = Path(sys.argv[1])
spec = importlib.util.spec_from_file_location("paint_outfits", root / "tools" / "paint_outfits.py")
po = importlib.util.module_from_spec(spec)
spec.loader.exec_module(po)
c = po.c

JEANS = c(0.2, 0.3, 0.5)
DARK_JEANS = c(0.11, 0.15, 0.26)
BLACK = c(0.07, 0.07, 0.08)
CHINO = c(0.66, 0.58, 0.42)
GREY = c(0.45, 0.46, 0.48)
WHITE_SHOE = c(0.92, 0.92, 0.9)
BROWN_SHOE = c(0.3, 0.19, 0.1)
CLUB_RED = c(0.82, 0.07, 0.1)


def outfit(skin, top, sleeves, legs, shoes, **extra):
    o = {"skin_tint": skin, "torso": top, "upperarm": top, "forearm": sleeves,
         "pelvis": legs, "thigh": legs, "calf": legs, "foot": shoes}
    o.update(extra)
    return o


# name: (outfit rules, scarf colours or None)
FANS = {
    # Home shirt, jeans, red and white scarf.
    "fan_shirt": (outfit(1.0, CLUB_RED, "skin", JEANS, WHITE_SHOE, collar=c(0.95, 0.95, 0.93)), (CLUB_RED, c(0.95, 0.95, 0.93))),
    # Navy winter coat over grey trousers.
    "fan_winter": (outfit(0.62, c(0.1, 0.13, 0.25), c(0.1, 0.13, 0.25), GREY, BROWN_SHOE, hem=c(0.07, 0.09, 0.18), torso_low=0.86), (CLUB_RED, c(0.95, 0.95, 0.93))),
    # Grey hoodie and black joggers.
    "fan_hoodie": (outfit(1.08, c(0.55, 0.56, 0.58), c(0.55, 0.56, 0.58), BLACK, WHITE_SHOE, collar=c(0.45, 0.46, 0.48)), None),
    # Green rain jacket and chinos.
    "fan_rain": (outfit(0.85, c(0.2, 0.42, 0.3), c(0.2, 0.42, 0.3), CHINO, BROWN_SHOE, torso_low=0.84, hem=c(0.15, 0.32, 0.22)), None),
    # White polo, chinos.
    "fan_polo": (outfit(0.75, c(0.93, 0.93, 0.92), "skin", CHINO, BROWN_SHOE, collar=c(0.1, 0.13, 0.25)), None),
    # Away fan: sky blue shirt, dark jeans, blue and white scarf.
    "fan_away": (outfit(1.12, c(0.42, 0.66, 0.9), "skin", DARK_JEANS, WHITE_SHOE), (c(0.12, 0.25, 0.6), c(0.95, 0.95, 0.93))),
    # Black leather jacket, dark jeans, red scarf.
    "fan_leather": (outfit(0.95, c(0.09, 0.08, 0.08), c(0.09, 0.08, 0.08), DARK_JEANS, BLACK), (CLUB_RED, CLUB_RED)),
    # Burgundy bomber jacket, black trousers.
    "fan_bomber": (outfit(0.55, c(0.45, 0.1, 0.14), c(0.45, 0.1, 0.14), BLACK, WHITE_SHOE, hem=c(0.12, 0.12, 0.12), torso_low=0.9), None),
    # Visiting supporters: yellow shirt with black collar, yellow and black scarf.
    "fan_yellow": (outfit(0.7, c(0.98, 0.8, 0.12), "skin", JEANS, BLACK, collar=c(0.08, 0.08, 0.08)), (c(0.98, 0.8, 0.12), c(0.08, 0.08, 0.08))),
    # Club staff for the corridors of level 4: red polo with white collar, and navy polo.
    "staff_red": (outfit(0.9, c(0.78, 0.07, 0.1), "skin", BLACK, BLACK, collar=c(0.95, 0.95, 0.93)), None),
    "staff_navy": (outfit(0.6, c(0.1, 0.14, 0.3), "skin", c(0.25, 0.26, 0.28), BLACK, collar=c(0.78, 0.07, 0.1)), None),
}


def add_scarf(albedo, region_map, y_map, ax_map, cols):
    """A knitted band round the neck, in stripes of two colours, with an end hanging on the chest."""
    a = albedo.astype(np.float32) / 255.0
    trunk = (region_map == po.TORSO) | (region_map == po.HEAD)
    band = trunk & (y_map > 1.43) & (y_map < 1.57) & (ax_map < 0.15)
    hang = (region_map == po.TORSO) & (y_map > 1.3) & (y_map <= 1.43) & (ax_map > 0.05) & (ax_map < 0.09)
    sel = band | hang
    stripe = (np.floor(y_map * 16).astype(np.int32) % 2) == 0
    col = np.where(stripe[..., None], cols[0], cols[1])
    a[sel] = col[sel] * 0.95
    return (np.clip(a, 0, 1) * 255).astype(np.uint8)


def main():
    out_dir = root / "assets" / "characters" / "outfits"
    pos, uv, regions, tris, color_path, normal_path = po.load_body(root / "assets/characters/base/Superhero_Male_FullBody.gltf")
    region_map, y_map, ax_map = po.rasterise(pos, uv, regions, tris, po.SIZE)
    base_rgb = np.asarray(Image.open(color_path).convert("RGB").resize((po.SIZE, po.SIZE), Image.LANCZOS))
    base_n = np.asarray(Image.open(normal_path).convert("RGB").resize((po.SIZE, po.SIZE), Image.LANCZOS))
    for name, (rules, scarf) in FANS.items():
        albedo, normal = po.paint(rules, base_rgb, base_n, region_map, y_map, ax_map)
        if scarf:
            albedo = add_scarf(albedo, region_map, y_map, ax_map, scarf)
        Image.fromarray(albedo).save(out_dir / f"{name}_albedo.png")
        Image.fromarray(normal).resize((po.NORMAL_SIZE, po.NORMAL_SIZE), Image.LANCZOS).save(out_dir / f"{name}_normal.png")
        print("painted", name)


main()
