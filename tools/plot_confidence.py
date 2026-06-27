#!/usr/bin/env python3
"""Gate confidence field (031, §0.5): geomorph-surface where LOW confidence is visible by transparency
and hatching. High confidence (near soundings/contours) — opaque; wide empty faces —
transparent/hatched. PLOT only. Input: stdin '# x y depth confidence', argv[1]=out.png."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource

plt.rcParams["hatch.color"] = (0.6, 0.0, 0.0, 0.55)
plt.rcParams["hatch.linewidth"] = 0.5

rows = [list(map(float, ln.split())) for ln in sys.stdin if ln.strip() and not ln.startswith("#")]
d = np.array(rows)
n = int(round(len(d) ** 0.5))
R = lambda c: d[:, c].reshape(n, n)
X, Y, Z, C = R(0), R(1), R(2), R(3)

# Confidence in [0,1]; alpha = confidence (low => transparent). Hatch where confidence below threshold.
Cf = np.nan_to_num(C, nan=0.0)
ls = LightSource(azdeg=315, altdeg=40)
shade = ls.hillshade(-np.nan_to_num(Z, nan=np.nanmean(Z)), vert_exag=8, dx=1, dy=1)

fig, ax = plt.subplots(1, 3, figsize=(16.5, 5.6))

# (1) reference surface — how it looks without confidence.
ax[0].imshow(shade, cmap="gray", origin="lower")
ax[0].set_title("geomorph-surface (relief)")

# (2) same surface, transparency = confidence: little data → surface "fades".
rgba = plt.cm.gray(shade)
rgba[..., 3] = Cf  # alpha-channel = confidence
ax[1].imshow(np.ones_like(shade), cmap="gray", vmin=0, vmax=1, origin="lower")  # white background
ax[1].imshow(rgba, origin="lower")
# Hatch over low-confidence zones (threshold = median) — separate alpha-independent channel
thr = float(np.nanmedian(Cf))
ax[1].contourf(np.arange(n), np.arange(n), Cf, levels=[0.0, thr], colors="none",
               hatches=["xxxx"])
ax[1].set_title(f"transparency=confidence; hatch <{thr:.2f} (low)")

# (3) confidence field itself.
im = ax[2].imshow(Cf, origin="lower", cmap="viridis", vmin=0, vmax=1)
ax[2].set_title("confidence field C∈(0,1]")
fig.colorbar(im, ax=ax[2], fraction=0.046)

for a in ax:
    a.set_xticks([])
    a.set_yticks([])

lo, hi = float(np.nanmin(Cf)), float(np.nanmax(Cf))
fig.suptitle(f"Reconstruction confidence (§0.5): high near data, low in wide faces "
             f"(C∈[{lo:.2f},{hi:.2f}])", fontsize=12)
fig.tight_layout(rect=[0, 0, 1, 0.96])
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
