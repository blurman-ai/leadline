#!/usr/bin/env python3
"""Zone B section s40 (hidden 100 m rung of GR4APP12): depth profiles of several variants on one plot, with the
full-chart P1 surface as the local reference. Plotting and table only.
Usage: sections_plot.py OUT.png [*]LABEL=FILE.tsv ...   (a label starting with * is drawn as the reference)
The files are --holdout-section / --section outputs (columns s, wx, wy, z, c0_ins, c0_z, ...). `s` is measured
from the start of the extended line, as in the 2026-12-12 study: the charted 50 m contour sits near s = 300
and the charted 100 m contour near s = 520."""
import csv, sys
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

S_OFFSET = 0.0  # the bench measures s from the start of the extended line, as the 2026-12-12 study did
PROBES = (400, 500, 600, 700)


def load(path):
    rows = list(csv.DictReader(open(path), delimiter='\t'))
    return [(float(r['s']) + S_OFFSET, float(r['z'])) for r in rows]


def crossing(profile, level=100.0):
    out = []
    for (s0, z0), (s1, z1) in zip(profile, profile[1:]):
        if (z0 - level) * (z1 - level) < 0:
            out.append(s0 + (level - z0) / (z1 - z0) * (s1 - s0))
    return out


def at(profile, s):
    return min(profile, key=lambda p: abs(p[0] - s))[1]


def main():
    out, args = sys.argv[1], sys.argv[2:]
    series = [(label, load(path)) for label, path in (a.split('=', 1) for a in args)]
    reference = next((item for item in series if item[0].startswith('*')), None)
    print('%-34s %s  %s' % ('surface', '  '.join('z(%d)' % p for p in PROBES), '100 m crossing at s'))
    if reference:
        p = reference[1]
        print('%-34s %s  %s' % (reference[0][1:], '  '.join('%6.1f' % at(p, s) for s in PROBES), ', '.join('%.0f' % c for c in crossing(p)) or 'none'))
    for label, p in series:
        if (label, p) == reference:
            continue
        print('%-34s %s  %s' % (label, '  '.join('%6.1f' % at(p, s) for s in PROBES), ', '.join('%.0f' % c for c in crossing(p)) or 'none'))
    fig, ax = plt.subplots(figsize=(12, 6))
    if reference:
        ax.plot([s for s, _ in reference[1]], [z for _, z in reference[1]], color='black', linewidth=2.2, label=reference[0][1:])
    for label, p in series:
        if (label, p) == reference:
            continue
        ax.plot([s for s, _ in p], [z for _, z in p], linewidth=1.4, label=label)
    ax.axhline(100.0, color='grey', linestyle='--', linewidth=0.8)
    ax.axhline(50.0, color='grey', linestyle='--', linewidth=0.8)
    ax.set_xlabel('s along the extended s40 line (m)')
    ax.set_ylabel('depth (m)')
    ax.set_title('GR4APP12 zone B, hidden 100 m rung: reconstructed profiles')
    ax.grid(alpha=0.3)
    ax.legend(fontsize=8)
    fig.tight_layout()
    fig.savefig(out, dpi=110)
    print('wrote', out)


main()
