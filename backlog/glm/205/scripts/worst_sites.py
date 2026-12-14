#!/usr/bin/env python3
"""#205: where does a longer tension length change the surface? Local-strip-width bins vs chart averages.

For one chart, compares the base solve with the ts10 solve sample by sample on the FROZEN population
(direction 1 = hidden rung -> reconstruction: the row set is identical in both solves; direction 0's row
count depends on the reconstruction and cannot be paired) and reports
  - the worst sample's coordinates / deviation / local strip width for both,
  - mean |dev| and mean |Δdev| per local-strip-width bin (the local scale, not the chart's p50),
  - the Spearman-free rank sum: the share of the total dev change that sits in samples whose local
    strip width is above the chart's p50.
This separates "the chart's average scale governs" from "the local distance to the bracketing source
contours governs".
"""
import os
import statistics
import sys

ROOT = os.getcwd()


def read(path):
    rows = []
    with open(path) as fh:
        head = fh.readline().rstrip("\n").split("\t")
        idx = {k: i for i, k in enumerate(head)}
        for line in fh:
            p = line.rstrip("\n").split("\t")
            if len(p) < len(head):
                continue
            if int(float(p[idx["dir"]])) != 1:
                continue
            rows.append((float(p[idx["x"]]), float(p[idx["y"]]), abs(float(p[idx["dev"]])),
                         float(p[idx["width"]])))
    return rows


def main(pair, base_tag="base", wide_tag="ts10", dirs="data-local/205"):
    chart = pair.split("__")[0]
    a = read(os.path.join(ROOT, dirs, base_tag, f"{base_tag}__{pair}.rec.tsv"))
    b = read(os.path.join(ROOT, dirs, wide_tag, f"{wide_tag}__{pair}.rec.tsv"))
    if len(a) != len(b):
        raise SystemExit(f"sample count mismatch {len(a)} vs {len(b)} for {pair}")
    wa = max(a, key=lambda r: r[2])
    wb = max(b, key=lambda r: r[2])
    p50 = statistics.median([r[3] for r in a])
    bins = [(0, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 5000), (5000, 1e9)]
    print(f"### {pair}: n={len(a)}  local strip width p50={p50:.0f} m")
    print(f"  worst d1: base dev={wa[2]:.1f} m at ({wa[0]:.0f},{wa[1]:.0f}) width={wa[3]:.0f} m | "
          f"ts10 dev={wb[2]:.1f} m at ({wb[0]:.0f},{wb[1]:.0f}) width={wb[3]:.0f} m")
    print("  width bin (m) | n | mean dev base | mean dev ts10 | mean |dDev|")
    tot_delta = 0.0
    above = 0.0
    for lo, hi in bins:
        sel = [i for i in range(len(a)) if lo <= a[i][3] < hi]
        if not sel:
            continue
        d_base = sum(a[i][2] for i in sel) / len(sel)
        d_wide = sum(b[i][2] for i in sel) / len(sel)
        delta = sum(abs(b[i][2] - a[i][2]) for i in sel) / len(sel)
        tot_delta += sum(abs(b[i][2] - a[i][2]) for i in sel)
        if lo >= p50:
            above += sum(abs(b[i][2] - a[i][2]) for i in sel)
        print(f"  {lo:>5.0f}-{hi if hi < 1e8 else 99999:>5.0f} | {len(sel):5d} | {d_base:12.1f} | {d_wide:12.1f} | {delta:12.1f}")
    print(f"  share of the total |dDev| sitting above the chart's p50 width: {100.0 * above / max(1e-9, tot_delta):.1f}%")


if __name__ == "__main__":
    for p in sys.argv[1:]:
        main(p)
