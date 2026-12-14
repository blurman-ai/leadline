#!/usr/bin/env python3
"""Separate band-to-band chart disagreement from interpolation in the truth-isobath records.

For every truth-isobath sample: dsame = distance to the COARSE chart's contour of the same level
(inf if the coarse chart does not draw that level), dany = distance to the nearest coarse contour of
any level (> 0). Zones by dany: pinned (< 50 m, the surface is held by a source contour: error there
is mostly chart disagreement), near (50-200 m), interior (> 200 m, between rungs: interpolation decides).
A/B between variants per zone on points where the two surfaces differ by > 1 cm. Naive only as tripwire.
"""
import csv, math, os, sys
from collections import defaultdict

D, PAIRS_FILE, CH = sys.argv[1], sys.argv[2], sys.argv[3]
CAP = 3000.0
CELL = 250.0
ZONES = [("pinned<50", 0, 50), ("near50-200", 50, 200), ("interior>200", 200, 1e18)]
VARS = ["canonold", "canonnew", "canonnewwarp"]
AB = [("canonold", "canonnew"), ("canonnew", "canonnewwarp")]

def read_chart(path):
    segs = defaultdict(list)
    with open(path) as f:
        sx = sy = 1.0; ox = oy = 0.0
        it = iter(f)
        for line in it:
            t = line.split()
            if not t: continue
            if t[0] == "META":
                v = [float(x) for x in t[1:]]
                if len(v) >= 4: sx, sy, ox, oy = v[0], v[1], v[2], v[3]
                else: sx = sy = v[0]; ox, oy = v[1], v[2]
            elif t[0] == "CONTOUR":
                lvl, n = float(t[1]), int(t[2])
                for _ in range(n):
                    a = next(it).split()
                    x1, y1, x2, y2 = (int(a[0]) / sx + ox, int(a[1]) / sy + oy, int(a[2]) / sx + ox, int(a[3]) / sy + oy)
                    if lvl > 0: segs[lvl].append((x1, y1, x2, y2))
    return segs

class Index:
    def __init__(self, segs):
        self.g = defaultdict(list)
        for s in segs:
            x1, y1, x2, y2 = s
            for i in range(int(min(x1, x2) // CELL), int(max(x1, x2) // CELL) + 1):
                for j in range(int(min(y1, y2) // CELL), int(max(y1, y2) // CELL) + 1):
                    self.g[(i, j)].append(s)
    def dist(self, x, y):
        ci, cj = int(x // CELL), int(y // CELL)
        best = math.inf
        for r in range(0, int(CAP // CELL) + 2):
            if best <= (r - 1) * CELL: break
            for i in range(ci - r, ci + r + 1):
                for j in range(cj - r, cj + r + 1):
                    if max(abs(i - ci), abs(j - cj)) != r: continue
                    for (x1, y1, x2, y2) in self.g.get((i, j), ()):
                        dx, dy = x2 - x1, y2 - y1
                        L = dx * dx + dy * dy
                        t = 0.0 if L == 0 else max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / L))
                        d = math.hypot(x - x1 - t * dx, y - y1 - t * dy)
                        if d < best: best = d
        return min(best, CAP)

def load(pair, v):
    out = {}
    with open(os.path.join(D, f"{pair}.{v}.tsv")) as f:
        for r in csv.DictReader(f, delimiter="\t"):
            if r["bracketed"] == "1":
                out[int(r["idx"])] = (float(r["level"]), float(r["wx"]), float(r["wy"]), float(r["z"]), abs(float(r["err"])))
    return out

def zone(d):
    for name, lo, hi in ZONES:
        if lo <= d < hi: return name

pairs = [l.strip() for l in open(PAIRS_FILE) if l.strip() and not l.startswith("#")]
cache = {}
ab = defaultdict(lambda: [0, 0.0, 0.0, 0, 0])
trip = defaultdict(lambda: [0, 0.0, 0.0])
disagree = defaultdict(list)
perpair = []
for pair in pairs:
    coarse = pair.split("__")[0]
    if coarse not in cache:
        segs = read_chart(os.path.join(CH, coarse + ".chart"))
        cache[coarse] = ({L: Index(s) for L, s in segs.items()}, Index([x for s in segs.values() for x in s]))
    byLevel, anyIdx = cache[coarse]
    vs = {v: load(pair, v) for v in ["naive"] + VARS}
    z = {}
    with open(os.path.join(D, f"{pair}.dist.tsv"), "w") as fo:
        fo.write("idx\tdsame\tdany\n")
        for i, (L, x, y, _, _) in vs["naive"].items():
            ds = byLevel[L].dist(x, y) if L in byLevel else math.inf
            da = anyIdx.dist(x, y)
            fo.write(f"{i}\t{ds:.1f}\t{da:.1f}\n")
            z[i] = zone(da)
            if L in byLevel: disagree[z[i]].append(ds)
    cnt = defaultdict(int)
    for i in z: cnt[z[i]] += 1
    perpair.append((pair, dict(cnt)))
    for a, b in AB:
        for i, zn in z.items():
            za, ea = vs[a][i][3], vs[a][i][4]; zb, eb = vs[b][i][3], vs[b][i][4]
            if abs(za - zb) <= 0.01: continue
            t = ab[(a, b, zn)]; t[0] += 1; t[1] += ea; t[2] += eb; t[3] += ea < eb; t[4] += eb < ea
    for v in VARS:
        for i, zn in z.items():
            zv, ev = vs[v][i][3], vs[v][i][4]; zn_, en = vs["naive"][i][3], vs["naive"][i][4]
            if abs(zv - zn_) <= 0.01: continue
            t = trip[(pair, v, zn)]; t[0] += 1; t[1] += ev; t[2] += en

def med(v):
    v = sorted(v); return v[len(v) // 2] if v else float("nan")
print("## Zone sizes (bracketed truth-isobath samples) per pair")
print("| pair | " + " | ".join(n for n, _, _ in ZONES) + " |"); print("|---|" + "---:|" * len(ZONES))
for p, c in perpair: print(f"| {p} | " + " | ".join(str(c.get(n, 0)) for n, _, _ in ZONES) + " |")
print("\n## Chart disagreement: distance from truth isobath to the coarse contour of the SAME level (m), by zone")
print("| zone | n | median | p90 |"); print("|---|---:|---:|---:|")
for n, _, _ in ZONES:
    v = sorted(x for x in disagree[n] if math.isfinite(x))
    if v: print(f"| {n} | {len(v)} | {med(v):.0f} | {v[int(0.9 * (len(v) - 1))]:.0f} |")
print("\n## A/B by zone (all pairs pooled, points where the two surfaces differ > 1 cm)")
print("| A vs B | zone | n | mean|err| A | mean|err| B | A closer | B closer |"); print("|---|---|---:|---:|---:|---:|---:|")
for a, b in AB:
    for n, _, _ in ZONES:
        t = ab[(a, b, n)]
        if t[0]: print(f"| {a} vs {b} | {n} | {t[0]} | {t[1]/t[0]:.3f} | {t[2]/t[0]:.3f} | {t[3]} | {t[4]} |")
print("\n## Naive tripwire by zone (pooled over pairs): FLAG where naive is closer in aggregate")
print("| variant | zone | n | mean|err| variant | mean|err| naive | FLAG |"); print("|---|---|---:|---:|---:|---|")
for v in VARS:
    for n, _, _ in ZONES:
        s = [0, 0.0, 0.0]
        for (p, vv, zn), t in trip.items():
            if vv == v and zn == n: s[0] += t[0]; s[1] += t[1]; s[2] += t[2]
        if s[0]: print(f"| {v} | {n} | {s[0]} | {s[1]/s[0]:.3f} | {s[2]/s[0]:.3f} | {'NAIVE CLOSER' if s[2] < s[1] else ''} |")
print("\n## Naive tripwire, interior zone per pair")
print("| pair | variant | n | mean|err| variant | mean|err| naive | FLAG |"); print("|---|---|---:|---:|---:|---|")
for (p, v, zn), t in sorted(trip.items()):
    if zn == "interior>200" and t[0]:
        print(f"| {p} | {v} | {t[0]} | {t[1]/t[0]:.3f} | {t[2]/t[0]:.3f} | {'NAIVE CLOSER' if t[2] < t[1] else ''} |")
