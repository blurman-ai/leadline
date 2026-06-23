#!/usr/bin/env python3
"""Гейт банок/ям: поверхность CT+купола + карта разницы (где банка поднята). ТОЛЬКО рисование.
Вход: stdin '# x y zct zbank', argv[1]=out.png."""
import sys
import numpy as np
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import LightSource

rows = [list(map(float, ln.replace("nan", "nan").split())) for ln in sys.stdin if ln.strip() and not ln.startswith("#")]
d = np.array(rows)
n = int(round(len(d) ** 0.5))
R = lambda c: d[:, c].reshape(n, n)
X, Y, ZC, ZB = R(0), R(1), R(2), R(3)
diff = ZB - ZC  # >0 там, где банка поднята (мельче)

ls = LightSource(azdeg=315, altdeg=40)
fig, ax = plt.subplots(1, 3, figsize=(16.5, 5.6))

ax[0].imshow(ls.hillshade(-np.nan_to_num(ZC, nan=np.nanmean(ZC)), vert_exag=8, dx=1, dy=1), cmap="gray", origin="lower")
ax[0].set_title("CT (без банок)")
ax[1].imshow(ls.hillshade(-np.nan_to_num(ZB, nan=np.nanmean(ZB)), vert_exag=8, dx=1, dy=1), cmap="gray", origin="lower")
ax[1].set_title("CT + купола банок (мельчайший видимый соундинг, shoal-bias)")
im = ax[2].imshow(np.abs(diff), origin="lower", cmap="inferno", vmin=0, vmax=max(0.1, np.nanmax(np.abs(diff))))
ax[2].set_title("|подъём| банок, м (где сработало)")
fig.colorbar(im, ax=ax[2], fraction=0.046)
for a in ax:
    a.set_xticks([])
    a.set_yticks([])

up = np.nanmax(np.abs(diff))
fig.suptitle(f"Банки/ямы на реальном дне: подъём к МЕЛЬЧАЙШЕМУ видимому соундингу — shoal-bias "
             f"(max {up:.2f} м; per-грань; Calder-Mayer 2003 / IHO S-44)", fontsize=11)
fig.tight_layout(rect=[0, 0, 1, 0.96])
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
