#!/usr/bin/env python3
"""#237 session 3 OPEN controls for round rH, from the rG critic finding F1 (orchestrator; open to
executors). The chart's contour interval is coarser than the feature relief, so no isobath closes
around the feature; it is described by soundings and the TIN only. Background: tilted plane,
contours are open lines across the scene.
  o8_flatpit_noiso_a35_dx10    closed flat-bottom rectangular pit 500 x 140 m, relief 3.5 m    no channel
  o8_flatpit_noiso_a8_dx12     closed flat-bottom rectangular pit 1200 x 150 m, relief 3.5 m   no channel
  o8_capsule_noiso_a5_dx14     closed capsule pit 1000 x 200 m, relief 3 m, sparse soundings    no channel
  o8_channel_noiso_dx12        channel 1400 x 140 m, relief 3.5 m, one end leaves the scene     channel
  o8_channel_noiso2_dx10       bent channel 120 m, relief 3 m, open at one end                  channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / 'F21' / 'limit_controls8'
L.OUT = OUT
LEVELS = [5.0, 11.0, 14.0]


def bg(X, Y, cx, cy):
    return 6.0 + 0.0030 * (X - cx) + 0.0020 * (Y - cy)        # bank ~6 m at the feature


def rot(X, Y, cx, cy, deg):
    r = math.radians(deg)
    return (X - cx) * math.cos(r) + (Y - cy) * math.sin(r), -(X - cx) * math.sin(r) + (Y - cy) * math.cos(r)


def pit(man, name, dx, n, hl, hw, ang, rel, outline, snd):
    X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx
    u, v = rot(X, Y, c, c, ang)
    if outline == 'rect':
        sd = np.minimum(hl - np.abs(u), hw - np.abs(v))
    else:
        au = np.abs(u); sd = hw - np.where(au <= hl - hw, np.abs(v), np.hypot(au - (hl - hw), v))
    z = bg(X, Y, c, c) + rel * np.clip((sd + 20.0) / 40.0, 0, 1)
    man['scenes'][name] = L.build(name, 'basin', z, dx, np.zeros(X.shape, bool), LEVELS, snd_step=snd)


def channel(man, name, dx, n, pts, w, rel):
    X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx
    pts = np.asarray(pts, float); d = M.seg_dist(X, Y, pts); hb = 0.35 * w
    cut = np.maximum(0.0, rel - np.maximum(0.0, d - hb) * (rel / (0.15 * w)))
    z = bg(X, Y, c, c) + cut
    man['scenes'][name] = L.build(name, 'channel', z, dx, cut > 0.25 * rel, LEVELS,
                                  axes=[{'points_xy': pts.tolist(), 'width_m': float(w)}], snd_step=3)


def main():
    OUT.mkdir(exist_ok=True); man = {'scenes': {}}
    pit(man, 'o8_flatpit_noiso_a35_dx10', 10.0, 161, 250.0, 70.0, 20.0, 3.5, 'rect', 3)
    pit(man, 'o8_flatpit_noiso_a8_dx12', 12.0, 171, 600.0, 75.0, -35.0, 3.5, 'rect', 4)
    pit(man, 'o8_capsule_noiso_a5_dx14', 14.0, 161, 500.0, 100.0, 70.0, 3.0, 'capsule', 7)
    channel(man, 'o8_channel_noiso_dx12', 12.0, 171, [[-40.0, 900.0], [1400.0, 1150.0]], 140.0, 3.5)
    channel(man, 'o8_channel_noiso2_dx10', 10.0, 171, M.quad_bezier((1720.0, 300.0), (900.0, 600.0), (500.0, 1400.0)), 120.0, 3.0)
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1); print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
