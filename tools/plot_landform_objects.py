#!/usr/bin/env python3
"""#251 gate: draw consolidated landform objects over the chart. PLOT only.

Input: stdout of `landform_object_probe --gate` (CONTOUR/SOUNDING/RING/ANCHOR/OBJECT lines).
argv[1]: output PNG path.
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon

KIND_COLOR = {"Bank": "#e8a33d", "Pit": "#6d5bb7", "DryingShoal": "#3f9c8f", "Island": "#8c6d3f",
              "Unknown": "#8a8a8a"}
KIND_NAME = {"Bank": "bank", "Pit": "pit", "DryingShoal": "drying shoal", "Island": "island",
             "Unknown": "unknown"}


def parse(lines):
    contours, soundings, rings, anchors, objects = [], [], {}, {}, {}
    for ln in lines:
        f = ln.split()
        if not f or f[0].startswith("#"):
            continue
        if f[0] == "CONTOUR":
            contours.append((float(f[1]), tuple(float(v) for v in f[2:6])))
        elif f[0] == "SOUNDING":
            soundings.append((float(f[1]), float(f[2]), float(f[3])))
        elif f[0] == "RING":
            rings.setdefault(int(f[1]), []).append((float(f[2]), float(f[3])))
        elif f[0] == "ANCHOR":
            anchors[int(f[1])] = (float(f[2]), float(f[3]), float(f[4]))
        elif f[0] == "OBJECT":
            objects[int(f[1])] = dict(
                kind=f[2].split("=")[1],
                evidence=f[3].split("=")[1],
                state=f[4].split("=")[1],
            )
    return contours, soundings, rings, anchors, objects


def draw(ax, contours, soundings, rings, anchors, objects):
    for level, (ax0, ay0, ax1, ay1) in contours:
        ax.plot([ax0, ax1], [ay0, ay1], color="#8f8f8f", lw=0.9, zorder=1)
    for x, y, z in soundings:
        ax.plot([x], [y], marker=".", ms=1.5, color="#555555", zorder=2)
        ax.annotate(f"{z:g}", (x, y), xytext=(0, 2), textcoords="offset points", ha="center",
                    fontsize=3.2, color="#555555", zorder=2)
    for idx, pts in rings.items():
        o = objects.get(idx, {})
        color = KIND_COLOR.get(o.get("kind"), "#8a8a8a")
        ax.add_patch(Polygon(pts, closed=True, fill=True, facecolor=color, alpha=0.18, edgecolor=color, lw=2.0,
                            zorder=3))
        cx = sum(p[0] for p in pts) / len(pts)
        cy = sum(p[1] for p in pts) / len(pts)
        label = f"{KIND_NAME.get(o.get('kind'), '?')} · {o.get('evidence')} · {o.get('state')}"
        ax.annotate(label, (cx, cy), xytext=(0, 20), textcoords="offset points", ha="center", va="center",
                    fontsize=6.5, color=color, zorder=5)
    for idx, (x, y, z) in anchors.items():
        o = objects.get(idx, {})
        color = KIND_COLOR.get(o.get("kind"), "#444444")
        ax.plot([x], [y], marker="v", ms=8, color=color, mec="black", mew=0.8, zorder=6)
        ax.annotate(f"{KIND_NAME.get(o.get('kind'), '?')} {z:.1f} m", (x, y), xytext=(0, -13),
                    textcoords="offset points", ha="center", fontsize=7, zorder=6)


def main():
    lines = sys.stdin.read().splitlines()
    contours, soundings, rings, anchors, objects = parse(lines)
    fig, ax = plt.subplots(figsize=(11, 8.5))
    draw(ax, contours, soundings, rings, anchors, objects)
    ax.set_aspect("equal")
    ax.autoscale_view()
    ax.set_title("Landform objects (#251): isobaths, soundings, ring/region, extremum anchor, evidence",
                 fontsize=11)
    ax.set_xlabel("x (grid)")
    ax.set_ylabel("y (grid)")
    ax.grid(True, color="#eeeeee", lw=0.4)
    fig.tight_layout()
    fig.savefig(sys.argv[1], dpi=150)
    print("wrote", sys.argv[1])


if __name__ == "__main__":
    main()
