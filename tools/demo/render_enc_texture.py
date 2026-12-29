"""Generate a crisp, authentic NOAA ENC / IHO S-52 (day) chart texture from scene.npz.

Strictly matches the exact world coordinates [X0, X1] x [Y0, Y1] of the 3D Lituya Bay meshes so it
can be UV-mapped directly onto the seabed and land in Blender with zero drift.

Note: Shallow water is darker blue (standard nautical chart convention, IHO S-4 / S-52).
"""
import math
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.colors import BoundaryNorm, ListedColormap
import matplotlib.tri as mtri
import numpy as np

scene_path, out_path = sys.argv[1], sys.argv[2]
D = np.load(scene_path)

# Exact world bounding box matching the Blender UV mapping
X0, X1 = -400.0, 9200.0
Y0, Y1 = -400.0, 8800.0

v = D["v_naive"]
f = D["f_naive"]
snd = D["snd"]
iso = D["iso"]
shore = D["shore"]
contours = D["contours"]

# IHO S-52 / NOAA ENC Day palette: shallow = stronger blue, deep = near-white paper
LEVELS = [0.0, 5.4, 9.1, 18.2, 36.5, 54.8, 73.1, 200.0]
COLORS = [
    "#7fb9d9",  # 0 - 5.4 m (shallowest blue)
    "#a8cfe6",  # 5.4 - 9.1 m
    "#cde3f0",  # 9.1 - 18.2 m
    "#e5f0f6",  # 18.2 - 36.5 m
    "#eef5f9",  # 36.5 - 54.8 m
    "#f4f8fb",  # 54.8 - 73.1 m
    "#f8fbfd",  # > 73.1 m (deep white)
]
LAND_PAPER = "#e6d8b3"
SHORE_INK = "#2b3236"
CONTOUR_INK = "#3f5d75"
SOUNDING_INK = "#16202a"
GRID_INK = "#6e8699"

fig = plt.figure(figsize=(10.24, 10.24), dpi=300, facecolor=LAND_PAPER)
ax = fig.add_axes([0.0, 0.0, 1.0, 1.0], facecolor=LAND_PAPER)
ax.set_xlim(X0, X1)
ax.set_ylim(Y0, Y1)
ax.set_aspect("equal", adjustable="box")
ax.axis("off")

# 1. Filled depth bands using exact chart triangulation (S-52 shallow-darker convention)
# Filter out degenerate triangles
a, b, c = (v[f[:, i], :2] for i in range(3))
area = np.abs((b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]))
f_good = f[area > 1e-3]
tri = mtri.Triangulation(v[:, 0], v[:, 1], f_good)
cmap = ListedColormap(COLORS)
norm = BoundaryNorm(LEVELS, cmap.N)
ax.tricontourf(tri, v[:, 2], levels=LEVELS, cmap=cmap, norm=norm, zorder=1)

# 2. Subtle nautical graticule grid (every 1000 m)
for gx in range(0, 9500, 1000):
    ax.plot([gx, gx], [Y0, Y1], color=GRID_INK, lw=0.45, alpha=0.35, ls="-", zorder=2)
for gy in range(0, 9500, 1000):
    ax.plot([X0, X1], [gy, gy], color=GRID_INK, lw=0.45, alpha=0.35, ls="-", zorder=2)

# 3. Charted contours (solid crisp blue-slate lines)
if len(iso):
    lc = LineCollection(iso, colors=CONTOUR_INK, linewidths=1.05, alpha=0.92, zorder=3)
    ax.add_collection(lc)

# 4. Shoreline (heavy dark nautical ink)
if len(shore):
    ls_c = LineCollection(shore, colors=SHORE_INK, linewidths=2.0, alpha=0.96, zorder=4)
    ax.add_collection(ls_c)

# 5. Sounding numerals with greedy non-overlap placement (authentic ENC look)
# Sort shallowest first (safe-side priority, IHO S-4)
order = np.argsort(snd[:, 2], kind="stable")
placed = []  # (x, y, rx, ry)
for idx in order:
    x, y, d = float(snd[idx, 0]), float(snd[idx, 1]), float(snd[idx, 2])
    if d <= 0.1 or not (X0 + 80 <= x <= X1 - 80 and Y0 + 80 <= y <= Y1 - 80):
        continue
    label = f"{d:.1f}" if d < 10.0 else f"{d:.0f}"
    # Approximate box in world metres
    rx = 115.0 + 38.0 * len(label)
    ry = 110.0
    clash = False
    for px, py, prx, pry in placed:
        if abs(x - px) < (rx + prx) and abs(y - py) < (ry + pry):
            clash = True
            break
    if clash:
        continue
    placed.append((x, y, rx, ry))
    # Subtle tiny halo behind numeral so it stays legible across contour lines
    ax.text(
        x, y, label,
        fontsize=6.2, fontweight="bold", fontfamily="DejaVu Sans",
        color=SOUNDING_INK, ha="center", va="center", zorder=6,
        bbox=dict(boxstyle="square,pad=0.05", facecolor=(1, 1, 1, 0.35), edgecolor="none"),
    )

# 6. Contour depth labels on longer charted segments
# Estimate level of each segment from v_naive z at endpoints or midpoint
def drape_mid(segs):
    # Quick nearest sounding/vertex depth lookup
    mids = segs.mean(axis=1)
    # Vectorized chunked nearest neighbour is fast for 692? We have 10k verts.
    return mids

mids = iso.mean(axis=1)
label_placed = []
for lv in [5.4, 9.1, 18.2, 36.5, 54.8, 73.1]:
    # Pick vertices close to this level
    on_lv = np.abs(v[:, 2] - lv) < 0.08
    if not np.any(on_lv):
        continue
    pts = v[on_lv, :2]
    # Thin out evenly along space
    step = max(1, len(pts) // 24)
    for x, y in pts[::step]:
        if not (X0 + 250 <= x <= X1 - 250 and Y0 + 250 <= y <= Y1 - 250):
            continue
        if any(math.hypot(x - lx, y - ly) < 1100.0 for lx, ly in label_placed):
            continue
        # Don't sit directly on top of a sounding numeral
        if any(abs(x - px) < 260.0 and abs(y - py) < 200.0 for px, py, _, _ in placed):
            continue
        label_placed.append((float(x), float(y)))
        ax.text(
            float(x), float(y), f"{lv:g}",
            fontsize=6.6, fontweight="bold", fontfamily="DejaVu Sans",
            color="#2b465c", ha="center", va="center", zorder=5,
            bbox=dict(boxstyle="round,pad=0.14", facecolor="#f4f8fb", edgecolor=CONTOUR_INK, lw=0.45, alpha=0.92),
        )

# 7. Subtle outer chart border frame
ax.plot([X0 + 30, X1 - 30, X1 - 30, X0 + 30, X0 + 30],
        [Y0 + 30, Y0 + 30, Y1 - 30, Y1 - 30, Y0 + 30],
        color=SHORE_INK, lw=2.2, zorder=7)

os.makedirs(os.path.dirname(out_path), exist_ok=True)
fig.savefig(out_path, dpi=300, facecolor=LAND_PAPER)
plt.close(fig)
print(f"WROTE {out_path} ({len(placed)} sounding labels, {len(label_placed)} contour labels)")
