#!/usr/bin/env python3
"""#237 session 3 OPEN controls for round rG (orchestrator; open to executors).
  o6_branch_arm_inside_dx12   main channel crossing the scene; a branch arm leaves it at a junction
                              and ends inside the scene (open only through the junction)     channel
  o6_branch_arm_inside2_dx10  same idea, other angle/width, arm aspect ~5                      channel
  o6_flatpit_ell_a6_dx10      closed flat-bottom elliptic pit 1640 x 270 m (aspect ~6)            no channel
  o6_flatpit_ell_a85_dx12     closed flat-bottom elliptic pit 1700 x 200 m (aspect 8.5)           no channel
  o6_pitchain3_rim35_dx12     3 pits d 300 m, rims shallower than floors by 35 % of relief         no channel
  o6_pitchain5_rim40_dx14     5 pits d 220 m, rims shallower than floors by 40 % of relief         no channel
  o6_bigpit_rect_dx16         closed rectangular flat pit 1830 x 230 m on a coarse grid, tilted     no channel
  o6_bigpit_capsule_dx18      closed capsule flat pit 1760 x 360 m on a coarse grid                  no channel
  o6_pitchain3_wide_dx13      3 pits d 180 m spaced 1.6 d, rims 36 % of relief above floors          no channel
  o6_flatpit_step_dx10        closed flat pit 1700 x 280 m with a vertical step wall                 no channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / 'F21' / 'limit_controls6'
L.OUT = OUT


def lv(z, step):
    return np.arange(math.ceil((float(np.percentile(z, 2)) + 0.3) / step) * step, float(z.max()) - 0.2, step).tolist()


def main():
    OUT.mkdir(exist_ok=True); man = {'scenes': {}}
    for name, dx, n, main_pts, arm_pts, wm, wa in (
            ('o6_branch_arm_inside_dx12', 12.0, (151, 121), [[-30, 700], [1830, 640]], [[800, 680], [1250, 1150]], 170.0, 150.0),
            ('o6_branch_arm_inside2_dx10', 10.0, (181, 141), [[900, -30], [700, 1440]], [[790, 620], [1450, 820]], 160.0, 130.0)):
        nx, ny = n; X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
        mp = np.array(main_pts, float); ap = np.array(arm_pts, float)
        z, _, _ = M.build_grid(nx, ny, dx, [{'points': mp, 'width_m': wm, 'half_bed': wm * 0.4, 'relief': 7.0, 'side_slope': 0.4},
                                            {'points': ap, 'width_m': wa, 'half_bed': wa * 0.4, 'relief': 7.0, 'side_slope': 0.4}])
        d1 = M.seg_dist(X, Y, mp); d2 = M.seg_dist(X, Y, ap)
        truth = (np.maximum(0, 7 - np.maximum(0, d1 - wm * 0.4) * 0.4) > 1.75) | (np.maximum(0, 7 - np.maximum(0, d2 - wa * 0.4) * 0.4) > 1.75)
        man['scenes'][name] = L.build(name, 'channel', z, dx, truth, lv(z, 2.0),
            axes=[{'points_xy': mp.tolist(), 'width_m': wm}, {'points_xy': ap.tolist(), 'width_m': wa}])
    none = lambda X: np.zeros(X.shape, bool)
    # long flat-bottom elliptic pit, aspect ~6 and ~8.5 (closed: not a channel)
    for name, dx, n, a_, b_, ang, snd in (('o6_flatpit_ell_a6_dx10', 10.0, 181, 820.0, 135.0, -25.0, 5),
                                          ('o6_flatpit_ell_a85_dx12', 12.0, 171, 850.0, 100.0, 60.0, 4)):
        X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx; r = math.radians(ang)
        u = (X - c) * math.cos(r) + (Y - c) * math.sin(r); v = -(X - c) * math.sin(r) + (Y - c) * math.cos(r)
        e = np.sqrt((u / a_) ** 2 + (v / b_) ** 2)
        z = 6.0 + 6.0 * np.clip((1.0 - e) * b_ / 25.0, 0, 1)   # flat floor, ~25 m wall
        man['scenes'][name] = L.build(name, 'basin', z, dx, none(X), [7, 9, 11], snd_step=snd)
    # pit chains whose rims are shallower than the floors by only ~35-40 % of relief
    for name, dx, n, npit, d, sp, rim, ang in (('o6_pitchain3_rim35_dx12', 12.0, 161, 3, 300.0, 1.25, 0.35, 15.0),
                                               ('o6_pitchain5_rim40_dx14', 14.0, 171, 5, 220.0, 1.15, 0.40, -40.0)):
        X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx; r = math.radians(ang)
        u = (X - c) * math.cos(r) + (Y - c) * math.sin(r); v = -(X - c) * math.sin(r) + (Y - c) * math.cos(r)
        rel = 7.0; ks = np.arange(npit) - (npit - 1) / 2.0
        pit = np.max([np.exp(-((u - k * sp * d) ** 2 + v ** 2) / (2 * (0.42 * d) ** 2)) for k in ks], axis=0)
        z = 6.0 + rel * pit
        # clamp the saddle depth between neighbours to floor - rim*relief (rims shallower than floors by `rim`)
        ridge = (np.abs(u) <= (npit - 1) / 2.0 * sp * d) & (np.abs(v) < 0.5 * d)
        z = np.where(ridge, np.maximum(z, 6.0 + rel * (1.0 - rim) * np.exp(-v ** 2 / (2 * (0.42 * d) ** 2))), z)
        man['scenes'][name] = L.build(name, 'basin', z, dx, none(X), [8, 10, 12], snd_step=4)
    # large closed flat-bottom pits on coarse grids (rectangle, capsule), gently tilted surround
    def rotuv(X, Y, cx, cy, ang):
        r = math.radians(ang)
        return (X - cx) * math.cos(r) + (Y - cy) * math.sin(r), -(X - cx) * math.sin(r) + (Y - cy) * math.cos(r)
    for name, dx, n, hl, hw, ang, outline, rel, snd in (('o6_bigpit_rect_dx16', 16.0, 180, 800.0, 115.0, 35.0, 'rect', 6.0, 5),
                                                     ('o6_bigpit_capsule_dx18', 18.0, 170, 700.0, 180.0, -60.0, 'capsule', 5.5, 6)):
        X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx
        u, v = rotuv(X, Y, c, c, ang)
        if outline == 'rect':
            sd = np.minimum(hl + hw - np.abs(u), hw - np.abs(v))
        else:
            au = np.abs(u); sd = hw - np.where(au <= hl, np.abs(v), np.hypot(au - hl, v))
        z = 7.0 + 0.0004 * X - 0.0003 * Y + rel * np.clip((sd + 30.0) / 60.0, 0, 1)
        man['scenes'][name] = L.build(name, 'basin', z, dx, none(X), lv(z, 1.0), snd_step=snd)
    # widely spaced gaussian pit chain (spacing 1.6 D), rims 36 % of relief above floors
    dx = 13.0; n = 181; X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx
    u, v = rotuv(X, Y, c, c, 75.0); D = 180.0; ks = np.array([-1.0, 0.0, 1.0])
    pit = np.max([np.exp(-((u - k * 1.6 * D) ** 2 + v ** 2) / (2 * (0.45 * D) ** 2)) for k in ks], axis=0)
    z = 9.0 + 5.0 * pit
    ridge = (np.abs(u) <= 1.6 * D) & (np.abs(v) < 0.5 * D)
    z = np.where(ridge, np.maximum(z, 9.0 + 5.0 * 0.64 * np.exp(-v ** 2 / (2 * (0.45 * D) ** 2))), z)
    man['scenes']['o6_pitchain3_wide_dx13'] = L.build('o6_pitchain3_wide_dx13', 'basin', z, dx, none(X), lv(z, 1.0), snd_step=3)
    # long flat pit with a vertical step wall
    dx = 10.0; n = 181; X, Y = np.meshgrid(np.arange(n) * dx, np.arange(n) * dx); c = 0.5 * n * dx
    u, v = rotuv(X, Y, c, c, -20.0)
    z = np.where((u / 850.0) ** 2 + (v / 140.0) ** 2 < 1, 13.0, 6.5)
    man['scenes']['o6_flatpit_step_dx10'] = L.build('o6_flatpit_step_dx10', 'basin', z, dx, none(X), [7.5, 9.5, 11.5])
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1); print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
