#!/usr/bin/env python3
"""Thalweg gate: hillshade of analytical seabed + network of channels (blue) and ridges (red) on top.
PLOTTING ONLY. Input: stdin (GRID + polylines C/R), argv[1]=out.png."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource

lines = sys.stdin.read().splitlines()
nx, ny = map(int, lines[0].split()[1:3])
g = np.array([list(map(float, lines[1 + k].split())) for k in range(nx * ny)])
X = g[:, 0].reshape(ny, nx)
Y = g[:, 1].reshape(ny, nx)
Z = g[:, 2].reshape(ny, nx)
paths = lines[1 + nx * ny:]

fig, ax = plt.subplots(figsize=(7.5, 7.0))
ls = LightSource(azdeg=315, altdeg=40)
ax.imshow(ls.hillshade(-Z, vert_exag=6, dx=1, dy=1), cmap="gray", origin="lower",
          extent=[X.min(), X.max(), Y.min(), Y.max()])
nc = nr = 0
for ln in paths:
    t = ln.split()
    if not t:
        continue
    xs = list(map(float, t[1::2]))
    ys = list(map(float, t[2::2]))
    if t[0] == "C":
        ax.plot(xs, ys, "-", color="deepskyblue", lw=1.6, alpha=0.9)
        nc += 1
    else:
        ax.plot(xs, ys, "-", color="red", lw=1.2, alpha=0.8)
        nr += 1
ax.set_title(f"Thalwegs (blue, {nc}) and ridges (red, {nr}) over seabed relief")
ax.set_xticks([])
ax.set_yticks([])
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=110)
print(f"wrote {sys.argv[1]}: channels={nc} ridges={nr}")  # noqa: no translation needed for output
