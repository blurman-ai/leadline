"""limit_controls10b (orchestrator, 2026-12-21, round rJ): curved sounding-only channels and
bent closed troughs, contour interval coarser than the relief. Open reproduction of the lc8
`o8_channel_noiso2` failure (bent sounding-only channel lost by every version up to rI).

  o10_bend_q1_dx10       quadratic bend, w 120 m, relief 3 m, one end leaves the scene     channel
  o10_bend_q2_dx12       stronger quadratic bend, w 150 m, relief 4 m, leaves the scene    channel
  o10_bend_s_dx12        S-bend (cubic), w 130 m, relief 3.5 m, leaves the scene           channel
  o10_bend_tight_dx14    tight quadratic bend, w 160 m, relief 4 m, leaves the scene      channel
  o10_trough_bent_flat_dx12  bent closed flat-bottom trough 1100 x 150 m, relief 3.5 m     no channel
  o10_trough_bent_smooth_dx10 bent closed smooth trough 1000 x 130 m, relief 3 m           no channel

No source isobath lies within 2 widths of any channel axis or inside 1 width of a trough
(checked at build time)."""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / 'F21' / 'limit_controls10b'
L.OUT = OUT
LEVELS = [3.0, 12.5, 16.0]


def bg(X, Y, c):
    return 6.0 + 0.0015 * (X - c) - 0.0010 * (Y - c)


def check_levels(z, corr, name):
    lo, hi = float(z[corr].min()), float(z[corr].max())
    bad = [lv for lv in LEVELS if lo <= lv <= hi]
    assert not bad, f'{name}: level {bad} inside corridor depth range {lo:.2f}-{hi:.2f}'


def channel(man, name, dx, n, pts, w, rel, basin=None):
    X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx
    pts = np.asarray(pts, float); d = M.seg_dist(X, Y, pts); hb = 0.35 * w
    cut = np.maximum(0.0, rel - np.maximum(0.0, d - hb) * (rel / (0.15 * w)))
    z = bg(X, Y, c) + cut
    if basin is not None:
        bx, by, r, amp = basin
        z = np.maximum(z, bg(X, Y, c) + amp * np.clip(1 - np.hypot(X - bx, Y - by) / r, 0, 1) ** 0.5)
    check_levels(z, d <= 2.0 * w, name)
    man['scenes'][name] = L.build(name, 'channel', z, dx, cut > 0.25 * rel, LEVELS,
                                  axes=[{'points_xy': pts.tolist(), 'width_m': float(w)}], snd_step=2)


def trough(man, name, dx, n, pts, w, rel, flat):
    X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx
    pts = np.asarray(pts, float); d = M.seg_dist(X, Y, pts)
    if flat:
        cut = rel * np.clip((0.5 * w - d + 15.0) / 30.0, 0, 1)
    else:
        cut = rel * np.clip(1 - d / (0.5 * w), 0, 1) ** 0.7
    z = bg(X, Y, c) + cut
    check_levels(z, d <= 1.0 * w, name)
    man['scenes'][name] = L.build(name, 'basin', z, dx, np.zeros(X.shape, bool), LEVELS, snd_step=2)


def main():
    OUT.mkdir(parents=True, exist_ok=True); man = {'scenes': {}}
    channel(man, 'o10_bend_q1_dx10', 10.0, 171, M.quad_bezier((-30.0, 400.0), (900.0, 300.0), (1300.0, 1400.0)), 120.0, 3.0)
    channel(man, 'o10_bend_q2_dx12', 12.0, 161, M.quad_bezier((1950.0, 1500.0), (400.0, 1600.0), (700.0, 300.0)), 150.0, 4.0)
    channel(man, 'o10_bend_s_dx12', 12.0, 161, M.cubic_bezier((-30.0, 600.0), (800.0, 200.0), (1000.0, 1500.0), (1700.0, 1300.0)), 130.0, 3.5)
    channel(man, 'o10_bend_tight_dx14', 14.0, 151, M.quad_bezier((2150.0, 700.0), (500.0, 300.0), (900.0, 1700.0)), 160.0, 4.0)
    trough(man, 'o10_trough_bent_flat_dx12', 12.0, 161, M.quad_bezier((500.0, 500.0), (1300.0, 600.0), (1300.0, 1400.0)), 150.0, 3.5, True)
    trough(man, 'o10_trough_bent_smooth_dx10', 10.0, 171, M.quad_bezier((400.0, 1300.0), (700.0, 400.0), (1350.0, 500.0)), 130.0, 3.0, False)
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1); print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
