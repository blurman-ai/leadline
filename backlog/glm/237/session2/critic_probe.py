#!/usr/bin/env python3
"""Critic probes for #237 rC: semantic counterexamples against axis_prototype.detect.

Scenes are synthetic depth fields + charts (META/CONTOUR/SOUNDING only). No control
masks or project truth used. Verdicts printed per scene.
"""
import math, os, sys
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import importlib.util
spec = importlib.util.spec_from_file_location('ax', os.path.join(HERE, 'axis_prototype.py'))
AX = importlib.util.module_from_spec(spec)
spec.loader.exec_module(AX)

SCALE = 100.0
DX = 10.0

def smoothstep(d, w):  # soft edge helper
    t = np.clip(0.5 + d / max(w, 1e-9), 0, 1)
    return t * t * (3 - 2 * t)

def depth_field(nx, ny, feats, sigma=12.0):
    """feats: list of (kind, params, depth). kind: 'disc' (cx,cy,r,depth), 'capsule'
    (x0,y0,x1,y1,halfw,depth). Deeper feature wins. Bank depth 2.0 base."""
    xs = np.arange(nx) * DX; ys = np.arange(ny) * DX
    X, Y = np.meshgrid(xs, ys)
    D = np.full(X.shape, 2.0)
    for kind, prm, dep in feats:
        if kind == 'disc':
            cx, cy, r = prm
            g = dep * np.exp(-np.maximum(np.hypot(X - cx, Y - cy) - r * 0.6, 0) ** 2 / (2 * (r * 0.45) ** 2))
            g = np.where(np.hypot(X - cx, Y - cy) <= r * 0.7, dep, g)
        elif kind == 'capsule':
            x0, y0, x1, y1, hw = prm
            L = np.hypot(x1 - x0, y1 - y0)
            t = np.clip(((X - x0) * (x1 - x0) + (Y - y0) * (y1 - y0)) / (L * L), 0, 1)
            px = x0 + t * (x1 - x0); py = y0 + t * (y1 - y0)
            d = np.hypot(X - px, Y - py)
            g = dep * smoothstep(-(d - hw), hw * 0.8)
        D = np.maximum(D, g)
    return D

def chart_from_field(D, levels):
    """Extract contour polylines at levels -> chart text (META/CONTOUR only)."""
    ny, nx = D.shape
    xs = np.arange(nx) * DX; ys = np.arange(ny) * DX
    X, Y = np.meshgrid(xs, ys)
    fig = plt.figure(); ax = fig.add_subplot(111)
    out = []
    for lev in levels:
        cs = ax.contour(X, Y, D, levels=[lev], extend='neither')
        segs = []
        for p in cs.get_paths():
            v = p.vertices
            if len(v) < 3:
                continue
            for a, b in zip(v[:-1], v[1:]):
                segs.append((a[0], a[1], b[0], b[1]))
        if not segs:
            continue
        toks = ' '.join('%d %d %d %d' % tuple(int(round(c * SCALE)) for c in s) for s in segs)
        out.append(f'CONTOUR {lev:.1f} {len(segs)} ' + toks)
    plt.close(fig)
    return out

def write_chart(path, contours, soundings):
    with open(path, 'w') as f:
        f.write('# critic probe chart\n')
        f.write(f'META {SCALE} {SCALE} 0.0 0.0\n')
        f.write('\n'.join(contours) + '\n')
        if soundings:
            toks = ' '.join('%d %d %.1f' % (int(round(x * SCALE)), int(round(y * SCALE)), d)
                            for x, y, d in soundings)
            f.write(f'SOUNDING {len(soundings)} {toks}\n')

def run(name, D, levels, soundings):
    ny, nx = D.shape
    chart = os.path.join(HERE, f'{name}.chart')
    write_chart(chart, chart_from_field(D, levels), soundings)
    feat = {'z_p1': D}
    scene = dict(ny=ny, nx=nx, dx=DX, x0=0.0, y0=0.0, chart=chart, name=name)
    r = AX.detect(feat, scene)
    src = AX._load_sources(chart)
    comp_of, infos = AX._contour_components(src)
    p2a_closed = sorted(round(i['p2a'], 1) for i in infos if i['closed'])
    print(f'== {name}: axes {len(r["axes"])} cells {int(r["cells"].sum())} | '
          f'closed-loop P2A {p2a_closed}')
    for k, a in enumerate(r['axes']):
        pts = np.asarray(a['points']); st = [e['status'] for e in a['evidence']]
        sr = [e.get('source') for e in a['evidence']]
        bc = [e.get('bracket_comp') for e in a['evidence'] if e.get('bracket_comp')]
        bcn = sorted({(c, round(infos[c]["p2a"], 1) if infos[c]["closed"] else 'open')
                      for lst in bc for c in lst}) if infos else []
        L = float(np.sum(np.hypot(np.diff(pts[:, 0]), np.diff(pts[:, 1]))))
        print(f'   axis{k} len {L:.0f}m w med {np.median(a["width_m"]):.0f} '
              f'st sup={st.count("supported")} weak={st.count("weak")} '
              f'abs={st.count("absent")} ins={st.count("insufficient")} '
              f'src snd={sr.count("sounding")} brk={sr.count("bracket")} bridged={sr.count("bridged")} '
              f'bracket comps {bcn}')
    return r

def line_snd(x0, y0, x1, y1, d, step=50.0):
    L = math.hypot(x1 - x0, y1 - y0); n = max(2, int(L / step) + 1)
    return [(x0 + t * (x1 - x0) / (n - 1) + 3.0 * math.sin(t), y0 + t * (y1 - y0) / (n - 1), d)
            for t in range(n)]

def _main():
    # --- P1: dumbbell channel — real channel between two deep basins, brackets are
    # nested closed loops around the whole structure. Truth: channel.
    D1 = depth_field(80, 60, [('disc', (160, 300, 130), 10.0),
                              ('disc', (640, 300, 130), 10.0),
                              ('capsule', (200, 300, 600, 300, 45), 8.0)])
    s1 = line_snd(160, 300, 640, 300, 8.6) + line_snd(140, 260, 180, 340, 9.0) + line_snd(620, 260, 660, 340, 9.0)
    run('P1_dumbbell', D1, [4, 6, 8], s1)

if __name__ == '__main__':
    _main()

# --- P3: real channel with a shallow sill (rock bar) in the middle.
def sill_field():
    nx, ny = 90, 40
    xs = np.arange(nx) * DX; ys = np.arange(ny) * DX
    X, Y = np.meshgrid(xs, ys)
    trough = np.where(np.abs(Y - 200) <= 45, 9.0, 2.0)
    sill = np.where(np.abs(X - 450) <= 80, 4.2, 0.0)
    D = np.maximum(trough, np.where(sill > 0, sill, trough))
    D = 2.0 + (D - 2.0) * smoothstep(np.abs(Y - 200) - 45, 35)
    D = np.where(np.abs(X - 450) <= 80, np.minimum(D, 4.2 + 0 * X), D)
    D = np.where(np.abs(Y - 200) <= 45, D, 2.0)
    return D


def _main_p34():
    try:
        D3 = sill_field()
    except Exception:
        D3 = np.array([[max(2.0, (9.0 if abs(j * DX - 200) <= 45 else 2.0) *
                           (1.0 if abs(i * DX - 450) > 80 else 0.47))
                       for i in range(90)] for j in range(40)])
        for _ in range(2):
            D3 = np.pad(D3, 1, 'edge')
            D3 = (D3[:-2, :-2] + D3[2:, :-2] + D3[:-2, 2:] + D3[2:, 2:] + 4 * D3[1:-1, 1:-1]) / 8.0
            D3 = D3[1:-1, 1:-1]
    s3 = line_snd(100, 200, 350, 200, 8.8) + line_snd(550, 200, 800, 200, 8.8) + line_snd(400, 200, 500, 200, 4.0)
    run('P3_sill', D3, [4, 6, 8], s3)

    # --- P4: channel with a closed compact pothole loop in the middle.
    D4 = depth_field(80, 60, [('capsule', (60, 300, 740, 300, 40), 8.0),
                              ('disc', (400, 300, 40), 9.0)])
    s4 = line_snd(80, 300, 720, 300, 8.4)
    run('P4_channel_with_pothole', D4, [4, 6, 8], s4)


if __name__ == '__main__':
    _main_p34()
