#!/usr/bin/env python3
"""Характерные участки DDT (084): авто-поиск мест, где разворот диагонали ЗАМЕТЕН и осмыслен.
Вход stdin — блоки BEFORE/AFTER из ddt_gate (TAG nv nf flips; nv×'x y depth'; nf×'a b c').
argv[1]=out.png, argv[2]=N (сколько участков, деф. 6).
Ранжирует флипы по ЛОКАЛЬНОМУ перепаду глубины квада (= сила фичи: канал/стенка/склон), берёт топ-N,
рисует каждый КРУПНЫМ планом: фон = глубина (тёмное глубже), серая локальная сетка, СТАРАЯ диагональ
(красная пунктир, Делоне-поперёк), НОВАЯ (зелёная, DDT-вдоль). Видно «было поперёк → стало вдоль»."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection, PolyCollection


def read_block(lines, i):
    _, nv, nf, _ = lines[i].split()
    nv, nf = int(nv), int(nf)
    i += 1
    xs, ys, dz = [], [], []
    for _ in range(nv):
        t = lines[i].split()
        xs.append(float(t[0])); ys.append(float(t[1])); dz.append(float(t[2])); i += 1
    faces = []
    for _ in range(nf):
        t = lines[i].split()
        faces.append((int(t[0]), int(t[1]), int(t[2]))); i += 1
    return (xs, ys, dz, faces), i


def ekey(u, v):
    return (u, v) if u < v else (v, u)


lines = [ln for ln in sys.stdin.read().splitlines() if ln.strip()]
i = 0
(bx, by, bz, bfaces), i = read_block(lines, i)
(ax, ay, az, afaces), i = read_block(lines, i)
N = int(sys.argv[2]) if len(sys.argv) > 2 else 6

# рёбра до/после + апексы каждого ребра в BEFORE (для пары старой/новой диагонали)
before_e, after_e = set(), set()
edge2apex = {}
for (a, b, c) in bfaces:
    for u, v, w in ((a, b, c), (b, c, a), (c, a, b)):
        k = ekey(u, v); before_e.add(k); edge2apex.setdefault(k, []).append(w)
for (a, b, c) in afaces:
    for u, v in ((a, b), (b, c), (c, a)):
        after_e.add(ekey(u, v))

# флипы: ребро было и исчезло; пара — два апекса в BEFORE. Ранг = перепад глубины квада.
patches = []
for (a, b) in (before_e - after_e):
    ap = edge2apex.get((a, b), [])
    if len(ap) != 2:
        continue
    c, d = ap
    if ekey(c, d) not in after_e:
        continue
    quad = [a, b, c, d]
    relief = max(bz[q] for q in quad) - min(bz[q] for q in quad)
    patches.append((relief, a, b, c, d))
patches.sort(reverse=True)
patches = patches[:N]

cols = 3
rows = (len(patches) + cols - 1) // cols
fig, axes = plt.subplots(rows, cols, figsize=(5 * cols, 4.6 * rows))
axes = axes.ravel() if hasattr(axes, "ravel") else [axes]
zmin, zmax = min(bz), max(bz)

for ax, (relief, a, b, c, d) in zip(axes, patches):
    quad = [a, b, c, d]
    qx = [bx[q] for q in quad]; qy = [by[q] for q in quad]
    cxw, cyw = sum(qx) / 4, sum(qy) / 4
    half = max(max(qx) - min(qx), max(qy) - min(qy)) * 1.25 + 1e-6
    win = (cxw - half, cxw + half, cyw - half, cyw + half)
    # локальные грани (фон по глубине, ЛОКАЛЬНАЯ шкала) + серая сетка
    polys, cvals, segs = [], [], []
    for (f0, f1, f2) in bfaces:
        cx3 = (bx[f0] + bx[f1] + bx[f2]) / 3; cy3 = (by[f0] + by[f1] + by[f2]) / 3
        if not (win[0] <= cx3 <= win[1] and win[2] <= cy3 <= win[3]):
            continue
        polys.append([(bx[f0], by[f0]), (bx[f1], by[f1]), (bx[f2], by[f2])])
        cvals.append((bz[f0] + bz[f1] + bz[f2]) / 3)
        for u, v in ((f0, f1), (f1, f2), (f2, f0)):
            segs.append([(bx[u], by[u]), (bx[v], by[v])])
    pc = PolyCollection(polys, array=np.array(cvals), cmap="Blues", edgecolors="none")
    pc.set_clim(min(cvals), max(cvals))  # ЛОКАЛЬНАЯ шкала — виден локальный градиент
    ax.add_collection(pc)
    ax.add_collection(LineCollection(segs, colors="0.5", linewidths=0.4))
    # стрелка уклона (вниз по склону): МНК-плоскость по 4 вершинам квада
    A = np.array([[qx[k], qy[k], 1.0] for k in range(4)])
    gx, gy, _ = np.linalg.lstsq(A, np.array([bz[q] for q in quad]), rcond=None)[0]
    gnorm = (gx * gx + gy * gy) ** 0.5
    if gnorm > 0:
        ax.annotate("", xy=(cxw + gx / gnorm * half * 0.7, cyw + gy / gnorm * half * 0.7), xytext=(cxw, cyw),
                    arrowprops=dict(arrowstyle="-|>", color="black", lw=1.6))
        ax.text(cxw, cyw - half * 0.92, "↓ уклон (стрелка) → диагональ хороша ПОПЕРЁК неё", fontsize=7, ha="center")
    ax.plot([bx[a], bx[b]], [by[a], by[b]], color="#d62728", lw=2.6, ls="--", label="было поперёк фичи (Делоне)")
    ax.plot([bx[c], bx[d]], [by[c], by[d]], color="#2ca02c", lw=2.6, label="стало вдоль фичи (DDT)")
    ax.set_xlim(win[0], win[1]); ax.set_ylim(win[2], win[3]); ax.set_aspect("equal")
    ax.set_title(f"перепад глубины = {relief:.1f} м", fontsize=10)
    ax.set_xticks([]); ax.set_yticks([])
    ax.legend(loc="upper right", fontsize=7)

for ax in axes[len(patches):]:
    ax.axis("off")
fig.suptitle("DDT (084): характерные участки — разворот диагонали вдоль фичи (красн.=было поперёк, зел.=стало вдоль)",
             fontsize=13)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1], "| участков:", len(patches))
