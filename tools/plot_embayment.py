"""#119 gate render: chart hard lines/isobaths with water-compartment geometry candidates.

usage: plot_embayment.py <chart> <compartments.txt> <out.png> [--window x0 x1 y0 y1]
                         [--max N] [--min-confidence C] [--title T]
Coastline/walls black, isobaths grey, embayments blue, contour corridors green, flat pockets purple.
Mouth/open closures magenta; base points red, head points cyan. Plotting only (AGENTS.md).
"""
import argparse
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.patches import Polygon


def isnum(t):
    try:
        float(t); return True
    except ValueError:
        return False


def read_chart(path):
    toks = []
    for line in open(path):
        if not line.startswith('#'):
            toks.extend(line.split())
    sx = sy = 1.0; ox = oy = 0.0
    contours = []; walls = []; land = []; snd = []; i = 0

    def xy(x, y):
        return (ox + x / sx, oy + y / sy)
    while i < len(toks):
        kw = toks[i]; i += 1
        if kw == 'META':
            if i + 3 < len(toks) and all(isnum(toks[i + k]) for k in range(4)):
                sx, sy, ox, oy = (float(toks[i + k]) for k in range(4)); i += 4
            else:
                sx = sy = float(toks[i]); ox, oy = float(toks[i + 1]), float(toks[i + 2]); i += 3
        elif kw == 'CONTOUR':
            n = int(toks[i + 1]); i += 2
            for _ in range(n):
                ax, ay, bx, by = (int(toks[i + k]) for k in range(4)); i += 4
                contours.append((xy(ax, ay), xy(bx, by)))
        elif kw == 'SOUNDING':
            n = int(toks[i]); i += 1
            for _ in range(n):
                snd.append(xy(int(toks[i]), int(toks[i + 1]))); i += 3
        elif kw == 'WALL':
            if isnum(toks[i]):
                n = int(toks[i]); i += 1
            else:
                n = int(toks[i + 2]); i += 3
            pts = []
            for _ in range(n):
                pts.append(xy(int(toks[i]), int(toks[i + 1]))); i += 2
            walls.append(pts)
        elif kw == 'LAND':
            n = int(toks[i]); i += 1
            for _ in range(n):
                ax, ay, bx, by = (int(toks[i + k]) for k in range(4)); i += 4
                land.append((xy(ax, ay), xy(bx, by)))
        elif kw == 'DEPARE':
            i += 3 + 4 * int(toks[i + 2])
        elif kw == 'GEOREF':
            while i < len(toks) and isnum(toks[i]):
                i += 1
        else:
            raise SystemExit(f'{path}: unknown chart section {kw!r}; refusing to plot a partial chart')
    return (sx, sy, ox, oy), contours, walls, land, snd


def read_comps(path, meta):
    sx, sy, ox, oy = meta
    comps = {}; cur = None
    def xy(x, y):
        return (ox + x / sx, oy + y / sy)
    for line in open(path):
        if line.startswith('#'):
            continue
        t = line.split()
        if not t:
            continue
        if t[0] == 'COMPARTMENT':
            cur = {'id': int(t[1]), 'kind': int(t[2]), 'mech': int(t[3]), 'evidence': int(t[4]),
                   'parent': int(t[5]), 'area': float(t[6]), 'conf': float(t[11]), 'ring': [],
                   'closures': [], 'base': [], 'head': []}
            comps[cur['id']] = cur
        elif t[0] == 'RINGPT' and cur is not None:
            cur['ring'].append(xy(int(t[2]), int(t[3])))
        elif t[0] == 'CLOSURE' and cur is not None:
            cur['closures'].append((xy(int(t[3]), int(t[4])), xy(int(t[5]), int(t[6]))))
        elif t[0] == 'POINT' and cur is not None:
            target = cur['head'] if int(t[2]) == 2 else cur['base']
            target.append(xy(int(t[6]), int(t[7])))
    return list(comps.values())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart'); ap.add_argument('compartments'); ap.add_argument('out')
    ap.add_argument('--window', nargs=4, type=float)
    ap.add_argument('--max', type=int, default=0)
    ap.add_argument('--min-confidence', type=float, default=0.0)
    ap.add_argument('--title', default='')
    a = ap.parse_args()
    meta, contours, walls, land, snd = read_chart(a.chart)
    comps = [c for c in read_comps(a.compartments, meta) if c['conf'] >= a.min_confidence]
    if a.max > 0:
        comps = sorted(comps, key=lambda c: c['area'], reverse=True)[:a.max]
    fig, ax = plt.subplots(figsize=(11, 10), dpi=150)
    ax.add_collection(LineCollection(contours, colors='0.72', linewidths=0.35))
    ax.add_collection(LineCollection(land, colors='0.45', linewidths=0.35, alpha=0.5))
    wall_segs = []
    for line in walls:
        wall_segs.extend(list(zip(line[:-1], line[1:])))
    ax.add_collection(LineCollection(wall_segs, colors='black', linewidths=0.7))
    if snd:
        ax.scatter([p[0] for p in snd], [p[1] for p in snd], s=1.0, c='0.35', lw=0)
    colors = {0: 'tab:blue', 1: 'tab:green', 2: 'tab:purple', 3: 'tab:brown'}
    closure_lines = []
    for c in comps:
        color = colors.get(c['kind'], 'tab:red')
        if len(c['ring']) >= 3:
            ax.add_patch(Polygon(c['ring'], closed=True, facecolor=color, edgecolor=color,
                                 alpha=0.16, linewidth=1.0))
        closure_lines.extend(c['closures'])
        for p in c['base']:
            ax.plot(p[0], p[1], 'o', color='red', ms=2.2)
        for p in c['head']:
            ax.plot(p[0], p[1], 'o', color='cyan', ms=2.5, mec='black', mew=0.3)
        if c['ring']:
            x = sum(p[0] for p in c['ring']) / len(c['ring'])
            y = sum(p[1] for p in c['ring']) / len(c['ring'])
            ax.text(x, y, str(c['id']), fontsize=4, color=color, ha='center', va='center')
    ax.add_collection(LineCollection(closure_lines, colors='magenta', linewidths=1.0))
    if a.window:
        x0, x1, y0, y1 = a.window
        ax.set_xlim(x0, x1); ax.set_ylim(y0, y1)
    else:
        ax.autoscale()
    ax.set_aspect('equal')
    ax.set_title(f"{a.title}  compartments={len(comps)} blue bay green corridor purple pocket; "
                 'magenta closures, red base, cyan head', fontsize=8)
    ax.set_xlabel('x, m'); ax.set_ylabel('y, m')
    fig.tight_layout(); fig.savefig(a.out); print('wrote', a.out)


if __name__ == '__main__':
    main()
