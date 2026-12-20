#!/usr/bin/env python3
"""#237 session 2 fresh transfer check closed3 (orchestrator only; run once on the final rC).
  c3_flatpit_long_dx10   high-aspect flat pit rx 900 / ry 150 m, rotated 70 deg          no channel
  c3_pitchain5_dx12      five pits d 220 m, spacing 260 m, gently curved line            no channel
  c3_contour_straight_dx15 straight 220 m channel, no soundings within 400 m of axis      channel
  c3_nan120_dx10         160 m channel at -35 deg, 120 m NaN band crossing it at right angle (fixed 2026-12-21: first build ran the band almost along the channel)            channel
  c3_shallow_drying_dx10 90 m channel bed 1.4 m between drying banks (-0.5 m)            channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE / 'closed3'
L.OUT = OUT


def main():
    OUT.mkdir(exist_ok=True); man = {'scenes': {}}
    dx = 10.0; nx, ny = 181, 161
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx); none = np.zeros((ny, nx), bool)
    a = math.radians(70); u = (X - 900) * math.cos(a) + (Y - 800) * math.sin(a); v = -(X - 900) * math.sin(a) + (Y - 800) * math.cos(a)
    z = np.where((u / 900.0) ** 2 + (v / 150.0) ** 2 < 1, 14.0, 7.0)
    man['scenes']['c3_flatpit_long_dx10'] = L.build('c3_flatpit_long_dx10', 'basin', z, dx, none, [8, 10, 12])
    dx = 12.0; nx, ny = 161, 131
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx); none = np.zeros((ny, nx), bool)
    z = np.full((ny, nx), 9.0)
    for k in range(5):
        cx = 300 + 260 * k; cy = 700 + 120 * math.sin(k / 4 * math.pi)
        z = np.maximum(z, 9.0 + 6.0 * np.clip(1 - np.hypot(X - cx, Y - cy) / 110.0, 0, 1) ** 0.5)
    man['scenes']['c3_pitchain5_dx12'] = L.build('c3_pitchain5_dx12', 'basin', z, dx, none, [10, 12, 14])
    dx = 15.0; nx, ny = 131, 111
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.straight_axis(980.0, 820.0, 1700.0, 8.0)
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 220.0, 'half_bed': 95.0, 'relief': 8.0, 'side_slope': 0.35}])
    dd = M.seg_dist(X, Y, pts); truth = np.maximum(0.0, 8.0 - np.maximum(0.0, dd - 95.0) * 0.35) > 2.0
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 98)); levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    man['scenes']['c3_contour_straight_dx15'] = L.build('c3_contour_straight_dx15', 'channel', zz, dx, truth, levels.tolist(),
        axes=[{'points_xy': pts.tolist(), 'width_m': 220.0}], snd_drop=lambda x, y: float(M.seg_dist(np.array([x]), np.array([y]), pts)[0]) <= 400.0)
    dx = 10.0; nx, ny = 181, 161
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.straight_axis(900.0, 800.0, 1500.0, -35.0)
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 160.0, 'half_bed': 70.0, 'relief': 9.0, 'side_slope': 0.45}])
    dd = M.seg_dist(X, Y, pts); truth = np.maximum(0.0, 9.0 - np.maximum(0.0, dd - 70.0) * 0.45) > 2.25
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 98)); levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    man['scenes']['c3_nan120_dx10'] = L.build('c3_nan120_dx10', 'channel', zz, dx, truth, levels.tolist(),
        axes=[{'points_xy': pts.tolist(), 'width_m': 160.0}], nan_pred=lambda x, y: abs((x - 900) * 0.8192 + (y - 800) * -0.5736) <= 60)
    pts = M.quad_bezier((200.0, 300.0), (800.0, 1400.0), (1600.0, 900.0)); dd = M.seg_dist(X, Y, pts)
    z = -0.5 + 1.9 * np.clip((45.0 - dd) / 20.0, 0, 1)
    man['scenes']['c3_shallow_drying_dx10'] = L.build('c3_shallow_drying_dx10', 'channel', z, dx, dd <= 45.0, [0.0, 0.7],
        axes=[{'points_xy': pts.tolist(), 'width_m': 90.0}])
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1); print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
