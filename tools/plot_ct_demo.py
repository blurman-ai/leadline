#!/usr/bin/env python3
"""Рисует исходную P1-триангуляцию vs сглаженную Clough-Tocher по данным ct_square_demo.
ТОЛЬКО рисование — никакой геометрии (вся логика в C++). Вход: stdin '# x y znaive zct'."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

rows = [list(map(float, ln.split())) for ln in sys.stdin if ln.strip() and not ln.startswith("#")]
d = np.array(rows)
x, y, zn, zc = d[:, 0], d[:, 1], d[:, 2], d[:, 3]
n = int(round(len(x) ** 0.5))
X, Y = x.reshape(n, n), y.reshape(n, n)
ZN, ZC = zn.reshape(n, n), zc.reshape(n, n)

fig = plt.figure(figsize=(15, 5.2))
kw = dict(rstride=2, cstride=2, linewidth=0.2, edgecolor="0.3", antialiased=True)

ax1 = fig.add_subplot(1, 3, 1, projection="3d")
ax1.plot_surface(X, Y, ZN, cmap="viridis", vmin=5, vmax=7, **kw)
ax1.set_title("Исходная триангуляция (P1)\nфасеты + излом по диагонали", fontsize=11)

ax2 = fig.add_subplot(1, 3, 2, projection="3d")
ax2.plot_surface(X, Y, ZC, cmap="viridis", vmin=5, vmax=7, **kw)
ax2.set_title("Сглаженная Clough-Tocher (C1)\nизлом убран", fontsize=11)

for ax in (ax1, ax2):
    ax.set_zlim(4.8, 7.2)
    ax.set_xlabel("x, м")
    ax.set_ylabel("y, м")
    ax.set_zlabel("высота, м")
    ax.view_init(elev=22, azim=-60)

# Сечение перпендикулярно диагонали-креше A-C (вдоль анти-диагонали B->D, x+y=10).
ax3 = fig.add_subplot(1, 3, 3)
idx = [np.argmin(np.abs(x - (10 - yy)) + np.abs(y - yy)) for yy in np.linspace(0, 10, n)]
s = np.linspace(0, np.hypot(10, 10), n)
ax3.plot(s, zn[idx], "o-", ms=3, label="исходная P1 (V-излом)", color="tab:red")
ax3.plot(s, zc[idx], "-", lw=2.5, label="Clough-Tocher (гладко)", color="tab:blue")
ax3.set_title("Сечение поперёк диагонали-крешa", fontsize=11)
ax3.set_xlabel("вдоль B→D, м")
ax3.set_ylabel("высота, м")
ax3.grid(alpha=0.3)
ax3.legend(fontsize=9)

fig.suptitle("Квадрат 10 м: диагональ A-C=5 м, B-D=7 м, вертикальные нормали", fontsize=12)
fig.tight_layout()
out = sys.argv[1] if len(sys.argv) > 1 else "ct_demo.png"
fig.savefig(out, dpi=130)
print("wrote", out)
