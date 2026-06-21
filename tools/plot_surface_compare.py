#!/usr/bin/env python3
"""Hillshade-сравнение двух .grid (наив P1 vs Clough-Tocher) на реальном дне. ТОЛЬКО рисование.
Вход: argv[1]=naive.grid argv[2]=geomorph.grid argv[3]=out.png. Формат grid: 'nx ny x0 y0 dx dy' + ny строк."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource


def readgrid(path):
    with open(path) as f:
        h = f.readline().split()
        nx, ny, dx = int(h[0]), int(h[1]), float(h[4])
        z = np.array([list(map(float, f.readline().split())) for _ in range(ny)])
    return z, dx


zn, dx = readgrid(sys.argv[1])
zc, _ = readgrid(sys.argv[2])
ls = LightSource(azdeg=315, altdeg=40)
ve = 8  # вертикальное преувеличение — дно пологое, иначе фасеты не видно

fig, ax = plt.subplots(1, 3, figsize=(16.5, 5.6))
for a, (z, t) in zip(ax[:2], [(zn, "наив P1 — фасетные грани (террасы)"), (zc, "Clough-Tocher — гладко")]):
    a.imshow(ls.hillshade(-z, vert_exag=ve, dx=dx, dy=dx), cmap="gray", origin="lower")
    a.set_title(t, fontsize=12)
    a.set_xticks([])
    a.set_yticks([])

# Сечение через средний ряд: наив — изломы на гранях, CT — гладко.
r = zn.shape[0] // 2
x = np.arange(zn.shape[1]) * dx
ax[2].plot(x, zn[r], "-", color="tab:red", lw=1.0, label="наив P1 (изломы)")
ax[2].plot(x, zc[r], "-", color="tab:blue", lw=1.8, label="Clough-Tocher")
ax[2].set_title("Сечение (средний ряд)", fontsize=12)
ax[2].set_xlabel("x, м")
ax[2].set_ylabel("глубина, м")
ax[2].invert_yaxis()
ax[2].grid(alpha=0.3)
ax[2].legend()

fig.suptitle("Поверхность дна: наив P1 vs Clough-Tocher (C1 + МНК-градиенты + натяжение) — реальное дно", fontsize=13)
fig.tight_layout(rect=[0, 0, 1, 0.96])
fig.savefig(sys.argv[3], dpi=130)
print("wrote", sys.argv[3])
