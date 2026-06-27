#!/usr/bin/env python3
"""Gate TIN densification with Steiner vertices (040). Plotting only.
Input stdin: BEFORE/AFTER blocks from refine_gate — 'TAG nv nf flat origV',
nv rows 'x y depth', nf rows 'a b c isFlat'. argv[1]=out.png.
Flat faces (false terraces) filled red; edges gray. Inserted Steiner vertices
(index >= origV) — blue points. Shows: new vertices/edges appear between contours,
large faces subdivided, original nodes in place, some terraces gone."""
import sys
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon
from matplotlib.collections import PatchCollection


def read_block(lines, i):
    tag, nv, nf, flat, origv = lines[i].split()
    nv, nf, flat, origv = int(nv), int(nf), int(flat), int(origv)
    i += 1
    xy = []
    for _ in range(nv):
        t = lines[i].split()
        xy.append((float(t[0]), float(t[1])))
        i += 1
    faces = []
    for _ in range(nf):
        t = lines[i].split()
        faces.append((int(t[0]), int(t[1]), int(t[2]), int(t[3])))
        i += 1
    return (tag, xy, faces, flat, origv), i


lines = [ln for ln in sys.stdin.read().splitlines() if ln.strip()]
i = 0
before, i = read_block(lines, i)
after, i = read_block(lines, i)

fig, axes = plt.subplots(1, 2, figsize=(15, 7.5))
for ax, (tag, xy, faces, flat, origv) in zip(axes, [before, after]):
    flat_polys, edge_polys = [], []
    for a, b, c, isf in faces:
        tri = [xy[a], xy[b], xy[c]]
        (flat_polys if isf else edge_polys).append(Polygon(tri, closed=True))
    ax.add_collection(PatchCollection(edge_polys, facecolor="none", edgecolor="0.8", linewidths=0.2))
    ax.add_collection(
        PatchCollection(flat_polys, facecolor="#d62728", edgecolor="0.5", linewidths=0.2, alpha=0.85)
    )
    n_new = len(xy) - origv
    if n_new > 0:
        nx = [xy[k][0] for k in range(origv, len(xy))]
        ny = [xy[k][1] for k in range(origv, len(xy))]
        ax.scatter(nx, ny, s=6, c="#1f77b4", zorder=3, label=f"Steiner ×{n_new}")
        ax.legend(loc="upper right", fontsize=9)
    xs = [p[0] for p in xy]
    ys = [p[1] for p in xy]
    ax.set_xlim(min(xs), max(xs))
    ax.set_ylim(min(ys), max(ys))
    ax.set_aspect("equal")
    ax.set_title(f"{tag}: flat faces = {flat}, vertices = {len(xy)}", fontsize=12)
    ax.set_xticks([])
    ax.set_yticks([])

fig.suptitle(
    "TIN densification with Steiner vertices (040): blue = inserted points, red = flat faces (terraces)",
    fontsize=13,
)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
