#!/usr/bin/env python3
"""Vertical section along a bench --section line: canonical and naive z(s), chart contours and soundings on the line.
Usage: section_plot.py COARSE TRUTH X1 Y1 X2 Y2 CANON.tsv NAIVE.tsv OUT.png [zmin zmax]"""
import csv, math, sys
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

coarse, truth = sys.argv[1:3]
x1, y1, x2, y2 = map(float, sys.argv[3:7])
canon, naive, out = sys.argv[7:10]
zlim = (float(sys.argv[10]), float(sys.argv[11])) if len(sys.argv) > 11 else None

def georef(path):
    g = {}
    for tok in open(path).readline().split():
        if '=' in tok:
            k, v = tok.split('='); g[k] = float(v)
    return g

def read(path):
    sx = sy = 1.0; ox = oy = 0.0; cur = None; lvl = None; o = {'contour': [], 'snd': []}
    for line in open(path):
        t = line.split()
        if not t: continue
        k = t[0]
        if k == 'META':
            v = [float(x) for x in t[1:]]
            sx, sy, ox, oy = (v[0], v[1], v[2], v[3]) if len(v) >= 4 else (v[0], v[0], v[1], v[2])
            continue
        if k == 'CONTOUR': cur = 'contour'; lvl = float(t[1]); continue
        if k in ('WALL', 'LAND', 'DEPARE', 'SOUNDING'): cur = 'snd' if k == 'SOUNDING' else None; continue
        if k.startswith('#'): continue
        if cur == 'contour':
            o['contour'].append((lvl, int(t[0]) / sx + ox, int(t[1]) / sy + oy, int(t[2]) / sx + ox, int(t[3]) / sy + oy))
        elif cur == 'snd':
            o['snd'].append((int(t[0]) / sx + ox, int(t[1]) / sy + oy, float(t[2])))
    return o

def seg_hits(ax, ay, bx, by, P, Q):
    """(t, u) where the chart segment (ax,ay)-(bx,by) meets the section P-Q, t along the section, u along the segment."""
    rx, ry = Q[0] - P[0], Q[1] - P[1]
    sx, sy = bx - ax, by - ay
    den = rx * sy - ry * sx
    if abs(den) < 1e-12:
        return None
    t = ((ax - P[0]) * sy - (ay - P[1]) * sx) / den
    u = ((ax - P[0]) * ry - (ay - P[1]) * rx) / den
    return (t, u) if 0 <= t <= 1 and 0 <= u <= 1 else None

def crossing_s(path, P, Q, mapper=None):
    o = read(path); hits = []
    for lv, ax, ay, bx, by in o['contour']:
        if mapper: ax, ay, bx, by = mapper(ax, ay) + mapper(bx, by)
        h = seg_hits(ax, ay, bx, by, P, Q)
        if h: hits.append((h[0] * L, lv))
    return sorted(hits), o

P, Q = (x1, y1), (x2, y2)
L = math.hypot(Q[0] - P[0], Q[1] - P[1])
gc, gt = georef(coarse), georef(truth)
mp = lambda x, y: (x * gc['mx'] / gt['mx'] + (gt['lon0'] - gc['lon0']) * 1e-7 * gc['mx'], y * gc['my'] / gt['my'] + (gt['lat0'] - gc['lat0']) * 1e-7 * gc['my'])
chits, C = crossing_s(coarse, P, Q)
thits, T = crossing_s(truth, P, Q, mp)
def along(x, y): return ((x - P[0]) * (Q[0] - P[0]) + (y - P[1]) * (Q[1] - P[1])) / L
def offset(x, y): return abs((x - P[0]) * (Q[1] - P[1]) - (y - P[1]) * (Q[0] - P[0])) / L
def load(path):
    return [{k: float(v) for k, v in r.items()} for r in csv.DictReader(open(path), delimiter='\t')]
cs, ns = load(canon), load(naive)
fig, ax = plt.subplots(figsize=(15, 6.5))
ax.plot([r['s'] for r in ns], [r['z'] for r in ns], color='0.45', lw=2.2, label='naive (P1)')
ax.plot([r['s'] for r in cs], [r['z'] for r in cs], color='tab:blue', lw=1.6, label='canonical')
cmap = plt.get_cmap('tab10')
for i, (s, lv) in enumerate(chits):
    ax.axvline(s, color='tab:blue', lw=0.8, alpha=0.6); ax.text(s, 0.02, 'coarse %g' % lv, rotation=90, fontsize=7, color='tab:blue', transform=ax.get_xaxis_transform())
for s, lv in thits:
    ax.axvline(s, color='red', lw=1.0, ls='--', alpha=0.8); ax.text(s, 0.02, 'TRUTH %g' % lv, rotation=90, fontsize=7, color='red', transform=ax.get_xaxis_transform())
for x, y, z in C['snd']:
    if offset(x, y) <= 60: ax.plot(along(x, y), z, 'v', color='darkred', ms=7); ax.text(along(x, y), z + 0.05, '%g' % z, color='darkred', fontsize=8)
for x, y, z in T['snd']:
    tx, ty = mp(x, y)
    if offset(tx, ty) <= 60: ax.plot(along(tx, ty), z, '^', color='red', ms=7); ax.text(along(tx, ty), z + 0.05, 'truth %g' % z, color='red', fontsize=8)
ax.set_xlabel('s along the section, m (0 = (%.0f, %.0f), end = (%.0f, %.0f))' % (x1, y1, x2, y2)); ax.set_ylabel('depth, m (down = deeper)')
if zlim: ax.set_ylim(*zlim)
ax.grid(True, alpha=0.3); ax.legend(loc='upper left'); ax.set_title(out.split('/')[-1], fontsize=10)
plt.tight_layout(); plt.savefig(out, dpi=110)
print('wrote', out, '| coarse crossings:', [(round(s), lv) for s, lv in chits], '| truth crossings:', [(round(s), lv) for s, lv in thits])
