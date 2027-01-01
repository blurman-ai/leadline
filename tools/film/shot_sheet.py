"""The sheet between four charted depths: flat triangles fold, the elastic sheet bends. Heights from elastic_export (sheet.npz).

blender -b -P shot_sheet.py -- OUTDIR first last step | OUTDIR at 1.5 6
"""
import os
import sys

sys.path += [os.path.dirname(os.path.abspath(__file__))]
import numpy as np

import world as wd
from world import FT, ease

A = sys.argv[sys.argv.index('--') + 1:]
out = A[0]
os.makedirs(out, exist_ok=True)
D = np.load('in/sheet.npz')
FIX = D['fix']
_i = np.round(D['P'] * 120 / 1000).astype(int)
_o = np.lexsort((_i[:, 0], _i[:, 1]))
P, BEND = D['P'][_o], D['b'][_o]
n_ = np.arange(121 * 121).reshape(121, 121)
q_ = [v.ravel() for v in (n_[:-1, :-1], n_[:-1, 1:], n_[1:, 1:], n_[1:, :-1])]
F = np.concatenate([np.stack([q_[0], q_[1], q_[3]], 1), np.stack([q_[1], q_[2], q_[3]], 1)])      # cell sides along the fold
FLAT = 8 + 32 * np.abs(P.sum(1) / 1000 - 1)        # two plane triangles through 40, 8, 40, 8 m, joined at the 8 m corners
w = wd.World((500, 500), sea=7., sun=(-60, 46), haze=(50, 60), samples=int(os.environ.get('SPP', 24)))
bed = wd.Bed(w, np.c_[P, -FLAT], F, deep=44)
T = dict(flat=1.6, fold=4.2, bend=6.2, done=9.2, end=13.)
SQ = np.array([[0, 0], [1000, 0], [1000, 1000], [0, 1000], [0, 0]], float)


def along(z, q):
    """Height of the sheet on a line of the square, from its nearest vertices."""
    i = ((q[:, None] - P[None]) ** 2).sum(-1).argmin(1)
    return z[i]


def frame(t):
    w.look(500, 500, -22, 2.95, 62 + 50 * t / T['end'], 36, lens=50)
    k = ease(t, T['bend'], T['done'])
    z = -(FLAT + k * (BEND - FLAT))
    bed.height(z + 1e-9 * t)
    on = ease(t, T['flat'], T['flat'] + 1.4)
    bed.o.hide_render = on <= 0
    if on < 1:
        bed.cut(np.array([-60 + 1120 * on, 0.]), np.array([1., 0.]))
    else:
        bed.cut()
    w.clip = (np.array([-60 + 1120 * on, 0.]), np.array([-1., 0.])) if on < 1 else None
    if on > 0:
        bed.isobaths([l * FT for l in range(30, 131, 10)], 3., 'iso', .95)
    w.clip = None
    # the water the depths are counted from
    c = w.pos(np.c_[SQ, np.zeros(5)])
    w.path(c, 2.5, 'water', 1.)
    for x, y, d in FIX:
        a, b = w.pos([x, y, 0]), w.pos([x, y, -d])
        u = np.linspace(0, 1, 24)[:, None]
        s = a + u * (b - a)
        w.segs(s[:-1:2], s[1::2], 2.5, 'gold_ink', .8)
        w.dots(b[None], 11, 'gold', rim='gold_ink', lift=.02)
        w.label(f'{d / FT:.0f} ft', b, 'callout', 1., dx=-46, dy=44)
    f = ease(t, T['fold'] - 1., T['fold'] - .2) * (1 - ease(t, T['bend'], T['bend'] + 1.2))
    if f > 0:
        # the fold runs between two of the four depths: the diagonal where the flat sheet has its crease
        q = np.linspace(0, 1, 60)[:, None]
        da = [np.array([[0, 0], [1000, 1000]], float), np.array([[1000, 0], [0, 1000]], float)]
        mid = -along(FLAT, np.array([[500., 500.]]))[0]
        for (a, b), (i, j) in zip(da, ((0, 2), (1, 3))):
            if abs(mid + (FIX[i, 2] + FIX[j, 2]) / 2) < 1:
                l = a + q * (b - a)
                w.path(w.pos(np.c_[l, -(FIX[i, 2] + q[:, 0] * (FIX[j, 2] - FIX[i, 2]))]), 6, 'naive', f, lift=.008)
                w.label('A fold nobody measured', w.pos([500, 500, mid]), 'naive', f, dy=-50)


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
