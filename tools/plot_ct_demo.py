#!/usr/bin/env python3
"""Comparison of smoothing methods on ct_square_demo data: '# x y zP1 zPhong zCoons zCT'.
Plotting only (geometry in C++)."""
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
    ("P1 naive", d[:, 2], "kink 29.8°"),
    ("Phong (estimated normals)", d[:, 3], "kink 2.6° — C0, residual"),
    ("Coons bilinear (quad)", d[:, 4], "kink 0° — smooth"),
    ("Clough-Tocher (C1)", d[:, 5], "kink 0° — smooth"),
]

fig = plt.figure(figsize=(16, 8))
kw = dict(rstride=2, cstride=2, linewidth=0.2, edgecolor="0.3", antialiased=True)
for k, (name, z, sub) in enumerate(surfs):
    ax = fig.add_subplot(2, 4, k + 1, projection="3d")
    ax.plot_surface(X, Y, R(z), cmap="viridis", vmin=5, vmax=7, **kw)
    ax.set_zlim(4.8, 7.2)
    ax.set_title(f"{name}\n{sub}", fontsize=10)
    ax.set_xlabel("x, m")
    ax.set_ylabel("y, m")
    ax.view_init(elev=22, azim=-60)

# Cross-section along diagonal (anti-diagonal B→D, x+y=10).
idx = [np.argmin(np.abs(x - (10 - yy)) + np.abs(y - yy)) for yy in np.linspace(0, 10, n)]
s = np.linspace(0, np.hypot(10, 10), n)
axc = fig.add_subplot(2, 1, 2)
styles = [("P1 naive", "o-", "tab:red"), ("Phong", "--", "tab:orange"),
          ("Coons quad", "-", "tab:green"), ("Clough-Tocher", "-", "tab:blue")]
for (name, st, col), (_, z, _) in zip(styles, surfs):
    axc.plot(s, z[idx], st, ms=3, lw=2, color=col, label=name)
axc.set_title("Cross-section along diagonal-crest: P1/Phong — sharp V; Coons/CT — smooth", fontsize=11)
axc.set_xlabel("along B→D, m")
axc.set_ylabel("height, m")
axc.grid(alpha=0.3)
axc.legend(ncol=4)

fig.suptitle("Smoothing comparison: tilted quad (A=5 B=10 C=8 D=7 m, normals estimated from data)", fontsize=13)
fig.tight_layout(rect=[0, 0, 1, 0.96])
out = sys.argv[1] if len(sys.argv) > 1 else "ct_demo.png"
fig.savefig(out, dpi=120)
print("wrote", out)
