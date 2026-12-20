#!/usr/bin/env python3
"""#237 session 2 closed controls (orchestrator only; never copied to the executor scratch).

Fresh variants of the limit classes with other dx / geometry / sounding density:
  c2_flatpit_dx12      flat-bottom elliptic pit rx 600 / ry 200 m rotated 30 deg, relief 6 m   no channel
  c2_pitchain_dx15     three round pits, diameter 300 m, spacing 380 m, diagonal            no channel
  c2_shallow_bend_dx12 bent channel 100 m wide, bed 2.4 m in a 0.8 m flat                  channel
  c2_shallow_sparse_dx10 straight 70 m channel, bed 1.8 m in 0.3 m flat, sparse soundings   channel
  c2_nanstrip_dx15     200 m channel, 75 m NaN strip across it                              channel
"""
import json, math
from pathlib import Path
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE / 'closed2'
L.OUT = OUT


def main():
    OUT.mkdir(exist_ok=True)
    man = {'scenes': {}}
    # flat pit
    dx = 12.0; nx, ny = 151, 121
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx); none = np.zeros((ny, nx), bool)
    a = math.radians(30); u = (X - 900) * math.cos(a) + (Y - 720) * math.sin(a); v = -(X - 900) * math.sin(a) + (Y - 720) * math.cos(a)
    z = np.where((u / 600.0) ** 2 + (v / 200.0) ** 2 < 1, 16.0, 10.0)
    man['scenes']['c2_flatpit_dx12'] = L.build('c2_flatpit_dx12', 'basin', z, dx, none, [11, 13, 15])
    # pit chain
    dx = 15.0; nx, ny = 141, 121
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx); none = np.zeros((ny, nx), bool)
    z = np.full((ny, nx), 9.0)
    for k in range(3):
        r = np.hypot(X - (600 + 270 * k), Y - (500 + 270 * k))
        z = np.maximum(z, 9.0 + 7.0 * np.clip(1 - r / 150.0, 0, 1) ** 0.5)
    man['scenes']['c2_pitchain_dx15'] = L.build('c2_pitchain_dx15', 'basin', z, dx, none, [10, 12, 14])
    # shallow bend
    dx = 12.0; nx, ny = 151, 121
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.quad_bezier((150.0, 300.0), (900.0, 1300.0), (1650.0, 500.0))
    dd = M.seg_dist(X, Y, pts)
    z = 0.8 + 1.6 * np.clip((50.0 - dd) / 25.0, 0, 1)
    man['scenes']['c2_shallow_bend_dx12'] = L.build('c2_shallow_bend_dx12', 'channel', z, dx, dd <= 50.0, [1.2, 1.8],
                                                    axes=[{'points_xy': pts.tolist(), 'width_m': 100.0}])
    # shallow sparse
    dx = 10.0; nx, ny = 181, 141
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.straight_axis(900.0, 700.0, 1500.0, -20.0)
    dd = M.seg_dist(X, Y, pts)
    z = 0.3 + 1.5 * np.clip((35.0 - dd) / 17.5, 0, 1)
    man['scenes']['c2_shallow_sparse_dx10'] = L.build('c2_shallow_sparse_dx10', 'channel', z, dx, dd <= 35.0, [0.8, 1.3],
                                                      axes=[{'points_xy': pts.tolist(), 'width_m': 70.0}], snd_step=8)
    # nan strip
    dx = 15.0; nx, ny = 131, 101
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.straight_axis(980.0, 750.0, 1700.0, 12.0)
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 200.0, 'half_bed': 85.0, 'relief': 9.0, 'side_slope': 0.4}])
    dd = M.seg_dist(X, Y, pts)
    truth = np.maximum(0.0, 9.0 - np.maximum(0.0, dd - 85.0) * 0.4) > 0.25 * 9.0
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 98))
    levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    man['scenes']['c2_nanstrip_dx15'] = L.build('c2_nanstrip_dx15', 'channel', zz, dx, truth, levels.tolist(),
                                                axes=[{'points_xy': pts.tolist(), 'width_m': 200.0}], nan_box=(1100, 1175, 0, 1600))
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1)
    print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
