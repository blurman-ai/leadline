#!/usr/bin/env python3
"""Гейт 030: анизотропная (steered MLS) vs изотропная (P1) интерполяция против truth.
ТОЛЬКО рисование. Вход: gates/aniso_analytic.dat (столбцы wx wy truth p1 iso_mls ani_mls
coherence), argv[1]=out.png. Геометрию/ошибки считает C++ (tools/aniso_gate), здесь — отрисовка.

Панели: (1) truth-дно; (2) |P1−truth|; (3) |aniMLS−truth|; (4) поле когерентности c.
В подписи — RMSE по всем точкам и по полосе высокой когерентности; видно честно, что на этом
аналитическом дне P1 уже почти оптимален, а направленность лишь чуть двигает поверхность."""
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
ax[0, 0].set_title("Truth-дно (глубина, м)")
fig.colorbar(im0, ax=ax[0, 0], shrink=0.8)

im1 = ax[0, 1].imshow(ep1, origin="lower", extent=ext, cmap="magma", vmin=0, vmax=emax)
ax[0, 1].set_title(f"|P1 − truth|  (RMSE={rmse_p1:.3f} м)")
fig.colorbar(im1, ax=ax[0, 1], shrink=0.8)

im2 = ax[1, 0].imshow(ean, origin="lower", extent=ext, cmap="magma", vmin=0, vmax=emax)
ax[1, 0].set_title(f"|анизо MLS − truth|  (RMSE={rmse_ani:.3f} м)")
fig.colorbar(im2, ax=ax[1, 0], shrink=0.8)

im3 = ax[1, 1].imshow(gc, origin="lower", extent=ext, cmap="cividis", vmin=0, vmax=1)
ax[1, 1].set_title("Когерентность c (1=чёткое направление)")
fig.colorbar(im3, ax=ax[1, 1], shrink=0.8)

for a in ax.flat:
    a.set_xticks([])
    a.set_yticks([])

fig.suptitle(
    "Анизотропная интерполяция вдоль склона/русла (030)\n"
    f"все точки: P1={rmse_p1:.3f}  изоMLS={rmse_iso:.3f}  анизоMLS={rmse_ani:.3f} м    "
    f"|    c≥0.8: изоMLS={rmse_iso_hi:.3f}  анизоMLS={rmse_ani_hi:.3f} м",
    fontsize=11,
)
fig.tight_layout(rect=[0, 0, 1, 0.95])
fig.savefig(out, dpi=110)
print(f"wrote {out}: rmse P1={rmse_p1:.4f} isoMLS={rmse_iso:.4f} aniMLS={rmse_ani:.4f}")
