#!/usr/bin/env python3
"""Гейт DDT (084, Dyn-Levin-Rippa 1990 ABN edge-swap). ТОЛЬКО рисование.
Вход stdin: блоки BEFORE/AFTER из ddt_gate — 'TAG nv nf flips', nv строк 'x y depth',
nf строк 'a b c'. argv[1]=out.png. Фон — глубина (виден канал/склон/банка). Диагонали,
которые DDT развернул: КРАСНАЯ пунктирная = старая (Делоне, поперёк фичи), ЗЕЛЁНАЯ = новая
(вдоль фичи). Скептик-метрика: видно, что зелёные ложатся вдоль изобат/русла, а не поперёк."""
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
old_diag = eb - ea  # рёбра, которые flip УБРАЛ (старая диагональ, поперёк фичи)
new_diag = ea - eb  # рёбра, которые flip ДОБАВИЛ (новая диагональ, вдоль фичи)

fig, axes = plt.subplots(1, 2, figsize=(16, 8))
for ax, blk, diag, col, lab in (
    (axes[0], before, old_diag, "#d62728", "старая диагональ (Делоне, поперёк)"),
    (axes[1], after, new_diag, "#2ca02c", "новая диагональ (DDT, вдоль фичи)"),
):
    tag, xs, ys, dz, faces, _ = blk
    ax.tripcolor(xs, ys, faces, dz, shading="gouraud", cmap="Blues", alpha=0.9)
    # вся сетка тонким серым (LineCollection — быстро на больших картах)
    mesh = [[(xs[u], ys[u]), (xs[v], ys[v])] for e in (edge_set(faces),) for (u, v) in e]
    ax.add_collection(LineCollection(mesh, colors="0.6", linewidths=0.12, zorder=2))
    # развёрнутые диагонали — жирно
    ls = "--" if tag == "BEFORE" else "-"
    seg = [[(xs[u], ys[u]), (xs[v], ys[v])] for (u, v) in diag]
    ax.add_collection(LineCollection(seg, colors=col, linewidths=1.2, linestyles=ls, zorder=3))
    if len(sys.argv) >= 6:  # опц. зум: argv[2..5] = xmin ymin xmax ymax
        bb = [float(a) for a in sys.argv[2:6]]
        ax.set_xlim(bb[0], bb[2])
        ax.set_ylim(bb[1], bb[3])
    else:
        ax.set_xlim(min(xs), max(xs))
        ax.set_ylim(min(ys), max(ys))
    ax.set_aspect("equal")
    ax.set_title(f"{tag}: {lab}  ({len(diag)} рёбер)", fontsize=12)
    ax.set_xticks([])
    ax.set_yticks([])

fig.suptitle(
    f"DDT ABN-swap (084): {flips} диагоналей развёрнуто вдоль фич — фон = глубина (тёмное = глубже)",
    fontsize=13,
)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
