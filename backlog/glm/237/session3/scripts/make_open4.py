#!/usr/bin/env python3
"""#237 session 3 OPEN controls, round rE, corrected for rF (orchestrator; open to executors).
Correction: per the class definition a channel is open at least at one end. In v1 these channels
were closed at both ends (by definition a closed depression, not a channel). Now the first end of
every channel is extended past the scene edge; the other end stays inside the scene.
Reproduces on open data a regression seen on the closed battery (class P4 data gap):
  o4_onesided_gap_dx15      channel ending inside the scene (all isobaths around it are closed loops),
                            crossed by a 90 m missing-depth band (z_p1 = NaN) at ~85 deg   channel
  o4_onesided_gap2_dx14     same idea, 120 m band at ~60 deg, narrower channel             channel
  o4_onesided_nogap_dx15    guard: the first channel without the band                      channel
  o4_flat_low_*             as low_* on a level surround (closed isobaths)                   channel
  o4_rough_gap_s*           level-surround onesided channels, irregular banks (+-0.8 m), band  channel
  o4_onesided_low_*         low-relief (3-3.5 m) onesided channels with/without a band      channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / "F21" / "limit_controls4"
L.OUT = OUT


def scene(man, name, dx, nx, ny, cx, cy, length, ang, width, half_bed, relief, band=None, flat=False, rough=0.0, seed=0):
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    pts = M.straight_axis(cx, cy, length, ang)
    u = (pts[0] - pts[1]) / np.linalg.norm(pts[0] - pts[1]); W, H = nx * dx, ny * dx
    ts = [t for t in ((((W if u[0] > 0 else 0.0) - pts[0][0]) / u[0]) if abs(u[0]) > 1e-9 else 1e18,
                      (((H if u[1] > 0 else 0.0) - pts[0][1]) / u[1]) if abs(u[1]) > 1e-9 else 1e18) if t >= 0]
    pts = np.vstack([pts[0] + (min(ts) + 3 * dx) * u, pts[1]])  # first end leaves the scene (open)
    zz, _, _ = M.build_grid(nx, ny, dx, [{"points": pts, "width_m": width, "half_bed": half_bed, "relief": relief, "side_slope": 0.4}])
    if rough:
        rng = np.random.default_rng(seed)
        sg = 60.0 / dx; ky = np.fft.fftfreq(zz.shape[0])[:, None]; kx = np.fft.fftfreq(zz.shape[1])[None, :]
        nz = np.real(np.fft.ifft2(np.fft.fft2(rng.standard_normal(zz.shape)) * np.exp(-2 * (np.pi * sg) ** 2 * (kx ** 2 + ky ** 2))))
        zz = zz + rough * nz / (np.abs(nz).max() + 1e-9)  # irregular banks / bed
    if flat:
        zz = zz - (0.0018 * X + 0.0012 * Y)  # level surround: every isobath around the channel is a closed loop
    dd = M.seg_dist(X, Y, pts)
    truth = np.maximum(0.0, relief - np.maximum(0.0, dd - half_bed) * 0.4) > 0.25 * relief
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 99.9))
    step = 1.0 if flat else 2.0
    levels = np.arange(math.ceil((lo + 0.3) / step) * step, hi - 0.2, step)
    nan_pred = None
    if band:
        frac, cross_deg, bw = band
        p0 = pts[0] + frac * (pts[1] - pts[0])
        nd = math.radians(ang + 90.0 - cross_deg)  # band normal; crossing angle to the axis = cross_deg
        n = (math.cos(nd), math.sin(nd)); h = bw / 2.0
        def nan_pred(x, y, _n=n, _p=p0, _h=h):
            return abs((x - _p[0]) * _n[0] + (y - _p[1]) * _n[1]) <= _h
        X2 = np.abs((X - p0[0]) * n[0] + (Y - p0[1]) * n[1]) <= h
        truth = truth & ~X2
    man["scenes"][name] = L.build(name, "channel", zz, dx, truth, levels.tolist(),
                                  axes=[{"points_xy": pts.tolist(), "width_m": float(width)}], nan_pred=nan_pred)


def main():
    OUT.mkdir(exist_ok=True); man = {"scenes": {}}
    scene(man, "o4_onesided_gap_dx15", 15.0, 170, 150, 1250, 1100, 1500, 20, 200, 80, 7.0, band=(0.42, 85, 90))
    scene(man, "o4_onesided_gap2_dx14", 14.0, 170, 160, 1200, 1100, 1300, -15, 160, 60, 6.0, band=(0.55, 60, 120))
    scene(man, "o4_onesided_low_gap_dx17", 17.0, 170, 160, 1400, 1600, 1450, 15, 220, 70, 3.0, band=(0.40, 84, 90))
    scene(man, "o4_onesided_low_gap2_dx16", 16.0, 170, 160, 1300, 1200, 1350, -30, 190, 60, 3.5, band=(0.60, 70, 110))
    scene(man, "o4_onesided_low_nogap_dx17", 17.0, 170, 160, 1400, 1600, 1450, 15, 220, 70, 3.0)
    scene(man, "o4_flat_low_gap_dx17", 17.0, 170, 160, 1400, 1600, 1450, 15, 220, 70, 3.0, band=(0.40, 84, 90), flat=True)
    scene(man, "o4_flat_low_gap2_dx16", 16.0, 170, 160, 1300, 1200, 1350, -30, 190, 60, 3.5, band=(0.60, 70, 110), flat=True)
    scene(man, "o4_flat_low_nogap_dx17", 17.0, 170, 160, 1400, 1600, 1450, 15, 220, 70, 3.0, flat=True)
    for k in range(6):
        scene(man, f"o4_rough_gap_s{k}_dx17", 17.0, 170, 160, 1400, 1500, 1450, 15 + 25 * k, 220, 70, 3.0,
              band=(0.35 + 0.05 * k, 60 + 6 * k, 90), flat=True, rough=0.8, seed=k)
    scene(man, "o4_onesided_nogap_dx15", 15.0, 170, 150, 1250, 1100, 1500, 20, 200, 80, 7.0)
    json.dump(man, open(OUT / "manifest.json", "w"), indent=1); print("ok", list(man["scenes"]))


if __name__ == "__main__":
    main()
