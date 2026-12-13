#!/usr/bin/env python3
"""Plan view of a truth-isobath site with the variants' own isobaths (bench --iso-lines).
Usage: isoplan.py COARSE TRUTH X0 X1 Y0 Y1 ZONES.tsv CANON_LINES.tsv NAIVE_LINES.tsv OUT.png [LEVELS e.g. 5.4]"""
import csv, sys
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
sys.path.insert(0, 'diag/q1')
coarse, truth = sys.argv[1:3]
x0, x1, y0, y1 = map(float, sys.argv[3:7])
zones, cl, nl, out = sys.argv[7:11]
want = [float(v) for v in sys.argv[11].split(',')] if len(sys.argv) > 11 else [5.4]
inw = lambda x, y: x0 <= x <= x1 and y0 <= y <= y1
def georef(path):
    g = {}
    for tok in open(path).readline().split():
        if '=' in tok:
            k, v = tok.split('='); g[k] = float(v)
    return g
def read(path):
    sx = sy = 1.0; ox = oy = 0.0; cur = None; lvl = None; o = {'contour': [], 'wall': [], 'snd': []}
    for line in open(path):
        t = line.split()
        if not t: continue
        k = t[0]
        if k == 'META':
            v = [float(x) for x in t[1:]]
            sx, sy, ox, oy = (v[0], v[1], v[2], v[3]) if len(v) >= 4 else (v[0], v[0], v[1], v[2]); continue
        if k == 'CONTOUR': cur = 'contour'; lvl = float(t[1]); continue
        if k == 'WALL': cur = 'wall'; continue
        if k in ('LAND', 'DEPARE', 'SOUNDING'): cur = 'snd' if k == 'SOUNDING' else None; continue
        if k.startswith('#'): continue
        if cur == 'contour':
            o['contour'].append((lvl, int(t[0]) / sx + ox, int(t[1]) / sy + oy, int(t[2]) / sx + ox, int(t[3]) / sy + oy))
        elif cur == 'wall':
            o['wall'] += [(int(t[i]) / sx + ox, int(t[i + 1]) / sy + oy) for i in range(0, len(t) - 1, 2)]
        elif cur == 'snd':
            o['snd'].append((int(t[0]) / sx + ox, int(t[1]) / sy + oy, float(t[2])))
    return o
gc, gt = georef(coarse), georef(truth)
mp = lambda x, y: (x * gc['mx'] / gt['mx'] + (gt['lon0'] - gc['lon0']) * 1e-7 * gc['mx'], y + (gt['lat0'] - gc['lat0']) * 1e-7 * gc['my'])
C, T = read(coarse), read(truth)
fig, ax = plt.subplots(figsize=(14, 14 * (y1 - y0) / (x1 - x0)))
cmap = plt.get_cmap('viridis')
levels = sorted(set(c[0] for c in C['contour'] if c[0] > 0))
col = {lv: cmap(0.25 + 0.7 * i / max(1, len(levels) - 1)) for i, lv in enumerate(levels)}
tlevels = sorted(set(c[0] for c in T['contour'] if c[0] > 0))
tcol = {lv: c for lv, c in zip(tlevels, ['tab:green', 'tab:orange', 'tab:pink', 'tab:brown', 'tab:olive', 'tab:cyan'])}
for lv, a, b, c, d in T['contour']:
    if lv in tcol and (inw(*mp(a, b)) or inw(*mp(c, d))):
        ax.plot(*zip(mp(a, b), mp(c, d)), color=tcol[lv], lw=1.5, ls=(0, (4, 3)), zorder=3)
for lv, a, b, c, d in C['contour']:
    if lv > 0 and (inw(a, b) or inw(c, d)):
        ax.plot([a, c], [b, d], color=col[lv], lw=1.4, zorder=2)
if C['wall']:
    wp = [p for p in C['wall'] if inw(*p)]
    if wp: ax.plot([p[0] for p in wp], [p[1] for p in wp], 's', color='0.45', ms=2.5)
for x, y, z in C['snd']:
    if inw(x, y): ax.text(x, y, '%g' % z, fontsize=8, color='darkred', weight='bold', zorder=7)
def lines(path):
    by = {}
    for r in csv.DictReader(open(path), delimiter='\t'):
        lv = round(float(r['level']), 2)
        if lv in [round(w, 2) for w in want]:
            by.setdefault(lv, []).append((float(r['x1']), float(r['y1']), float(r['x2']), float(r['y2'])))
    return by
for lv, segs in lines(nl).items():
    for a, b, c, d in segs:
        if inw(a, b) or inw(c, d): ax.plot([a, c], [b, d], color='black', lw=1.1, zorder=4)
for lv, segs in lines(cl).items():
    for a, b, c, d in segs:
        if inw(a, b) or inw(c, d): ax.plot([a, c], [b, d], color='tab:blue', lw=1.0, zorder=5)
for r in csv.DictReader(open(zones), delimiter='\t'):
    if inw(float(r['x']), float(r['y'])) and r['dsame'] != 'inf':
        ax.plot(float(r['x']), float(r['y']), 'o', ms=3.2, mfc=plt.cm.coolwarm(min(1, max(0, 0.5 + (float(r['pc']) - float(r['pn'])) / 800))), mec='none', zorder=6)
ax.set_xlim(x0, x1); ax.set_ylim(y0, y1); ax.set_aspect('equal'); ax.grid(True, alpha=0.3)
ax.set_xlabel('x, m (coarse frame)'); ax.set_ylabel('y, m (coarse frame)')
ax.legend(handles=[plt.Line2D([], [], color=col[lv], lw=1.4, label='coarse %g m' % lv) for lv in levels] +
                  [plt.Line2D([], [], color=tcol[lv], lw=1.5, ls='--', label='TRUTH %g m' % lv) for lv in tlevels] +
                  [plt.Line2D([], [], color='tab:blue', lw=1.0, label='canonical isobath L+eps'), plt.Line2D([], [], color='black', lw=1.1, label='naive isobath L+eps'),
                   plt.Line2D([], [], color='red', marker='o', ls='', mfc='red', label='truth sample: red = canonical worse (pos), blue = better')],
          fontsize=8, loc='upper left')
ax.set_title('%s  levels %s' % (out.split('/')[-1], want), fontsize=10)
plt.tight_layout(); plt.savefig(out, dpi=120)
print('wrote', out)
