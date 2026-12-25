"""#118 audit of <out>.iso.thalwegs against the chart: what a reader of the map would object to.

usage: audit_thalwegs.py <chart> <thalwegs> [--worst N]
Prints one row: lines by rank, km by source, crossings of coast or quay, crossings of isobaths, of those the ones where a
line that has crossed an isobath downwards crosses one at the same or a shallower depth later (it climbs), bends over 60
degrees, and the share of the length that runs within a quarter of its own width of another line (doubles).
"""
import argparse
import numpy as np
from chartio import parse_chart
from plot_thalwegs import read_lines


def crossed(p, q, a, b):
    """Proper crossings of p-q with the segments a-b."""
    def side(o, d, r):
        return (d[..., 0] - o[..., 0]) * (r[..., 1] - o[..., 1]) - (d[..., 1] - o[..., 1]) * (r[..., 0] - o[..., 0])
    box = ((np.maximum(a[:, 0], b[:, 0]) >= min(p[0], q[0])) & (np.minimum(a[:, 0], b[:, 0]) <= max(p[0], q[0])) &
           (np.maximum(a[:, 1], b[:, 1]) >= min(p[1], q[1])) & (np.minimum(a[:, 1], b[:, 1]) <= max(p[1], q[1])))
    i = np.nonzero(box)[0]
    s1, s2 = side(p, q, a[i]), side(p, q, b[i])
    s3, s4 = side(a[i], b[i], p), side(a[i], b[i], q)
    i = i[(s1 * s2 < 0) & (s3 * s4 < 0)]
    den = side(p, q, b[i]) - side(p, q, a[i])
    at = a[i] + (b[i] - a[i]) * (-side(p, q, a[i]) / np.where(den == 0, 1, den))[:, None]
    from_p, from_q = np.hypot(*(at - p).T), np.hypot(*(at - q).T)
    keep = (from_p > 0.05) & (from_q > 0.05)  # a head lies on its line, up to the digits of the file
    return i[keep][np.argsort(from_p[keep])]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart')
    ap.add_argument('lines')
    ap.add_argument('--worst', type=int, default=0)
    args = ap.parse_args()
    c = parse_chart(args.chart)
    lines = read_lines(args.lines)
    scale, o = np.array([c['scaleX'], c['scaleY']]), np.array([c['ox'], c['oy']])

    def world(s):
        s = np.array(s, float).reshape(-1, 4)
        return o + s[:, :2] / scale, o + s[:, 2:] / scale
    wall = [s for l in c['land'] for s in l]
    for w in c['walls']:
        pts = w['line'] if isinstance(w, dict) else w
        wall += [(*pts[i][:2], *pts[i + 1][:2]) for i in range(len(pts) - 1)]
    wa, wb = world(wall)
    ia, ib = world([s for _, segs in c['contours'] for s in segs])
    depth = np.array([z for z, segs in c['contours'] for _ in segs])
    km, bends, on_wall, iso, climbs, doubled, total, notes = [0, 0, 0], 0, 0, 0, 0, 0.0, 0.0, []
    line_pts = [np.array([p[:2] for p in l['pts']]) for l in lines]
    ends = np.array([p[k] for p in line_pts for k in (0, -1)]) if lines else np.zeros((0, 2))
    sa = np.concatenate([p[:-1] for p in line_pts]) if lines else np.zeros((0, 2))
    sb = np.concatenate([p[1:] for p in line_pts]) if lines else np.zeros((0, 2))
    owner = np.concatenate([np.full(len(p) - 1, k) for k, p in enumerate(line_pts)]) if lines else np.zeros(0)
    for k, l in enumerate(lines):
        p = line_pts[k]
        deepest = -np.inf
        # only what lies in the box of this line, for speed
        low, high = p.min(0), p.max(0)
        wide = max(q[2] for q in l['pts'])

        def boxed(a, b, margin=0.0):
            return ((np.minimum(a, b) <= high + margin) & (np.maximum(a, b) >= low - margin)).all(1)
        w, s = boxed(wa, wb), boxed(ia, ib)
        la, lb, ca, cb, cz = wa[w], wb[w], ia[s], ib[s], depth[s]
        o = boxed(sa, sb, wide) & (owner != k)
        oa, ob = sa[o], sb[o]
        near_ends = ends[boxed(ends, ends, wide)]
        for i in range(len(p) - 1):
            step = float(np.hypot(*(p[i + 1] - p[i])))
            km[l['pts'][i][3]] += step / 1000
            hit = crossed(p[i], p[i + 1], la, lb)
            on_wall += len(hit)
            notes += [(1e9, 'wall', *np.round(p[i]))] if len(hit) else []
            for j in crossed(p[i], p[i + 1], ca, cb):
                iso += 1
                if cz[j] <= deepest and l['rank'] > 0:
                    climbs += 1
                    notes.append((step, 'climbs', *np.round(p[i])))
                deepest = max(deepest, cz[j])
            total += step
            width = l['pts'][i][2]
            mid = (p[i] + p[i + 1]) / 2
            if width > 0 and len(oa):
                d = ob - oa
                t = np.clip(((mid - oa) * d).sum(1) / np.maximum((d * d).sum(1), 1e-9), 0, 1)
                off = np.hypot(*(oa + d * t[:, None] - mid).T)
                far = min(np.hypot(*(p[0] - mid)), np.hypot(*(p[-1] - mid))) > width / 2
                if far and off.min() < width / 4 and np.hypot(*(near_ends - mid).T).min() > width / 2:
                    doubled += step
                    notes.append((step, 'double', *np.round(mid)))
            if i:
                u, v = p[i] - p[i - 1], p[i + 1] - p[i]
                cos = float(u @ v) / max(1e-9, np.hypot(*u) * np.hypot(*v))
                bends += cos < 0.5
    n = [sum(l['rank'] == r for l in lines) for r in range(3)]
    print(f"{n[0]}/{n[1]}/{n[2]} km {km[0]:.1f}/{km[1]:.1f}/{km[2]:.1f} wall {on_wall} iso {iso} climbs {climbs} "
          f"bends60 {bends} double {100 * doubled / max(total, 1e-9):.1f}%")
    for note in sorted(notes, reverse=True, key=lambda x: x[0])[:args.worst]:
        print('   ', *note)


if __name__ == '__main__':
    main()
