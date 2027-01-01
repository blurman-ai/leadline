"""When the way is open: the tide at which the bed joins berth and sea for this ship, and the hours of the day above it (#259).

tide_window.py: run in the work directory of the film; reads src/, writes src/cooperport_window.json (minutes of the local day).
The lane is one beam wide. One tide level for the whole river. Needs numpy and shapely.
"""
import csv
import json
import os
import struct

import numpy as np
import shapely

FT, UTC = .3048, 240
src = open(os.path.dirname(os.path.abspath(__file__)) + '/world.py').read()       # world.py itself needs Blender
i = src.index('def load_glb')
ns = dict(np=np, json=json, struct=struct)
exec(src[i:src.index('\ndef ', i + 5)], ns)
J = json.load(open('src/cooperport.go.json'))
NEED, BEAM = J['ship']['draught_m'] + J['margin_m'], J['ship']['beam_m']
tr = np.array([[float(r['x']), float(r['y'])] for r in csv.DictReader(open('src/ais/cooperport_tracks.csv')) if r['track_id'] == 'C0001'])
line = shapely.LineString(tr)
corridor = line.buffer(900).bounds
ENDS = line.interpolate(230), shapely.Point(tr[-1])
TIDE = [(int(p['t'][11:13]) * 60 + int(p['t'][14:]) - UTC, float(p['v'])) for p in json.load(open('src/cooperport_tide.json'))['predictions']]


def load(f):
    V, F, _ = ns['load_glb'](f)
    q, (x0, y0, x1, y1) = V[F], corridor
    q = q[(q[..., 0].max(1) > x0) & (q[..., 0].min(1) < x1) & (q[..., 1].max(1) > y0) & (q[..., 1].min(1) < y1)]
    return q, -q[..., 2]


def deeper(q, z, need):
    """The part of every triangle that is at least this deep."""
    k = z >= need
    n = k.sum(1)
    out = [shapely.polygons(q[n == 3][..., :2])]
    for m in (1, 2):
        s = n == m
        Q, Z, K = q[s], z[s], k[s]
        i = (K if m == 1 else ~K).argmax(1)
        r = np.arange(len(Q))
        a, b, c = Q[r, i], Q[r, (i + 1) % 3], Q[r, (i + 2) % 3]
        za, zb, zc = Z[r, i], Z[r, (i + 1) % 3], Z[r, (i + 2) % 3]
        u = a + (b - a) * ((need - za) / (zb - za))[:, None]
        v = a + (c - a) * ((need - za) / (zc - za))[:, None]
        out.append(shapely.polygons(np.stack([a, u, v] if m == 1 else [u, b, c, v], 1)[..., :2]))
    return shapely.union_all(np.concatenate(out), grid_size=.001).buffer(.05)


def joined(g):
    e = [p for p in shapely.get_parts(g.buffer(-BEAM / 2)) if p.area > 0]
    s = [min(range(len(e)), key=lambda k: e[k].distance(p)) for p in ENDS]
    return s[0] == s[1] and max(e[s[0]].distance(p) for p in ENDS) < 60


q, z = load('src/cooperport.surface.glb')
lo, hi = -1.5, 4.
while hi - lo > .01:
    m = (lo + hi) / 2
    lo, hi = (lo, m) if joined(deeper(q, z, NEED - m)) else (m, hi)
spans, on = [], None
for m, v in TIDE:
    if v >= hi and on is None:
        on = m
    if v < hi and on is not None:
        spans.append((on, m))
        on = None
if on is not None:
    spans.append((on, TIDE[-1][0]))
json.dump(dict(level_m=round(hi, 3), rebuilt=spans), open('src/cooperport_window.json', 'w'))
print(f'tide needed {hi:.2f} m = {hi / FT:.2f} ft; minutes of the local day', spans)
