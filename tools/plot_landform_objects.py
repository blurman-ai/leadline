#!/usr/bin/env python3
"""#251 gate: draw consolidated landform objects. PLOT only.

Input: stdout of `landform_object_probe --gate` (CONTOUR/RING/ANCHOR/OBJECT lines).
argv[1]: output PNG path.
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon

KIND_COLOR = {"Bank": "#e8a33d", "Pit": "#6d5bb7", "Unknown": "#8a8a8a"}


def parse(lines):
    contours, rings, anchors, objects = [], {}, {}, {}
    for ln in lines:
        f = ln.split()
        if not f or f[0].startswith("#"):
            continue
        if f[0] == "CONTOUR":
            contours.append((float(f[1]), tuple(float(v) for v in f[2:6])))
        elif f[0] == "RING":
            rings.setdefault(int(f[1]), []).append((float(f[2]), float(f[3])))
        elif f[0] == "ANCHOR":
            anchors[int(f[1])] = (float(f[2]), float(f[3]), float(f[4]))
        elif f[0] == "OBJECT":
            objects[int(f[1])] = dict(
                kind=f[2].split("=")[1],
                evidence=f[3].split("=")[1],
                state=f[4].split("=")[1],
                conf=float([v for v in f if v.startswith("conf=")][0].split("=")[1]),
            )
    return contours, rings, anchors, objects


def main():
    lines = sys.stdin.read().splitlines()
    contours, rings, anchors, objects = parse(lines)
    fig, ax = plt.subplots(figsize=(10.5, 6.4))
    for level, (ax0, ay0, ax1, ay1) in contours:
        ax.plot([ax0, ax1], [ay0, ay1], color="#9a9a9a", lw=1.0, zorder=1)
    for idx, pts in rings.items():
        o = objects.get(idx, {})
        color = KIND_COLOR.get(o.get("kind"), "#8a8a8a")
        ax.add_patch(Polygon(pts, closed=True, fill=True, facecolor=color, alpha=0.18, edgecolor=color, lw=2.0,
                            zorder=2))
        cx = sum(p[0] for p in pts) / len(pts)
        cy = sum(p[1] for p in pts) / len(pts)
        label = f"{o.get('kind')} · {o.get('evidence')}\n{o.get('state')} (conf {o.get('conf', 0):.2f})"
        ax.annotate(label, (cx, cy), xytext=(0, 24), textcoords="offset points", ha="center", va="center",
                    fontsize=8.5, color=color, zorder=4)
    for idx, (x, y, z) in anchors.items():
        o = objects.get(idx, {})
        color = KIND_COLOR.get(o.get("kind"), "#444444")
        ax.plot([x], [y], marker="v", ms=9, color=color, mec="black", mew=0.8, zorder=5)
        ax.annotate(f"sounding {z:.1f} m", (x, y), xytext=(0, -14), textcoords="offset points", ha="center",
                    fontsize=8, zorder=5)
    ax.set_aspect("equal")
    ax.set_title("Landform objects (#251): ring/region, extremum anchor and evidence class", fontsize=11)
    ax.set_xlabel("x (grid)")
    ax.set_ylabel("y (grid)")
    ax.grid(True, color="#dddddd", lw=0.5)
    fig.tight_layout()
    fig.savefig(sys.argv[1], dpi=130)
    print("wrote", sys.argv[1])


if __name__ == "__main__":
    main()
