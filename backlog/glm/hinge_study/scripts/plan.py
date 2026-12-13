"""Plan view of a coarse/truth chart pair in the coarse frame (plotting only).
Usage: plan.py COARSE TRUTH x0 x1 y0 y1 OUT.png [--rec RECORDS.tsv] [--levels 30,50,100,200]"""
import csv, sys
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

def georef(path):
    line = open(path).readline()
    f = line.split()
    g = {k.rstrip('='): float(v) for k, v in zip(f[4::2], f[5::2])} if False else {}
    for tok in line.split():
        if '=' in tok:
            k, v = tok.split('=')
            g[k] = float(v)
    return g

def read(path):
    sx = sy = 1.0; ox = oy = 0.0; cur = None; lvl = None
    out = {'contour': [], 'wall': [], 'snd': [], 'land': []}
    for line in open(path):
        t = line.split()
        if not t: continue
        k = t[0]
        if k == 'META':
            v = [float(x) for x in t[1:]]
            sx, sy, ox, oy = (v[0], v[1], v[2], v[3]) if len(v) >= 4 else (v[0], v[0], v[1], v[2])
            continue
        if k == 'CONTOUR': cur = 'contour'; lvl = float(t[1]); continue
        if k in ('WALL', 'LAND', 'SOUNDING', 'DEPARE'): cur = {'WALL': 'wall', 'LAND': 'land', 'SOUNDING': 'snd'}.get(k); continue
        if k.startswith('#'): continue
        if cur == 'contour':
            out['contour'].append((lvl, int(t[0]) / sx + ox, int(t[1]) / sy + oy, int(t[2]) / sx + ox, int(t[3]) / sy + oy))
        elif cur == 'wall':
            out['wall'].append([(int(t[i]) / sx + ox, int(t[i + 1]) / sy + oy) for i in range(0, len(t) - 1, 2)])
        elif cur == 'land':
            out['land'].append((int(t[0]) / sx + ox, int(t[1]) / sy + oy))
        elif cur == 'snd':
            out['snd'].append((int(t[0]) / sx + ox, int(t[1]) / sy + oy, float(t[2])))
    return out, g if False else None

coarse, truth = sys.argv[1], sys.argv[2]
x0, x1, y0, y1 = map(float, sys.argv[3:7]); out = sys.argv[7]
rec = sys.argv[sys.argv.index('--rec') + 1] if '--rec' in sys.argv else None
iso = sys.argv[sys.argv.index('--iso') + 1] if '--iso' in sys.argv else None
gc, gt = georef(coarse), georef(truth)
tox = lambda x: x * (gc['mx'] / gt['mx']) + (gt['lon0'] - gc['lon0']) * 1e-7 * gc['mx']
toy = lambda y: y * (gt['my'] / gt['my']) + (gt['lat0'] - gc['lat0']) * 1e-7 * gc['my']
C, _ = read(coarse); T, _ = read(truth)
inw = lambda x, y: x0 <= x <= x1 and y0 <= y <= y1
cmap = plt.get_cmap('viridis')
levels = sorted(set(c[0] for c in C['contour']))
col = {lv: cmap(i / max(1, len(levels) - 1)) for i, lv in enumerate(levels)}
tcol = {lv: c for lv, c in zip(sorted(set(c[0] for c in T['contour'])), ['tab:blue', 'tab:green', 'red', 'tab:purple', 'tab:orange', 'tab:brown', 'tab:pink', 'tab:gray', 'tab:olive', 'tab:cyan'])}
fig, ax = plt.subplots(figsize=(13, 13 * (y1 - y0) / (x1 - x0)))
for lv, a, b, c, d in C['contour']:
    if inw(a, b) or inw(c, d):
        ax.plot([a, c], [b, d], color=col[lv], lw=1.3, zorder=2)
for pts in C['wall']:
    pts = [p for p in pts if inw(*p)]
    if pts: ax.plot([p[0] for p in pts], [p[1] for p in pts], 'k.', ms=3)
if C['land']:
    lp = [p for p in C['land'] if inw(*p)]
    if lp: ax.plot([p[0] for p in lp], [p[1] for p in lp], 's', color='0.55', ms=3)
for lv, a, b, c, d in T['contour']:
    if lv in tcol and (inw(tox(a), toy(b)) or inw(tox(c), toy(d))):
        ax.plot([tox(a), tox(c)], [toy(b), toy(d)], color=tcol[lv], lw=1.9, ls=(0, (5, 3)), zorder=6)
for x, y, z in C['snd']:
    if inw(x, y): ax.text(x, y, '%g' % z, fontsize=9, color='darkred', weight='bold', zorder=7)
if rec:
    allrows = list(csv.DictReader(open(rec), delimiter='\t'))
    r0 = [r for r in allrows if r['dir'] == '0' and inw(float(r['x']), float(r['y']))]
    ax.scatter([float(r['x']) for r in r0], [float(r['y']) for r in r0], marker='+', c='black', s=16, linewidths=0.7, zorder=5)
    rows = [r for r in allrows if r['dir'] == '1' and inw(float(r['x']), float(r['y']))]
    xs = [float(r['x']) for r in rows]; ys = [float(r['y']) for r in rows]; dv = [float(r['dev']) for r in rows]
    sc = ax.scatter(xs, ys, c=dv, cmap='coolwarm', vmin=-150, vmax=150, s=16, edgecolors='none', zorder=4)
    plt.colorbar(sc, ax=ax, fraction=0.03, label='hidden-rung sample -> nearest reconstructed 100 m point (m, + = deeper)')
if iso:
    z = [r for r in csv.DictReader(open(iso), delimiter='\t') if r['bracketed'] if False] if False else None
if iso:
    zr = [r for r in csv.DictReader(open(iso), delimiter='\t') if inw(float(r['x']), float(r['y'])) and r['dsame'] != 'inf']
    sc = ax.scatter([float(r['x']) for r in zr], [float(r['y']) for r in zr], c=[float(r['pc']) - float(r['pn']) for r in zr],
                    cmap='coolwarm', vmin=-400, vmax=400, s=22, edgecolors='none', zorder=4)
    plt.colorbar(sc, ax=ax, fraction=0.03, label='truth-isobath sample: canonical pos - naive pos (m, + = canonical worse)')
    r0 = [r for r in csv.DictReader(open(iso), delimiter='\t') if inw(float(r['x']), float(r['y'])) and r['dsame'] == 'inf']
    ax.scatter([float(r['x']) for r in r0], [float(r['y']) for r in r0], marker='.', c='orange', s=6, zorder=3, label='truth-isobath samples on levels the coarse chart does not draw')
ax.add_patch(plt.Rectangle((35000, 41000), 1000, 1000, fill=False, ec='magenta', lw=1.5))
ax.set_xlim(x0, x1); ax.set_ylim(y0, y1); ax.set_aspect('equal'); ax.grid(True, alpha=0.3)
ax.set_title('%s  [%s]' % (out.split('/')[-1], (rec or iso or 'no records').split('/')[-1]), fontsize=10)
ax.set_xlabel('x, m (coarse frame)'); ax.set_ylabel('y, m (coarse frame)')
ax.legend(handles=[plt.Line2D([], [], color=col[lv], lw=1.3, label='coarse %g m' % lv) for lv in levels] +
                  [plt.Line2D([], [], color=tcol[lv], lw=1.9, ls='--', label='TRUTH %g m' % lv) for lv in tcol] +
                  [plt.Line2D([], [], color='black', marker='+', ls='', label='reconstructed 100 m isobath'), plt.Line2D([], [], color='magenta', label='zone B window')],
          fontsize=8, loc='upper left')
plt.tight_layout(); plt.savefig(out, dpi=110)
print('wrote', out, '| coarse contour segs in window:', sum(1 for c in C['contour'] if inw(c[1], c[2]) or inw(c[3], c[4])))
