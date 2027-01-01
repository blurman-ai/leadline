"""The charted depth areas of a place as a plain S-52 picture, laid over the 3D world of world.py.

flat_map.py CHART OUT.png x0 x1 y0 y1 PX [need_m x y ...]: areas at the given points that start shallower than need_m are red.
"""
import sys

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.collections import LineCollection
from matplotlib.patches import PathPatch
from matplotlib.path import Path as MplPath

from prof import chart
from style import FT, WORLD


def rings(segs):
    key = lambda p: (round(p[0], 2), round(p[1], 2))
    adj = {}
    for a, b in segs:
        a, b = key(a), key(b)
        if a != b:
            adj.setdefault(a, []).append(b)
            adj.setdefault(b, []).append(a)
    seen, out = set(), []
    for st in adj:
        if st in seen:
            continue
        r = [st]
        seen.add(st)
        while True:
            nx = [p for p in adj[r[-1]] if p not in seen]
            if not nx:
                break
            r.append(nx[0])
            seen.add(nx[0])
        if len(r) > 2:
            out.append(np.array(r))
    area = lambda r: abs(np.dot(r[:, 0], np.roll(r[:, 1], -1)) - np.dot(r[:, 1], np.roll(r[:, 0], -1))) / 2
    return sorted(out, key=area, reverse=True)


def areas(path):
    L = open(path).read().splitlines()
    sx, sy = map(float, L[1].split()[1:3])
    raw, g = [], None
    for l in L[2:]:
        if l and l[0].isalpha():
            c = l.split()
            g = [] if c[0] in ('DEPARE', 'DRGARE') else None
            if g is not None:
                raw.append((float(c[1]), g))
        elif g is not None:
            v = [float(a) for a in l.split()]
            g.append(((v[0] / sx, v[1] / sy), (v[2] / sx, v[3] / sy)))
    return [(d, r) for d, s in raw if (r := rings(s))]


def patch(rs, **k):
    v, c = [], []
    for r in rs:
        v.append(np.vstack([r, r[:1]]))
        q = np.full(len(r) + 1, MplPath.LINETO, np.uint8)
        q[0], q[-1] = MplPath.MOVETO, MplPath.CLOSEPOLY
        c.append(q)
    return PathPatch(MplPath(np.vstack(v), np.concatenate(c)), **k)


def tone(d):
    return WORLD['intertidal' if d < 0 else 'depvs' if d / FT < 11.5 else 'depms' if d / FT < 24.5 else 'depdw']


if __name__ == '__main__':
    src, out = sys.argv[1:3]
    x0, x1, y0, y1, px = map(float, sys.argv[3:8])
    need = float(sys.argv[8]) if len(sys.argv) > 8 else 0
    at = np.array(sys.argv[9:], float).reshape(-1, 2)
    A = areas(src)
    red = set()
    for p in at:
        hit = [(np.ptp(r[0][:, 0]) * np.ptp(r[0][:, 1]), i) for i, (d, r) in enumerate(A) if 0 <= d < need and MplPath(r[0]).contains_point(p)]
        if hit:
            red.add(min(hit)[1])
    fig = plt.figure(figsize=(px / 100, px / 100 * (y1 - y0) / (x1 - x0)), dpi=100, facecolor=WORLD['land'])
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(x0, x1), ax.set_ylim(y0, y1), ax.axis('off')
    for i, (d, r) in enumerate(A):
        ax.add_patch(patch(r, facecolor=WORLD['blocker'] if i in red else tone(d), edgecolor='none', zorder=3 if i in red else 1 + max(d, 0) / 100))
    fig.savefig(out, facecolor=WORLD['land'])
    one = {}     # the shore: sides that only one depth area has
    for d, r in A:
        for q in r:
            for a, b in zip(q, np.roll(q, -1, 0)):
                k = tuple(sorted((tuple(np.round(a, 1)), tuple(np.round(b, 1)))))
                one[k] = one.get(k, 0) + 1
    np.save(out[:-4] + '_coast.npy', np.array([k for k, n in one.items() if n == 1]))
    from PIL import Image
    im = np.array(Image.open(out).convert('RGB')).astype(int)
    dry = np.zeros(im.shape[:2], bool)
    for k in ('land', 'intertidal'):
        dry |= np.abs(im - [int(WORLD[k][i:i + 2], 16) for i in (1, 3, 5)]).sum(-1) < 24
    Image.fromarray(im.astype(np.uint8)).save(out)
    Image.fromarray((dry * 255).astype(np.uint8)).save(out[:-4] + '_dry.png')
    if red:
        hit = np.abs(im - [int(WORLD['blocker'][i:i + 2], 16) for i in (1, 3, 5)]).sum(-1) < 120
        Image.fromarray((hit * 255).astype(np.uint8)).save(out[:-4] + '_red.png')
    from scipy.ndimage import distance_transform_edt
    dry = dry[::-1][::2, ::2]
    np.save(out[:-4] + '_dry.npy', dry)
    np.save(out[:-4] + '_inland.npy', (distance_transform_edt(dry) * (x1 - x0) / dry.shape[1]).astype('f4'))  # metres from the charted shore
    print(out, len(A), 'areas', sorted({round(d, 1) for d, _ in A}), 'red', len(red))
