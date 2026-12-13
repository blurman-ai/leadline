#!/usr/bin/env python3
"""Q4: join canonical and naive truth-isobath records, split by chart agreement, list the worst agreed points.
Usage: zones_ab.py COARSE.chart CANON.tsv NAIVE.tsv [worstN] [rows.tsv]
dsame = distance from a truth-isobath sample to the coarse chart's contour of the same level (inf when the
coarse chart does not draw that level); dany = to the nearest coarse contour of any level."""
import csv, math, sys
from collections import defaultdict

CAP, CELL = 3000.0, 250.0
coarse, canon, naive = sys.argv[1:4]
worstN = int(sys.argv[4]) if len(sys.argv) > 4 else 15
out = sys.argv[5] if len(sys.argv) > 5 else None

def read_chart(path):
    segs = defaultdict(list)
    it = iter(open(path))
    for line in it:
        t = line.split()
        if not t:
            continue
        if t[0] == 'META':
            v = [float(x) for x in t[1:]]
            sx, sy, ox, oy = (v[0], v[1], v[2], v[3]) if len(v) >= 4 else (v[0], v[0], v[1], v[2])
        elif t[0] == 'CONTOUR':
            lvl, n = float(t[1]), int(t[2])
            for _ in range(n):
                a = next(it).split()
                segs[lvl].append(tuple(int(p) / sx + (ox if k % 2 == 0 else oy) for k, p in enumerate(a[:4])))
    return segs

class Index:
    def __init__(self, segs):
        self.g = defaultdict(list)
        for x1, y1, x2, y2 in segs:
            for i in range(int(min(x1, x2) // CELL), int(max(x1, x2) // CELL) + 1):
                for j in range(int(min(y1, y2) // CELL), int(max(y1, y2) // CELL) + 1):
                    self.g[(i, j)].append((x1, y1, x2, y2))
    def dist(self, x, y):
        ci, cj = int(x // CELL), int(y // CELL)
        best = math.inf
        for r in range(0, int(CAP // CELL) + 2):
            if best <= (r - 1) * CELL:
                break
            for i in range(ci - r, ci + r + 1):
                for j in range(cj - r, cj + r + 1):
                    if max(abs(i - ci), abs(j - cj)) != r:
                        continue
                    for x1, y1, x2, y2 in self.g.get((i, j), ()):
                        dx, dy = x2 - x1, y2 - y1
                        L = dx * dx + dy * dy
                        t = 0.0 if L == 0 else max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / L))
                        best = min(best, math.hypot(x - x1 - t * dx, y - y1 - t * dy))
        return min(best, CAP)

def load(path):
    return {int(r['idx']): r for r in csv.DictReader(open(path), delimiter='\t')}

segs = read_chart(coarse)
same = {lv: Index(s) for lv, s in segs.items()}
anyidx = Index([s for lst in segs.values() for s in lst])
C, N = load(canon), load(naive)
rows = []
for i, c in C.items():
    if c['bracketed'] != '1' or i not in N:
        continue
    n = N[i]
    x, y, lv = float(c['wx']), float(c['wy']), float(c['level'])
    rows.append(dict(idx=i, level=lv, x=x, y=y, dsame=same[lv].dist(x, y) if lv in same else math.inf, dany=anyidx.dist(x, y),
                     pc=float(c['pos']), pn=float(n['pos']), zc=float(c['z']), zn=float(n['z']), ec=float(c['err']), en=float(n['err'])))
zones = [('agree<50', lambda r: r['dsame'] < 50), ('dsame50-300', lambda r: 50 <= r['dsame'] < 300), ('dsame>=300', lambda r: r['dsame'] >= 300)]
print('%-13s %6s %9s %9s %9s %9s' % ('zone', 'n', 'canon', 'naive', 'canon<naive', 'naive<canon'))
for name, pred in zones:
    z = [r for r in rows if pred(r)]
    if not z:
        print('%-13s %6d' % (name, 0)); continue
    m = lambda k: sum(r[k] for r in z) / len(z)
    print('%-13s %6d %9.1f %9.1f %9d %9d' % (name, len(z), m('pc'), m('pn'), sum(r['pc'] < r['pn'] - 1 for r in z), sum(r['pn'] < r['pc'] - 1 for r in z)))
ag = [r for r in rows if r['dsame'] < 50]
by = defaultdict(list)
for r in ag:
    by[r['level']].append(r)
print('agree<50 by level: ' + ' | '.join('L%g n=%d canon %.0f naive %.0f' % (lv, len(v), sum(r['pc'] for r in v) / len(v), sum(r['pn'] for r in v) / len(v)) for lv, v in sorted(by.items())))
print('--- worst %d agreed points by (canonical - naive) positional error, m ---' % worstN)
print('%6s %6s %8s %8s %7s %7s %8s %8s %8s %8s' % ('idx', 'level', 'x', 'y', 'dany', 'dsame', 'canon', 'naive', 'zc-L', 'zn-L'))
for r in sorted(ag, key=lambda r: -(r['pc'] - r['pn']))[:worstN]:
    print('%6d %6g %8.0f %8.0f %7.0f %7.1f %8.1f %8.1f %8.2f %8.2f' % (r['idx'], r['level'], r['x'], r['y'], r['dany'], r['dsame'], r['pc'], r['pn'], r['ec'], r['en']))
if out:
    with open(out, 'w') as f:
        w = csv.DictWriter(f, delimiter='\t', fieldnames=list(rows[0].keys()))
        w.writeheader(); w.writerows(rows)
    print('wrote', out, len(rows), 'rows')
