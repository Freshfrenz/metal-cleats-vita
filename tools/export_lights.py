#!/usr/bin/env python3
"""Copies the OmniLight3D lamps of a Godot level into the level's .env file as
"light x y z r g b energy range" lines, and the Sun as "sun x y z energy" (the direction\ntowards it, for the shadows). Old light and sun lines are replaced.
The Vita draws no real lights: the engine turns these into glowing pools on
the floor, a halo round the lamp and the colour of the room (game.cpp).

    python3 tools/export_lights.py <level .tscn> data/levels/levelN.env
"""
import re
import sys

tscn, env = sys.argv[1], sys.argv[2]
text = open(tscn).read()

nodes = []   # (name, type, parent, props)
for block in re.split(r"\n(?=\[)", text):
    m = re.match(r'\[node name="([^"]+)"(?: type="([^"]+)")?(?: parent="([^"]*)")?', block)
    if not m:
        continue
    props = {}
    for line in block.split("\n")[1:]:
        if " = " in line:
            k, v = line.split(" = ", 1)
            props[k.strip()] = v.strip()
    nodes.append((m.group(1), m.group(2), m.group(3), props))


def origin(props):
    t = props.get("transform")
    if not t:
        return (0.0, 0.0, 0.0)
    v = [float(x) for x in re.findall(r"-?[\d.]+(?:e-?\d+)?", t.split("(", 1)[1])]
    return (v[9], v[10], v[11])


# Global position by walking the parents (rotation of parents is ignored: the
# light groups are plain Node3D holders).
by_path = {}
for name, typ, parent, props in nodes:
    path = name if parent in (None, ".") else (parent + "/" + name)
    if parent is None:
        path = "."
    by_path[path] = (parent, props)


def global_pos(path):
    x = y = z = 0.0
    while path and path != ".":
        parent, props = by_path[path]
        ox, oy, oz = origin(props)
        x, y, z = x + ox, y + oy, z + oz
        path = parent
    return x, y, z


lines = []
for name, typ, parent, props in nodes:
    if typ != "OmniLight3D":
        continue
    path = name if parent == "." else parent + "/" + name
    x, y, z = global_pos(path)
    col = [float(v) for v in re.findall(r"-?[\d.]+", props.get("light_color", "Color(1, 1, 1, 1)").split("(", 1)[1])][:3]
    energy = float(props.get("light_energy", "1.0"))
    rng = float(props.get("omni_range", "5.0"))
    lines.append("light %f %f %f %f %f %f %f %f" % (x, y, z, col[0], col[1], col[2], energy, rng))

# The sun: the direction towards it (its basis z), for the shadows.
for name, typ, parent, props in nodes:
    if typ == "DirectionalLight3D" and name == "Sun" and "transform" in props:
        t = [float(x) for x in re.findall(r"-?[\d.]+(?:e-?\d+)?", props["transform"].split("(", 1)[1])]
        energy = float(props.get("light_energy", "1.0"))
        lines.append("sun %f %f %f %f" % (t[2], t[5], t[8], energy))

old = [l for l in open(env).read().split("\n") if l.strip() and not l.startswith(("light ", "sun "))]
open(env, "w").write("\n".join(old + lines) + "\n")
print(env, len(lines), "lights")
