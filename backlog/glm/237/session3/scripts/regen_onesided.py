#!/usr/bin/env python3
"""#237 session 3: regenerate the pre-spec synthetic control sets so that every main channel is
open at its first end (it leaves the scene), as CLASS_SPEC_237 requires ("a channel is open at least
at one end"). Branch arms (built from explicit point lists) are unchanged: they open into the main
channel at the junction. No-channel scenes must come out byte-identical (checked by the caller).
Output: <set>_os directories next to the originals."""
import importlib, json, sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE)); sys.path.insert(0, str(HERE.parent / 'S236'))
import make_axis_controls as M
import make_limit_controls as L

EXT = 4000.0
_sa, _qb, _cb = M.straight_axis, M.quad_bezier, M.cubic_bezier


def _open_first(p):
    p = np.asarray(p, float); u = p[0] - p[1]; u /= np.linalg.norm(u)
    return np.vstack([p[0] + EXT * u, p])


M.straight_axis = lambda *a, **k: _open_first(_sa(*a, **k))
M.quad_bezier = lambda *a, **k: _open_first(_qb(*a, **k))
M.cubic_bezier = lambda *a, **k: _open_first(_cb(*a, **k))


def clip_manifest(d):
    mf = d / 'manifest.json'; man = json.load(open(mf))
    for g in man['scenes'].values():
        if g['kind'] != 'channel':
            continue
        W, H, dx = g['nx'] * g['dx'], g['ny'] * g['dx'], g['dx']
        p = np.array(g['axes'][0]['points_xy'], float)
        if np.linalg.norm(p[0] - p[1]) < EXT - 1:
            continue
        u = (p[0] - p[1]) / np.linalg.norm(p[0] - p[1])
        ts = [t for t in (((W if u[0] > 0 else 0.0) - p[1][0]) / u[0] if abs(u[0]) > 1e-9 else 1e18,
                          ((H if u[1] > 0 else 0.0) - p[1][1]) / u[1] if abs(u[1]) > 1e-9 else 1e18) if t >= 0]
        p[0] = p[1] + (min(ts) + 3 * dx) * u
        g['axes'][0]['points_xy'] = p.tolist()
    json.dump(man, open(mf, 'w'), indent=1)


def main():
    root = HERE.parent
    # S236 open + closed sets
    M.write_set(root / 'F21' / 'axis_controls_open_os', M.specs_open())
    M.write_set(root / 'S236' / 'closed_controls_os', M.specs_closed())
    clip_manifest(root / 'F21' / 'axis_controls_open_os'); clip_manifest(root / 'S236' / 'closed_controls_os')
    # L.build based sets
    for mod, out in (('make_limit_controls', HERE / 'limit_controls_os'), ('make_open2', root / 'F21' / 'limit_controls2_os'),
                     ('make_closed2', HERE / 'closed2_os'), ('make_closed3', HERE / 'closed3_os')):
        m = L if mod == 'make_limit_controls' else importlib.import_module(mod)
        m.OUT = out; L.OUT = out
        out.mkdir(exist_ok=True)
        m.main()
        clip_manifest(out)
        print('made', out)


if __name__ == '__main__':
    main()
