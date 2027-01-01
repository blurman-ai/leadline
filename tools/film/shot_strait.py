"""One wide depth area closes a strait: US4AK5RJ, Favorite Channel, Alaska. Flat chart, the red opens from the deep axis.

blender -b -P shot_strait.py -- OUTDIR first last step | OUTDIR at 1.5 6
"""
import csv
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
BOX = (0, 24000, 8300, 33300)
inb = lambda p: (p[:, 0] > BOX[0]) & (p[:, 0] < BOX[1]) & (p[:, 1] > BOX[2]) & (p[:, 1] < BOX[3])
cache = 'strait_tin.npz'
if os.path.exists(cache):
    d = np.load(cache)
    V, F = d['V'], d['F']
else:
    V, F, _ = wd.load_glb('in/v317/favorite.surface.glb')
    F = F[inb(V[F].mean(1))]
    u, F = np.unique(F, return_inverse=True)
    V, F = V[u], F.reshape(-1, 3)
    np.savez(cache, V=V, F=F)
S, C = chart('in/v317/favorite.chart')
S, C = S[inb(S)], C[inb(C) & (C[:, 4] > .1)]
SHORE = np.load('strait_map_coast.npy')
R = [r for r in csv.DictReader(open('in/v317/ais/favorite_tracks.csv')) if r['track_id'] == 'F0040']      # a cruise ship, 2019-07-18
TR = np.array([[float(r['x']), float(r['y'])] for r in R])
TR = TR[inb(TR)]
w = wd.World((11300, 21500), sea=1., samples=int(os.environ.get('SPP', 8)))
w.sky.default_value = wd.lin(wd.WORLD['land']) + (1,)
w.plain()
w.dry_from('strait_map_dry.npy', BOX)
bed = wd.Bed(w, V, F, deep=200, tex=os.path.abspath('strait_map.png'), tex_box=BOX)
bed.height(V[:, 2], 1e-4)
bed.haze(900, 1000)
LEV = [300, 240, 180, 120, 60, 30]
ISO = {}
for l in LEV:
    s = wd.slice_level(V, F, V[:, 2], -l * FT)
    ISO[l] = s[w.wet(s.mean(1))]
o = [int(np.argmin(np.hypot(*(S[:, :2] - [11000, 23000]).T)))]
RANK = np.zeros(len(S))
RANK[o[0]] = 1e9
dd = np.hypot(*(S[:, :2] - S[o[0], :2]).T)
for _ in range(len(S) - 1):
    i = int(dd.argmax())
    if dd[i] <= 0:
        break
    RANK[i] = dd[i]
    dd = np.minimum(dd, np.hypot(*(S[:, :2] - S[i, :2]).T))
flatp = lambda s: w.pos(np.concatenate([s, np.zeros(s.shape[:-1] + (1,))], -1), 1e-4)
T = dict(open=4.2, done=8.2, end=12.5)


def frame(t):
    k = .405 * 1080 / 968
    cam = track([(0, (11300, 21700, 0, 11.6 / k, 245, 89.99)), (T['end'], (11300, 21900, 0, 10.2 / k, 245, 89.99))], t)
    a = np.radians(245)
    sh = 56 / 1080 * cam[3] * .405 * 1000
    w.look(cam[0] + np.sin(a) * sh, cam[1] + np.cos(a) * sh, *cam[2:], lens=50)
    g = ease(t, T['open'], T['done'])
    lv = np.exp(np.log(420) + g * (np.log(30) - np.log(420)))
    bed.set(map=1, lit=0, open=999 if g <= 0 else lv * FT)
    for l in LEV:
        s = flatp(ISO[l])
        a_ = ease(np.log(l) - np.log(lv), -.05, .12) if g > 0 else 0
        if l == 30:
            a_ = ease(t, T['done'] - .3, T['done'] + .4)
        w.segs(s[:, 0], s[:, 1], 3.6 if l == 30 else 1.6, 'open' if l == 30 else 'contour', (1 if l == 30 else .6) * a_)
    g = flatp(C[:, :4].reshape(-1, 2, 2))
    w.segs(g[:, 0], g[:, 1], 2., 'gold')
    g = flatp(SHORE)
    w.segs(g[:, 0], g[:, 1], 1.8, 'coast', .9)
    p = flatp(TR)
    w.path(p, 9, 'bar', lift=.005)
    w.path(p, 4, 'ink', lift=.006)
    P = flatp(S[:, :2])
    xy, z = w.project(P)
    k = ease(RANK * w.f / 26000, 47, 48)
    for i in np.flatnonzero((k > .02) & (xy[:, 0] > -20) & (xy[:, 0] < wd.W + 20) & (xy[:, 1] > 60) & (xy[:, 1] < wd.H + 20)):
        w.dots(P[i:i + 1], 3.4, 'gold', k[i], rim='gold_ink', rim_px=1.8)
        w.label(f'{S[i, 2] / FT:.0f}', P[i], 'depth', k[i], dy=-17)
    a = ease(t, .6, 1.) * (1 - ease(t, T['open'] - .3, T['open'] + .2))
    w.label('Closed', flatp(np.array([9780., 25615.])), 'pill blocker', a, dy=-90)
    w.label('Open', flatp(np.array([9780., 25615.])), 'pill open', ease(t, T['done'] + .2, T['done'] + .7), dy=-90)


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
