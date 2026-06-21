#!/usr/bin/env python3
"""Сравнение методов сглаживания по данным ct_square_demo: '# x y zP1 zPhong zCoons zCT'.
ТОЛЬКО рисование (геометрия в C++)."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

rows = [list(map(float, ln.split())) for ln in sys.stdin if ln.strip() and not ln.startswith("#")]
d = np.array(rows)
x, y = d[:, 0], d[:, 1]
n = int(round(len(x) ** 0.5))
R = lambda a: a.reshape(n, n)
X, Y = R(x), R(y)
surfs = [
    ("P1 наив", d[:, 2], "излом 29.8°"),
    ("Phong (оцен. нормали)", d[:, 3], "излом 2.6° — C0, остаток"),
    ("Coons билинейный (квад)", d[:, 4], "излом 0° — гладко"),
    ("Clough-Tocher (C1)", d[:, 5], "излом 0° — гладко"),
]

fig = plt.figure(figsize=(16, 8))
kw = dict(rstride=2, cstride=2, linewidth=0.2, edgecolor="0.3", antialiased=True)
for k, (name, z, sub) in enumerate(surfs):
    ax = fig.add_subplot(2, 4, k + 1, projection="3d")
    ax.plot_surface(X, Y, R(z), cmap="viridis", vmin=5, vmax=7, **kw)
    ax.set_zlim(4.8, 7.2)
    ax.set_title(f"{name}\n{sub}", fontsize=10)
    ax.set_xlabel("x,м")
    ax.set_ylabel("y,м")
    ax.view_init(elev=22, azim=-60)

# Сечение поперёк диагонали (анти-диагональ B→D, x+y=10).
idx = [np.argmin(np.abs(x - (10 - yy)) + np.abs(y - yy)) for yy in np.linspace(0, 10, n)]
s = np.linspace(0, np.hypot(10, 10), n)
axc = fig.add_subplot(2, 1, 2)
styles = [("P1 наив", "o-", "tab:red"), ("Phong", "--", "tab:orange"),
          ("Coons квад", "-", "tab:green"), ("Clough-Tocher", "-", "tab:blue")]
for (name, st, col), (_, z, _) in zip(styles, surfs):
    axc.plot(s, z[idx], st, ms=3, lw=2, color=col, label=name)
axc.set_title("Сечение поперёк диагонали-крешa: P1/Phong — острый V; Coons/CT — гладко", fontsize=11)
axc.set_xlabel("вдоль B→D, м")
axc.set_ylabel("высота, м")
axc.grid(alpha=0.3)
axc.legend(ncol=4)

fig.suptitle("Сравнение сглаживаний: наклонённый квад (A=5 B=10 C=8 D=7 м, нормали оценены из данных)", fontsize=13)
fig.tight_layout(rect=[0, 0, 1, 0.96])
out = sys.argv[1] if len(sys.argv) > 1 else "ct_demo.png"
fig.savefig(out, dpi=120)
print("wrote", out)
