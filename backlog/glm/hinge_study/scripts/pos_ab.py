#!/usr/bin/env python3
"""Positional truth-isobath comparison: pos = distance (m) from a truth isobath sample to the variant's own
isobath of the same level (extracted at L+eps). Variants compared with each other point by point; naive only
as a tripwire. Zones by dsame (truth isobath -> coarse contour of the same level, from corpus_iso/*.dist.tsv):
charts agree (< 50 m), moderate (50-300), charts disagree (>= 300), absent level (coarse lacks the level)."""
import csv, math, os, sys
from collections import defaultdict
D, DIST, PAIRS = sys.argv[1], sys.argv[2], sys.argv[3]
pairs = [l.strip() for l in open(PAIRS) if l.strip() and not l.startswith("#")]
V = ["naive", "canonold", "canonnew", "canonnewwarp"]
AB = [("canonold", "canonnew"), ("canonnew", "canonnewwarp"), ("canonold", "canonnewwarp")]
ZONES = ["agree<50", "50-300", "disagree>=300", "absent level"]
def zone(ds):
    if ds == "inf": return "absent level"
    d = float(ds)
    return "agree<50" if d < 50 else "50-300" if d < 300 else "disagree>=300"
def load(p, v):
    return {int(r["idx"]): float(r["pos"]) for r in csv.DictReader(open(f"{D}/{p}.{v}.tsv"), delimiter="\t") if r["bracketed"] == "1"}
mean_all = {}
ab = defaultdict(lambda: [0, 0.0, 0.0, 0, 0])
trip = defaultdict(lambda: [0, 0.0, 0.0])
for p in pairs:
    dist = {int(r["idx"]): r["dsame"] for r in csv.DictReader(open(f"{DIST}/{p}.dist.tsv"), delimiter="\t")}
    vs = {v: load(p, v) for v in V}
    assert len(vs["naive"]) == len(dist), (p, len(vs["naive"]), len(dist))
    mean_all[p] = {v: (sum(x.values()) / len(x) if x else float("nan")) for v, x in vs.items()}
    for a, b in AB + [(v, "naive") for v in V[1:]]:
        for i, pa in vs[a].items():
            pb = vs[b][i]
            if abs(pa - pb) <= 0.5: continue
            z = zone(dist[i])
            if b == "naive":
                t = trip[(p, a, z)]; t[0] += 1; t[1] += pa; t[2] += pb
            else:
                t = ab[(a, b, z)]; t[0] += 1; t[1] += pa; t[2] += pb; t[3] += pa < pb; t[4] += pb < pa
print("## Mean positional deviation per pair, all bracketed truth-isobath samples (m)")
print("| pair | " + " | ".join(V) + " |"); print("|---|" + "---:|" * len(V))
for p in pairs: print(f"| {p} | " + " | ".join(f"{mean_all[p][v]:.1f}" for v in V) + " |")
print("\n## A/B between variants, points where pos differs by > 0.5 m, pooled over pairs, by zone")
print("| A vs B | zone | n | mean pos A | mean pos B | A closer | B closer |"); print("|---|---|---:|---:|---:|---:|---:|")
for a, b in AB:
    for z in ZONES:
        t = ab[(a, b, z)]
        if t[0]: print(f"| {a} vs {b} | {z} | {t[0]} | {t[1]/t[0]:.1f} | {t[2]/t[0]:.1f} | {t[3]} | {t[4]} |")
print("\n## Naive tripwire (pos): pair x variant x zone where naive is closer in aggregate")
print("| pair | variant | zone | n | mean pos variant | mean pos naive |"); print("|---|---|---|---:|---:|---:|")
nflag = 0
for (p, v, z), t in sorted(trip.items()):
    if t[0] and t[2] < t[1]:
        nflag += 1; print(f"| {p} | {v} | {z} | {t[0]} | {t[1]/t[0]:.1f} | {t[2]/t[0]:.1f} |")
print(f"\nflags: {nflag} of {sum(1 for t in trip.values() if t[0])} cells")
print("\n## Naive tripwire pooled by zone")
print("| variant | zone | n | mean pos variant | mean pos naive |"); print("|---|---|---:|---:|---:|")
for v in V[1:]:
    for z in ZONES:
        s = [0, 0.0, 0.0]
        for (p, vv, zz), t in trip.items():
            if vv == v and zz == z: s[0] += t[0]; s[1] += t[1]; s[2] += t[2]
        if s[0]: print(f"| {v} | {z} | {s[0]} | {s[1]/s[0]:.1f} | {s[2]/s[0]:.1f} |")
