#!/usr/bin/env python3
"""#205: render one markdown sensitivity table per chart from a summ.py TSV (columns read by name)."""
import sys

lines = [l.rstrip("\n").split("\t") for l in open(sys.argv[1]) if l.strip()]
head, rows = lines[0], lines[1:]
order = [r[0] for r in rows]
charts = []
for r in rows:
    c = r[1].split("__")[0]
    if c not in charts:
        charts.append(c)
for c in charts:
    sub = [dict(zip(head, r)) for r in rows if r[1].split("__")[0] == c]
    print(f"\n### {c} {sub[0]['pair']}\n")
    print("| tag | segs | d1 mean / p95 / max (m) | d0 mean / p95 / max (m) | maxTurn10 | sp50 | unexc | maxUnexc | gate | L_t m | free |")
    print("|---|---:|---|---|---:|---:|---:|---:|---|---:|---:|")
    for r in sub:
        print(f"| `{r['tag']}` | {r['segs']} | {r['d1_mean']} / {r['d1_p95']} / {r['d1_max']} | "
              f"{r['d0_mean']} / {r['d0_p95']} / {r['d0_max']} | {r['maxTurn10']} | {r['spikes50']} | "
              f"{r['unexc50']} | {r['maxUnexc10']} | {r['gate']} | {r['L_t']} | {r['free']} |")
