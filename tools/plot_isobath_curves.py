#!/usr/bin/env python3
"""#231 visual review: source isobaths as charted polylines vs interpolating curves through the same vertices.

Input: the TSV written by `isobath_curve_probe --emit chart x0,y0,x1,y1 out.tsv`. Drawing only; the geometry
(chaining, curves, crossing fallback, zoom centre) comes from the C++ tool.
Panels: window as charted | same window with curves | zoom (window / 6) at the sharpest source corner, with
the charted polyline (black, vertices as dots) and the curve (red) overlaid.
Usage: plot_isobath_curves.py window.tsv out.png [title]
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib import cm, colors  # noqa: E402
from matplotlib.collections import LineCollection  # noqa: E402

FIXED = (("LAND", "0.6", 0.8), ("COAST", "black", 1.0), ("QUAY", "magenta", 2.2))


def load(path):
    rows = {k: [] for k in ("POLY", "CURVE", "FALLBACK", "LAND", "COAST", "QUAY", "SND")}
    meta = {}
    with open(path) as f:
        for ln in f:
            t = ln.split()
            if not t:
                continue
            if t[0] == "WINDOW":
                meta["window"] = (t[1], *map(float, t[2:6]))
            elif t[0] == "ZOOM":
                meta["zoom"] = tuple(map(float, t[1:4]))
            elif t[0] == "SND":
                rows["SND"].append(tuple(map(float, t[1:4])))
            elif t[0] in rows:
                v = list(map(float, t[1:6]))
                rows[t[0]].append((v[0], ((v[1], v[2]), (v[3], v[4]))))
    return meta, rows


def fixed(ax, rows):
    for tag, color, width in FIXED:
        segs = [s for _, s in rows[tag]]
        if segs:
            ax.add_collection(LineCollection(segs, colors=color, linewidths=width, zorder=3))


def soundings(ax, rows, box, label):
    x0, y0, x1, y1 = box
    snd = [s for s in rows["SND"] if x0 <= s[1] <= x1 and y0 <= s[2] <= y1]
    if snd:
        ax.scatter([s[1] for s in snd], [s[2] for s in snd], s=4, c="0.3", zorder=4)
    if label and len(snd) <= 120:
        for z, x, y in snd:
            ax.annotate("%g" % z, (x, y), fontsize=6, color="0.25", xytext=(2, 2), textcoords="offset points")


def frame(ax, box, title):
    ax.set_xlim(box[0], box[2])
    ax.set_ylim(box[1], box[3])
    ax.set_aspect("equal")
    ax.set_title(title, fontsize=10)
    ax.tick_params(labelsize=7)


def by_level(ax, segs, norm, width=1.3, color=None):
    if segs:
        cols = [color or cm.viridis(norm(lv)) for lv, _ in segs]
        ax.add_collection(LineCollection([s for _, s in segs], colors=cols, linewidths=width, zorder=2))


def zoom_panel(ax, rows, box):
    fixed(ax, rows)
    by_level(ax, rows["CURVE"], None, 1.6, "red")
    by_level(ax, rows["FALLBACK"], None, 1.6, "orange")
    by_level(ax, rows["POLY"], None, 0.9, "black")
    pts = {p for _, s in rows["POLY"] for p in s}
    pts = [p for p in pts if box[0] <= p[0] <= box[2] and box[1] <= p[1] <= box[3]]
    ax.scatter([p[0] for p in pts], [p[1] for p in pts], s=7, c="black", zorder=5)
    soundings(ax, rows, box, True)


def main():
    meta, rows = load(sys.argv[1])
    name, x0, y0, x1, y1 = meta["window"]
    box = (x0, y0, x1, y1)
    levels = sorted({lv for lv, _ in rows["POLY"]}) or [0.0, 1.0]
    hi = max(levels) if max(levels) > min(levels) else min(levels) + 1
    norm = colors.Normalize(vmin=min(levels), vmax=hi)
    fig, axes = plt.subplots(1, 3, figsize=(19, 6.6), layout="constrained")
    for ax, kinds, title in ((axes[0], ["POLY"], "as charted (straight segments)"),
                             (axes[1], ["CURVE", "FALLBACK"], "curve through the same vertices")):
        fixed(ax, rows)
        for k in kinds:
            by_level(ax, rows[k], norm, color="orange" if k == "FALLBACK" else None)
        soundings(ax, rows, box, False)
        frame(ax, box, title)
    zx, zy, zturn = meta.get("zoom", ((x0 + x1) / 2, (y0 + y1) / 2, 0.0))
    h = (x1 - x0) / 12.0
    zbox = (zx - h, zy - h, zx + h, zy + h)
    for ax in axes[:2]:
        ax.add_patch(plt.Rectangle((zbox[0], zbox[1]), 2 * h, 2 * h, fill=False, ec="red", lw=1.0, zorder=6))
    zoom_panel(axes[2], rows, zbox)
    frame(axes[2], zbox, "zoom x6 at the sharpest corner (%.0f deg): black charted, red curve" % zturn)
    fig.colorbar(cm.ScalarMappable(norm=norm, cmap=cm.viridis), ax=axes[:2], shrink=0.8, label="level (m)")
    nfb = len(rows["FALLBACK"])
    title = sys.argv[3] if len(sys.argv) > 3 else ""
    fig.suptitle("%s  %s   window %.0f m   magenta quay, black coast, grey land%s"
                 % (name, title, x1 - x0, ", orange = straight fallback (%d)" % nfb if nfb else ""), fontsize=11)
    fig.savefig(sys.argv[2], dpi=110)


if __name__ == "__main__":
    main()
