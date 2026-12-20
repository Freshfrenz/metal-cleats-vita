#!/usr/bin/env python3
"""Notes, objectives and Bram's messages for one level, as tab separated text.
   python3 tools/convert_text.py <MetalCleats2 root> <level number> <out file>
Lines: N id title body | O id title | C id title | L id who text | Q text"""
import sys, json, os
root, num, out = sys.argv[1], sys.argv[2], sys.argv[3]
d = os.path.join(root, "data")
notes = json.load(open(os.path.join(d, "notes.json")))
objs = json.load(open(os.path.join(d, "objectives.json"))).get("level_%s" % num, {})
dia = json.load(open(os.path.join(d, "dialogue", "level_%s.json" % num)))
esc = lambda t: str(t).replace("\t", " ").replace("\n", "\\n")
os.makedirs(os.path.dirname(out), exist_ok=True)
with open(out, "w") as f:
    for nid, n in notes.items():
        if nid.startswith("l%s_" % num):
            f.write("N\t%s\t%s\t%s\n" % (nid, esc(n.get("title", "")), esc(n.get("body", ""))))
    for oid, o in objs.items():
        f.write("O\t%s\t%s\n" % (oid, esc(o.get("title", ""))))
    for cid, c in dia.get("conversations", {}).items():
        f.write("C\t%s\t%s\n" % (cid, esc(c.get("title", ""))))
        for who, text in c.get("lines", []):
            f.write("L\t%s\t%s\t%s\n" % (cid, who, esc(text)))
    for q in dia.get("caught_quips", {}).get("level_%s" % num, []):
        f.write("Q\t%s\n" % esc(q))
print("text written", out)
