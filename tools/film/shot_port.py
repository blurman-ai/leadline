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
from film_navigation import UTC, clock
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
RELIEF = ('ship', 'ukcA', 'ukcB', 'four1', 'four2', 'four3')
w = wd.World((2300, 5300), sea=SEA, sun=(60, 44), haze=(20, 60), samples=int(os.environ.get('SPP', 24 if SC in RELIEF else 8)))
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


WAYS = ('Wait, and pay for the hours', 'Load less cargo', 'Cross the red at your own risk')


def scene_open(t):
    for i, text in enumerate(WAYS):         # the decision, over the whole chart; then the scene goes on
        w.labels.append([text, (330, 850, 1420)[i], 985, 'pill blocker', round(ease(t, 3.2 + 1.1 * i, 3.6 + 1.1 * i) * (1 - ease(t, 8.0, 8.4)), 3)])
    t = min(t, 2.6) if t < 8.2 else t - 5.6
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


BILGE = 2.1         # radius of the turn of the bilge, metres


class Ship:
    def __init__(self):
        L, b = LEN, BEAM / 2
        u = np.r_[-.5, -.48, -.45, -.41, -.36, -.28, -.1, .1, .18, np.linspace(.22, .5, 22)]        # from stern to bow, in lengths
        run = lambda x, c, p: np.maximum(1 - np.clip(x, 0, 1) ** p, 0) ** c
        fore, aft = (u - .2) / .3, (-.3 - u) / .2
        deck = np.where(u > 0, run(fore * .985, .55, 2.6), 1 - .16 * np.clip(aft, 0, 1) ** 2)
        line_ = np.where(u > 0, run(fore / .965, .9, 2.0), 1 - .30 * np.clip(aft, 0, 1) ** 2)       # the waterline is finer than the deck
        foot = np.where(u > 0, run(fore / .93, 1.15, 1.7), 1 - .75 * np.clip(aft, 0, 1) ** 1.6)
        deep = np.where(u > 0, 1, 1 - .45 * np.clip(aft, 0, 1) ** 2)
        top = 3.2 + 2.6 * ease(u, .30, .47)
        x = lambda z: u * L + np.where(u > .2, (z + DRAUGHT) / 14 * 3.4 * fore ** 3, 0) - 3.4 * np.clip(fore, 0, 1) ** 3       # the raked stem
        def row_(z, h):
            return np.stack([x(np.broadcast_to(z, len(u))), np.r_[np.maximum(h, .012)[:-1], 0] * b, np.broadcast_to(z, len(u))], 1)
        R_, D = BILGE, DRAUGHT * deep
        q_ = np.linspace(0, np.pi / 2, 9)
        under = [row_(-D, foot * 0), *[row_(-D + R_ * (1 - np.cos(q)), foot * (1 - R_ / b * (1 - np.sin(q)))) for q in q_]]
        mid = [row_(-D + R_ + (D - R_ - .5) * v, foot + (line_ - foot) * ease(v, 0, 1)) for v in np.linspace(.15, 1, 7)]
        P = under + mid + [row_(0., line_)] + [row_(top * v, line_ + (deck * 1.02 - line_) * v ** 1.7) for v in np.linspace(.15, 1, 7)]
        k = len(under) + len(mid)
        self.u = u * L
        self.parts = []
        for cols, mat in ((P[:k], 'boot'), (P[k - 1:k + 1], 'house'), (P[k:], 'hull')):
            self.skin(cols, mat)
        n = len(u)
        d = np.concatenate([P[-1] - [0, 0, .05], (P[-1] - [0, 0, .05]) * [1, -1, 1]])
        self.add(d, np.array([[i, i + 1, n + i + 1, n + i] for i in range(n - 1)]), 'deck')
        # the bulb under the stem and the anchors in the bow
        th, ph = np.meshgrid(np.linspace(0, np.pi, 15), np.linspace(0, 2 * np.pi, 25))
        v = np.stack([.455 * L + 7.2 * np.cos(th), 1.75 * np.sin(th) * np.cos(ph), -DRAUGHT + 3.05 + 2.55 * np.sin(th) * np.sin(ph)], -1).reshape(-1, 3)
        self.add(v, np.array([[i * 15 + j, i * 15 + j + 1, i * 15 + j + 16, i * 15 + j + 15] for i in range(24) for j in range(14)]), 'boot')
        for s_ in (1, -1):
            j = int(np.searchsorted(u, .462))
            c = P[-3][j] * [1, s_, 1]
            self.add(*box(c[0] - .2, c[0] + .9, c[1] - .45, c[1] + .45, c[2] - .9, c[2] + .7), 'hatch')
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
        o = wd.mesh('ship', w.pos(np.c_[v[:, :2] + w.c, v[:, 2]]), f, mats[mat][0], smooth=mat in ('boot', 'hull'))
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
            g[:, 2] = (water + np.where(v[:, 2] < 0, v[:, 2] * ex, v[:, 2] * min(ex, 1.6))) * wd.U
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
    """The recorded passage: the ship on the water of its hour, the clearance box under her, the bed below."""
    T = dict(go=1., stop=21., conf=22.6, up=29., flat=33., end=36.)
    u = np.clip((t - T['go']) / (T['stop'] - T['go']), 0, 1)
    s = s0 + (.6 * u + .4 * ease(t, T['go'], T['stop'])) * (UKC_S + 420 - s0)
    lvl = tide(np.interp(s, LS, _t) / 60)
    p, _ = place(s)
    hd = np.interp(s, np.arange(len(HEAD)) * 20., HEAD)
    look = np.interp(s + 250, np.arange(len(EASY)) * 20., EASY)
    look = CUTH + .62 * (look - CUTH)
    q, _ = place(s + 90)
    start = ease(t, 0, 5)
    cam = np.array([q[0], q[1], -4, 1.7 - .85 * start, look + 24 - 10 * start, 36 - 9 * start])
    k = ease(t, T['stop'] - 1.5, T['conf'] + 1.6)
    CF = np.array([2330., 5420., -2, 2.05, CUTH + 20, 38])
    cam = cam * (1 - k) + CF * k
    k = ease(t, T['up'], T['flat'])
    wide = np.array(WIDE, float)
    wide[4] = CF[4] + (wide[4] - CF[4] + 180) % 360 - 180
    cam = np.r_[cam[:3] * (1 - k) + wide[:3] * k, np.exp(np.log(cam[3]) * (1 - k) + np.log(wide[3]) * k), cam[4:] * (1 - k) + wide[4:] * k]
    w.sea = 5.
    w.look(*cam, lens=50)
    fl = max(1 - ease(t, T['up'] + .6, T['flat'] - .3) * (1 - 1e-4), 1e-4)
    hz = (cam[3] + 1.9, cam[3] + 8) if fl == 1 else (cam[3] + 1.9 + 60 * (1 - fl), cam[3] + 8 + 90 * (1 - fl))
    for z_ in (far, whz, *[m_[1] for m_ in mats.values()]):
        z_.inputs[1].default_value, z_.inputs[2].default_value = hz
    bed.haze(*hz)
    bed.height(zr, fl)
    need = DRAUGHT + J['margin_m'] - lvl
    mp = ease(t, T['up'] + 1.2, T['flat'] - .6)
    cf = ease(t, T['conf'], T['conf'] + 1.4) - ease(t, T['up'] - .2, T['up'] + 1.2)
    bed.set(map=mp, lit=1 - mp, conf=cf, need=need, red=(1 - cf) * .9, open=need)
    wa = .07 * (1 - ease(t, T['stop'] - .5, T['conf']))
    sea.hide_render = sea.hide_viewport = bool(wa < .005)
    wd.set_alpha(wm, wa)
    w.state['sea'] = float(wa), lvl
    v = sq.copy()
    v[:, 2] = lvl
    sea.data.vertices.foreach_set('co', w.pos(v).astype('f4').ravel())
    sea.data.update()
    lo = .5 * cf
    for ft in (6, 12, 24, 36):
        isobath(ft, 1.8, 'iso' if mp < .5 else 'contour', (.8 - lo) * (1 if mp < .5 else .6), fl)
    isobath(round(need / FT, 2), 4. - 1.5 * mp, 'open' if mp > .5 else 'iso', 1 - cf, fl)
    _iso.pop(round(need / FT, 2), None)
    near = None
    if cam[5] < 50 and fl > .9:
        P = w.pos(np.c_[S[:, :2], -S[:, 2]], fl)
        xy, z_ = w.project(P)
        near = np.nan_to_num(z_, nan=99) < cam[3] + 2.4
        near &= (xy[:, 0] > -20) & (xy[:, 0] < wd.W + 20) & (xy[:, 1] > 60) & (xy[:, 1] < wd.H + 20)
        ix = np.flatnonzero(near)
        sea.hide_viewport = True
        ship.show(False)
        near[ix] = w.seen(P[ix], 30.)
        sea.hide_viewport = bool(wa < .005)
    chart_over(fl, gold=3., near=near, gap=40.)
    on = 1 - ease(t, T['up'], T['up'] + .8)
    ship.show(bool(fl > .5))
    ship.put(p, hd, lvl * w.sea, w.sea)
    # the clearance box, red where the bed comes into it
    r = np.radians(hd)
    fx, fy = np.array([np.sin(r), np.cos(r)]), np.array([np.cos(r), -np.sin(r)])
    c = [p + i * LEN / 2 * fx + j * BEAM / 2 * fy for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    z0, z1 = -need, lvl - DRAUGHT
    for i in range(4):
        a_, b_ = c[i], c[(i + 1) % 4]
        w.quads(w.pos(np.array([[*a_, z0], [*b_, z0], [*b_, z1], [*a_, z1]]))[None], 'open', .75 * on, lift=.0008)
        for h_ in (z0, z1):
            w.segs(w.pos(np.r_[a_, h_])[None], w.pos(np.r_[b_, h_])[None], 2.5, 'bar', on, lift=.001)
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


# -- the tide of the day and the clearance under the keel
TIDE = np.array([(sum(int(q) * k for q, k in zip(p['t'][11:].split(':'), (60, 1))), float(p['v'])) for p in json.load(open('src/cooperport_tide.json'))['predictions']], float)
tide = lambda m_: float(np.interp(m_, *TIDE.T))
UKC_S = 6818.       # the place on the way, metres from its start; passed at 20:21 UTC
CHARTED = 18 * FT   # the shallow edge of the depth area here
_u = {}


def ukc_place():
    """Ship on its recorded way; the section through it; the three beds on the section and under the hull."""
    p, hd = place(UKC_S)
    a = np.radians(hd)
    fx, fy = np.array([np.sin(a), np.cos(a)]), np.array([np.cos(a), -np.sin(a)])
    Vn, Fn, _ = wd.load_glb('port_naive.surface.glb')
    Fn = Fn[np.hypot(*(Vn[Fn][..., :2].mean(1) - p).T) < 1500]
    Fr = F[np.hypot(*(V[F][..., :2].mean(1) - p).T) < 1500]
    xs = np.linspace(-LEN / 2, UKC_CUT, 120)
    ys = np.r_[np.arange(-300, -40, 4.), np.arange(-40, 40, .25), np.arange(40, 301, 4.)]
    g = p + xs[:, None, None] * fx + np.linspace(-BEAM / 2, BEAM / 2, 31)[None, :, None] * fy
    line = p + UKC_CUT * fx + ys[:, None] * fy
    beds = lambda q: [np.full(len(q), -CHARTED), np.minimum(wd.interpolate(Vn, Fn, q), 1.), np.minimum(wd.interpolate(np.c_[V[:, :2], zr], Fr, q), 1.)]
    return dict(p=p, hd=hd, fx=fx, fy=fy, g=g, under=[z.reshape(g.shape[:2]) for z in beds(g.reshape(-1, 2))], ys=ys, line=line, sec=[np.nan_to_num(z) for z in beds(line)])


UKC_CUT = -6.       # the section of the beds, metres ahead of the middle of the ship


def scene_ukc(t, cut):
    """The drawing of the handbooks (AMSA fact sheet UKCM, PIANC 121): the whole ship from ahead, water, draught, tide, chart datum and the
    clearance under the keel. The seabed of each source comes up to its level. One true scale, a long lens. ukcA: the relief, ukcB: the drawing."""
    T = dict(turn=3.6, draught=5.2, tide=6.4, box=7.8, push=9.8, chart=11.2, flat=15.6, new=20., end=26.)
    if not _u:
        _u.update(ukc_place())
        print('ukc', [(round(float(z.max()) / -FT, 1), round(float(z.min()) / -FT, 1)) for z in _u['under']])
    u = _u
    lvl = tide(20 * 60 + 21)
    w.sea = 1.
    k, c = ease(t, 0, T['turn']), ease(t, T['push'], T['push'] + 2.2)
    lens, px = 2000, 13 * (1 - k) + 30 * k + 13 * c       # px: pixels per metre at the ship
    d_ = lens / 36 * wd.W / px / 1000
    bow = u['p'] + u['fx'] * (LEN / 2 + 2)
    w.look(*(u['p'] * (1 - k) + bow * k), 4.4 * k - 7.0 * c, d_, u['hd'] + 180 + 40 * (1 - k), 16 * (1 - k) + .5 * k, lens=lens)
    hz = (d_ + .5 - .42 * k, d_ + 3.5 - 3.2 * k)       # from ahead the far river goes into the haze: a clean sheet behind the ship
    bed.haze(*hz)
    for z_ in (far, whz, *[m_[1] for m_ in mats.values()]):
        z_.inputs[1].default_value, z_.inputs[2].default_value = hz
    for m_ in mats.values():
        m_[1].inputs[1].default_value, m_[1].inputs[2].default_value = d_ + 1, d_ + 9
    bed.height(zr, 1.)
    bed.set(map=0, lit=1, conf=0, need=NEED, red=0, open=999)
    sea.hide_render = sea.hide_viewport = bool(cut)
    wd.set_alpha(wm, .13)
    v = sq.copy()
    v[:, 2] = lvl
    sea.data.vertices.foreach_set('co', w.pos(v).astype('f4').ravel())
    sea.data.update()
    w.state['sea'] = .13, lvl, cut
    for m_ in mats.values():
        mx = next(n_ for n_ in m_[0].node_tree.nodes if n_.type == 'MIX_SHADER' and n_.inputs[1].links and n_.inputs[1].links[0].from_node.type == 'EMISSION' and n_.inputs[2].links[0].from_node.type == 'BSDF_DIFFUSE')
        mx.inputs[0].default_value = .95
    w.sun.data.energy = 2.7
    sa, se = np.radians(u['hd'] + 180 - 62), np.radians(38)        # light from the side of the bow, so that her lines are seen
    w.sun.rotation_euler = wd.Vector((np.sin(sa) * np.cos(se), np.cos(sa) * np.cos(se), -np.sin(se))).to_track_quat('-Z', 'Y').to_euler()
    ship.show(True)
    ship.put(u['p'], u['hd'], lvl, 1.)
    if not cut:
        return
    ys, B2 = u['ys'], BEAM / 2
    at = lambda y, z, x=LEN / 2 + 2: w.pos(np.array([*(u['p'] + x * u['fx'] + y * u['fy']), z]))
    row = lambda z, x=LEN / 2 + 2: w.pos(np.c_[u['p'] + x * u['fx'] + ys[:, None] * u['fy'], np.broadcast_to(z, len(ys))])
    bed.cut(u['p'] - LEN * u['fx'], u['fx'])
    def fill(lo, hi, col, a, lift, x=LEN / 2 + 2):
        lo, hi = np.broadcast_to(lo, len(ys)), np.broadcast_to(hi, len(ys))
        on = ((hi - lo)[1:] > 1e-3) & ((hi - lo)[:-1] > 1e-3)
        a_, b_ = row(lo, x), row(hi, x)
        w.quads(np.stack([a_[:-1], a_[1:], b_[1:], b_[:-1]], 1)[on], col, a, lift=lift)
    # the seabed of the source that speaks: it comes from below the picture and goes on to the next one
    e1, e2, e3 = ease(t, T['chart'], T['chart'] + 1.5), ease(t, T['flat'], T['flat'] + 1.4), ease(t, T['new'], T['new'] + 1.4)
    chart_, flat_, new_ = u['sec']
    g = (new_ - 14.) * (1 - e1) + np.maximum(chart_, new_) * e1
    g = g * (1 - e2) + flat_ * e2
    g = g * (1 - e3) + new_ * e3
    # water behind the ship, deeper blue with depth, and a thin veil in front of her
    zz = np.linspace(-34, lvl, 61)
    for i in range(60):
        h = .75 * (1 - (i + .5) / 60)
        c0, c1 = (np.array([int(wd.WORLD[n][j:j + 2], 16) for j in (1, 3, 5)]) for n in ('depms', 'edge'))
        fill(zz[i], zz[i + 1], '#%02x%02x%02x' % tuple(np.round(c0 * (1 - h) + c1 * h).astype(int)), 1., 0, x=-LEN / 2 - 3)
    fill(-34, lvl, 'water', .20, .0005)
    w.path(row(lvl), 3.5, 'iso', lift=.001)
    # the clearance under the keel
    turn = np.clip(np.abs(ys) - (B2 - BILGE), 0, BILGE)
    keel = lvl - DRAUGHT + BILGE - np.sqrt(BILGE**2 - turn**2)
    top = lvl - DRAUGHT
    bot = top - J['margin_m']
    m_ = np.abs(ys) <= B2 + 1e-6
    b = ease(t, T['box'], T['box'] + 1.)
    only = lambda z: np.where(m_, z, -99.)
    clear = float((g[m_] < bot + .01).all())
    fill(only(bot), only(top), 'open', .50 * b, .0012)
    ground = ['#%02x%02x%02x' % tuple(np.round(np.array([205, 191, 149]) * (1 - i / 11) + np.array([154, 138, 100]) * i / 11).astype(int)) for i in range(12)]
    dz = np.r_[0, np.geomspace(.5, 40, 12)]
    for i in range(12):
        fill(g - dz[i + 1], g - dz[i], ground[i], 1., .0015)
    # what of the clearance and of the ship stands in this seabed
    fill(only(bot), only(np.clip(g, bot, top)), 'blocker', .60 * b, .002)
    fill(only(keel), only(np.maximum(g, keel)), 'blocker', .88, .002)
    w.path(row(g), 5, 'gold_ink', lift=.0022)
    dash = lambda z, y0, y1, px_, col, a: [w.segs(at(y, z)[None], at(min(y + .55, y1), z)[None], px_, col, a, lift=.003) for y in np.arange(y0, y1, 1.)]
    dash(bot, -B2 - 2.5, B2 + 2.5, 3, 'ink', b)
    def arrow(y, z0, z1, col, a):
        """A dimension line with its two heads."""
        r = 1 / px
        w.segs(at(y, z0)[None], at(y, z1)[None], 3, col, a, lift=.004)
        for z_, s_ in ((z0, 1), (z1, -1)):
            q = [at(y, z_), at(y - 7 * r, z_ + s_ * 15 * r), at(y + 7 * r, z_ + s_ * 15 * r)]
            w.quads(np.array([[q[0], q[1], q[2], q[2]]]), col, a, lift=.004)
    a = ease(t, T['draught'], T['draught'] + .6)
    arrow(-B2 - 1.8, top, lvl, 'ink', a)
    w.segs(at(-B2, top)[None], at(-B2 - 2.6, top)[None], 3, 'ink', a, lift=.003)
    w.label('Draught', at(-B2 - 1.8, lvl - DRAUGHT * .6), 'name', a, dx=82)
    a = ease(t, T['tide'], T['tide'] + .6) * (1 - ease(t, T['push'], T['push'] + .8))
    dash(0., -40, 40, 3, 'ink', a)
    arrow(-B2 - 8, 0., lvl, 'ink', a)
    w.label('Tide', at(-B2 - 8, lvl / 2), 'name', a, dx=60)
    w.label('Chart datum', at(-B2 - 14, 0), 'name', a, dy=30)
    w.label('Water level', at(-B2 - 14, lvl), 'name', a, dy=-28)
    arrow(B2 + 1.6, bot, top, 'ink', b)
    w.segs(at(B2, top)[None], at(B2 + 2.4, top)[None], 3, 'ink', b, lift=.003)
    w.label('Required clearance', at(B2 + 2.2, (bot + top) / 2), 'name', b, dx=-150)
    for a, name, style in ((e1 * (1 - e2), 'Seabed by the chart', 'pill blocker'), (e2 * (1 - e3), 'Seabed by flat triangles', 'pill blocker'), (e3, 'Seabed rebuilt by Leadline', 'pill open')):
        w.label(name, at(0, bot - 3.4), style, a)


LS = np.array([SL[np.hypot(*(LK - q).T).argmin()] for q in TR])
along = lambda m_: float(np.interp((m_ + UTC) * 60, _t, LS))       # metres of the way at a minute of the day


def symbol(p, hd, col='ink', a=1.):
    """Own ship as the chart shows it: her outline to scale."""
    r = np.radians(hd)
    fx, fy = np.array([np.sin(r), np.cos(r)]), np.array([np.cos(r), -np.sin(r)])
    L, b = LEN / 2, BEAM / 2
    o = np.array([[-L, -b], [L * .72, -b], [L, 0], [L * .72, b], [-L, b], [-L, -b]])
    q = w.pos(np.c_[p + o[:, :1] * fx + o[:, 1:] * fy, np.zeros(6)], 1e-4)
    w.quads(np.array([[q[0], q[1], q[3], q[4]], [q[1], q[2], q[2], q[3]]]), 'bar', a, lift=.011)
    w.path(q, 5, col, a, lift=.012)


def scene_tide(t):
    """One day over the bend: the same rebuilt bed, the water of the hour."""
    c = rot(np.array([2290., 5330.]) - MID, ANG)
    flat(over(c[0] + 90, c[1], 640), 999)
    m_ = clock(t)
    need = DRAUGHT + J['margin_m'] - tide(m_ + UTC)
    bed.set(open=need)
    _iso.pop('now', None)
    s = wd.slice_level(V, NEARF, zr, -need)
    s = s[w.wet(s.mean(1))]
    q = w.pos(np.concatenate([s, np.full(s.shape[:2] + (1,), -need)], -1), 1e-4)
    w.segs(q[:, 0], q[:, 1], 4.5, 'open', 1., .0045)
    route(1e-4, 1.)
    chart_over(1e-4, gold=2.4)
    p, hd = place(along(m_))
    symbol(p, hd)
    w.labels = [l for l in w.labels if np.hypot(*(np.array(l[1:3]) - w.project(w.pos(np.r_[p, 0], 1e-4))[0])) > 110]


NEARF = F[np.hypot(*(V[F][..., :2].mean(1) - [2290., 5330.]).T) < 1500] if SC == 'tide' else None


SCENES = dict(tide=(scene_tide, 28.), ukcA=(lambda t: scene_ukc(t, 0), 26.), ukcB=(lambda t: scene_ukc(t, 1), 26.), open=(scene_open, 26.1), hand=(scene_hand, 14.2), ship=(scene_ship, 36.), duoA=(lambda t: scene_duo(t, 0), 16.), duoB=(lambda t: scene_duo(t, 1), 16.),
              **{f'four{k}': (lambda t, k=k: scene_four(t, k), 7.) for k in range(4)})
frame, END = SCENES[SC]
if SC not in RELIEF:
    w.plain()
bed.height(zr, 1. if SC in RELIEF else 1e-4)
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
