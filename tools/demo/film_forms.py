"""Landforms and confidence for the film: outputs of the program -> one .npz. Nothing is found or judged here but one rule:
a form is drawn as sure only if a sounding tells its height and a charted isobath goes round it; else as weak.
Suppressed and ambiguous forms are left out.

usage: film_forms.py CHART SCENE.npz FORMS.txt PAIRS.txt THALWEGS SURFACE.glb OUT.npz
  FORMS     landform_object_probe --gate --chart CHART
  PAIRS     isobath_channel_probe --chart CHART --out PAIRS.txt
  THALWEGS  leadline densify CHART out 5 10 --uniform -> out.thalwegs
  SURFACE   leadline export CHART out --format glb -> out.surface.glb
"""
import json
import os
import struct
import sys

import numpy as np
import shapely

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from chartio import parse_chart  # noqa: E402

chart_path, scene, forms, pairs, lines, glb, out = sys.argv[1:]
chart, D = parse_chart(chart_path), np.load(scene)
k = np.array([chart["scaleX"], chart["scaleY"]])
v, f = D["v_naive"], D["f_naive"]
middle = shapely.points(v[f][:, :, :2].mean(1))
closed = lambda p: np.stack([p, np.roll(p, -1, 0)], 1)

# banks and pits
objects, rings, tops = {}, {}, {}
for w in map(str.split, open(forms)):
    if w[0] == "OBJECT":
        objects[int(w[1])] = dict(x.split("=", 1) for x in w[2:])
    elif w[0] == "RING":
        rings.setdefault(int(w[1]), []).append([int(w[2]), int(w[3])])
    elif w[0] == "ANCHOR":
        tops[int(w[1])] = [int(w[2]) / k[0], int(w[3]) / k[1], float(w[4])]
spots, seg, owner, tint = [], [], [], np.zeros((len(f), 3), "f4")  # tint: channel, bank, pit
for i, o in objects.items():
    if o["kind"] not in ("Bank", "Pit") or o["state"] not in ("Anchored", "Candidate"):
        continue
    pit, weak = o["kind"] == "Pit", i not in rings or i not in tops or o["state"] != "Anchored"
    ring = np.array(rings[i]) / k if i in rings else None
    x, y, z = tops[i] if i in tops else [*ring.mean(0), float(o["level"])]
    if ring is not None:
        s = closed(ring)
        owner += [len(spots)] * len(s)
        seg.append(np.concatenate([s, np.full((len(s), 2, 1), -float(o["level"]))], -1))
        tint[shapely.contains(shapely.Polygon(ring), middle), 2 if pit else 1] = .45 if weak else 1
    spots.append([x, y, z, pit, weak])
    print("Pit " if pit else "Bank", "weak" if weak else "sure", round(x), round(y), f"{z:g} m", "ring" if ring is not None else "no ring")

# channels: all water that belongs to one and that the chart's depths name, and the lines
rows = [w.split() for w in open(pairs) if not w.startswith("#")]
shown = {w[1] for w in rows if w[0] == "PAIR" and int(w[16]) >= 0}
for i in shown:
    ring = np.array([[int(w[2]), int(w[3])] for w in rows if w[0] == "RINGPT" and w[1] == i]) / k
    tint[shapely.contains(shapely.make_valid(shapely.Polygon(ring)), middle), 0] = 1
    print("channel: ring of", len(ring), "points")
rows, i, path = [w.split() for w in open(lines) if not w.startswith("#")], 0, []
while i < len(rows):
    n = int(rows[i][1])
    p = np.array(rows[i + 1:i + 1 + n], float)
    for a, b in zip(p, p[1:]):  # weak: only the shape of the water tells the line
        path.append([*a[:2], *b[:2], a[3] == 2 or rows[i][2] != "0"])
    i += 1 + n

# confidence of the exported surface; its vertices are those of the scene
b = open(glb, "rb").read()
n = struct.unpack("<I", b[12:16])[0]
j = json.loads(b[20:20 + n])


def values(i):
    a = j["accessors"][i]
    at = 28 + n + j["bufferViews"][a["bufferView"]].get("byteOffset", 0) + a.get("byteOffset", 0)
    return np.frombuffer(b, {5126: "<f4", 5121: "u1", 5125: "<u4"}[a["componentType"]], a["count"] * (3 if a["type"] == "VEC3" else 1), at)


prim = j["meshes"][0]["primitives"][0]
p = values(prim["attributes"]["POSITION"]).reshape(-1, 3)
assert len(p) == len(D["v_on"]) and np.abs(p * [1, -1, -1] - D["v_on"][:, [0, 2, 1]]).max() < .01, "another surface"
t, kind = values(prim["indices"]).reshape(-1, 3), values(prim["extras"]["faceEvidence"])
u, w = p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]
area = np.abs(u[:, 0] * w[:, 2] - u[:, 2] * w[:, 0]) / 2
for c, name in enumerate(prim["extras"]["evidenceClasses"][:3]):
    print(f"{name}: {100 * area[kind == c].sum() / area[kind < 3].sum():.0f} % of the water")
np.savez(out, conf=values(prim["attributes"]["_CONFIDENCE"]), tint=tint, spots=np.array(spots, float).reshape(-1, 5),
         ring=np.concatenate(seg) if seg else np.zeros((0, 2, 3)), owner=np.array(owner, int), path=np.array(path, float))
