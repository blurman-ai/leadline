#!/usr/bin/env python3
"""Hillshade comparison of two .grid files (naive P1 vs Clough-Tocher) on real seabed. PLOTTING ONLY.
Input: argv[1]=naive.grid argv[2]=geomorph.grid argv[3]=out.png. Grid format: 'nx ny x0 y0 dx dy' + ny rows."""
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
ve = 8  # vertical exaggeration — seabed is gentle, otherwise facets are invisible

fig, ax = plt.subplots(1, 3, figsize=(16.5, 5.6))
for a, (z, t) in zip(ax[:2], [(zn, "naive P1 — faceted faces (terraces)"), (zc, "Clough-Tocher — smooth")]):
    a.imshow(ls.hillshade(-z, vert_exag=ve, dx=dx, dy=dx), cmap="gray", origin="lower")
    a.set_title(t, fontsize=12)
    a.set_xticks([])
    a.set_yticks([])

# Cross-section through middle row: naive — kinks on faces, CT — smooth.
r = zn.shape[0] // 2
x = np.arange(zn.shape[1]) * dx
ax[2].plot(x, zn[r], "-", color="tab:red", lw=1.0, label="naive P1 (kinks)")
ax[2].plot(x, zc[r], "-", color="tab:blue", lw=1.8, label="Clough-Tocher")
ax[2].set_title("Cross-section (middle row)", fontsize=12)
ax[2].set_xlabel("x, m")
ax[2].set_ylabel("depth, m")
ax[2].invert_yaxis()
ax[2].grid(alpha=0.3)
ax[2].legend()

fig.suptitle("Seabed surface: naive P1 vs Clough-Tocher (C1 + LSQ gradients + tension) — real seabed", fontsize=13)
fig.tight_layout(rect=[0, 0, 1, 0.96])
fig.savefig(sys.argv[3], dpi=130)
print("wrote", sys.argv[3])
