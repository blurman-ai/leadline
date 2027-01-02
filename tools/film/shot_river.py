"""The river of the navigation film: one unbroken camera move over US5LMOEE, Louisiana.

Flat chart, flat triangles, deep axis, inserted vertices, rebuilt bed, comparison, section, confidence, flight along the bed.
blender -b -P shot_river.py -- OUTDIR first last step | OUTDIR at 1.5 20 33
Heights: the two exports of the program (naive, default) and nothing else; the moments between them are display only.
"""
import os
import sys

sys.path += [os.path.dirname(os.path.abspath(__file__))]
import numpy as np

import world as wd
from prof import chart
from world import FT, ease, track

A = sys.argv[sys.argv.index('--') + 1:]
out = A[0]
os.makedirs(out, exist_ok=True)
V, F, at = wd.load_glb('in/v317/lmoee.surface.glb')
S, C = chart('in/v317/lmoee.chart')
cache = 'lmoee_naive_z.npy'
if os.path.exists(cache):
    zn = np.load(cache)
else:
    Vn, Fn, _ = wd.load_glb('in/v317/lmoeenaive.surface.glb')
    zn = wd.interpolate(Vn, Fn, V[:, :2])
    print('outside the naive surface', np.isnan(zn).sum())
    zn = np.where(np.isnan(zn), V[:, 2], zn)
    np.save(cache, zn)
zr = V[:, 2]
w = wd.World((3600, 4800), sea=45, sun=(-50, 40), haze=(6.5, 15), samples=int(os.environ.get('SPP', 24)))
w.dry_from('lmoee_map_dry.npy', (0, 7271, 1200, 8349))
zr, zn = w.bank(V[:, :2], zr), w.bank(V[:, :2], zn)
bed = wd.Bed(w, V, F, deep=6.3, tex=os.path.abspath('lmoee_map.png'), tex_box=(0, 7271, 1200, 8349), conf=at['_SUPPORT'].astype(float), conf_range=(.88, 1))
# land beyond the cell
m, _ = wd.plate(w, 'far', 'land')
x0, x1, y0, y1 = V[:, 0].min(), V[:, 0].max(), V[:, 1].min(), V[:, 1].max()
B = 40000
fv = w.pos(np.array([[x, y, 0] for x in (-B, x0, x1, B) for y in (-B, y0, y1, B)], float))
wd.mesh('far', fv, np.array([[i * 4 + j, i * 4 + 4 + j, i * 4 + 5 + j, i * 4 + 1 + j] for i in range(3) for j in range(3) if (i, j) != (1, 1)]), m)

# the program's own deep axis (thalweg export of the same chart)
L = []
for l in open('lmoee.thalwegs'):
    if l[0] != '#':
        L.append([]) if l[0].isalpha() else L[-1].append([float(v) for v in l.split()[:2]])
a = next(np.array(q) for q in L if np.hypot(*(np.array(q[0]) - [1697, 3312])) < 3 and np.hypot(*(np.array(q[-1]) - [2435, 4390])) < 3)
b = next(np.array(q) for q in L if np.hypot(*(np.array(q[0]) - [2435, 4390])) < 3)
AX = wd.smooth_path(np.vstack([a, b[1:]]), 10., 41)   # display: 400 m window over the joint of two exported lines
s_of = np.arange(len(AX)) * 10.


def along(p):
    o = np.empty(len(p))
    for i in range(0, len(p), 3000):
        o[i:i + 3000] = s_of[((p[i:i + 3000, None] - AX[None]) ** 2).sum(-1).argmin(1)]
    return o


sv = along(V[:, :2])
pA, pB = np.array([2221., 4150.]), np.array([4574., 5405.])   # the two charted depths in the channel, 19 and 17 ft
sA, sB = along(pA[None])[0], along(pB[None])[0]
iA, iB = (int(np.argmin(np.hypot(*(S[:, :2] - p).T))) for p in (pA, pB))
# edges of the naive triangles near the river, as they are
Vn, Fn, _ = wd.load_glb('in/v317/lmoeenaive.surface.glb')
Fn = Fn[~np.all(Vn[Fn, 2] >= -.001, axis=1)]
E = np.unique(np.sort(np.concatenate([Fn[:, [0, 1]], Fn[:, [1, 2]], Fn[:, [2, 0]]]), 1), axis=0)
E = E[w.wet(Vn[E][:, :, :2].mean(1))]
sE = along(Vn[E][:, :, :2].mean(1))
C = C[np.hypot(C[:, 2] - C[:, 0], C[:, 3] - C[:, 1]) > .01]
NV = np.arange(sA + 130, sB - 90, 120.)     # where the shown vertices go in
pv = np.stack([np.interp(NV, s_of, AX[:, k]) for k in (0, 1)], 1)
pvn, pvr = np.zeros(len(NV)), np.zeros(len(NV))
k = [np.argmin(((V[:, :2] - p) ** 2).sum(1)) for p in pv]
pvn, pvr = zn[k], zr[k]
xc = np.array([3150., 4800.])    # middle of the gap
fly = wd.smooth_path(AX, 20., 61)
d_ = np.gradient(fly, axis=0)
faz = np.degrees(np.unwrap(np.arctan2(d_[:, 0], d_[:, 1])))

T = dict(tri=3.4, drop=6.6, shelf=10.2, pair=14.4, axis=17.6, one=21., many=25., hold=33., wipe=36., cut=43.5, conf=54., fly=62., end=74.)
#      time     x     y    z  dist   az   el
CAM = [(0., (3450, 4800, 0, 7.6, 0, 89.99)), (T['drop'] - .5, (3450, 4800, 0, 7.6, 0, 89.99)),
       (T['shelf'], (3350, 4880, -3, 6.3, 10, 50)), (T['pair'], (3380, 4900, -3, 5.9, 17, 50)),
       (T['axis'], (3380, 4880, -4, 5.9, 15, 51)), (T['one'] - .7, (3370, 4880, -4, 5.8, 14, 51)), (T['one'] + 1.2, (2680, 4560, -4, 2.5, 6, 46)), (T['many'] - .2, (2750, 4600, -4, 2.5, 2, 46)),
       (T['hold'], (3330, 4850, -4, 4.9, -6, 50)), (T['wipe'], (3300, 4830, -4, 5.0, -8, 51)), (T['cut'], (3300, 4830, -4, 5.0, -8, 51)),
       (T['conf'] + 1.8, (3300, 4850, -4, 5.0, 16, 50)), (T['fly'] - .6, (3300, 4850, -4, 5.0, 12, 50))]


SEC = sA + .30 * (sB - sA), sA + .62 * (sB - sA)     # two places of the river, each with a section that stands still
MOVE = 48.2, 50.
# the front part of the ground fades out and comes back: these seconds are mixed by dissolve.py from two passes, CUT=0 and CUT=1
SHOWN = [(45.7, 46.5, 47.7, 48.5), (50., 50.8, 52., 52.8)]
CUT = os.environ.get('CUT', '0') == '1'


def frame(t):
    wipe = ease(t, T['wipe'] + .2, T['wipe'] + 2.) - ease(t, T['cut'] - 3.2, T['cut'] - 1.4)
    tilt = ease(t, T['drop'], T['shelf'] - .3)
    # camera: fixed keys, then the flight
    cam = track(CAM, t)
    if t > T['fly'] - .6:
        u = (t - T['fly'] - 1.6) / (T['end'] - T['fly'] - 1.6)
        i = np.clip(u, 0, 1)
        i = (i * .9 + .1 * ease(i)) * (len(fly) - 1) * .52 + len(fly) * .03
        g = lambda q: np.interp(i + 22, np.arange(len(fly)), q)
        fl = np.array([g(fly[:, 0]), g(fly[:, 1]), -3, 1.7, g(faz), 17])
        h = ease(t, T['fly'] - .6, T['fly'] + 2.2)
        c0 = np.array(CAM[-1][1], float)
        cam = c0 * (1 - h) + fl * h
    sc = SEC[0] if t < 49. else SEC[1]
    p = np.array([np.interp(sc, s_of, AX[:, 0]), np.interp(sc, s_of, AX[:, 1])])
    i = int(np.clip(sc / 10, 30, len(AX) - 31))
    n = AX[i + 30] - AX[i - 30]
    n = n / np.hypot(*n)
    h = ease(t, T['cut'], T['cut'] + 2.2) - ease(t, T['conf'] - 1.2, T['conf'] + 1.6)
    if h > 0:
        sm = SEC[0] + (SEC[1] - SEC[0]) * ease(t, *MOVE)       # it stands while a section is shown
        pm = np.array([np.interp(sm, s_of, AX[:, 0]), np.interp(sm, s_of, AX[:, 1])])
        cam = np.array(cam) * (1 - h) + h * np.array([pm[0], pm[1], 0, 2.9, np.interp(sm, [sA, sB], [50, 64]), 21])
    w.look(*cam, lens=50)
    # heights
    front = np.interp(t, [T['many'], T['hold'] - .6], [NV[0] - 350, sB + 500])
    wave = ease((front - sv) / 420.)
    bump = .95 * ease(t, T['one'] + .9, T['one'] + 2.8) * np.exp(-((V[:, :2] - pv[0]) ** 2).sum(1) / 170. ** 2)
    k = np.maximum(wave, bump) if t < T['hold'] else np.ones(len(V))
    edge = None
    if wipe > 0:       # a line across the locked frame: triangles on its left, the rebuilt bed on its right
        xy, _ = w.project(w.pos(np.c_[V[:, :2], np.full(len(V), -3.)]))
        edge = -60 + wipe * (wd.W * .56 + 60)
        k = (xy[:, 0] > edge).astype(float)
    z = zn + k * (zr - zn)
    bed.height(z, max(tilt, 1e-4))
    mp = 1 - ease(t, T['drop'] + .4, T['shelf'] - .8)
    cf = ease(t, T['conf'], T['conf'] + 1.6) - ease(t, T['fly'] - 1.2, T['fly'] + .6)
    bed.set(map=mp, lit=1 - mp, conf=cf)
    far = cam[3] * 1.
    bed.haze(far + 3.2, far + 11) if t < T['fly'] else bed.haze(4.5, 11)
    # the cut
    cut = CUT
    rule = max(ease(t, a_ - .9, a_ - .1) * (t < d_ + .05) for a_, _, _, d_ in SHOWN)
    if not cut and rule > 0:        # first the line of the section on the whole bed
        q = p + np.linspace(-4500, 4500, 1501)[:, None] * np.array([n[1], -n[0]])
        q = q[np.abs(np.linspace(-1, 1, 1501)) <= rule]
        w.path(w.pos(np.c_[q, heights(q)[0]]), 6, 'iso', min(1, 2 * rule), lift=.005)
    if cut:
        bed.cut(p, -n)
        side = np.array([n[1], -n[0]])
        w.clip = (p, n)
        xs_ = np.linspace(-4500, 4500, 1501)
        q = p + xs_[:, None] * side
        zzr, zzn = heights(q)
        R0 = w.wall(q, zzr)
        P = lambda z: w.pos(np.c_[q, z])
        gap = np.where(np.abs(xs_) < 420, zzn - zzr, 0)
        al = max(ease(t, b_ - .3, b_ + .3) * (1 - ease(t, c_ + .3, c_ + .7)) for _, b_, c_, _ in SHOWN)
        N0 = P(zzn)
        on = (gap[1:] > .1) & (gap[:-1] > .1)
        w.quads(np.stack([R0[:-1], R0[1:], N0[1:], N0[:-1]], 1)[on], 'naive', .45 * al)
        w.segs(R0[:-1], R0[1:], 6, 'iso')
        w.segs(N0[:-1][on], N0[1:][on], 5, 'naive', al)
        j = gap.argmax()
        if gap[j] > .9:
            w.segs(N0[j:j + 1], R0[j:j + 1], 3, 'ink', al)
            w.label(f'{gap[j] / FT:.0f} ft deeper', R0[j], 'callout', al, dx=-100, dy=44)
            w.label('Flat triangles', N0[j], 'naive', al, dy=-36)
    else:
        w.clip = None
        bed.cut()
    c_off = 1 - cf * .55
    # edges of the triangles
    ea = ease(t, T['tri'], T['drop'] - .8)
    if t < T['hold'] or wipe > 0:
        p = w.pos(Vn[E], max(tilt, 1e-4))
        if wipe > 0:
            xm = w.project(p)[0][..., 0]
            m_ = (xm < edge).all(1)
            w.segs(p[m_, 0], p[m_, 1], 1.5, 'edge', .55)
        else:
            far_ = np.hypot(*(Vn[E][:, 0, :2] - xc).T)
            al = ease((ea * 5200 - far_) / 900) * (1 - ease((front - sE) / 420.)) * np.interp(t, [T['one'], T['one'] + 1], [.75, .5])
            w.segs(p[:, 0], p[:, 1], 1.6, 'edge', al)
    # computed isobaths: cut from the surface of this very moment
    ia = ease(t, T['shelf'], T['shelf'] + 1.2)
    if ia > 0:
        bed.isobaths([l * FT for l in (4, 8, 10, 14, 16)], 2.0, 'iso', .9 * ia * c_off, skip=edge)
    # charted data, fixed
    fl = max(tilt, 1e-4)
    for lv in np.unique(C[:, 4]):
        g = w.kept(C[C[:, 4] == lv, :4].reshape(-1, 2, 2))
        g = w.pos(np.concatenate([g, np.full(g.shape[:2] + (1,), -lv)], -1), fl)
        w.segs(g[:, 0], g[:, 1], 3.4 if lv > .1 else 2.2, 'gold' if lv > .1 else 'coast', 1 if lv > .1 else .9)
    near = np.ones(len(S), bool)
    if cut:
        near = (S[:, :2] - p) @ n > 0
    P = w.pos(np.c_[S[:, :2], -S[:, 2]], fl)
    top = w.pos(np.c_[S[:, :2], np.zeros(len(S))], fl)
    w.segs(P[near], top[near], 1.6, 'gold_ink', .55 * (tilt - ease(t, T['pair'] - 1, T['pair'])))
    if cam[5] < 45:
        near &= w.seen(P, 5.)
    big = ease(t, T['pair'], T['pair'] + .8) - ease(t, T['hold'] + 1, T['hold'] + 2)
    for i in np.flatnonzero(near):
        r = 5.5 + (4.5 * big if i in (iA, iB) else 0)
        w.dots(P[i:i + 1], r, 'gold', rim='gold_ink')
        zz = w.project(P[i])[1]
        if zz < 9:
            w.label(f'{S[i, 2] / FT:.0f}', P[i], 'big' if big > .5 and i in (iA, iB) else 'num', 1., dy=-25 - 12 * big * (i in (iA, iB)))
    # the axis, then the vertices that go in along it
    xa = ease(t, T['axis'], T['one'] - .5)
    if xa > 0 and t < T['hold'] + 1.5:
        s = s_of[(s_of >= sA) & (s_of <= sA + (sB - sA) * xa)]
        if len(s) > 2:
            q = np.stack([np.interp(s, s_of, AX[:, j]) for j in (0, 1)], 1)
            zz = heights(q)
            kk = np.maximum(ease((front - s) / 420.), .95 * ease(t, T['one'] + .9, T['one'] + 2.8) * np.exp(-((q - pv[0]) ** 2).sum(1) / 170. ** 2)) if t < T['hold'] else np.ones(len(s))
            ps = w.pos(np.c_[q, zz[1] + kk * (zz[0] - zz[1])])
            w.path(ps, 6, 'axis', 1 - ease(t, T['hold'] + .4, T['hold'] + 1.4), lift=.006)
    if T['one'] < t < T['hold'] + 1.5:
        born = np.r_[T['one'] + .1, np.interp(NV[1:], np.linspace(NV[0] - 350, sB + 500, 50), np.linspace(T['many'], T['hold'] - .6, 50)) - .9]
        pop = ease((t - born) / .45)
        sink = ease((front - NV) / 420.)
        sink[0] = max(sink[0], .95 * ease(t, T['one'] + .9, T['one'] + 2.8))
        P0, P1 = w.pos(np.c_[pv, pvn]), w.pos(np.c_[pv, pvn + sink * (pvr - pvn)])
        o = 1 - ease(t, T['hold'] + .4, T['hold'] + 1.4)
        w.segs(P0, P1, 2.4, 'iso', (sink > .05) * o)
        for i in np.flatnonzero(pop > .02):
            w.dots(P1[i:i + 1], 7 * pop[i] * (1.5 if i == 0 and t < T['many'] else 1), 'vertex', o, rim='axis', rim_px=3)
    if edge is not None and 0 < edge:
        w.labels.append(['Flat triangles', round(edge - 24, 1), 1000, 'left', round(float(min(1, wipe * 3)), 3)])
        w.labels.append(['Leadline seabed', round(edge + 24, 1), 1000, 'right', round(float(min(1, wipe * 3)), 3)])
        w.labels.append(['|', round(float(edge), 1), 0, 'bar', 1.])


_h = {}


def heights(q):
    """Rebuilt and naive heights along a plan line, read from the two surfaces."""
    return _ir(q), _in(q)


def sampler(z, g=6.):
    """Heights of a TIN on demand, through its own triangles."""
    xs = np.arange(1200, 5600, g)
    ys = np.arange(3000, 6400, g)
    f = f'lmoee_grid4_{"r" if z is zr else "n"}.npy'
    if os.path.exists(f):
        G = np.load(f)
    else:
        X, Y = np.meshgrid(xs, ys)
        G = wd.interpolate(np.c_[V[:, :2], z], F, np.c_[X.ravel(), Y.ravel()]).reshape(X.shape)
        np.save(f, np.nan_to_num(G))
        G = np.nan_to_num(G)

    def at_(q):
        u, v = (q[:, 0] - xs[0]) / g, (q[:, 1] - ys[0]) / g
        i, j = np.clip(u.astype(int), 0, len(xs) - 2), np.clip(v.astype(int), 0, len(ys) - 2)
        u, v = np.clip(u - i, 0, 1), np.clip(v - j, 0, 1)
        return (G[j, i] * (1 - u) + G[j, i + 1] * u) * (1 - v) + (G[j + 1, i] * (1 - u) + G[j + 1, i + 1] * u) * v
    return at_


_ir, _in = sampler(zr), sampler(zn)
if A[1] == 'at':
    for t in map(float, A[2:]):
        frame(t)
        w.render(out, int(round(t * 30)))
else:
    a0, a1, st = int(A[1]), int(A[2]), int(A[3])
    for i in range(a0, min(a1, int(T['end'] * 30)), st):
        if not os.path.exists(f'{out}/{i:05d}.json'):
            frame(i / 30)
            w.render(out, i)
