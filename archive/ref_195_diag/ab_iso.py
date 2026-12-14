#!/usr/bin/env python3
"""Point-by-point A/B of truth-isobath records between variants of the same pair.

Population: bracketed truth-isobath samples where the two variants' surfaces differ by > 1 cm.
Reports |err| (depth vs truth level) and horiz (local isobath displacement estimate, m) on that
population, plus how many points each variant is closer at. No normalization by naive.
"""
import csv, gzip, math, sys, os
from collections import defaultdict

D = sys.argv[1]
PAIRS = [l.strip() for l in open(sys.argv[2]) if l.strip() and not l.startswith('#')]
AB = [("canonold", "canonnew"), ("canonnew", "canonnewwarp"), ("canonold", "canonnewwarp")]
TRIP = ["canonold", "canonnew", "canonnewwarp"]

def load(pair, v):
    p = os.path.join(D, f"{pair}.{v}.tsv")
    rows = {}
    with open(p) as f:
        for r in csv.DictReader(f, delimiter='\t'):
            if r['bracketed'] == '1':
                rows[int(r['idx'])] = (float(r['z']), abs(float(r['err'])), min(float(r['horiz']), 5000.0))
    return rows

def compare(a, b):
    n = 0; ea = eb = ha = hb = 0.0; wa = wb = 0
    for i, (za, ea_, ha_) in a.items():
        zb, eb_, hb_ = b[i]
        if abs(za - zb) <= 0.01:
            continue
        n += 1; ea += ea_; eb += eb_; ha += ha_; hb += hb_
        if ea_ < eb_: wa += 1
        elif eb_ < ea_: wb += 1
    return n, ea, eb, ha, hb, wa, wb

tot = defaultdict(lambda: [0, 0.0, 0.0, 0.0, 0.0, 0, 0])
print("| pair | A vs B | n differ | mean|err| A | mean|err| B | horiz A m | horiz B m | A closer | B closer |")
print("|---|---|---:|---:|---:|---:|---:|---:|---:|")
data = {}
for pair in PAIRS:
    vs = {v: load(pair, v) for v in ["naive"] + TRIP}
    data[pair] = vs
    for a, b in AB:
        n, ea, eb, ha, hb, wa, wb = compare(vs[a], vs[b])
        t = tot[(a, b)]
        for k, x in enumerate((n, ea, eb, ha, hb, wa, wb)):
            t[k] += x
        if n:
            print(f"| {pair} | {a} vs {b} | {n} | {ea/n:.3f} | {eb/n:.3f} | {ha/n:.1f} | {hb/n:.1f} | {wa} | {wb} |")
        else:
            print(f"| {pair} | {a} vs {b} | 0 | - | - | - | - | - | - |")
print()
print("## Corpus total (all pairs pooled, differing points only)")
print("| A vs B | n differ | mean|err| A | mean|err| B | horiz A m | horiz B m | A closer | B closer |")
print("|---|---:|---:|---:|---:|---:|---:|---:|")
for (a, b), (n, ea, eb, ha, hb, wa, wb) in tot.items():
    if n:
        print(f"| {a} vs {b} | {n} | {ea/n:.3f} | {eb/n:.3f} | {ha/n:.1f} | {hb/n:.1f} | {wa} | {wb} |")
print()
print("## Naive tripwire (aggregate over points where the variant moved the surface)")
print("Naive carries strictly less evidence: an aggregate where naive is closer marks an instrument or method defect at that pair.")
print("| pair | variant | n differ | mean|err| variant | mean|err| naive | FLAG |")
print("|---|---|---:|---:|---:|---|")
for pair, vs in data.items():
    for v in TRIP:
        n, ev, en, _, _, _, _ = compare(vs[v], vs["naive"])
        if n:
            flag = "NAIVE CLOSER" if en < ev else ""
            print(f"| {pair} | {v} | {n} | {ev/n:.3f} | {en/n:.3f} | {flag} |")
