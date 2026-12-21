#!/usr/bin/env python3
"""#237 session 3 OPEN controls for round rH (orchestrator; open to executors).
A channel may be open only because it connects to deeper water; neither end leaves the scene.
  o7_ch_into_basin_dx14     straight channel, closed start inside the scene, the other end opens
                            into a deeper round basin                                      channel
  o7_ch_into_basin2_dx16    same idea, wider gentler channel, rotated, basin off-axis      channel
  o7_ch_into_basin3_dx12    bent channel into a deeper basin                               channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / 'F21' / 'limit_controls7'
L.OUT = OUT


def scene(man, name, dx, n, pts, w, hb, rel, sl, bc, bamp, bsig, tilt=(0.0006, 0.0004)):
    X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx)
    pts = np.asarray(pts, float)
    d = M.seg_dist(X, Y, pts)
    cut = np.maximum(0.0, rel - np.maximum(0.0, d - hb) * sl)
    basin = bamp * np.exp(-((X - bc[0]) ** 2 + (Y - bc[1]) ** 2) / (2 * bsig ** 2))
    z = 8.0 + tilt[0] * X + tilt[1] * Y + np.maximum(cut, basin + 0.0)
    truth = (cut > 0.25 * rel) & (basin < 0.25 * rel)
    lo, hi = float(np.percentile(z, 2)), float(z.max())
    levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0).tolist()
    man['scenes'][name] = L.build(name, 'channel', z, dx, truth, levels,
                                  axes=[{'points_xy': pts.tolist(), 'width_m': float(w)}], snd_step=3)


def main():
    OUT.mkdir(exist_ok=True); man = {'scenes': {}}
    scene(man, 'o7_ch_into_basin_dx14', 14.0, 170, [[350, 1100], [1800, 1350]], 210, 70, 8.0, 0.2, (1800, 1350), 9.5, 320)
    scene(man, 'o7_ch_into_basin2_dx16', 16.0, 165, [[500, 2100], [1700, 700]], 240, 80, 7.0, 0.15, (1780, 640), 9.0, 360)
    scene(man, 'o7_ch_into_basin3_dx12', 12.0, 170, M._qb((300.0, 400.0), (900.0, 1500.0), (1500.0, 1300.0)) if hasattr(M, '_qb') else M.quad_bezier((300.0, 400.0), (900.0, 1500.0), (1500.0, 1300.0)),
          180, 65, 7.5, 0.3, (1560, 1290), 10.0, 300)
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1); print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
