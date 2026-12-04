#!/usr/bin/env python3
# Visual gate only: renders rows written by lines_first_lab. No pipeline logic.
import sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection

inp, outbase = sys.argv[1], sys.argv[2]
rows = []
points = []
meta = {}
summary = []
for line in open(inp):
    p = line.split()
    if not p:
        continue
    if p[0] == "PLAN":
        rows.append((p[1], [float(x) for x in p[2:6]]))
    elif p[0] == "PNT":
        points.append((p[1], float(p[2]), float(p[3])))
    elif p[0] == "META":
        meta = {p[i]: p[i + 1] for i in range(1, len(p) - 1, 2)}
    elif p[0] == "SUMMARY":
        summary.append(line.strip())

def draw(tagset, suffix, center=None, half=2500.0):
    sel = [r for r in rows if r[0] in tagset]
    if not sel:
        return
    if center is None:
        xs = [x for _, s in sel for x in (s[0], s[2])]
        ys = [y for _, s in sel for y in (s[1], s[3])]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    else:
        cx, cy = center
        x0, x1, y0, y1 = cx - half, cx + half, cy - half, cy + half
    fig, ax = plt.subplots(figsize=(12, 10))
    styles = {"L1": ("#1f77b4", 1.1, "50 m"), "L2": ("#9467bd", 1.1, "200 m"),
              "REF": ("#2ca02c", 1.6, "true hidden 100 m"), "NEAREST": ("#d62728", 1.0, "nearest morph"),
              "NORMAL": ("#ff7f0e", 1.0, "normal-ray morph"), "MUTUAL": ("#8c564b", 1.0, "mutual morph"),
              "MIDLINE": ("#7f7f7f", 1.0, "nearest midpoint"),
              "NAIVE": ("#ff7f0e", 1.1, "naive surface"), "FUSED": ("#000000", 1.7, "fused construction"),
              "FALLBACK": ("#17becf", 0.8, "coverage fallback")}
    for tag in tagset:
        color, width, label = styles[tag]
        segs = [[(s[0], s[1]), (s[2], s[3])] for rowtag, s in rows
                if rowtag == tag and not (s[2] < x0 or s[0] > x1 or s[3] < y0 or s[1] > y1)]
        if segs:
            ax.add_collection(LineCollection(segs, colors=color, linewidths=width, alpha=0.85, label=label))
    for tag, px, py in points:
        if x0 <= px <= x1 and y0 <= py <= y1:
            ax.scatter([px], [py], s=5, c="#d62728" if tag == "SHALLOW_SND" else "#9467bd", alpha=0.35,
                       marker="o", linewidths=0)
    ax.set_xlim(x0, x1); ax.set_ylim(y0, y1); ax.set_aspect("equal")
    ax.set_title(f"#156 {meta.get('chart','')} hidden {meta.get('holdout','')} m, t={float(meta.get('fraction','0')):.3f}")
    ax.legend(loc="best", fontsize=8); ax.grid(alpha=0.2)
    fig.tight_layout(); fig.savefig(f"{outbase}_{suffix}.png", dpi=150); plt.close(fig)

fusedtags = ["L1", "L2", "REF", "NEAREST", "NAIVE", "FUSED"]
draw(fusedtags, "fused_overview")
draw(fusedtags, "fused_zoom_west", center=(9000.0, 16000.0), half=4500.0)
draw(fusedtags, "fused_zoom_east", center=(21000.0, 30000.0), half=5500.0)
draw(["L1", "L2", "REF", "NEAREST", "FUSED", "FALLBACK"], "fallback_zoom_west", center=(9000.0, 16000.0), half=4500.0)
alltags = ["L1", "L2", "REF", "NEAREST", "NORMAL", "MUTUAL", "MIDLINE"]
draw(alltags, "overview")
draw(["L1", "L2", "REF", "NEAREST", "MIDLINE"], "nearest_overview")
draw(["L1", "L2", "REF", "NEAREST", "MIDLINE"], "nearest_zoom_west", center=(9000.0, 16000.0), half=4500.0)
draw(["L1", "L2", "REF", "NEAREST", "MIDLINE"], "nearest_zoom_east", center=(21000.0, 30000.0), half=5500.0)
# Fixed development zooms on large coherent GR4APP12 structures, plus worst-region windows selected
# only from chart geometry extents (truth is never used to tune construction).
draw(alltags, "zoom_west", center=(9000.0, 16000.0), half=4500.0)
draw(alltags, "zoom_east", center=(21000.0, 30000.0), half=5500.0)
with open(f"{outbase}_summary.txt", "w") as f:
    f.write("\n".join(summary) + "\n")
print(f"wrote {outbase}_overview.png {outbase}_zoom_west.png {outbase}_zoom_east.png")
