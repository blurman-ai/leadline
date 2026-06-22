#!/usr/bin/env python3
"""ТОЛЬКО рисование (027). Вход: stdin (GRID + строки F cx cy logA channel sink), argv[1]=out.png.
Грани-точки окрашены по log(A) накопления; русла (channel) — крупные жёлтые; sink — красные x."""
import sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

lines = sys.stdin.read().splitlines()
assert lines[0].startswith("GRID")
nx, ny = map(int, lines[0].split()[1:3])
xs = np.empty(nx * ny); ys = np.empty(nx * ny); zs = np.empty(nx * ny)
for k in range(nx * ny):
    x, y, z = map(float, lines[1 + k].split())
    xs[k], ys[k], zs[k] = x, y, z
Z = zs.reshape(ny, nx)

cx, cy, la, ch, sk = [], [], [], [], []
for ln in lines[1 + nx * ny:]:
    t = ln.split()
    if not t or t[0] != "F":
        continue
    cx.append(float(t[1])); cy.append(float(t[2])); la.append(float(t[3]))
    ch.append(int(t[4])); sk.append(int(t[5]))
cx = np.array(cx); cy = np.array(cy); la = np.array(la)
ch = np.array(ch); sk = np.array(sk)

fig, ax = plt.subplots(figsize=(9, 9))
ax.imshow(Z, origin="lower", extent=[xs.min(), xs.max(), ys.min(), ys.max()],
          cmap="gray_r", aspect="equal", alpha=0.55)
sc = ax.scatter(cx, cy, c=la, s=5, cmap="viridis")
fig.colorbar(sc, ax=ax, label="log10(накопление A)", shrink=0.7)
if ch.any():
    ax.scatter(cx[ch == 1], cy[ch == 1], s=14, facecolors="none", edgecolors="yellow",
               linewidths=0.6, label=f"русло ({int(ch.sum())})")
if sk.any():
    ax.scatter(cx[sk == 1], cy[sk == 1], s=10, c="red", marker="x", label=f"sink ({int(sk.sum())})")
if ch.any() or sk.any():
    ax.legend(loc="upper right")
ax.set_title("Накопление стока + русла (027): log(A) по граням, русла — slope-area Montgomery-Dietrich")
ax.set_xticks([]); ax.set_yticks([])
out = sys.argv[1] if len(sys.argv) > 1 else "flow_accum.png"
fig.tight_layout()
fig.savefig(out, dpi=90)
print(f"wrote {out}: channels={int(ch.sum())} sinks={int(sk.sum())}")
