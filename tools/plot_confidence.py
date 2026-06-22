#!/usr/bin/env python3
"""Гейт поля доверия (031, §0.5): геоморф-поверхность, где НИЗКАЯ уверенность видна прозрачностью
и штриховкой. Высокая уверенность (у соундингов/контуров) — непрозрачно; широкие пустые грани —
прозрачно/заштриховано. ТОЛЬКО рисование. Вход: stdin '# x y depth confidence', argv[1]=out.png."""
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

# Доверие в [0,1]; альфа = доверие (низкое => прозрачно). Штриховка там, где доверие ниже порога.
Cf = np.nan_to_num(C, nan=0.0)
ls = LightSource(azdeg=315, altdeg=40)
shade = ls.hillshade(-np.nan_to_num(Z, nan=np.nanmean(Z)), vert_exag=8, dx=1, dy=1)

fig, ax = plt.subplots(1, 3, figsize=(16.5, 5.6))

# (1) опорная поверхность — как она выглядит без учёта доверия.
ax[0].imshow(shade, cmap="gray", origin="lower")
ax[0].set_title("геоморф-поверхность (рельеф)")

# (2) та же поверхность, но прозрачность = доверие: где данных мало — поверхность «тает».
rgba = plt.cm.gray(shade)
rgba[..., 3] = Cf  # альфа-канал = доверие
ax[1].imshow(np.ones_like(shade), cmap="gray", vmin=0, vmax=1, origin="lower")  # белый фон
ax[1].imshow(rgba, origin="lower")
# штриховка поверх зон низкого доверия (порог = медиана) — второй, независимый от alpha канал
thr = float(np.nanmedian(Cf))
ax[1].contourf(np.arange(n), np.arange(n), Cf, levels=[0.0, thr], colors="none",
               hatches=["xxxx"])
ax[1].set_title(f"прозрачность=доверие; штрих <{thr:.2f} (низкое)")

# (3) само поле доверия.
im = ax[2].imshow(Cf, origin="lower", cmap="viridis", vmin=0, vmax=1)
ax[2].set_title("поле доверия C∈(0,1]")
fig.colorbar(im, ax=ax[2], fraction=0.046)

for a in ax:
    a.set_xticks([])
    a.set_yticks([])

lo, hi = float(np.nanmin(Cf)), float(np.nanmax(Cf))
fig.suptitle(f"Доверие реконструкции (§0.5): высоко у данных, низко в широких гранях "
             f"(C∈[{lo:.2f},{hi:.2f}])", fontsize=12)
fig.tight_layout(rect=[0, 0, 1, 0.96])
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
