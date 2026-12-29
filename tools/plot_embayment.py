"""#119 gate render: chart hard lines/isobaths with water-compartment geometry candidates.

usage: plot_embayment.py <chart> <compartments.txt> <out.png> [--window x0 x1 y0 y1]
                         [--max N] [--min-confidence C] [--title T]
                         [--only bays|corridors|reaches]
Coastline/walls black, isobaths grey, bays blue, contour corridors green, reaches between two shores
orange with one bank red and the other blue. Weak compartments are grey with a dashed closure.
Mouth/open closures magenta; base points red, head points cyan. Islands and attached land are cut out of the
fill, outlined and hatched; yellow is the water of a junction (J); piers and other hard lines inside are thick purple. Every nested level adds one
layer of fill, so nested compartments look darker. Plotting only (AGENTS.md).
"""
import argparse
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.patches import PathPatch
from matplotlib.path import Path as MplPath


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
        elif kw in ('DEPARE', 'DRGARE'):
            i += 3 + 4 * int(toks[i + 2])
        elif kw == 'GEOREF':
            while i < len(toks) and isnum(toks[i]):
                i += 1
        else:
            raise SystemExit(f'{path}: unknown chart section {kw!r}; refusing to plot a partial chart')
    return (sx, sy, ox, oy), contours, walls, land, snd


def read_comps(path, meta):
    sx, sy, ox, oy = meta
    comps = {}; cur = None; junctions = {}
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
                   'closures': [], 'base': [], 'head': [], 'banks': [], 'holes': [], 'barriers': [],
                   'weak': len(t) > 13 and t[13] == '0'}
            comps[cur['id']] = cur
        elif t[0] == 'RINGPT' and cur is not None:
            cur['ring'].append(xy(int(t[2]), int(t[3])))
        elif t[0] == 'BANK' and cur is not None:
            cur['banks'].append((int(t[2]), int(t[3])))
        elif t[0] == 'HOLE' and cur is not None:
            cur['holes'].append([])
        elif t[0] == 'HOLEPT' and cur is not None:
            cur['holes'][-1].append(xy(int(t[2]), int(t[3])))
        elif t[0] == 'BARRIER' and cur is not None:
            cur['barriers'].append([])
        elif t[0] == 'BARRIERPT' and cur is not None:
            cur['barriers'][-1].append(xy(int(t[2]), int(t[3])))
        elif t[0] == 'CLOSURE' and cur is not None:
            cur['closures'].append((xy(int(t[3]), int(t[4])), xy(int(t[5]), int(t[6]))))
        elif t[0] == 'JUNCTION':
            junctions[int(t[1])] = []
        elif t[0] == 'JUNCTIONPT':
            junctions[int(t[1])].append(xy(int(t[2]), int(t[3])))
        elif t[0] == 'POINT' and cur is not None:
            target = cur['head'] if int(t[2]) == 2 else cur['base']
            target.append(xy(int(t[6]), int(t[7])))
    return list(comps.values()), junctions


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart'); ap.add_argument('compartments'); ap.add_argument('out')
    ap.add_argument('--window', nargs=4, type=float)
    ap.add_argument('--max', type=int, default=0)
    ap.add_argument('--min-confidence', type=float, default=0.0)
    ap.add_argument('--title', default='')
    ap.add_argument('--only', choices=['bays', 'corridors', 'reaches'])
    a = ap.parse_args()
    meta, contours, walls, land, snd = read_chart(a.chart)
    comps, junctions = read_comps(a.compartments, meta)
    comps = [c for c in comps if c['conf'] >= a.min_confidence]
    if a.only:
        comps = [c for c in comps if c['mech'] == ['bays', 'corridors', 'reaches'].index(a.only)]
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
    strong_closures = []
    weak_closures = []
    for c in comps:
        reach = c['mech'] == 2
        color = 'tab:orange' if reach else {0: 'tab:blue', 1: 'tab:green'}.get(c['kind'], 'tab:purple')
        color = '0.55' if c['weak'] else color
        verts = []
        codes = []
        for ring in [c['ring']] + c['holes']:
            verts += ring + ring[:1]
            codes += [MplPath.MOVETO] + [MplPath.LINETO] * (len(ring) - 1) + [MplPath.CLOSEPOLY]
        ax.add_patch(PathPatch(MplPath(verts, codes), facecolor=color, edgecolor='none', alpha=0.25))
        for ring in c['holes']:
            ax.add_patch(PathPatch(MplPath(ring + ring[:1]), facecolor='none', edgecolor='saddlebrown', lw=0.6,
                                   hatch='////', zorder=3))
        for line in c['barriers']:
            ax.plot(*zip(*line), color='purple', lw=1.8, zorder=4)
        (weak_closures if c['weak'] else strong_closures).extend(c['closures'])
        if reach and not c['weak']:
            for (first, last), bank in zip(c['banks'], ['red', 'blue']):
                ax.plot(*zip(*c['ring'][first:last + 1]), color=bank, lw=0.9)
        elif not c['weak']:
            ax.plot([p[0] for p in c['base']], [p[1] for p in c['base']], 'o', color='red', ms=1.8, lw=0)
        ax.plot([p[0] for p in c['head']], [p[1] for p in c['head']], 'o', color='cyan', ms=2.2, mec='black',
                mew=0.3, lw=0)
        x = sum(p[0] for p in c['ring']) / len(c['ring'])
        y = sum(p[1] for p in c['ring']) / len(c['ring'])
        ax.text(x, y, str(c['id']), fontsize=4, color='black' if reach else color, ha='center', va='center')
    for number, ring in junctions.items():
        if ring and a.only in (None, 'reaches'):
            ax.add_patch(PathPatch(MplPath(ring + ring[:1]), facecolor='gold', edgecolor='none', alpha=0.6))
            ax.text(sum(p[0] for p in ring) / len(ring), sum(p[1] for p in ring) / len(ring), f'J{number}',
                    fontsize=4, ha='center', va='center')
    ax.add_collection(LineCollection(strong_closures, colors='magenta', linewidths=0.9))
    ax.add_collection(LineCollection(weak_closures, colors='0.45', linewidths=0.6, linestyles='dashed'))
    if a.window:
        x0, x1, y0, y1 = a.window
        ax.set_xlim(x0, x1); ax.set_ylim(y0, y1)
    else:
        ax.autoscale()
    ax.set_aspect('equal')
    ax.set_title(f"{a.title}  {len(comps)} compartments, {sum(c['weak'] for c in comps)} weak (grey, dashed); "
                 'blue bay, green isobath corridor, orange reach with red/blue banks, magenta closures, yellow junctions, brown hatched land inside, purple barriers', fontsize=6)
    ax.set_xlabel('x, m'); ax.set_ylabel('y, m')
    fig.tight_layout(); fig.savefig(a.out); print('wrote', a.out)


if __name__ == '__main__':
    main()
