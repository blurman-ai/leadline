#!/usr/bin/env python3
"""#237 plot: candidate axes coloured by status/source over z_p1, soundings, source isobaths, control outline."""
import json, sys, os
from pathlib import Path
import matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
import numpy as np
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent
sys.path.insert(0, str(ROOT / 'S236')); sys.path.insert(0, str(HERE))
import axis_score as AS, src_evidence as SE
TUNE = ROOT / 'F20' / 'F18' / 'rA'
COL = {'supported/sounding': '#ff6f00', 'supported/bracket': '#d500f9', 'supported/bridged': '#00b0ff',
       'weak': '#ffd600', 'unconstrained': '#212121', 'absent': '#e53935', 'insufficient': '#9e9e9e'}


def lab(e):
    s = e['status']
    if s == 'supported': return 'supported/' + e.get('source', 'sounding')
    if s == 'weak': return 'weak'
    if s == 'insufficient' and e.get('margin_m') is not None: return 'unconstrained'
    return s


def main(cand, key, out, bbox=None, tag=''):
    g = json.load(open(TUNE / 'tune/manifest.json'))['charts'][key]
    P = AS.load_classifier(cand)
    feat, scene, res, errs, warns, dt = AS.run_chart(P, str(TUNE / g['chart']), str(TUNE / g['tsv']), dict(dx=g['dx'], x0=g['x0'], y0=g['y0'], name=key))
    z = feat['z_p1']; ny, nx = z.shape; dx, x0, y0 = g['dx'], g['x0'], g['y0']
    tu = np.zeros((ny, nx), bool)
    for f in g['features']:
        if f['label'] == 'tune': tu |= np.load(os.path.join(TUNE, g['truth_dir'], f['mask'])).astype(bool)
    src = SE.load_sources(str(TUNE / g['chart']))
    ext = [x0 - dx / 2, x0 + (nx - .5) * dx, y0 - dx / 2, y0 + (ny - .5) * dx]
    fig, ax = plt.subplots(figsize=(11, 11))
    zz = np.where(np.isfinite(z), z, np.nan)
    im = ax.imshow(zz, origin='lower', extent=ext, cmap='Blues', vmin=np.nanpercentile(zz, 2), vmax=np.nanpercentile(zz, 98))
    plt.colorbar(im, ax=ax, shrink=.6, label='z_p1 depth (m)')
    ax.imshow(np.where(res['cells'], 1.0, np.nan), origin='lower', extent=ext, cmap='autumn', alpha=.25, vmin=0, vmax=1)
    ax.contour(np.arange(nx) * dx + x0, np.arange(ny) * dx + y0, tu.astype(float), levels=[.5], colors='lime', linewidths=1.2)
    segs = np.stack([src['A'], src['B']], 1)
    ax.add_collection(LineCollection(segs, colors='#546e7a', linewidths=.5))
    s = src['snd']; ax.scatter(s[:, 0], s[:, 1], s=3, c='k', zorder=5)
    for ai, a in enumerate(res['axes']):
        p = np.asarray(a['points']); ev = a['evidence']
        for k in range(len(p) - 1):
            l = lab(ev[k]); ax.plot(p[k:k + 2, 0], p[k:k + 2, 1], color=COL[l], lw=2.4, zorder=8)
        ax.text(p[len(p) // 2, 0], p[len(p) // 2, 1], str(ai), fontsize=8, zorder=10, color='w', bbox=dict(fc='k', alpha=.6, pad=1))
    for l, c in COL.items(): ax.plot([], [], color=c, lw=3, label=l)
    ax.plot([], [], color='lime', label='tune control (eval only)'); ax.legend(loc='upper right', fontsize=8)
    if bbox: ax.set_xlim(bbox[0], bbox[1]); ax.set_ylim(bbox[2], bbox[3])
    ax.set_title(f'{key} {tag}: {len(res["axes"])} axes, {int(res["cells"].sum())} cells')
    fig.savefig(out, dpi=110, bbox_inches='tight'); print('saved', out)


if __name__ == '__main__':
    bb = [float(v) for v in sys.argv[4].split(',')] if len(sys.argv) > 4 and sys.argv[4] else None
    main(sys.argv[1], sys.argv[2], sys.argv[3], bb, sys.argv[5] if len(sys.argv) > 5 else '')
