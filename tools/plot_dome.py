#!/usr/bin/env python3
"""Гейт 061 region-lift: точечный бугор vs СВЯЗНЫЙ купол над областью замкнутой изобаты. ТОЛЬКО рисование.
Вход: stdin '# x y zpoint zregion', argv[1]=out.png."""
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
X, Y, ZP, ZR = R(0), R(1), R(2), R(3)

ls = LightSource(azdeg=315, altdeg=40)
fig, ax = plt.subplots(1, 3, figsize=(16.5, 5.6))

ax[0].imshow(ls.hillshade(-ZP, vert_exag=12, dx=1, dy=1), cmap="gray", origin="lower")
ax[0].set_title("Точечный per-грань бугор (042 C/D)")
ax[1].imshow(ls.hillshade(-ZR, vert_exag=12, dx=1, dy=1), cmap="gray", origin="lower")
ax[1].set_title("СВЯЗНЫЙ region-купол над петлёй (061)")
lvl = float(np.max(ZR))
im = ax[2].imshow(lvl - ZR, origin="lower", cmap="inferno", vmin=0, vmax=max(0.1, float(np.max(lvl - ZR))))
ax[2].set_title("|подъём| region-купола, м")
fig.colorbar(im, ax=ax[2], fraction=0.046)
for a in ax:
    a.set_xticks([])
    a.set_yticks([])

up = float(np.max(lvl - ZR))
fig.suptitle(f"061 region-lift: банка как СВЯЗНЫЙ купол над областью замкнутой изобаты "
             f"(гладкий радиальный профиль (1−t²)², пик {up:.1f} м, 0 на контуре)", fontsize=11)
fig.tight_layout(rect=[0, 0, 1, 0.96])
fig.savefig(sys.argv[1], dpi=130)
print("wrote", sys.argv[1])
