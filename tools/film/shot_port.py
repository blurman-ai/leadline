"""The port of the navigation film: Cooper River, one ship, from the closed chart to the open one.

blender -b -P shot_port.py -- SCENE OUTDIR first last step | SCENE OUTDIR at 1.5 20 33
open: the chart says no, contours by depth, the red opens. hand: what an officer does today. ship: the way out on the rebuilt
bed, the keel at the sounding, confidence, up to the flat chart. duoA, duoB: the closed and the open chart under one camera.
four0..four3: the four results on one bend. Every number is read from the run files in port/.
"""
import csv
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
SC, out = A[:2]
os.makedirs(out, exist_ok=True)
BOX = (-600, 5600, 0, 11600)
J = json.load(open('port/cooperport.go.json'))
NEED = J['ship']['draught_m'] + J['margin_m'] - J['level_m']
LEVEL, DRAUGHT, LEN, BEAM = J['level_m'], J['ship']['draught_m'], J['ship']['length_m'], J['ship']['beam_m']
cache = 'port_tin.npz'
if os.path.exists(cache):
    d = np.load(cache)
    V, F, SUP = d['V'], d['F'], d['s']
else:
    V, F, at = wd.load_glb('port/cooperport.surface.glb')
    q = V[F]
    F = F[(q[..., 0].max(1) > BOX[0]) & (q[..., 0].min(1) < BOX[1]) & (q[..., 1].max(1) > BOX[2]) & (q[..., 1].min(1) < BOX[3])]
    u, F = np.unique(F, return_inverse=True)
    V, F, SUP = V[u], F.reshape(-1, 3), at['_SUPPORT'][u].astype(float)
    np.savez(cache, V=V, F=F, s=SUP)
S, C = chart('port/cooperport.chart')
inb = lambda p: (p[:, 0] > BOX[0]) & (p[:, 0] < BOX[1]) & (p[:, 1] > BOX[2]) & (p[:, 1] < BOX[3])
S, C = S[inb(S)], C[inb(C) & (np.hypot(C[:, 2] - C[:, 0], C[:, 3] - C[:, 1]) > .01)]
SEA = 11.
w = wd.World((2300, 5300), sea=SEA, sun=(60, 44), haze=(20, 60), samples=int(os.environ.get('SPP', 24 if SC in ('ship', 'four1', 'four2', 'four3') else 8)))
w.dry_from('port_map_dry.npy', BOX)
zr = w.bank(V[:, :2], V[:, 2], 25.)
bed = wd.Bed(w, V, F, deep=13.5, tex=os.path.abspath('port_map.png'), tex_box=BOX, conf=SUP, conf_range=(.5, 1))
m, far = wd.plate(w, 'far', 'land', lit=0)
B = 60000
fv = w.pos(np.array([[x, y, -.05] for x in (-B, BOX[0] + 5, BOX[1] - 5, B) for y in (-B, BOX[2] + 5, BOX[3] - 5, B)], float))
wd.mesh('far', fv, np.array([[i * 4 + j, i * 4 + 4 + j, i * 4 + 5 + j, i * 4 + 1 + j] for i in range(3) for j in range(3) if (i, j) != (1, 1)]), m)

# the recorded track of the ship, AIS of 2024-07-16
R = [r for r in csv.DictReader(open('port/ais/cooperport_tracks.csv')) if r['track_id'] == 'C0001']
R = R[:1] + [b for a, b in zip(R, R[1:]) if np.hypot(float(a['x']) - float(b['x']), float(a['y']) - float(b['y'])) > 1.]
TR = np.array([[float(r['x']), float(r['y'])] for r in R])
_t = np.array([sum(int(q) * k for q, k in zip(r['time_utc'].split(':'), (3600, 60, 1))) for r in R], float)
_c, _v = np.radians([float(r['cog']) for r in R]), np.array([float(r['sog']) for r in R]) * .514444
_m = np.c_[np.sin(_c) * _v, np.cos(_c) * _v]
# between two recorded positions: the curve given by the recorded course and speed at both of them
LINE = []
for i in range(len(TR) - 1):
    u, h_ = np.linspace(0, 1, 40, endpoint=False)[:, None], _t[i + 1] - _t[i]
    LINE.append((2 * u**3 - 3 * u**2 + 1) * TR[i] + (u**3 - 2 * u**2 + u) * h_ * _m[i] + (-2 * u**3 + 3 * u**2) * TR[i + 1] + (u**3 - u**2) * h_ * _m[i + 1])
LINE = wd.resample(np.concatenate(LINE), 10.)
LK = LINE


def rot(p, a):
    c, s = np.cos(np.radians(a)), np.sin(np.radians(a))
    return np.stack([p[..., 0] * c - p[..., 1] * s, p[..., 0] * s + p[..., 1] * c], -1)


reach = TR[(TR[:, 1] > 2800) & (TR[:, 1] < 9200)]
ANG = -np.degrees(np.arctan2(*(reach[-1] - reach[0])[::-1]))     # the picture of the port: berth on the left, sea on the right
MID = (reach[0] + reach[-1]) / 2
if rot(reach - MID, ANG)[0, 0] > rot(reach - MID, ANG)[-1, 0]:
    ANG += 180
AZ = ANG % 360
plan = lambda rx, ry: MID + rot(np.array([rx, ry], float), -ANG)
RY = float(np.median(rot(reach - MID, ANG)[:, 1])) - 120.
BEND = np.array(J['chart']['breaks'][1]['at'], float).mean(0)
BR = rot(BEND - MID, ANG)
M = 1080 / 968


def over(rx, ry, high):
    """Camera straight above: high metres of the chart fit the picture under the title bar."""
    d_ = high * M / 1000 / (1080 / 1920 * 36 / 50)
    p = plan(rx, ry + 56 / 1080 * high * M)
    return (p[0], p[1], 0, d_, AZ, 89.99)


WIDE = over(120, RY, 2900)
NEAR = over(BR[0], BR[1], 1120)
_iso = {}


def isobath(ft, px, col, a, fl, lift=.004):
    """The computed contour of the whole port, cut once from the surface."""
    if a <= .004:
        return
    if ft not in _iso:
        s = wd.slice_level(V, F, zr, -ft * FT)
        _iso[ft] = s[w.wet(s.mean(1))]
    s = w.kept(_iso[ft])
    p = w.pos(np.concatenate([s, np.full(s.shape[:2] + (1,), -ft * FT)], -1), fl)
    w.segs(p[:, 0], p[:, 1], px, col, a, lift)


def rank(S):
    """Distance from each sounding to the nearest one drawn before it: numbers come with the scale and never jump."""
    o = [int(np.argmin(np.hypot(*(S[:, :2] - BEND).T)))]
    r = np.zeros(len(S))
    dd = np.hypot(*(S[:, :2] - S[o[0], :2]).T)
    r[o[0]] = 1e9
    for _ in range(len(S) - 1):
        i = int(dd.argmax())
        if dd[i] <= 0:
            break
        r[i] = dd[i]
        dd = np.minimum(dd, np.hypot(*(S[:, :2] - S[i, :2]).T))
    return r


RANK = rank(S)
CC = {lv: C[C[:, 4] == lv] for lv in np.unique(C[:, 4]) if lv > .1}
SHORE = np.load('port_map_coast.npy')
SHORE = SHORE[inb(SHORE[:, 0])]


def chart_over(fl, gold=3., numbers=1., coast=1.8, near=None, a=1., size='depth', gap=44., mute=(), dot=3.6):
    """The chart itself: contours, shore and soundings, always in place."""
    for lv, c in CC.items():
        g = w.kept(c[:, :4].reshape(-1, 2, 2))
        g = w.pos(np.concatenate([g, np.full(g.shape[:2] + (1,), -lv)], -1), fl)
        w.segs(g[:, 0], g[:, 1], gold, 'gold', a)
    g = w.kept(SHORE)
    g = w.pos(np.concatenate([g, np.zeros(g.shape[:2] + (1,))], -1), fl)
    w.segs(g[:, 0], g[:, 1], coast, 'coast', .9)
    P = w.pos(np.c_[S[:, :2], -S[:, 2]], fl)
    xy, z = w.project(P)
    ok = (xy[:, 0] > -20) & (xy[:, 0] < wd.W + 20) & (xy[:, 1] > 60) & (xy[:, 1] < wd.H + 20)
    if near is not None:
        ok &= near
    with np.errstate(invalid='ignore'):
        k = ease(RANK * w.f / (z * 1000), gap * .96, gap * 1.06)
    i = np.flatnonzero(ok & (k > .02))
    for j in i:
        w.dots(P[j:j + 1], dot, 'gold', a * k[j], rim='gold_ink', rim_px=1.8)
        w.label(f'{S[j, 2] / FT:.0f}', P[j], size, numbers * k[j] * (1 - dict(mute).get(j, 0)), dy=-17 * dot / 3.6)
    return P, i


LZ = None


def route(fl, a, px=4., z=None):
    """The recorded way. In relief it lies at the depth the ship needs, so that it meets the edge of the lane where the chart does."""
    global LZ
    if LZ is None:
        f = 'port_line_z.npy'
        if not os.path.exists(f):
            np.save(f, np.nan_to_num(wd.interpolate(np.c_[V[:, :2], zr], F, LINE)))
        LZ = np.maximum(np.load(f), -NEED) + .15
    p = np.c_[LINE, LZ * 0 if z is None else LZ]
    g = np.stack([p[:-1], p[1:]], 1)
    if w.clip is not None:
        g = g[(((g[..., :2] - w.clip[0]) @ w.clip[1]) > 0).all(1)]
    q = w.pos(g, fl)
    w.segs(q[:, 0], q[:, 1], px + 5, 'bar', a, lift=.005)
    w.segs(q[:, 0], q[:, 1], px, 'ink', a, lift=.006)


STEPS = [3, 9, 15, 21, 24, 27, 33, 36, 39, 42]
BREAK = [np.array(b['at'], float).mean(0) for b in J['chart']['breaks']]


def flat(cam, op):
    w.look(*cam, lens=50)
    w.sky.default_value = wd.lin(wd.WORLD['land']) + (1,)
    bed.haze(900, 1000)
    far.inputs[1].default_value, far.inputs[2].default_value = 900, 1000
    bed.set(map=1, lit=0, open=op)


def scene_open(t):
    T = dict(zoom=3.2, near=6.0, lines=9.6, red=13.4, end=20.5)
    cam = track([(0, WIDE), (T['zoom'], WIDE), (T['near'], NEAR), (T['end'] - 1.6, NEAR), (T['end'], over(BR[0], BR[1], 980))], t)
    k = ease(t, T['red'], T['red'] + 2.4)
    flat(cam, 999 if k <= 0 else 13.4 + k * (NEED - 13.4))
    for i, ft in enumerate(STEPS):
        t0 = T['lines'] + i * .34
        a = ease(t, t0, t0 + .3)
        new = a * (1 - ease(t, t0 + .4, t0 + 1.1))
        isobath(ft, 1.6 + 2.4 * new, 'ink' if new > .05 or ft <= 21 else 'contour', a * (.5 + .45 * new), 1e-4)
    isobath(NEED / FT, 4.5, 'open', ease(t, T['red'] + 2., T['red'] + 2.8), 1e-4, lift=.0045)
    route(1e-4, 1.)
    chart_over(1e-4, gold=2.6)
    a = ease(t, .5, .9) * (1 - ease(t, T['zoom'] - .1, T['zoom'] + .5))
    for b in BREAK:
        w.label('Closed', w.pos(np.r_[b, 0], 1e-4), 'pill blocker', a, dy=-90)
    a = ease(t, T['red'] + 2.4, T['red'] + 3.)
    w.label(f'Open: a lane {J["seabed"]["widest_lane_m"] / FT:.0f} ft wide', w.pos(np.r_[BEND, 0], 1e-4), 'pill open', a, dx=-20, dy=180)


def hand_geometry():
    """Soundings that are too shallow, and the hops between the deep ones beside the track (port.py)."""
    L = wd.resample(TR, 5.)
    g = np.arange(len(L)) * 5.
    a, b = (np.array(p, float) for p in J['chart']['breaks'][-1]['at'])
    k0, k1 = sorted(np.hypot(*(L - p).T).argmin() * 5. for p in (a, b))
    hop, bad = [], []
    for j, (x, y, z) in enumerate(S):
        e = np.hypot(*(L - [x, y]).T)
        i = e.argmin()
        if z >= NEED and e[i] < 62 and k0 - 430 < g[i] < k1 + 430:
            hop.append((g[i], x, y, z, j))
        if z < NEED and e[i] < 430 and k0 - 650 < g[i] < k1 + 650:
            bad.append((g[i], x, y, z))
    hop.sort()
    keep = []
    for h in hop:
        if not keep or h[0] - keep[-1][0] > 45:
            keep.append(h)
    return np.array(keep), np.array(sorted(bad))


def scene_hand(t):
    T = dict(cross=1.0, hop=3.4, name=8.6, end=14.2)
    cam = track([(0, over(BR[0], BR[1], 1180)), (2, over(BR[0], BR[1], 1120)), (T['end'], over(BR[0], BR[1], 1080))], t)
    k = ease(t, T['name'], T['name'] + 2.6)
    flat(cam, 999 if k <= 0 else 13.4 + k * (NEED - 13.4))
    for ft in STEPS:
        isobath(ft, 1.6, 'ink' if ft <= 21 else 'contour', .5 * k, 1e-4)
    isobath(NEED / FT, 4.5, 'open', ease(t, T['name'] + 2.2, T['name'] + 3.), 1e-4, lift=.0045)
    bed.set(shut=0)
    hop, bad = HAND
    off = 1 - ease(t, T['name'] - .2, T['name'] + .6)
    chart_over(1e-4, gold=2.6, mute=[(int(h[4]), ease(t, T['hop'] + 3.6 * i / len(hop), T['hop'] + 3.6 * i / len(hop) + .3) * off) for i, h in enumerate(hop)])
    sc = cam[3] / w.f     # km per pixel
    for i, b in enumerate(bad):
        a = ease(t, T['cross'] + 2.2 * i / len(bad), T['cross'] + 2.2 * i / len(bad) + .2) * off
        p = w.pos(np.r_[b[1:3], 0], 1e-4)
        r = 15 * sc
        x, y = w.R[:, 0] * r, w.R[:, 1] * r
        w.segs(np.array([p - x - y, p - x + y]), np.array([p + x + y, p + x - y]), 6, 'naive', a, lift=.012)
    for i, h in enumerate(hop):
        t0 = T['hop'] + 3.6 * i / len(hop)
        p = w.pos(np.r_[h[1:3], 0], 1e-4)
        w.dots(p[None], 21 * ease(t, t0, t0 + .3), 'open', .9 * off, lift=.008, rim='bar', rim_px=4)
        w.label(f'{h[3] / FT:.0f}', p, 'white', ease(t, t0 + .1, t0 + .4) * off)
        if i + 1 < len(hop):
            q = w.pos(np.r_[hop[i + 1][1:3], 0], 1e-4)
            u = np.linspace(0, 1, 41)[:, None]
            v = q - p
            n = np.cross(v, w.R[:, 2])
            c = p + u * v + n * .22 * 4 * u * (1 - u)
            dd = np.minimum(np.linalg.norm(c - p, axis=1), np.linalg.norm(c - q, axis=1))
            c = c[dd > 29 * sc]
            g = ease(t, t0 + .15, t0 + .5)
            if len(c) > 4 and g > 0:
                c = c[:max(3, int(len(c) * g))]
                w.path(c, 9, 'bar', off, lift=.0085)
                w.path(c, 5, 'open', off, lift=.009)
                e = c[-1] - c[-3]
                e /= np.linalg.norm(e)
                s_ = np.cross(e, w.R[:, 2])
                tip = c[-1]
                w.quads(np.array([[tip + e * 7 * sc, tip - e * 12 * sc + s_ * 11 * sc, tip - e * 12 * sc, tip - e * 12 * sc - s_ * 11 * sc]]), 'open', off, lift=.0095)


HAND = hand_geometry() if SC == 'hand' else None


# -- the ship: length, beam and draught of the AIS record, upper works a plain drawing
def box(x0, x1, y0, y1, z0, z1):
    v = np.array([[x, y, z] for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], float)
    return v, np.array([[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]])


class Ship:
    def __init__(self):
        L, b = LEN, BEAM / 2
        u = np.array([-.5, -.47, -.40, -.2, 0, .2, .30, .38, .44, .48, .5]) * L          # from stern to bow
        half = np.array([.72, .86, .97, 1, 1, 1, .95, .78, .5, .2, .02]) * b
        deep = np.array([.55, .8, 1, 1, 1, 1, 1, 1, 1, 1, .96])
        rows = lambda z, k: np.stack([u, half * k, np.broadcast_to(z, len(u))], 1)
        top = 3.2 + 2.2 * ease(u / L, .33, .46)
        P = [rows(-DRAUGHT * deep, .0), rows(-DRAUGHT * deep, .86), rows(-DRAUGHT * deep + 1.3, 1.), rows(-.5, 1.), rows(.0, 1.), rows(top, 1.02)]
        self.parts = []
        for cols, mat in ((P[:4], 'boot'), (P[3:5], 'house'), (P[4:], 'hull')):
            self.skin(cols, mat)
        n = len(u)
        d = np.concatenate([rows(top - .05, .99), rows(top - .05, .99) * [1, -1, 1]])
        self.add(d, np.array([[i, i + 1, n + i + 1, n + i] for i in range(n - 1)]), 'deck')
        for bx, mat in (((-.44 * L, -.30 * L, -6.4, 6.4, 3, 12.6), 'house'), ((-.34 * L, -.29 * L, -7.6, 7.6, 12.4, 15.4), 'house'),
                        ((-.289 * L, -.2885 * L, -7.2, 7.2, 13.3, 14.7), 'hull'), ((-.42 * L, -.38 * L, -2, 2, 12.6, 18.), 'funnel'),
                        ((-.32 * L, -.315 * L, -.35, .35, 15.4, 21.), 'house'), ((.40 * L, .403 * L, -.3, .3, 5, 14), 'house'),
                        ((-.24 * L, -.06 * L, -5.6, 5.6, 3, 4.6), 'hatch'), ((-.03 * L, .15 * L, -5.6, 5.6, 3, 4.6), 'hatch'), ((.18 * L, .30 * L, -5., 5., 3, 4.6), 'hatch')):
            self.add(*box(*bx), mat)

    def skin(self, rows, mat):
        for s in (1, -1):
            v = np.concatenate([r * [1, s, 1] for r in rows])
            n = len(rows[0])
            self.add(v, np.array([[j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i] for j in range(len(rows) - 1) for i in range(n - 1)]), mat)
            e = [j * n for j in range(len(rows))]        # the transom
            if len(rows) > 1:
                o = np.concatenate([r[:1] * [1, 1, 1] for r in rows] + [r[:1] * [1, -1, 1] for r in rows])
                k = len(rows)
                self.add(o, np.array([[j, j + 1, k + j + 1, k + j] for j in range(k - 1)]), mat)

    def add(self, v, f, mat):
        if mat not in mats:
            mats[mat] = wd.plate(w, 'ship_' + mat, mat, lit=.6)
        o = wd.mesh('ship', w.pos(np.c_[v[:, :2] + w.c, v[:, 2]]), f, mats[mat][0])
        o.visible_shadow = False
        self.parts.append((o, v))

    def put(self, p, head, water, ex):
        """p: plan metres; head: degrees from north; water: height of the waterline on screen; ex: vertical scale of the hull itself."""
        a = np.radians(head)
        fx, fy = np.array([np.sin(a), np.cos(a)]), np.array([np.cos(a), -np.sin(a)])
        w.state['ship'] = tuple(p), float(head), float(water)
        for o, v in self.parts:
            q = np.c_[p + v[:, :1] * fx + v[:, 1:2] * fy, np.zeros(len(v))]
            g = w.pos(q)
            g[:, 2] = (water + v[:, 2] * ex) * wd.U
            o.data.vertices.foreach_set('co', g.astype('f4').ravel())
            o.data.update()

    def cover(self):
        """No charted number is written over the ship."""
        for o, v in self.parts:
            g = np.empty(len(v) * 3, 'f4')
            o.data.vertices.foreach_get('co', g)
            xy, _ = w.project(g.reshape(-1, 3))
            (x0, y0), (x1, y1) = xy.min(0), xy.max(0)
            if x1 - x0 > 50:
                w.labels = [l for l in w.labels if l[3] not in ('depth', 'small', 'num') or not (x0 - 14 < l[1] < x1 + 14 and y0 - 12 < l[2] < y1 + 12)]

    def show(self, on):
        for o, _ in self.parts:
            o.hide_render = o.hide_viewport = not on


mats = {}
ship = Ship()
ship.show(False)
wm, whz = wd.plate(w, 'sea', 'water', lit=.3, alpha=.0)
sq = np.array([[x, y, 0] for x in (BOX[0] + 10, BOX[1] - 10) for y in (BOX[2] + 10, BOX[3] - 10)], float)
sea = wd.mesh('sea', w.pos(sq), np.array([[0, 2, 3, 1]]), wm)
sea.visible_shadow = False
sea.hide_render = True
SL = np.r_[0, np.cumsum(np.hypot(*np.diff(LK, axis=0).T))]
i0 = np.argmin(np.hypot(*(S[:, :2] - [2304.8, 5295.9]).T))     # the charted depth in the closed part, beside the track
KEEL = S[i0]
sK = SL[np.hypot(*(LK - KEEL[:2]).T).argmin()]
s0 = SL[np.hypot(*(LK - [1556.4, 7643.2]).T).argmin()]


def place(s):
    p = np.array([np.interp(s, SL, LK[:, k]) for k in (0, 1)])
    a, b = (np.array([np.interp(s + e, SL, LK[:, k]) for k in (0, 1)]) for e in (-60, 60))
    return p, np.degrees(np.arctan2(*(b - a)))


HEAD = np.degrees(np.unwrap(np.radians([place(s)[1] for s in np.arange(0, SL[-1], 20.)])))
_k = np.hanning(93)[1:-1]
EASY = np.convolve(np.pad(HEAD, 45, 'edge'), _k / _k.sum(), 'valid')      # the look of the camera: 1800 m of the way evened out
CUTH = np.interp(sK, np.arange(len(HEAD)) * 20., HEAD)
Gz = None


def across(xs):
    """The bed on the line square to the way, through the charted depth."""
    global Gz
    n = np.radians(CUTH)
    side = np.array([np.cos(n), -np.sin(n)])
    q = KEEL[:2] + xs[:, None] * side
    if Gz is None:
        k = np.hypot(*(V[F][:, :, :2].mean(1) - KEEL[:2]).T) < 1500
        Gz = wd.interpolate(np.c_[V[:, :2], zr], F[k], q)
        Gz = np.where(np.isnan(Gz), 0, Gz)
    return q, Gz


XS = np.r_[np.arange(-900, -60, 6.), np.arange(-60, 60, .5), np.arange(60, 901, 6.)]


def scene_ship(t):
    T = dict(go=1., stop=20.2, cut=20.9, true=24.3, chart=25.1, tide=29.1, bed=32.3, back=37.7, conf=40.5, up=46.3, flat=49.9, end=52.2)
    go = ease(t, T['go'] - 1.2, T['stop'])
    go = .55 * np.clip((t - T['go']) / (T['stop'] - T['go']), 0, 1) + .45 * ease(t, T['go'], T['stop'])
    s = s0 + go * (sK + 62 - s0)
    p, _ = place(s)
    hd = np.interp(s, np.arange(len(HEAD)) * 20., HEAD)
    # behind the ship, along the channel; the camera turns less and slower than the ship
    look = np.interp(s + 250, np.arange(len(EASY)) * 20., EASY)
    look = CUTH + .62 * (look - CUTH)
    q, _ = place(s + 130)
    start = ease(t, 0, 4.6)
    cam = np.array([q[0], q[1], -3, 2.3 - 1.15 * start, look + 14 * (1 - start), 40 - 14 * start])
    # the keel: the vertical scale comes down to true while the camera comes to the cut
    h = ease(t, T['cut'], T['true']) - ease(t, T['back'], T['back'] + 2.8)
    if h > 0:
        back = np.array([KEEL[0], KEEL[1], 1.5, .112, CUTH, 3.2])
        L_ = lambda a, b: a * (1 - h) + b * h
        cam = np.array([L_(cam[0], back[0]), L_(cam[1], back[1]), L_(cam[2], back[2]), np.exp(L_(np.log(cam[3]), np.log(back[3]))), L_(cam[4], back[4]), L_(cam[5], back[5])])
    if t > T['back'] + 1:
        CF = np.array([2330., 5420., -2, 2.05, CUTH + 20, 38])
        k = ease(t, T['back'] + 1, T['conf'] + .8)
        cam = cam * (1 - k) + CF * k
        k = ease(t, T['up'], T['flat'])
        wide = np.array(WIDE, float)
        wide[4] = CF[4] + (wide[4] - CF[4] + 180) % 360 - 180
        cam = np.r_[cam[:3] * (1 - k) + wide[:3] * k, np.exp(np.log(cam[3]) * (1 - k) + np.log(wide[3]) * k), cam[4:] * (1 - k) + wide[4:] * k]
    w.sea = SEA ** (1 - h)
    w.look(*cam, lens=50)
    fl = 1 - ease(t, T['up'] + .6, T['flat'] - .3) * (1 - 1e-4)
    fl = max(fl, 1e-4)
    hz = (cam[3] + 1.9, cam[3] + 8) if fl == 1 else (cam[3] + 1.9 + 60 * (1 - fl), cam[3] + 8 + 90 * (1 - fl))
    hz = tuple(v + 2. * h for v in hz)
    bed.haze(*hz)
    for z_ in (far, whz, *[m_[1] for m_ in mats.values()]):
        z_.inputs[1].default_value, z_.inputs[2].default_value = hz
    bed.height(zr, fl)
    mp = ease(t, T['up'] + 1.2, T['flat'] - .6)
    cf = ease(t, T['conf'], T['conf'] + 1.4) - ease(t, T['up'] - .2, T['up'] + 1.2)
    bed.set(map=mp, lit=1 - mp, conf=cf, need=NEED, red=(1 - cf) * .9, open=NEED)
    # the cut across the way
    n = np.array([np.sin(np.radians(CUTH)), np.cos(np.radians(CUTH))])
    sl = -700 * (1 - ease(t, T['cut'] + .2, T['true'] - .8)) - 700 * ease(t, T['back'] + .2, T['back'] + 2.4)
    cutting = T['cut'] + .2 < t < T['back'] + 2.4
    lvl = LEVEL * (1 if t < T['cut'] else 1 - ease(t, T['cut'], T['true']) + ease(t, T['tide'], T['tide'] + 1.8))
    w.clip = None
    if cutting:
        w.clip = (KEEL[:2] + n * sl, n)
        bed.cut(w.clip[0], -n)
        xs = XS
        qx, z = across(xs)
        if sl < -1:       # on its way the plane shows the bed where it is
            qq = qx + n * sl
            z = sampler(qq)
        # what the chart lets you count on: the shallow edge of its depth area
        ch = ease(t, T['chart'], T['chart'] + .8) - ease(t, T['bed'], T['bed'] + 1.6)
        top = w.wall(qx + n * sl, np.minimum(z, 1.2), base=-60, bands=12)
        wl = (ease(t, T['cut'] + 1.5, T['true']) - ease(t, T['back'], T['back'] + 1.2))
        Pz = lambda zz: w.pos(np.c_[qx + n * sl, zz])
        wet = z < lvl
        a_, b_ = Pz(np.minimum(z, lvl)), Pz(np.full(len(xs), lvl))
        on = wet[1:] | wet[:-1]
        w.quads(np.stack([a_[:-1], a_[1:], b_[1:], b_[:-1]], 1)[on], 'water', .42 * wl, lift=.001)
        w.segs(b_[:-1][on], b_[1:][on], 4, 'iso', wl, lift=.0015)
        band = -5.4
        mid = np.abs(xs) < 420
        deeper = mid & (z < band)
        if ch > 0:
            a_, b_ = Pz(np.minimum(z, band)), Pz(np.full(len(xs), band))
            on = deeper[1:] & deeper[:-1]
            drop = ease(t, T['bed'], T['bed'] + 1.6) if t > T['bed'] else 0
            b_ = b_ * (1 - drop) + a_ * drop
            w.quads(np.stack([a_[:-1], a_[1:], b_[1:], b_[:-1]], 1)[on], 'blocker', .80 * min(1, ch * 1.4), lift=.0018)
            w.segs(b_[:-1][on], b_[1:][on], 5, 'gold', ch, lift=.002)
        w.path(top, 5, 'iso')
        e = ease(t, T['true'] - .4, T['true'] + .3) - ease(t, T['back'] - .5, T['back'])
        P = w.pos(np.r_[KEEL[:2], -KEEL[2]])
        w.dots(P[None], 9, 'gold', e, rim='gold_ink', lift=.003)
        w.label(f'{KEEL[2] / FT:.0f} ft charted', P, 'name', e, dy=48)
        side = np.array([n[1], -n[0]])
        if ch > .02 and t < T['bed'] + .4:
            w.label('The chart counts 18 ft here', w.pos(np.r_[KEEL[:2] + side * 25., band]), 'naive', ch, dy=44)
        g = ease(t, T['bed'] + 1.4, T['bed'] + 2.2) - ease(t, T['back'] - .5, T['back'])
        if g > 0:
            k0, k1 = w.pos(np.r_[KEEL[:2], lvl - DRAUGHT]), P
            w.segs(k0[None], k1[None], 4, 'ink', g, lift=.004)
            w.label(f'{(KEEL[2] + lvl - DRAUGHT) / FT:.1f} ft under the keel', (k0 + k1) / 2, 'callout', g, dx=20)
        g = ease(t, T['tide'] + .2, T['tide'] + 1.) - ease(t, T['back'] - .5, T['back'])
        if g > 0:
            c0, c1 = (w.pos(np.r_[KEEL[:2] + side * 24., v]) for v in (0, max(lvl, .01)))
            z0 = w.pos(np.c_[KEEL[:2] + side * np.linspace(-40, 40, 41)[:, None], np.zeros(41)])
            w.segs(z0[::2][:-1], z0[1::2], 2.5, 'soft', g, lift=.002)
            w.label(f'Tide +{lvl / FT:.1f} ft', c1, 'callout', g, dy=-40)
    else:
        bed.cut()
    # water
    wa = .05 * (1 - ease(t, T['cut'], T['cut'] + 1.6)) * (1 - ease(t, T['conf'] - 1, T['conf'])) if t < T['back'] else 0
    sea.hide_render = sea.hide_viewport = wa < .005
    wd.set_alpha(wm, wa)
    w.state['sea'] = float(wa), float(lvl)
    v = sq.copy()
    v[:, 2] = lvl
    sea.data.vertices.foreach_set('co', w.pos(v).astype('f4').ravel())
    sea.data.update()
    # computed contours, white in relief
    lo = .5 * cf
    for ft in (6, 12, 24, 36):
        isobath(ft, 1.8, 'iso' if mp < .5 else 'contour', (.8 - lo) * (1 - h) * (1 if mp < .5 else .6), fl)
    isobath(NEED / FT, 4. - 1.5 * mp, 'open' if mp > .5 else 'iso', (1 - h) * (1 - cf), fl)
    near = None
    if w.clip:
        near = (S[:, :2] - w.clip[0]) @ n > 3
    if cam[5] < 50 and fl > .9:
        P = w.pos(np.c_[S[:, :2], -S[:, 2]], fl)
        xy, z_ = w.project(P)
        vis = np.nan_to_num(z_, nan=99) < cam[3] + 2.4
        vis &= (xy[:, 0] > -20) & (xy[:, 0] < wd.W + 20) & (xy[:, 1] > 60) & (xy[:, 1] < wd.H + 20)
        near = vis if near is None else near & vis
        ix = np.flatnonzero(near)
        sea.hide_viewport = True
        ship.show(False)
        near[ix] = w.seen(P[ix], 30.)
        sea.hide_viewport = wa < .005
    chart_over(fl, gold=3., near=near, numbers=1 - h, a=1, gap=40.)
    route(fl, (1 - h), z=0)
    on = True
    ship.show(on)
    if on:
        base = np.interp(s, np.arange(len(LZ)) * 10., LZ) * w.sea * fl + DRAUGHT       # the keel at the depth it needs
        ship.put(p, hd, base * (1 - h) + lvl * h, 1.)
        ship.cover()


_s = {}


def sampler(q):
    """Bed heights for the moving plane."""
    if 'g' not in _s:
        g = 8.
        xs, ys = np.arange(1300, 3400, g), np.arange(4200, 6600, g)
        f = 'port_grid.npy'
        if not os.path.exists(f):
            X, Y = np.meshgrid(xs, ys)
            np.save(f, np.nan_to_num(wd.interpolate(np.c_[V[:, :2], zr], F, np.c_[X.ravel(), Y.ravel()]).reshape(X.shape)))
        _s['g'] = xs, ys, np.load(f), g
    xs, ys, G, g = _s['g']
    u, v = np.clip((q[:, 0] - xs[0]) / g, 0, len(xs) - 1.001), np.clip((q[:, 1] - ys[0]) / g, 0, len(ys) - 1.001)
    i, j = u.astype(int), v.astype(int)
    u, v = u - i, v - j
    return (G[j, i] * (1 - u) + G[j, i + 1] * u) * (1 - v) + (G[j + 1, i] * (1 - u) + G[j + 1, i + 1] * u) * v


STRIP = 484 / 1080      # one half of the frame under the title bar


def scene_duo(t, op):
    """Strips of one camera: the whole way from berth to sea, then the bend."""
    T = dict(zoom=4.4, near=7.2, end=16.)
    o = lambda rx, ry, high: (*plan(rx, ry), 0, high / STRIP / 1000 / (1080 / 1920 * 36 / 50), AZ, 89.99)
    a, b = o(120, RY + 60, 2350), o(BR[0] - 40, BR[1] - 30, 980)
    cam = track([(0, a), (T['zoom'], a), (T['near'], b), (T['end'], b)], t)
    flat(cam, NEED if op else 999)
    if op:
        for ft in STEPS:
            isobath(ft, 1.4, 'ink' if ft <= 21 else 'contour', .45, 1e-4)
        isobath(NEED / FT, 4., 'open', 1., 1e-4, lift=.0045)
    route(1e-4, 1., px=4.5)
    chart_over(1e-4, gold=2.4)


def scene_four(t, k):
    """One bend, one slow camera, four results. Each fills a quarter of the frame."""
    w.s.render.resolution_percentage = 50
    w.look(2330., 5420., -2, 1.75, CUTH + 16 + 9 * ease(t / 8.), 42, lens=50)
    bed.haze(3.5, 11)
    far.inputs[1].default_value, far.inputs[2].default_value = 3.5, 11
    bed.set(map=1 if k == 0 else 0, lit=0 if k == 0 else 1, open=999, conf=k == 2, need=NEED, red=.95 * (k == 3))
    if k == 0:
        bed.height(zr, 1e-4)
    fl = 1e-4 if k == 0 else 1.
    for ft in (6, 12, 18, 24, 30, 36):
        isobath(ft, 5. if k == 0 else 2.8, 'ink' if k == 0 else 'iso', 1. if k == 0 else .8 if k == 1 else .35, fl)
    if k == 3:
        isobath(NEED / FT, 8., 'iso', 1., fl)
    near = None
    if k:
        P = w.pos(np.c_[S[:, :2], -S[:, 2]], fl)
        xy, z_ = w.project(P)
        near = (np.nan_to_num(z_, nan=99) < 4) & (xy[:, 0] > 0) & (xy[:, 0] < wd.W) & (xy[:, 1] > 0) & (xy[:, 1] < wd.H)
        ix = np.flatnonzero(near)
        sea.hide_viewport = True        # the water sheet must not hide the bed
        near[ix] = w.seen(P[ix], 30.)
    chart_over(fl, gold=5., coast=3., near=near, gap=110, size='quarter', dot=7.)


SCENES = dict(open=(scene_open, 20.5), hand=(scene_hand, 14.2), ship=(scene_ship, 52.2), duoA=(lambda t: scene_duo(t, 0), 16.), duoB=(lambda t: scene_duo(t, 1), 16.),
              **{f'four{k}': (lambda t, k=k: scene_four(t, k), 7.) for k in range(4)})
frame, END = SCENES[SC]
if SC not in ('ship', 'four1', 'four2', 'four3'):
    w.plain()
bed.height(zr, 1. if SC in ('ship', 'four1', 'four2', 'four3') else 1e-4)
if A[2] == 'at':
    for t in map(float, A[3:]):
        frame(t)
        w.render(out, int(round(t * 30)))
elif A[2] == 'labels':      # the numbers alone, over pictures that are already there
    for i in range(int(A[3]), min(int(A[4]), int(END * 30))):
        frame(i / 30)
        w.render(out, i, picture=False)
else:
    a0, a1, st = int(A[2]), int(A[3]), int(A[4])
    for i in range(a0, min(a1, int(END * 30)), st):
        if not os.path.exists(f'{out}/{i:05d}.json'):
            frame(i / 30)
            w.render(out, i)
