"""#238 gate render: chart isobaths and soundings with the product channel axes (<out>.iso.channels).

usage: plot_channel_axes.py <chart> <channels> <out.png> [--window x0 x1 y0 y1] [--title T]
Supported axis runs are drawn as thick lines (with their width as a translucent band), other
sections thin and dashed. Isobaths grey, soundings small dots. Plotting only (AGENTS.md).
"""
import argparse
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection


def read_chart(path):
    toks = []
    for line in open(path):
        if not line.startswith('#'):
            toks.extend(line.split())
    sx = sy = 1.0; ox = oy = 0.0; segs = []; snd = []; i = 0

    def isnum(t):
        try:
            float(t); return True
        except ValueError:
            return False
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
                segs.append(((ox + ax / sx, oy + ay / sy), (ox + bx / sx, oy + by / sy)))
        elif kw == 'SOUNDING':
            n = int(toks[i]); i += 1
            for _ in range(n):
                snd.append((ox + int(toks[i]) / sx, oy + int(toks[i + 1]) / sy)); i += 3
        else:
            break
    return segs, snd


def read_axes(path):
    axes = []; cur = None
    for line in open(path):
        if line.startswith('#'):
            continue
        if line.startswith('AXIS'):
            cur = []; axes.append(cur); continue
        x, y, w, st = line.split()
        cur.append((float(x), float(y), float(w), int(st)))
    return axes


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart'); ap.add_argument('channels'); ap.add_argument('out')
    ap.add_argument('--window', nargs=4, type=float); ap.add_argument('--title', default='')
    a = ap.parse_args()
    segs, snd = read_chart(a.chart)
    axes = read_axes(a.channels)
    fig, ax = plt.subplots(figsize=(10, 10), dpi=150)
    ax.add_collection(LineCollection(segs, colors='0.6', linewidths=0.4))
    if snd:
        ax.scatter([p[0] for p in snd], [p[1] for p in snd], s=1.5, c='0.3', lw=0)
    sup_lines, sup_w, other = [], [], []
    for axis in axes:
        for p, q in zip(axis[:-1], axis[1:]):
            seg = ((p[0], p[1]), (q[0], q[1]))
            if p[3] == 0 and q[3] == 0:
                sup_lines.append(seg); sup_w.append(0.5 * (p[2] + q[2]))
            else:
                other.append(seg)
    ax.add_collection(LineCollection(other, colors='tab:orange', linewidths=0.6, linestyles='dashed'))
    ax.add_collection(LineCollection(sup_lines, colors='tab:blue', linewidths=1.6))
    if a.window:
        x0, x1, y0, y1 = a.window
        ax.set_xlim(x0, x1); ax.set_ylim(y0, y1)
        lw_per_m = fig.dpi * 10 * 0.8 / max(x1 - x0, 1.0) * 72 / fig.dpi
        ax.add_collection(LineCollection(sup_lines, colors='tab:blue', alpha=0.18,
                                         linewidths=[w * lw_per_m for w in sup_w]))
    else:
        ax.autoscale()
    ax.set_aspect('equal')
    n_sup = sum(1 for axis in axes if any(s[3] == 0 for s in axis))
    ax.set_title(f'{a.title}  channel axes: {len(axes)} ({n_sup} with supported runs); '
                 'blue = supported (sounding / isobath bracket), orange dashed = weak/absent/insufficient',
                 fontsize=8)
    ax.set_xlabel('x, m'); ax.set_ylabel('y, m')
    fig.tight_layout(); fig.savefig(a.out); print('wrote', a.out)


if __name__ == '__main__':
    main()
