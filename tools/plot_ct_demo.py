#!/usr/bin/env python3
"""Рисует P1 vs Clough-Tocher + КРИТЕРИИ гладкости/излома по данным ct_square_demo.
ТОЛЬКО рисование (вся геометрия/энергии посчитаны в C++). Вход: '# x y zn zc bn bc'."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LogNorm

rows = [list(map(float, ln.split())) for ln in sys.stdin if ln.strip() and not ln.startswith("#")]
d = np.array(rows)
x, y, zn, zc, bn, bc = (d[:, k] for k in range(6))
n = int(round(len(x) ** 0.5))
R = lambda a: a.reshape(n, n)
X, Y, ZN, ZC, BN, BC = R(x), R(y), R(zn), R(zc), R(bn), R(bc)

fig = plt.figure(figsize=(15, 9))
kw = dict(rstride=2, cstride=2, linewidth=0.2, edgecolor="0.3", antialiased=True)

ax1 = fig.add_subplot(2, 3, 1, projection="3d")
ax1.plot_surface(X, Y, ZN, cmap="viridis", vmin=5, vmax=7, **kw)
ax1.set_title("Исходная P1: фасеты + излом 31.6° по диагонали")
ax2 = fig.add_subplot(2, 3, 2, projection="3d")
ax2.plot_surface(X, Y, ZC, cmap="viridis", vmin=5, vmax=7, **kw)
ax2.set_title("Clough-Tocher (C1): излом 0°, гладко")
for ax in (ax1, ax2):
    ax.set_zlim(4.8, 7.2)
    ax.set_xlabel("x, м")
    ax.set_ylabel("y, м")
    ax.view_init(elev=22, azim=-60)

ax3 = fig.add_subplot(2, 3, 3)
idx = [np.argmin(np.abs(x - (10 - yy)) + np.abs(y - yy)) for yy in np.linspace(0, 10, n)]
s = np.linspace(0, np.hypot(10, 10), n)
ax3.plot(s, zn[idx], "o-", ms=3, color="tab:red", label="P1 (острый V)")
ax3.plot(s, zc[idx], "-", lw=2.5, color="tab:blue", label="Clough-Tocher (гладко)")
ax3.set_title("Сечение поперёк диагонали")
ax3.set_xlabel("вдоль B→D, м")
ax3.set_ylabel("высота, м")
ax3.grid(alpha=0.3)
ax3.legend()

# Карты изгибной энергии (thin-plate) — где «живёт» негладкость. Общий лог-масштаб.
floor = max(1e-3, BC[BC > 0].min())
norm = LogNorm(vmin=floor, vmax=max(BN.max(), BC.max()))
for k, (B, ttl) in enumerate([(BN, "P1: вся энергия на ребре"), (BC, "CT: энергия размазана, тонко")]):
    ax = fig.add_subplot(2, 3, 4 + k)
    im = ax.pcolormesh(X, Y, np.maximum(B, floor), norm=norm, cmap="inferno", shading="auto")
    ax.set_title("Изгибная энергия — " + ttl)
    ax.set_xlabel("x, м")
    ax.set_ylabel("y, м")
    ax.set_aspect("equal")
    fig.colorbar(im, ax=ax, fraction=0.046)

ax6 = fig.add_subplot(2, 3, 6)
ax6.axis("off")
ax6.text(0.0, 0.95, "КРИТЕРИИ (посчитаны в C++):", fontsize=12, weight="bold", va="top")
txt = (
    "1) Двугранный угол нормалей на ребре (ИЗЛОМ):\n"
    "     P1 = 31.6°     CT = 0.0°        ← C1 убирает\n\n"
    "2) Изгибная энергия ∫(z_xx²+2z_xy²+z_yy²) (ГЛАДКОСТЬ):\n"
    "     P1 = 37.9      CT = 8.8   (4×; для P1 ∝1/h → ∞)\n\n"
    "3) Дирихле ∫|∇z|² (membrane):\n"
    "     P1 = 7.70      CT = 9.82   ≈ равны → НЕ различает\n"
    "     (и даже выше у CT — наклон-то остаётся)"
)
ax6.text(0.0, 0.82, txt, fontsize=10.5, va="top", family="monospace")

fig.suptitle("Критерии гладкости/излома на квадрате 10м (A-C=5м, B-D=7м, вертикальные нормали)", fontsize=13)
fig.tight_layout(rect=[0, 0, 1, 0.97])
out = sys.argv[1] if len(sys.argv) > 1 else "ct_demo.png"
fig.savefig(out, dpi=125)
print("wrote", out)
