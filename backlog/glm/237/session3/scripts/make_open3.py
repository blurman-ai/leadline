#!/usr/bin/env python3
"""#237 session 3 OPEN controls from the rC critic findings (orchestrator; open to executors).
  o3_closed_smooth_a4_dx10   smooth closed depression 900 x 220 m (aspect ~4)          no channel
  o3_closed_smooth_a6_dx10   smooth closed depression 900 x 150 m (aspect ~6)          no channel
  o3_closed_smooth_a11_dx10  smooth closed depression 900 x 80 m (aspect ~11)          no channel
  o3_flat_long_snd_dx12      flat-floor closed pit 1000 x 160 m, rotated 40 deg, floor soundings  no channel
  o3_channel_pocket_dx10     open channel (both ends leave the scene) with an over-deepened pocket
                             whose deepest contour forms a closed ring inside the channel   channel
  o3_channel_to_basin_dx12   channel entering a closed basin at one end, open at the other  channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / 'F21' / 'limit_controls3'
L.OUT = OUT


def ell(X, Y, cx, cy, a, b, rot):
    r = math.radians(rot); u = (X - cx) * math.cos(r) + (Y - cy) * math.sin(r); v = -(X - cx) * math.sin(r) + (Y - cy) * math.cos(r)
    return np.sqrt((u / a) ** 2 + (v / b) ** 2)


def main():
    OUT.mkdir(exist_ok=True); man = {'scenes': {}}
    dx = 10.0; nx, ny = 181, 141
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx); none = np.zeros((ny, nx), bool)
    for tag, b in (('a4', 110.0), ('a6', 75.0), ('a11', 40.0)):
        e = ell(X, Y, 900, 700, 450, b, 15)
        z = 6.0 + 6.0 * np.clip(1 - e ** 2, 0, 1)
        man['scenes'][f'o3_closed_smooth_{tag}_dx10'] = L.build(f'o3_closed_smooth_{tag}_dx10', 'basin', z, dx, none, [7, 9, 11])
    dx = 12.0; nx, ny = 171, 151
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx); none = np.zeros((ny, nx), bool)
    z = np.where(ell(X, Y, 1020, 900, 500, 80, 40) < 1, 14.0, 8.0)
    man['scenes']['o3_flat_long_snd_dx12'] = L.build('o3_flat_long_snd_dx12', 'basin', z, dx, none, [9, 11, 13], snd_step=3)
    dx = 10.0; nx, ny = 181, 141
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.straight_axis(900.0, 700.0, 2000.0, 5.0)
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 170.0, 'half_bed': 70.0, 'relief': 7.0, 'side_slope': 0.4}])
    dd = M.seg_dist(X, Y, pts)
    pocket = 4.0 * np.clip(1 - ell(X, Y, 900, 700, 260, 60, 5) ** 2, 0, 1)
    zz = zz + pocket
    truth = np.maximum(0.0, 7.0 - np.maximum(0.0, dd - 70.0) * 0.4) > 1.75
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 99.9))
    levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    man['scenes']['o3_channel_pocket_dx10'] = L.build('o3_channel_pocket_dx10', 'channel', zz, dx, truth, levels.tolist(),
        axes=[{'points_xy': pts.tolist(), 'width_m': 170.0}])
    dx = 12.0; nx, ny = 171, 141
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = np.array([[0.0, 900.0], [700.0, 850.0], [1250.0, 750.0]])
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 180.0, 'half_bed': 75.0, 'relief': 7.0, 'side_slope': 0.4}])
    basin = 9.0 * np.clip(1 - ell(X, Y, 1550, 700, 330, 300, 0) ** 2, 0, 1)
    zz = np.maximum(zz, zz - zz + (8.0 + 0.0018 * X + 0.0012 * Y) + basin)
    dd = M.seg_dist(X, Y, pts)
    truth = (np.maximum(0.0, 7.0 - np.maximum(0.0, dd - 75.0) * 0.4) > 1.75) & (ell(X, Y, 1550, 700, 330, 300, 0) > 1)
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 99.5))
    levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    man['scenes']['o3_channel_to_basin_dx12'] = L.build('o3_channel_to_basin_dx12', 'channel', zz, dx, truth, levels.tolist(),
        axes=[{'points_xy': pts.tolist(), 'width_m': 180.0}])
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1); print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
