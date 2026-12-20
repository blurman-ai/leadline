#!/usr/bin/env python3
"""Open data-gap check: candidate cells lying on NaN z_p1 cells in every scene of a controls dir.
Usage: python3 nan_check.py --classifier axis_prototype.py --controls limit_controls2"""
import argparse, json, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; sys.path.insert(0, str(HERE)); import axis_eval as AS
ap = argparse.ArgumentParser(); ap.add_argument('--classifier', default='axis_prototype.py'); ap.add_argument('--controls', default='limit_controls2'); a = ap.parse_args()
P = AS.load_classifier(a.classifier); d = HERE / a.controls
for name, g in json.load(open(d / 'manifest.json'))['scenes'].items():
    f, s, r, e, w, t = AS.run_chart(P, str(d / g['chart']), str(d / g['tsv']), dict(dx=g['dx'], x0=g['x0'], y0=g['y0'], name=name))
    m = ~np.isfinite(f['z_p1'])
    if m.any():
        print(f'{name}: cells on NaN {int((r["cells"] & m).sum())} of NaN cells {int(m.sum())}')
