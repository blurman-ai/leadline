#!/usr/bin/env python3
"""#237 constructed limit controls through the real chart pipeline (grid_to_chart -> regions_bench).

Truth comes from the analytic grid; the chart carries only sampled soundings and contours.
Scenes (written before the candidate is run on them):
  flat_pit_dx10      closed flat-bottom elliptic pit rx 800 / ry 250 m (critic #236)   no channel
  pit_chain_dx10     four round pits, diameter 240 m, spacing 300 m (critic #236)      no channel
  wall_gap_dx10      two dry strips (-3 m) 250 m apart; soundings/contours inside the
                     corridor removed, open water 4 m beyond one end (RU5NTL01 axis-1
                     analogue: a TIN trough with no observation inside)                no channel
  shallow_real_dx10  80 m wide channel, bed 2.0 m, in a 0.4 m flat, soundings sampled
                     along it (RU5NTL01 axis-9 analogue)                               channel
  nan_strip_dx10     straight 160 m channel; z_p1 set NaN in a 60 m strip across it
                     after the TSV is built (critic #236)                              channel
"""
import json, math, subprocess, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent
sys.path.insert(0, str(ROOT / 'S236'))
import make_axis_controls as M

OUT = HERE / 'limit_controls'


def write_grid(path, z, dx):
    ny, nx = z.shape
    with open(path, 'w') as f:
        f.write(f'{nx} {ny} 0.0 0.0 {dx} {dx}\n')
        for j in range(ny):
            f.write(' '.join(f'{z[j, i]:.4f}' for i in range(nx)) + '\n')


def edit_chart_remove(src, dst, box, snd_only_pred=None):
    """Drop soundings and contour segments with any endpoint inside box (world x0,x1,y0,y1)."""
    c = M.parse_chart(str(src))
    sx, sy, ox, oy = c['scaleX'], c['scaleY'], c['ox'], c['oy']
    inb = lambda gx, gy: box[0] <= ox + gx / sx <= box[1] and box[2] <= oy + gy / sy <= box[3]
    lines = ['# leadline sparse chart v1 (depth/isobath sanitized: META/CONTOUR/SOUNDING only)',
             'META %r %r %r %r' % (float(sx), float(sy), float(ox), float(oy))]
    for level, segs in c['contours']:
        keep = [s for s in segs if not (inb(s[0], s[1]) or inb(s[2], s[3]))]
        if keep:
            lines.append('CONTOUR %r %d' % (float(level), len(keep)))
            lines += ['%d %d %d %d' % s for s in keep]
    snd = [s for s in c['soundings'] if not inb(s[0], s[1])]
    if snd_only_pred is not None:
        snd = [s for s in snd if not snd_only_pred(ox + s[0] / sx, oy + s[1] / sy)]
    lines.append('SOUNDING %d' % len(snd)); lines += ['%d %d %r' % (gx, gy, float(d)) for gx, gy, d in snd]
    Path(dst).write_text('\n'.join(lines) + '\n')


def build(name, kind, z, dx, truth, levels, axes=(), remove_box=None, nan_box=None, quay_walls=None, snd_step=5, snd_drop=None, nan_pred=None):
    ny, nx = z.shape
    np.save(OUT / f'{name}_truth_mask.npy', truth)
    g = OUT / f'{name}.grid'; raw = OUT / f'.{name}_raw.chart'; ch = OUT / f'{name}.chart'; tsv = OUT / f'{name}.tsv'
    write_grid(g, z, dx)
    subprocess.run([str(M.G2C), str(g), str(raw), '--levels', ','.join(f'{v:g}' for v in levels),
                    '--scale', '100', '--sounding-step', str(snd_step)], check=True, capture_output=True)
    if remove_box or snd_drop:
        edit_chart_remove(raw, ch, remove_box or (1e18, -1e18, 1e18, -1e18), snd_drop)
    else:
        M.sanitize_chart(raw, ch)
    tin_chart = ch
    if quay_walls:
        # TIN/TSV built from the chart WITH quay walls (as the tune TSVs were built from full charts);
        # the classifier only sees the sanitized chart without them.
        c = M.parse_chart(str(ch)); sx, sy, ox, oy = c['scaleX'], c['scaleY'], c['ox'], c['oy']
        tin_chart = OUT / f'.{name}_walls.chart'
        txt = open(ch).read()
        for pts, dry in quay_walls:
            txt += 'WALL QUAY %r %d\n' % (float(dry), len(pts))
            txt += ''.join('%d %d\n' % (round((x - ox) * sx), round((y - oy) * sy)) for x, y in pts)
        tin_chart.write_text(txt)
    raw.unlink(); g.unlink()
    subprocess.run([str(M.RB), '--chart', str(tin_chart), '--out', str(tsv), '--nx', str(nx), '--ny', str(ny),
                    '--x0', '0', '--y0', '0', '--dx', str(dx), '--dy', str(dx)], check=True, capture_output=True)
    if quay_walls:
        tin_chart.unlink()
    if nan_box or nan_pred:
        lines = open(tsv).read().splitlines(); cols = lines[0].split('\t')
        ix, iy, iz = cols.index('x'), cols.index('y'), cols.index('z_p1'); out = [lines[0]]
        for ln in lines[1:]:
            v = ln.split('\t')
            x, y = float(v[ix]), float(v[iy])
            if (nan_pred(x, y) if nan_pred else (nan_box[0] <= x <= nan_box[1] and nan_box[2] <= y <= nan_box[3])):
                v[iz] = 'nan'
            out.append('\t'.join(v))
        open(tsv, 'w').write('\n'.join(out) + '\n')
    return dict(name=name, kind=kind, nx=nx, ny=ny, dx=dx, x0=0.0, y0=0.0, chart=f'{name}.chart', tsv=f'{name}.tsv',
                truth_mask=f'{name}_truth_mask.npy', axes=list(axes), nan_box=nan_box, remove_box=remove_box)


def main():
    OUT.mkdir(exist_ok=True)
    man = {'scenes': {}}
    dx = 10.0; nx, ny = 181, 141
    X, Y = np.meshgrid(np.arange(nx) * dx, np.arange(ny) * dx)
    none = np.zeros((ny, nx), bool)
    # 1 flat pit
    ell = ((X - 900) / 800.0) ** 2 + ((Y - 700) / 250.0) ** 2
    z = np.where(ell < 1, 16.0, 8.0)
    man['scenes']['flat_pit_dx10'] = build('flat_pit_dx10', 'basin', z, dx, none, [9, 11, 13, 15])
    # 2 pit chain
    z = np.full((ny, nx), 8.0)
    for k in range(4):
        r = np.hypot(X - (450 + 300 * k), Y - 700)
        z = np.maximum(z, 8.0 + 8.0 * np.clip(1 - r / 120.0, 0, 1) ** 0.5)
    man['scenes']['pit_chain_dx10'] = build('pit_chain_dx10', 'basin', z, dx, none, [9, 11, 13, 15])
    # 3 wall gap: dry strips at |y-700| in [125,175], x in [300,1500]; interior 1.0 m (unknown to chart)
    z = np.full((ny, nx), 4.0)
    d = np.abs(Y - 700)
    corr = (X >= 300) & (X <= 1500)
    z = np.where(corr & (d >= 125) & (d <= 175), -3.0, z)
    z = np.where(corr & (d < 125), 1.0, z)
    z = np.where((X > 1500) | (X < 300), 4.0, z)
    man['scenes']['wall_gap_dx10'] = build('wall_gap_dx10', 'basin', z, dx, none, [0, 2, 3],
                                           remove_box=(320, 1480, 700 - 120, 700 + 120))
    # 3b wall gap with ENC-style quay walls (dry height 3 m) and no observation between them
    z = np.full((ny, nx), 4.0)
    walls = [([(x, 700 + sgn * 150) for x in np.arange(300, 1501, 50)], 3.0) for sgn in (-1, 1)]
    man['scenes']['quay_gap_dx10'] = build('quay_gap_dx10', 'basin', z, dx, none, [2, 3],
                                           remove_box=(280, 1520, 700 - 170, 700 + 170), quay_walls=walls)
    # 4 shallow real channel: bed 2.0 m, 80 m wide (40 m flat bed + 20 m sides), in 0.4 m flat
    pts = M.straight_axis(900.0, 700.0, 1500.0, 15.0)
    dd = M.seg_dist(X, Y, pts)
    z = 0.4 + 1.6 * np.clip((40.0 - dd) / 20.0, 0, 1)
    truth = dd <= 40.0
    man['scenes']['shallow_real_dx10'] = build('shallow_real_dx10', 'channel', z, dx, truth, [1, 1.5],
                                               axes=[{'points_xy': pts.tolist(), 'width_m': 80.0}])
    # 5 nan strip across a 160 m channel
    pts = M.straight_axis(900.0, 700.0, 1450.0, 0.0)
    zz, _, _ = M.build_grid(nx, ny, dx, [{'points': pts, 'width_m': 160.0, 'half_bed': 70.0, 'relief': 9.0, 'side_slope': 0.45}])
    dd = M.seg_dist(X, Y, pts)
    truth = np.maximum(0.0, 9.0 - np.maximum(0.0, dd - 70.0) * 0.45) > 0.25 * 9.0
    lo, hi = float(np.percentile(zz, 2)), float(np.percentile(zz, 98))
    levels = np.arange(math.ceil((lo + 0.3) / 2) * 2, hi - 0.2, 2.0)
    man['scenes']['nan_strip_dx10'] = build('nan_strip_dx10', 'channel', zz, dx, truth, levels.tolist(),
                                            axes=[{'points_xy': pts.tolist(), 'width_m': 160.0}],
                                            nan_box=(870, 930, 0, 1400))
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1)
    print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
