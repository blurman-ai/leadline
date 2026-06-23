#!/usr/bin/env python3
"""Гейт коррекции плоских треугольников (041, Ware 1998). ТОЛЬКО рисование.
Вход stdin: блоки BEFORE/AFTER из flat_gate — 'TAG nv nf flat', nv строк 'x y',
nf строк 'a b c isFlat'. argv[1]=out.png. Плоские грани (ложные террасы) залиты красным,
исправленные — серым контуром. Видно, как часть террас уходит после edge-swap."""
import sys
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon
from matplotlib.collections import PatchCollection


def read_block(lines, i):
    tag, nv, nf, flat = lines[i].split()
    nv, nf, flat = int(nv), int(nf), int(flat)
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
    return (tag, xy, faces, flat), i


lines = [ln for ln in sys.stdin.read().splitlines() if ln.strip()]
i = 0
before, i = read_block(lines, i)
after, i = read_block(lines, i)

bflag = [f[3] for f in before[2]]  # была ли грань плоской ДО (индексы граней совпадают)

fig, axes = plt.subplots(1, 2, figsize=(15, 7.5))
for ax, (tag, xy, faces, flat) in zip(axes, [before, after]):
    flat_polys, fixed_polys, edge_polys = [], [], []
    for fi, (a, b, c, isf) in enumerate(faces):
        tri = [xy[a], xy[b], xy[c]]
        if isf:
            flat_polys.append(Polygon(tri, closed=True))
        elif tag == "AFTER" and fi < len(bflag) and bflag[fi]:
            fixed_polys.append(Polygon(tri, closed=True))  # была плоской, исправлена flip
        else:
            edge_polys.append(Polygon(tri, closed=True))
    ax.add_collection(PatchCollection(edge_polys, facecolor="none", edgecolor="0.8", linewidths=0.2))
    ax.add_collection(
        PatchCollection(flat_polys, facecolor="#d62728", edgecolor="0.5", linewidths=0.2, alpha=0.85)
    )
    if fixed_polys:
        ax.add_collection(
            PatchCollection(fixed_polys, facecolor="#2ca02c", edgecolor="0.4", linewidths=0.3, alpha=0.95)
        )
    xs = [p[0] for p in xy]
    ys = [p[1] for p in xy]
    ax.set_xlim(min(xs), max(xs))
    ax.set_ylim(min(ys), max(ys))
    ax.set_aspect("equal")
    extra = f"  (исправлено flip = {len(fixed_polys)} граней)" if tag == "AFTER" else ""
    ax.set_title(f"{tag}: плоских граней (террас) = {flat}{extra}", fontsize=12)
    ax.set_xticks([])
    ax.set_yticks([])

fig.suptitle(
    "Коррекция плоских треугольников (Ware 1998 edge-swap): красное = терраса, зелёное = исправлено",
    fontsize=13,
)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
