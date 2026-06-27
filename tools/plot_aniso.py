#!/usr/bin/env python3
"""Gate 030: anisotropic (steered MLS) vs isotropic (P1) interpolation vs truth.
PLOT only. Input: gates/aniso_analytic.dat (columns wx wy truth p1 iso_mls ani_mls
coherence), argv[1]=out.png. Geometry/errors computed by C++ (tools/aniso_gate), plot here.

Panels: (1) truth-seabed; (2) |P1−truth|; (3) |aniMLS−truth|; (4) coherence field c.
Caption: RMSE over all points and high-coherence band; on this analytic seabed P1 already near-optimal,
anisotropy only nudges surface slightly."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

dat = sys.argv[2] if len(sys.argv) > 2 else "gates/aniso_analytic.dat"
out = sys.argv[1] if len(sys.argv) > 1 else "gates/aniso_analytic.png"

rows = np.loadtxt(dat, skiprows=1)
wx, wy, truth, p1, iso_mls, ani_mls, coh = (rows[:, k] for k in range(7))


def rmse(pred, mask=None):
    e = pred - truth
    if mask is not None:
        e = e[mask]
    return float(np.sqrt(np.mean(e * e))) if e.size else 0.0


hi = coh >= 0.8
rmse_p1, rmse_iso, rmse_ani = rmse(p1), rmse(iso_mls), rmse(ani_mls)
rmse_iso_hi, rmse_ani_hi = rmse(iso_mls, hi), rmse(ani_mls, hi)


def grid(v):
    xs = np.unique(wx)
    ys = np.unique(wy)
    g = np.full((ys.size, xs.size), np.nan)
    xi = {x: i for i, x in enumerate(xs)}
    yi = {y: j for j, y in enumerate(ys)}
    for k in range(v.size):
        g[yi[wy[k]], xi[wx[k]]] = v[k]
    return g, [xs.min(), xs.max(), ys.min(), ys.max()]


fig, ax = plt.subplots(2, 2, figsize=(11, 10))
gt, ext = grid(truth)
ep1, _ = grid(np.abs(p1 - truth))
ean, _ = grid(np.abs(ani_mls - truth))
gc, _ = grid(coh)
emax = np.nanmax([np.nanmax(ep1), np.nanmax(ean)])

im0 = ax[0, 0].imshow(gt, origin="lower", extent=ext, cmap="viridis_r")
ax[0, 0].set_title("Truth-seabed (depth, m)")
fig.colorbar(im0, ax=ax[0, 0], shrink=0.8)

im1 = ax[0, 1].imshow(ep1, origin="lower", extent=ext, cmap="magma", vmin=0, vmax=emax)
ax[0, 1].set_title(f"|P1 − truth|  (RMSE={rmse_p1:.3f} m)")
fig.colorbar(im1, ax=ax[0, 1], shrink=0.8)

im2 = ax[1, 0].imshow(ean, origin="lower", extent=ext, cmap="magma", vmin=0, vmax=emax)
ax[1, 0].set_title(f"|aniso MLS − truth|  (RMSE={rmse_ani:.3f} m)")
fig.colorbar(im2, ax=ax[1, 0], shrink=0.8)

im3 = ax[1, 1].imshow(gc, origin="lower", extent=ext, cmap="cividis", vmin=0, vmax=1)
ax[1, 1].set_title("Coherence c (1=sharp direction)")
fig.colorbar(im3, ax=ax[1, 1], shrink=0.8)

for a in ax.flat:
    a.set_xticks([])
    a.set_yticks([])

fig.suptitle(
    "Anisotropic interpolation along slope/channel (030)\n"
    f"all points: P1={rmse_p1:.3f}  isoMLS={rmse_iso:.3f}  anisoMLS={rmse_ani:.3f} m    "
    f"|    c≥0.8: isoMLS={rmse_iso_hi:.3f}  anisoMLS={rmse_ani_hi:.3f} m",
    fontsize=11,
)
fig.tight_layout(rect=[0, 0, 1, 0.95])
fig.savefig(out, dpi=110)
print(f"wrote {out}: rmse P1={rmse_p1:.4f} isoMLS={rmse_iso:.4f} aniMLS={rmse_ani:.4f}")
