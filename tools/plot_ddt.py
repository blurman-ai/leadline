#!/usr/bin/env python3
"""DDT gate (084, Dyn-Levin-Rippa 1990 ABN edge-swap). Plotting only.
Input stdin: BEFORE/AFTER blocks from ddt_gate — 'TAG nv nf flips', nv rows 'x y depth',
nf rows 'a b c'. argv[1]=out.png. Background — depth (channel/slope/bank visible). Diagonals
flipped by DDT: RED dashed = old (Delaunay, across feature), GREEN = new
(along feature). Skeptic metric: green lines lie along isobaths/channels, not across."""
import sys
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection


def read_block(lines, i):
    tag, nv, nf, flips = lines[i].split()
    nv, nf, flips = int(nv), int(nf), int(flips)
    i += 1
    xs, ys, dz = [], [], []
    for _ in range(nv):
        t = lines[i].split()
        xs.append(float(t[0]))
        ys.append(float(t[1]))
        dz.append(float(t[2]))
        i += 1
    faces = []
    for _ in range(nf):
        t = lines[i].split()
        faces.append((int(t[0]), int(t[1]), int(t[2])))
        i += 1
    return (tag, xs, ys, dz, faces, flips), i


def edge_set(faces):
    es = set()
    for a, b, c in faces:
        for u, v in ((a, b), (b, c), (c, a)):
            es.add((u, v) if u < v else (v, u))
    return es


lines = [ln for ln in sys.stdin.read().splitlines() if ln.strip()]
i = 0
before, i = read_block(lines, i)
after, i = read_block(lines, i)
flips = before[5]

eb = edge_set(before[4])
ea = edge_set(after[4])
old_diag = eb - ea  # edges that flip removed (old diagonal, across feature)
new_diag = ea - eb  # edges that flip added (new diagonal, along feature)

fig, axes = plt.subplots(1, 2, figsize=(16, 8))
for ax, blk, diag, col, lab in (
    (axes[0], before, old_diag, "#d62728", "old diagonal (Delaunay, across)"),
    (axes[1], after, new_diag, "#2ca02c", "new diagonal (DDT, along feature)"),
):
    tag, xs, ys, dz, faces, _ = blk
    ax.tripcolor(xs, ys, faces, dz, shading="gouraud", cmap="Blues", alpha=0.9)
    # all mesh thin gray (LineCollection — fast on large maps)
    mesh = [[(xs[u], ys[u]), (xs[v], ys[v])] for e in (edge_set(faces),) for (u, v) in e]
    ax.add_collection(LineCollection(mesh, colors="0.6", linewidths=0.12, zorder=2))
    # flipped diagonals — thick
    ls = "--" if tag == "BEFORE" else "-"
    seg = [[(xs[u], ys[u]), (xs[v], ys[v])] for (u, v) in diag]
    ax.add_collection(LineCollection(seg, colors=col, linewidths=1.2, linestyles=ls, zorder=3))
    if len(sys.argv) >= 6:  # opt. zoom: argv[2..5] = xmin ymin xmax ymax
        bb = [float(a) for a in sys.argv[2:6]]
        ax.set_xlim(bb[0], bb[2])
        ax.set_ylim(bb[1], bb[3])
    else:
        ax.set_xlim(min(xs), max(xs))
        ax.set_ylim(min(ys), max(ys))
    ax.set_aspect("equal")
    ax.set_title(f"{tag}: {lab}  ({len(diag)} edges)", fontsize=12)
    ax.set_xticks([])
    ax.set_yticks([])

fig.suptitle(
    f"DDT ABN-swap (084): {flips} diagonals flipped along features — background = depth (dark = deeper)",
    fontsize=13,
)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
