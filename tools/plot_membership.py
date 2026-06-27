#!/usr/bin/env python3
"""Gate multi-scale fuzzy-membership bank/ridge (062). Membership field ∈[0,1] over analytical
seabed relief: HIGH membership should sit ON the bank (300,660), low on channel shoulders and
slope (single-scale smears there). Plotting only. Input: stdin '# x y depth membership',
argv[1]=out.png. Detector sources — Wood 1996 / Fisher-Wood-Cheng 2004 (see curvature.h)."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource

rows = [list(map(float, ln.split())) for ln in sys.stdin if ln.strip() and not ln.startswith("#")]
d = np.array(rows)
n = int(round(len(d) ** 0.5))
R = lambda c: d[:, c].reshape(n, n)
X, Y, Z, M = R(0), R(1), R(2), R(3)
Mf = np.nan_to_num(M, nan=0.0)

BANK = (300.0, 660.0)  # true bank center (SeabedParams)


def to_idx(xm, ym):
    return xm / 1000.0 * (n - 1), ym / 1000.0 * (n - 1)


ls = LightSource(azdeg=315, altdeg=40)
shade = ls.hillshade(-np.nan_to_num(Z, nan=np.nanmean(Z)), vert_exag=8, dx=1, dy=1)

fig, ax = plt.subplots(1, 3, figsize=(16.5, 5.6))

# (1) relief — where bank/channel/slope truly are.
ax[0].imshow(shade, cmap="gray", origin="lower")
bx, by = to_idx(*BANK)
ax[0].scatter([bx], [by], s=120, facecolors="none", edgecolors="red", linewidths=2)
ax[0].set_title("seabed relief (bank = red circle)")

# (2) membership over relief: opacity = membership (strong convexity at ALL scales).
ax[1].imshow(shade, cmap="gray", origin="lower")
ax[1].imshow(Mf, origin="lower", cmap="magma", vmin=0, vmax=1, alpha=0.6 * Mf)
ax[1].scatter([bx], [by], s=120, facecolors="none", edgecolors="cyan", linewidths=2)
ax[1].set_title("membership over relief (bank = cyan)")

# (3) membership field itself.
im = ax[2].imshow(Mf, origin="lower", cmap="magma", vmin=0, vmax=1)
ax[2].scatter([bx], [by], s=120, facecolors="none", edgecolors="cyan", linewidths=2)
ax[2].set_title("fuzzy-membership bank/ridge ∈[0,1]")
fig.colorbar(im, ax=ax[2], fraction=0.046)

for a in ax:
    a.set_xticks([])
    a.set_yticks([])

# skeptic-numbers right on the plot: membership mass near bank and its weighted centroid.
xm = X.ravel()
ym = Y.ravel()
mv = Mf.ravel()
near = np.hypot(xm - BANK[0], ym - BANK[1]) < 140.0
cx = float((mv * xm).sum() / mv.sum())
cy = float((mv * ym).sum() / mv.sum())
dist = float(np.hypot(cx - BANK[0], cy - BANK[1]))
fig.suptitle(
    "Multi-scale fuzzy-membership bank (062): scale-robust convexity. "
    f"mass at bank(<140m)={mv[near].sum() / mv.sum() * 100:.0f}%, weighted centroid d={dist:.0f}m",
    fontsize=11,
)
fig.tight_layout(rect=[0, 0, 1, 0.96])
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
