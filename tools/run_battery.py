#!/usr/bin/env python3
"""Independent battery over real charts: classifier predictions tested by
orchestrator-written morphology checks (flank / closure) on a detrended surface.

The classifier module (offline prototype or the tool under test) is loaded from
--classifier; it must expose `SCENES`, `classify(feat, key)` and
`dist_to_segments(segs, ny, nx, dx)`. It is not part of the product build.

Usage:
  python3 tools/run_battery.py --classifier <prototype.py> [--tsv-dir DIR]
  python3 tools/run_battery.py --classifier <prototype.py> --jobs reserve
"""
import argparse
import os
import sys

import numpy as np

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
from chartio import parse_chart
from verify_morph import BATTERY_VERSION, morph_report

JOBS = [
    ('balad', 'US5BALAD.chart', 'balad.tsv'),
    ('jp54nc8j', 'JP54NC8J.chart', 'jp54nc8j.tsv'),
    ('gr5qqk08', 'GR5QQK08.chart', 'gr5qqk08.tsv'),
    ('au5has01', 'AU5HAS01.chart', 'au5has01.tsv'),
    ('gr5v6k02', 'GR5V6K02.chart', 'gr5v6k02.tsv'),
    ('jp54nc8h', 'JP54NC8H.chart', 'jp54nc8h.tsv'),
    ('no5e1209', 'NO5E1209.chart', 'no5e1209.tsv'),
]

RESERVE_JOBS = [
    ('au5hin01', 'AU5HIN01.chart', 'au5hin01.tsv'),
    ('jp34nc8g', 'JP34NC8G.chart', 'jp34nc8g.tsv'),
    ('no5d1311', 'NO5D1311.chart', 'no5d1311.tsv'),
]


def load_classifier(path):
    import importlib.util
    spec = importlib.util.spec_from_file_location('classifier_under_test', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def classify_one(P, chart_path, tsv):
    cols = open(tsv).readline().strip().split('\t')
    arr = np.loadtxt(tsv, skiprows=1, delimiter='\t')
    ii = {k: cols.index(k) for k in ('i', 'j', 'x', 'y')}
    nx = int(arr[:, ii['i']].max()) + 1
    ny = int(arr[:, ii['j']].max()) + 1
    row0 = arr[arr[:, ii['j']] == 0]
    xs = np.sort(row0[:, ii['x']])
    dxs = np.diff(np.unique(xs))
    dx = float(np.median(dxs[dxs > 0]))
    c = parse_chart(chart_path)
    feat = {k: arr[:, i].reshape(ny, nx) for i, k in enumerate(cols)}
    z = feat['z_p1']
    valid = ~np.isnan(z)
    feat['z_p1'] = z
    for f in ('skel_chart_dist', 'd_wall'):
        if f in feat:
            feat[f] = np.nan_to_num(feat[f], nan=1e9)
    segs = []
    for pts in c['walls']:
        m = [(p[0] / c['scaleX'], p[1] / c['scaleY']) for p in pts]
        for a, b in zip(m, m[1:]):
            segs.append((a[0], a[1], b[0], b[1]))
    x0 = float(arr[:, ii['x']].min())
    y0 = float(arr[:, ii['y']].min())
    P.SCENES['_tmp'] = dict(ny=ny, nx=nx, dx=dx, x0=x0, y0=y0,
                            chart=chart_path, mem=None)
    if segs:
        feat['d_wall'] = P.dist_to_segments(segs, ny, nx, dx, x0, y0)
    else:
        feat['d_wall'] = np.full((ny, nx), 1e9)
    out = P.classify(feat, '_tmp')
    for k in out:
        out[k] = out[k] & valid
    pred = np.stack([out['channel'], out['pit'], out['bank']])
    zv = np.where(valid, feat['z_p1'], np.nan)
    return zv, pred, dx


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--classifier', default=os.path.join(
        ROOT, 'tmp', 'landform-experiment', 'F17', 'rA14', 'prototype.py'))
    ap.add_argument('--charts', default=os.path.join(ROOT, 'data', 'enc', 'crossband'))
    ap.add_argument('--tsv-dir')
    ap.add_argument('--jobs', choices=('dev', 'reserve', 'all'), default='dev')
    args = ap.parse_args()
    if args.tsv_dir is None:
        subdir = 'real_reserve' if args.jobs == 'reserve' else 'real'
        args.tsv_dir = os.path.join(ROOT, 'tmp', 'landform-experiment', 'heldout', subdir)
    jobs = {'dev': JOBS, 'reserve': RESERVE_JOBS, 'all': JOBS + RESERVE_JOBS}[args.jobs]
    if not os.path.exists(args.classifier):
        sys.exit(f'classifier not found: {args.classifier}')
    P = load_classifier(args.classifier)
    print(f'battery version {BATTERY_VERSION}; jobs {args.jobs}; classifier {args.classifier}')
    for name, chart, tsv in jobs:
        try:
            zv, pred, dx = classify_one(P, os.path.join(args.charts, chart),
                                        os.path.join(args.tsv_dir, tsv))
            print(morph_report(zv, pred, dx, name))
        except Exception as e:
            print(f'== {name}\n  ERROR {type(e).__name__}: {e}')
        print()


if __name__ == '__main__':
    main()
