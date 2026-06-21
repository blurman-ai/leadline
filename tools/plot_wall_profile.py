#!/usr/bin/env python3
"""Cross-section across the seawall: truth vs naive vs geomorph (the wall z-double, task 054).
Plotting only — reads the Stage-4 grids (truth/naive/geomorph) and draws. No geometry computed here.
Shows that the reconstructed bottom HOLDS the shallow quay depth right up to the wall, while the
naive method smears the deep water depth onto the shallow side. Usage: plot_wall_profile.py <s4dir> <out.png>
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402


def rd(p):
    t = open(p).read().split()
    nx, ny = int(t[0]), int(t[1])
    x0, y0, dx, dy = (float(v) for v in t[2:6])
    return np.array([float(z) for z in t[6:6 + nx * ny]]).reshape(ny, nx), (nx, ny, x0, y0, dx, dy)


d = sys.argv[1]
out = sys.argv[2]
T, (nx, ny, x0, y0, dx, dy) = rd(d + "/truth.grid")
N, _ = rd(d + "/naive.grid")
G, _ = rd(d + "/geomorph.grid")
WALLX, WY0, WY1 = 770.0, 210.0, 520.0  # из seabed.cpp (стена-причал)


def yj(y):
    return int(round((y - y0) / dy))


fig, (axm, axp) = plt.subplots(1, 2, figsize=(13.5, 5.4))

# Слева: карта дна (правда) сверху, где стена и где идёт разрез.
im = axm.imshow(T, origin="lower", extent=[x0, x0 + nx * dx, y0, y0 + ny * dy], cmap="viridis_r", aspect="equal")
axm.plot([WALLX, WALLX], [WY0, WY1], color="red", lw=2.6, label="стена (причал)")
axm.axhline(365, color="white", lw=1.1, ls="--")
axm.text(40, 380, "линия разреза", color="white", fontsize=9)
axm.set_title("Морское дно сверху: глубже — темнее")
axm.set_xlabel("x, метры")
axm.set_ylabel("y, метры")
axm.legend(loc="lower left", fontsize=9)
plt.colorbar(im, ax=axm, shrink=0.82, label="глубина, м (больше — глубже)")

# Справа: разрез поперёк стены на y=365.
j = yj(365)
xs = x0 + np.arange(nx) * dx
lo, hi = int((680 - x0) / dx), int((870 - x0) / dx)
xw = xs[lo:hi]
axp.plot(xw, T[j, lo:hi], color="black", lw=2.6, label="как на самом деле (правда)")
axp.plot(xw, N[j, lo:hi], color="#1f77b4", lw=2.0, ls="--", label="старый способ (наив) — смазывает")
axp.plot(xw, G[j, lo:hi], color="#2ca02c", lw=2.4, label="наш результат — держит глубину")
axp.axvline(WALLX, color="red", lw=1.6, alpha=0.6)
axp.text(WALLX + 3, axp.get_ylim()[0], "стена", color="red", fontsize=9, va="bottom")
axp.invert_yaxis()  # глубина растёт вниз — как под водой
axp.set_title("Разрез поперёк стены: у причала держим мелко, не смазываем")
axp.set_xlabel("x, метры (стена при x = 770)")
axp.set_ylabel("глубина, м (вниз — глубже)")
axp.legend(fontsize=9, loc="lower left")
axp.grid(alpha=0.3)

fig.suptitle("Причальная стена: дно держит проектную глубину вплотную к стене (задача 054)", fontsize=13)
fig.tight_layout(rect=(0, 0, 1, 0.96))
fig.savefig(out, dpi=115)
print("wrote", out)
