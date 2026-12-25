"""#118 gate render: a chart with the lines of <out>.iso.thalwegs. Plotting only (AGENTS.md).

usage: plot_thalwegs.py <chart> <thalwegs> <out.png> [--window x0 x1 y0 y1] [--title T] [--labels]
Channels blue; lines from a head red where only the shape of the water tells them, green where charted depths do;
branches thinner. Coast and quays black, land grey, isobaths blue-grey.
"""
import argparse
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from chartio import parse_chart


def read_lines(path):
    out = []
    for row in open(path):
        if row.startswith('#'):
            continue
        t = row.split()
        if t[0] == 'LINE':
            out.append({'rank': int(t[2]), 'joins': int(t[3]), 'pts': []})
        else:
            out[-1]['pts'].append((float(t[0]), float(t[1]), float(t[2]), int(t[3])))
    return out


def draw(ax, chart, lines, window=None, labels=False):
    sx, sy, ox, oy = chart['scaleX'], chart['scaleY'], chart['ox'], chart['oy']

    def world(x, y):
        return ox + x / sx, oy + y / sy

    def near(p):
        return window is None or (window[0] <= p[0] <= window[1] and window[2] <= p[1] <= window[3])
    levels = sorted({c[0] for c in chart['contours']})
    for level, segs in chart['contours']:
        shade = 0.72 - 0.5 * levels.index(level) / max(1, len(levels))
        ax.add_collection(LineCollection([(world(*s[:2]), world(*s[2:])) for s in segs],
                                         colors=[(shade * 0.8, shade * 0.95, min(1.0, shade + 0.25))], linewidths=0.6))
    for wall in chart['walls']:
        pts = wall if not isinstance(wall, dict) else wall['line']
        ax.add_collection(LineCollection([[world(*p[:2]) for p in pts]], colors='black', linewidths=0.8))
    for land in chart['land']:
        ax.add_collection(LineCollection([(world(*s[:2]), world(*s[2:])) for s in land], colors='0.45', linewidths=0.7))
    snd = [(*world(x, y), z) for x, y, z in chart['soundings']]
    snd = [s for s in snd if near(s)]
    ax.scatter([s[0] for s in snd], [s[1] for s in snd], s=1.5, c='0.35', lw=0)
    if labels:
        for x, y, z in snd:
            ax.text(x, y, f'{z:g}', fontsize=5, color='0.3', clip_on=True)
    colours = {0: '#1259c3', 1: '#0a8f3c', 2: '#d3202a'}
    for rank, width in ((2, 0.9), (1, 1.6), (0, 2.0)):
        for source, colour in colours.items():
            segs = [(l['pts'][i][:2], l['pts'][i + 1][:2]) for l in lines if l['rank'] == rank
                    for i in range(len(l['pts']) - 1) if l['pts'][i][3] == source]
            ax.add_collection(LineCollection(segs, colors=colour, linewidths=width, zorder=5))
    if window:
        ax.set_xlim(window[0], window[1])
        ax.set_ylim(window[2], window[3])
    else:
        ax.autoscale()
    ax.set_aspect('equal')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart')
    ap.add_argument('lines')
    ap.add_argument('out')
    ap.add_argument('--window', nargs=4, type=float)
    ap.add_argument('--title', default='')
    ap.add_argument('--labels', action='store_true')
    a = ap.parse_args()
    lines = read_lines(a.lines)
    fig, ax = plt.subplots(figsize=(11, 11), dpi=140)
    draw(ax, parse_chart(a.chart), lines, a.window, a.labels)
    n = [sum(1 for l in lines if l['rank'] == r) for r in range(3)]
    ax.set_title(f'{a.title}  channels {n[0]} (blue), main lines {n[1]}, branches {n[2]}; red: shape only, green: '
                 'charted depths', fontsize=8)
    fig.tight_layout()
    fig.savefig(a.out)


if __name__ == '__main__':
    main()
