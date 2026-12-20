#!/usr/bin/env python3
"""#237 session 2: OPEN constructed controls reproducing the classes that failed the closed battery
for executor rB (channel, pit chain, data gap) plus a closed-pit variant with floor soundings.
Written by the orchestrator from the class definitions, not from closed geometry:
  o2_contour_channel_dx10 bent 160 m channel, relief 9 m, all soundings within 320 m of the axis removed
                          (described by contour tongues only)                              channel
  o2_flatpit_snd_dx12     flat-bottom pit rx 700 / ry 220 m, rotated -20 deg, dense soundings
                          including the floor                                              no channel
  o2_pitchain_dx12        four round pits d 290 m, spacing 320 m, along a 35 deg line      no channel
  o2_nanoblique_dx12      180 m channel rotated 25 deg, 70 m NaN strip along x (oblique)    channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / 'F21' / 'limit_controls2'
L.OUT = OUT


def main():
    OUT.mkdir(exist_ok=True)
    man = {'scenes': {}}
    dx = 10.0; nx, ny = 181, 141
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.quad_bezier((150.0, 250.0), (850.0, 1350.0), (1650.0, 450.0))
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 160.0, 'half_bed': 70.0, 'relief': 9.0, 'side_slope': 0.45}])
    dd = M.seg_dist(X, Y, pts)
    truth = np.maximum(0.0, 9.0 - np.maximum(0.0, dd - 70.0) * 0.45) > 0.25 * 9.0
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 98))
    levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    def in_channel(x, y):
        return float(M.seg_dist(np.array([x]), np.array([y]), pts)[0]) <= 320.0
    man['scenes']['o2_contour_channel_dx10'] = L.build('o2_contour_channel_dx10', 'channel', zz, dx, truth, levels.tolist(),
        axes=[{'points_xy': pts.tolist(), 'width_m': 160.0}], snd_drop=in_channel)
    dx = 12.0; nx, ny = 161, 121
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx); none = np.zeros((ny, nx), bool)
    a = math.radians(-20); u = (X - 960) * math.cos(a) + (Y - 720) * math.sin(a); v = -(X - 960) * math.sin(a) + (Y - 720) * math.cos(a)
    z = np.where((u / 700.0) ** 2 + (v / 220.0) ** 2 < 1, 15.0, 8.0)
    man['scenes']['o2_flatpit_snd_dx12'] = L.build('o2_flatpit_snd_dx12', 'basin', z, dx, none, [9, 11, 13], snd_step=3)
    z = np.full((ny, nx), 8.0)
    for k in range(4):
        cx = 500 + 320 * k * math.cos(math.radians(35)); cy = 300 + 320 * k * math.sin(math.radians(35))
        r = np.hypot(X - cx, Y - cy)
        z = np.maximum(z, 8.0 + 7.0 * np.clip(1 - r / 145.0, 0, 1) ** 0.5)
    man['scenes']['o2_pitchain_dx12'] = L.build('o2_pitchain_dx12', 'basin', z, dx, none, [9, 11, 13])
    pts = M.straight_axis(960.0, 720.0, 1600.0, 25.0)
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 180.0, 'half_bed': 75.0, 'relief': 9.0, 'side_slope': 0.42}])
    dd = M.seg_dist(X, Y, pts)
    truth = np.maximum(0.0, 9.0 - np.maximum(0.0, dd - 75.0) * 0.42) > 0.25 * 9.0
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 98))
    levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    man['scenes']['o2_nanoblique_dx12'] = L.build('o2_nanoblique_dx12', 'channel', zz, dx, truth, levels.tolist(),
        axes=[{'points_xy': pts.tolist(), 'width_m': 180.0}], nan_pred=lambda x, y: 690 <= y <= 760)
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1)
    print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
