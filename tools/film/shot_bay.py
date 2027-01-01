"""The laws of the seabed on one bay: US5AK1NB, Lituya Bay, Alaska, in one camera move.

Shore profile, headland and bay, along the shore, no false trough, no invented pit, landforms, water level.
Red is always the same export with one rule switched off (rule_switch.patch), or straight joins for the shore profile.
blender -b -P shot_bay.py -- OUTDIR first last step | OUTDIR at 1.5 20 33
"""
import json
import os
import sys

sys.path += [os.path.dirname(os.path.abspath(__file__))]
import bpy
import numpy as np

import world as wd
from prof import chart
from world import FT, ease, track

A = sys.argv[sys.argv.index('--') + 1:]
out = A[0]
os.makedirs(out, exist_ok=True)
BOX = (0, 8697, 1800, 8349)
V, F, at = wd.load_glb('in/v317/lituya.surface.glb')
S, C = chart('in/v317/lituya.chart')
S = S[(S[:, 0] > 300) & (S[:, 0] < 8500) & (S[:, 1] > 1900) & (S[:, 1] < 8300)]
C = C[(np.hypot(C[:, 2] - C[:, 0], C[:, 3] - C[:, 1]) > .01) & (C[:, 1] < 8300) & (C[:, 1] > 1850)]
w = wd.World((5000, 5600), sea=5., sun=(-35, 47), haze=(9, 20), samples=int(os.environ.get('SPP', 24)))
w.dry_from('lituya_map_dry.npy', BOX)
zr = w.bank(V[:, :2], V[:, 2], 60.)


def other(name, src):
    f = f'lituya_{name}_z.npy'
    if os.path.exists(f):
        return np.load(f)
    a, b, _ = wd.load_glb(src)
    z = wd.interpolate(a, b, V[:, :2])
    z = np.where(np.isnan(z), V[:, 2], z)
    np.save(f, z)
    return z


z8 = w.bank(V[:, :2], other('p8', 'in/new/clear/lituyap8.surface.glb'), 60.)
bed = wd.Bed(w, V, F, deep=145, tex=os.path.abspath('lituya_map.png'), tex_box=BOX)
# land: USGS 3DEP, with its own vertical scale
D = np.load('in/v317/lituya.npz')
X, Y, Z = D['X'], D['Y'], D['Z']
G = np.stack([*np.meshgrid(X, Y), np.where(Z > 0, Z * .42, Z)], -1)
h_, w_ = Z.shape
i_ = np.arange(h_ * w_).reshape(h_, w_)
LV = G.reshape(-1, 3)
Q = np.stack([i_[:-1, :-1], i_[:-1, 1:], i_[1:, 1:], i_[1:, :-1]], -1).reshape(-1, 4)
Q = Q[(LV[Q, 2] > 0).any(1)]
land = wd.Bed(w, LV, Q, deep=145, name='land')
wd.put(land.me, 'land', np.ones(len(LV)))
LZ = LV[:, 2].copy()
m, far = wd.plate(w, 'far', 'land')
x0, x1, y0, y1 = V[:, 0].min(), V[:, 0].max(), V[:, 1].min(), V[:, 1].max()
B = 60000
fv = w.pos(np.array([[x, y, -.5] for x in (-B, x0, x1, B) for y in (-B, y0, y1, B)], float))
far_o = wd.mesh('far', fv, np.array([[i * 4 + j, i * 4 + 4 + j, i * 4 + 5 + j, i * 4 + 1 + j] for i in range(3) for j in range(3) if (i, j) != (1, 1)]), m)
# the sea, for the last scene
wm, whz = wd.plate(w, 'sea', 'water', lit=.55, alpha=.0)
sx = np.array([[x, y, 0] for x in (400, 8690) for y in (1900, 8340)], float)
sea = wd.mesh('sea', w.pos(sx), np.array([[0, 2, 3, 1]]), wm)
sea.visible_shadow = False
AXIS = [wd.resample(np.array(l), 30.) for l in json.load(open('in/v317/lituya.axis.json'))['0']]

#       start  point on the plane      second point        title side        rule-off source
CUTS = dict(p2=(12.0, 18.6, (4483, 5952), (4437, 5445), 'in/lituyanaive.surface.glb', 'Straight joins'),
            p1=(24.6, 31.0, (2499, 5333), (2744, 5971), 'in/v317/lituya.p1.surface.glb', 'Without the rule'),
            l6=(31.0, 37.6, (7184, 5605), (7230, 6397), 'in/v317/lituya.l6.surface.glb', 'Without the rule'))
# the section stands still; the front part of the ground fades out and comes back (dissolve.py mixes two passes, CUT=0 and CUT=1)
SHOWN = dict(p2=(14.2, 15., 17.5, 18.3), p1=(27., 27.8, 29.7, 30.5), l6=(33.8, 34.6, 36.3, 37.1))
CUT = os.environ.get('CUT', '0') == '1'
T = dict(tilt=.8, up=4.4, head=5.2, along=18.6, form=37.6, sea=44.4, end=54.)
CAM = [(0., (4700, 5400, 0, 9.3, 0, 89.99)), (.8, (4700, 5400, 0, 9.3, 0, 89.99)), (4.4, (4650, 5500, -40, 6.9, 14, 42)),
       (6.4, (4180, 5060, -30, 3.3, 186, 46)), (11.6, (4180, 5060, -30, 3.1, 196, 44)),
       (14.2, (4430, 5350, -25, 3.3, 276, 24)), (18.4, (4430, 5350, -25, 3.2, 284, 25)),
       (20.6, (4060, 5400, -60, 2.2, 354, 58)), (24.4, (4060, 5400, -60, 2.1, 362, 56)),
       (27.0, (2640, 5620, -8, 1.9, 246, 24)), (30.6, (2640, 5620, -8, 1.8, 252, 24)),
       (33.8, (7200, 6060, -60, 3.7, 278, 38)), (37.2, (7200, 6060, -60, 3.6, 284, 38)),
       (40.4, (6250, 5850, -60, 5.0, 306, 45)), (44.2, (6200, 5850, -60, 4.9, 318, 44)),
       (47.0, (5650, 6350, -30, 5.9, 350, 40)), (54., (5500, 6350, -40, 5.5, 334, 36))]
_c = {}


def grid(z):
    g = 10.
    xs, ys = np.arange(500, 8600, g), np.arange(1900, 8300, g)
    f = 'lituya_grid.npy'
    if os.path.exists(f):
        G = np.load(f)
    else:
        X, Y = np.meshgrid(xs, ys)
        G = np.nan_to_num(wd.interpolate(np.c_[V[:, :2], z], F, np.c_[X.ravel(), Y.ravel()]).reshape(X.shape))
        np.save(f, G)

    def at_(q):
        u, v = np.clip((q[:, 0] - xs[0]) / g, 0, len(xs) - 1.001), np.clip((q[:, 1] - ys[0]) / g, 0, len(ys) - 1.001)
        i, j = u.astype(int), v.astype(int)
        u, v = u - i, v - j
        return (G[j, i] * (1 - u) + G[j, i + 1] * u) * (1 - v) + (G[j + 1, i] * (1 - u) + G[j + 1, i + 1] * u) * v
    return at_


bedz = grid(zr)


def dem(q):
    i = np.clip(np.round((q[:, 0] - X[0]) / (X[1] - X[0])).astype(int), 0, len(X) - 1)
    j = np.clip(np.round((q[:, 1] - Y[0]) / (Y[1] - Y[0])).astype(int), 0, len(Y) - 1)
    return np.maximum(G[j, i, 2], -999)


def off_line(name):
    """Heights with the rule off, along the plane at rest."""
    if name not in _c:
        a, b, p, q_, src, _ = CUTS[name]
        p, q_ = np.array(p, float), np.array(q_, float)
        d = (q_ - p) / np.hypot(*(q_ - p))
        xs = np.linspace(-1200, 1800, 1001)
        q = p + xs[:, None] * d
        va, fa, _ = wd.load_glb(src)
        on, off = wd.interpolate(V, F, q), wd.interpolate(va, fa, q)
        _c[name] = q, on, np.where(np.isnan(off), on, off)
    return _c[name]


LEV = [l * FT for l in range(20, 480, 20)]
SHORE = (5000., 7120.)
LOOP = [360 * FT]


def frame(t):
    up = ease(t, T['tilt'], T['up'] - .4)
    fl = max(up, 1e-4)
    cam = track(CAM, t)
    w.look(*cam, lens=50)
    for b in (bed, land):
        b.haze(cam[3] + 5, cam[3] + 16)
    far.inputs[1].default_value, far.inputs[2].default_value = cam[3] + 5, cam[3] + 16
    # along the shore: the same surface with the rule off, then on
    k8 = ease(t, T['along'] + .2, T['along'] + 1.2) - ease(t, T['along'] + 3.1, T['along'] + 4.9)
    bed.height(zr + k8 * (z8 - zr), fl)
    mp = 1 - ease(t, T['tilt'] + .4, T['up'] - .8)
    bed.set(map=mp, lit=1 - mp)
    land.set(lit=1 - mp)
    land.height(LZ, fl)
    land.o.hide_render = land.o.hide_viewport = bool(up < .02)
    # the cut
    w.clip = None
    al = 0
    for name, (a, b, p, q_, src, word) in CUTS.items():
        if a <= t < b:
            p, q_ = np.array(p, float), np.array(q_, float)
            d = (q_ - p) / np.hypot(*(q_ - p))
            az = np.radians(next(c[1][4] for c in CAM if c[0] > a + 2))
            n = np.array([d[1], -d[0]])
            n = n if n @ [np.sin(az), np.cos(az)] > 0 else -n       # the camera looks along n
            i0, i1, o0, o1 = SHOWN[name]
            pp = p
            w.clip = (pp, n) if CUT else None
            q = pp + np.linspace(-5200, 5200, 2001)[:, None] * d
            z = np.where(w.wet(q), np.minimum(bedz(q), 0), np.maximum(dem(q), 0))
            if CUT:
                w.path(w.wall(q, z, base=-4000, bands=16), 5, 'iso')
            else:                   # first the line of the section on the whole bed
                rule = ease(t, i0 - .9, i0 - .1) * (t < o1 + .05)
                m_ = np.abs(np.linspace(-1, 1, 2001)) <= rule
                w.path(w.pos(np.c_[q, z])[m_], 5, 'iso', min(1, 2 * rule), lift=.005)
            al = (ease(t, i1 - .3, i1 + .3) - ease(t, o0 + .3, o0 + .7)) * CUT
            if al > 0:
                ql, on, off = off_line(name)
                wet = w.wet(ql)
                df = np.where(wet, off - on, 0)
                j = np.abs(df).argmax()
                keep = np.abs(df) > .35
                lo, hi = j, j
                while lo > 0 and keep[lo - 1]:
                    lo -= 1
                while hi < len(df) - 1 and keep[hi + 1]:
                    hi += 1
                s = slice(max(lo - 1, 0), hi + 2)
                P0, P1 = w.pos(np.c_[ql, on])[s], w.pos(np.c_[ql, off])[s]
                w.quads(np.stack([P0[:-1], P0[1:], P1[1:], P1[:-1]], 1), 'naive', .45 * al)
                w.path(P1, 5, 'naive', al)
                w.path(P0, 5, 'iso', al)
                below = df[j] < 0
                c_ = w.pos(np.r_[ql[j], off[j]])
                w.label(word, c_, 'naive', al, dy=40 if below else -40)
                w.label(f'{abs(df[j]) / FT:.0f} ft ' + ('of invented depth' if below else 'deeper'), c_ if below else w.pos(np.r_[ql[j], on[j]]), 'callout', al, dx=-150, dy=84 if below else 48)
                near = np.abs((S[:, :2] - p) @ n) < 8
                for s_ in S[near]:
                    P = w.pos(np.r_[s_[:2], -s_[2]])
                    w.dots(P[None], 8, 'gold', al, rim='gold_ink')
                    w.label(f'{s_[2] / FT:.0f} ft', P, 'num', al, dy=-28)
    (bed.cut(w.clip[0], -w.clip[1]), land.cut(w.clip[0], -w.clip[1])) if w.clip else (bed.cut(), land.cut())
    far_o.hide_render = far_o.hide_viewport = bool(w.clip is not None)
    # water
    lvl = 0.
    if t > T['sea'] - .2:
        fillw = ease(t, T['sea'], T['sea'] + 1.2)
        lvl = 120 * FT * ease(t, T['sea'] + 1.9, T['sea'] + 6.2)
        wd.set_alpha(wm, .80 * fillw)
        sea.hide_render = sea.hide_viewport = False
        v = sx.copy()
        v[:, 2] = -lvl - .05
        sea.data.vertices.foreach_set('co', w.pos(v).astype('f4').ravel())
        sea.data.update()
        whz.inputs[1].default_value, whz.inputs[2].default_value = cam[3] + 5, cam[3] + 16
        bed.set(mud=lvl)
        w.path  # the waterline below is cut from the same surface at the same level
        if lvl > .3:
            bed.isobaths([lvl], 5, 'iso', 1)
        under = 1 - fillw
        g = ease(t, T['sea'] + 6., T['sea'] + 6.6)
        w.label('The 120 ft contour', w.pos(np.r_[SHORE, -lvl]), 'callout', g, dx=-340, dy=46)
    else:
        sea.hide_render = sea.hide_viewport = True
        bed.set(mud=0)
        under = 1.
    ia = ease(t, T['up'] - 1., T['up'] + .4) * (1 if t < T['sea'] else max(under, 0))
    if ia > 0:
        wide = cam[3] > 4.4
        bed.isobaths(LEV[1::2] if wide else LEV, 1.8, 'iso', .85 * ia)
    if t > T['sea'] + 6.:
        pass
    if k8 > .02:       # the loops that only the rule-off surface has, in red
        bed.isobaths(LOOP, 5, 'naive', k8, box=(3900, 4260, 5300, 5690), lift=.006)
    for lv in np.unique(C[:, 4]):
        g = w.kept(C[C[:, 4] == lv, :4].reshape(-1, 2, 2))
        g = w.pos(np.concatenate([g, np.full(g.shape[:2] + (1,), -lv)], -1), fl)
        w.segs(g[:, 0], g[:, 1], 3. if lv > .1 else 2., 'gold' if lv > .1 else 'coast', (1 if lv > .1 else .9) * (1 if lv > .1 or up < .5 else .5))
    near = np.ones(len(S), bool) if w.clip is None else (S[:, :2] - w.clip[0]) @ w.clip[1] > 12
    P = w.pos(np.c_[S[:, :2], -S[:, 2]], fl)
    d_ = np.linalg.norm(P - w.eye, axis=1)
    near &= d_ < cam[3] * 1.5 + 1
    xy, _ = w.project(P)
    near &= (xy[:, 0] > -20) & (xy[:, 0] < wd.W + 20) & (xy[:, 1] > 90) & (xy[:, 1] < wd.H + 20)
    if cam[5] < 60:
        idx = np.flatnonzero(near)
        sea.hide_viewport = True
        near[idx] = w.seen(P[idx], 20.)
    wet_ = S[:, 2] > lvl
    a_ = 1. if t < T['sea'] else max(under, .0)
    w.dots(P[near], 4.5, 'gold', rim='gold_ink', alpha=np.where(wet_[near], a_, 1.))
    bare = np.clip((lvl - S[:, 2]) / 2.5, 0, 1)      # the water covers the numbers and gives them back where the bed falls dry
    for i in np.flatnonzero(near):
        w.label(f'{S[i, 2] / FT:.0f}', P[i], 'small', max(a_, bare[i]), dy=-20)
    # headland and bay: the same distance from the shore
    h3 = ease(t, T['head'] + .9, T['head'] + 1.3) - ease(t, 11.2, 11.9)
    if h3 > 0:
        for nm, a, b, col, dl in (('Headland', (3605, 5013), (3700, 5341), 'axis', .9), ('Bay', (4700, 4497), (4690, 4838), 'iso', 2.2)):
            g = ease(t, T['head'] + dl, T['head'] + dl + 1.6)
            if g <= 0:
                continue
            a, b = np.array(a, float), np.array(b, float)
            q = a + np.linspace(0, g, 90)[:, None] * (b - a)
            z = np.minimum(bedz(q), 0)
            w.path(w.pos(np.c_[q, z]), 8, 'ink', h3, lift=.005)
            w.path(w.pos(np.c_[q, z]), 5, col, h3, lift=.006)
            w.label(nm, w.pos(np.r_[a, 6.]), 'name', h3, dy=-26)
            if g > .98:
                e = w.pos(np.r_[b, z[-1]])
                w.dots(e[None], 8, 'gold', h3, lift=.008, rim='gold_ink')
                w.label(f'{-z[-1] / FT:.0f} ft', e, 'callout', h3, dx=18)
    # landforms
    fm = ease(t, T['form'] + 1.6, T['form'] + 2.) - ease(t, T['sea'] - .5, T['sea'])
    if fm > 0:
        g = ease(t, T['form'] + 1.6, T['form'] + 3.8)
        tot = sum(len(l) for l in AXIS[:1])
        for l in AXIS[:1]:
            l = l[:max(2, int(g * len(l)))]
            w.path(w.pos(np.c_[l, np.minimum(bedz(l), 0)]), 6, 'axis', fm, lift=.006)
        for nm, p, dl, st in (('Deep axis', (4900, 5960), 2.4, 'name'), ('Bank', (6726, 5442), 3.6, 'name'), ('Pit', (6703, 6078), 4.2, 'name')):
            a = ease(t, T['form'] + dl, T['form'] + dl + .5) * fm
            e = w.pos(np.r_[p, bedz(np.array([p], float))[0]])
            if nm != 'Deep axis':
                w.dots(e[None], 9, 'vertex', a, rim='ink', lift=.008)
            w.label(nm, e, st, a, dy=-40)


if A[1] == 'at':
    for t in map(float, A[2:]):
        frame(t)
        w.render(out, int(round(t * 30)))
elif A[1] == 'labels':      # the numbers alone, over pictures that are already there
    for i in range(int(A[2]), min(int(A[3]), int(T['end'] * 30))):
        frame(i / 30)
        w.render(out, i, picture=False)
else:
    a0, a1, st = int(A[1]), int(A[2]), int(A[3])
    for i in range(a0, min(a1, int(T['end'] * 30)), st):
        if not os.path.exists(f'{out}/{i:05d}.json'):
            frame(i / 30)
            w.render(out, i)
