"""#118 audit of <out>.iso.thalwegs against the chart: what a reader of the map would object to.

usage: audit_thalwegs.py <chart> <thalwegs> [--worst N]
Prints one row: lines by rank, km by source, crossings of coast or quay, crossings of isobaths, climbs, sills, bends over
60 degrees, the share of the length that runs within a quarter of its own width of another line (doubles), and stretches
along the edge of the chart (frame). For #252 a line must go down all the way from its head, also in the line it joins:
  climb: it crosses or meets an isobath not deeper than one it has met before, or than the isobath of its head;
  sill:  it meets a sounding or an isobath shallower than a depth before by more than 0.5 m + 1 % (CATZOC A1).
Channels are not lines from a head and may be crossed by isobaths both ways; the way of a line ends there.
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


class Evidence:
    """What a line has met so far on its way down."""

    def __init__(self):
        self.isobath = self.depth = -np.inf

    def meet(self, z, isobath):
        """'climbs', 'sill' or None for a charted depth met next."""
        bad = 'climbs' if isobath and z <= self.isobath else None
        if bad is None and z < self.depth - (0.5 + 0.01 * abs(self.depth)):
            bad = 'sill'
        self.isobath = max(self.isobath, z) if isobath else self.isobath
        self.depth = max(self.depth, z)
        return bad

    def add(self, other):
        self.isobath, self.depth = max(self.isobath, other.isobath), max(self.depth, other.depth)


def frame_of(c, wall):
    """Sides of depth areas that nothing else shares: there the chart ends."""
    count = {}
    for area in c['depare']:
        for s in (area[-1] if isinstance(area, tuple) else area.get('segments', []) if isinstance(area, dict) else area):
            k = tuple(sorted(((s[0], s[1]), (s[2], s[3]))))
            count[k] = count.get(k, 0) + 1
    shared = {tuple(sorted(((s[0], s[1]), (s[2], s[3])))) for s in wall}
    shared |= {tuple(sorted(((s[0], s[1]), (s[2], s[3])))) for _, segs in c['contours'] for s in segs}
    return [(*a, *b) for (a, b), n in count.items() if n == 1 and (a, b) not in shared]


def off_line(p, a, b):
    d = b - a
    t = np.clip(((p - a) * d).sum(1) / np.maximum((d * d).sum(1), 1e-9), 0, 1)
    return np.hypot(*(a + d * t[:, None] - p).T)


def upstream_first(lines):
    """Order in which every line comes after the ones that join it."""
    left = [0] * len(lines)
    for l in lines:
        if l['joins'] >= 0:
            left[l['joins']] += 1
    ready, out = [i for i, n in enumerate(left) if n == 0], []
    while ready:
        i = ready.pop()
        out.append(i)
        j = lines[i]['joins']
        if j >= 0:
            left[j] -= 1
            ready += [j] if left[j] == 0 else []
    return out + sorted(set(range(len(lines))) - set(out))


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
    fa, fb = world(frame_of(c, wall))
    met = {(s[0], s[1]): (s[2], False) for s in c['soundings']}
    for z, segs in c['contours']:
        for s in segs:
            met[s[0], s[1]] = met[s[2], s[3]] = (z, True)
    sills, frame, arrive = 0, 0, {}
    km, bends, on_wall, iso, climbs, doubled, total, notes = [0, 0, 0], 0, 0, 0, 0, 0.0, 0.0, []
    line_pts = [np.array([p[:2] for p in l['pts']]) for l in lines]
    ends = np.array([p[k] for p in line_pts for k in (0, -1)]) if lines else np.zeros((0, 2))
    sa = np.concatenate([p[:-1] for p in line_pts]) if lines else np.zeros((0, 2))
    sb = np.concatenate([p[1:] for p in line_pts]) if lines else np.zeros((0, 2))
    owner = np.concatenate([np.full(len(p) - 1, k) for k, p in enumerate(line_pts)]) if lines else np.zeros(0)
    for k in upstream_first(lines):
        l = lines[k]
        p = line_pts[k]
        way = Evidence()
        keys = [tuple(int(v) for v in np.round((q - o) * scale)) for q in p]
        # only what lies in the box of this line, for speed
        low, high = p.min(0), p.max(0)
        wide = max(q[2] for q in l['pts'])

        def boxed(a, b, margin=0.0):
            return ((np.minimum(a, b) <= high + margin) & (np.maximum(a, b) >= low - margin)).all(1)
        w, s = boxed(wa, wb), boxed(ia, ib)
        la, lb, ca, cb, cz = wa[w], wb[w], ia[s], ib[s], depth[s]
        other = boxed(sa, sb, wide) & (owner != k)
        oa, ob = sa[other], sb[other]
        near_ends = ends[boxed(ends, ends, wide)]
        for i in range(len(p) - 1):
            step = float(np.hypot(*(p[i + 1] - p[i])))
            km[l['pts'][i][3]] += step / 1000
            hit = crossed(p[i], p[i + 1], la, lb)
            on_wall += len(hit)
            notes += [(1e9, 'wall', *np.round(p[i]))] if len(hit) else []
            across = crossed(p[i], p[i + 1], ca, cb)
            iso += len(across)
            if l['rank'] > 0:
                for z, isobath in ([met[keys[i]]] if keys[i] in met and i == 0 else []) + [(cz[j], True) for j in across]:
                    bad = way.meet(z, isobath)
                    climbs, sills = climbs + (bad == 'climbs'), sills + (bad == 'sill')
                    notes += [(step, bad, *np.round(p[i]), k, z)] if bad else []
                if keys[i + 1] in met:
                    z, isobath = met[keys[i + 1]]
                    bad = way.meet(z, isobath)
                    climbs, sills = climbs + (bad == 'climbs'), sills + (bad == 'sill')
                    notes += [(step, bad, *np.round(p[i + 1]), k, z)] if bad else []
                for before in arrive.get((k, keys[i + 1]), []):
                    way.add(before)
                if len(fa):
                    along = max(off_line(q, fa, fb).min() for q in (p[i], (p[i] + p[i + 1]) / 2, p[i + 1])) < 0.1 * step
                    frame += along
                    notes += [(step, 'frame', *np.round(p[i]), k)] if along else []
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
        arrive.setdefault((l['joins'], keys[-1]), []).append(way)
    n = [sum(l['rank'] == r for l in lines) for r in range(3)]
    print(f"{n[0]}/{n[1]}/{n[2]} km {km[0]:.1f}/{km[1]:.1f}/{km[2]:.1f} wall {on_wall} iso {iso} climbs {climbs} sills {sills} "
          f"bends60 {bends} double {100 * doubled / max(total, 1e-9):.1f}% frame {frame}")
    for note in sorted(notes, reverse=True, key=lambda x: x[0])[:args.worst]:
        print('   ', *note)


if __name__ == '__main__':
    main()
