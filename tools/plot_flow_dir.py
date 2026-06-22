#!/usr/bin/env python3
"""ТОЛЬКО рисование (026). Вход: stdin (GRID + строки F cx cy dirX dirY isFlat), argv[1]=out.png.
Рисует quiver направления стока поверх фонового рельефа дна; flat/pit-грани — красными точками."""
import sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

lines = sys.stdin.read().splitlines()
assert lines[0].startswith("GRID"), "ожидается GRID в первой строке"
nx, ny = map(int, lines[0].split()[1:3])
xs = np.empty(nx * ny); ys = np.empty(nx * ny); zs = np.empty(nx * ny)
for k in range(nx * ny):
    x, y, z = map(float, lines[1 + k].split())
    xs[k], ys[k], zs[k] = x, y, z
X = xs.reshape(ny, nx); Y = ys.reshape(ny, nx); Z = zs.reshape(ny, nx)

fcx, fcy, fdx, fdy, flatx, flaty = [], [], [], [], [], []
for ln in lines[1 + nx * ny:]:
    t = ln.split()
    if not t or t[0] != "F":
        continue
    cx, cy, dx, dy = map(float, t[1:5])
    if int(t[5]) == 1:
        flatx.append(cx); flaty.append(cy)
    else:
        fcx.append(cx); fcy.append(cy); fdx.append(dx); fdy.append(dy)

fig, ax = plt.subplots(figsize=(9, 9))
ax.imshow(Z, origin="lower", extent=[X.min(), X.max(), Y.min(), Y.max()],
          cmap="gray_r", aspect="equal")
# subsample стрелок (граней много) — каждая 3-я для читаемости
s = slice(None, None, 3)
ax.quiver(np.array(fcx)[s], np.array(fcy)[s], np.array(fdx)[s], np.array(fdy)[s],
          color="#28c0ff", scale=40, width=0.0025, alpha=0.9)
if flatx:
    ax.scatter(flatx, flaty, s=6, c="red", label=f"flat/pit ({len(flatx)})")
    ax.legend(loc="upper right")
ax.set_title(f"Направление стока по граням TIN (026): стрелки вниз по склону, {len(fcx)} граней")
ax.set_xticks([]); ax.set_yticks([])
out = sys.argv[1] if len(sys.argv) > 1 else "flow_dir.png"
fig.tight_layout()
fig.savefig(out, dpi=90)
print(f"wrote {out}: arrows={len(fcx)} flat={len(flatx)}")
