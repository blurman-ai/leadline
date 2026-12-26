"""#118 independent check of <out>.iso.thalwegs: invariants that every line must keep, without any code of src/.

usage: check_thalwegs.py <chart> <thalwegs> <tin> [--channels PAIRS] [--list N]
Coordinates are read back to the integer grid of the chart; every answer below is a sign of an integer or a comparison of
fractions. <tin> is the chart triangulation as charted (expected_thalweg_probe --tin).
  land:     a point of a line lies strictly inside a land area, or a line passes through a coast or quay, at a vertex too
  climbs:   the chart as triangulated is shallower than the deepest place the line has reached, here or upstream, whatever
            told of that place; less than 0.5 m + 1 % (CATZOC A1) is no difference. One per stretch, by its gravest cause:
    isobath   an isobath shallower than that place is met
    over      the line goes over a shallower sounding
    spot      a side of a triangle from a shallower sounding is crossed: the sounding is beside the line
    slope     a side from a charted line to something deeper or shallower is crossed: a slope that may not be there
    dam       the side joins two charted lines of one depth: a false dam, the chart tells only that the bottom is not above
              them. Counted, no fault of the line
  joins:    the last point is not a vertex of the line that `joins` names
  overlap:  a line repeats a point, turns back on itself, crosses itself, or shares a stretch with another line
  cross:    two lines cross where neither has a vertex
  beside:   a line runs beside another one, or beside itself, nearer than a quarter of its width for longer than that width
  arm:      with --channels, the output of isobath_channel_probe: a channel line leaves deeper water aside at a fork (channel_forks.py)
A line of a channel may go over a sill; how many do and how much is told and is no fault.
"""
import argparse
import sys
from fractions import Fraction
import numpy as np
from channel_forks import ChannelForks, read_channels
from chartio import parse_chart
from plot_thalwegs import read_lines


def side(o, d, r):
    v = (d[0] - o[0]) * (r[1] - o[1]) - (d[1] - o[1]) * (r[0] - o[0])
    return (v > 0) - (v < 0)


def contacts(a, b, p, q):
    """Shares of the way a-b, as fractions, where the closed segment p-q meets it: none, one or the two ends of a run."""
    dx, dy = b[0] - a[0], b[1] - a[1]
    sp, sq = side(a, b, p), side(a, b, q)
    if sp * sq > 0:
        return []
    along = [Fraction((r[0] - a[0]) * dx + (r[1] - a[1]) * dy, dx * dx + dy * dy) for r in (p, q)]
    if sp == 0 and sq == 0:
        low, high = max(min(along), Fraction(0)), min(max(along), Fraction(1))
        return [] if low > high else sorted({low, high})
    cp = abs(dx * (p[1] - a[1]) - dy * (p[0] - a[0]))
    cq = abs(dx * (q[1] - a[1]) - dy * (q[0] - a[0]))
    t = along[0] + (along[1] - along[0]) * Fraction(cp, cp + cq)
    return [t] if 0 <= t <= 1 else []


class Edges:
    """Segments with a box search."""

    def __init__(self, segs):
        self.s = np.array(segs, dtype=np.int64).reshape(-1, 4)
        self.low = np.minimum(self.s[:, :2], self.s[:, 2:])
        self.high = np.maximum(self.s[:, :2], self.s[:, 2:])

    def boxed(self, low, high, among=None):
        i = np.arange(len(self.s)) if among is None else among
        return i[((self.low[i] <= high) & (self.high[i] >= low)).all(1)]

    def ends(self, i):
        x0, y0, x1, y1 = (int(v) for v in self.s[i])
        return (x0, y0), (x1, y1)


def inside(p, edges, rows):
    """Even-odd: True strictly inside, False outside or on the boundary. p may have fractions."""
    y = float(p[1])
    near = rows[(edges.low[rows, 1] <= y + 1) & (edges.high[rows, 1] >= y - 1) & (edges.high[rows, 0] >= float(p[0]) - 1)]
    odd = False
    for i in near:
        a, b = edges.ends(i)
        s = side(a, b, p)
        if s == 0 and min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1]):
            return False
        if (a[1] > p[1]) != (b[1] > p[1]) and (s > 0) == (b[1] > a[1]):
            odd = not odd
    return odd


def at(a, b, t):
    return a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t


CLIMBS = ('isobath', 'over', 'spot', 'slope', 'dam')


class Checker:
    def __init__(self, chart, lines, tin):
        self.c = chart
        self.scale, self.o = np.array([chart['scaleX'], chart['scaleY']]), np.array([chart['ox'], chart['oy']])
        self.lines = lines
        self.pts = [[tuple(int(v) for v in np.round((np.array(p[:2]) - self.o) * self.scale)) for p in l['pts']]
                    for l in lines]
        self.width = [[p[2] * chart['scaleX'] for p in l['pts']] for l in lines]
        self.found = []
        self.land = Edges([s for area in chart['land'] for s in area])
        self.area = np.concatenate([np.full(len(a), k) for k, a in enumerate(chart['land'])]) if chart['land'] else np.zeros(0)
        walls = [w['line'] if isinstance(w, dict) else w for w in chart['walls']]
        self.wall = Edges([(*w[i][:2], *w[i + 1][:2]) for w in walls for i in range(len(w) - 1)])
        self.next = {}
        for i in range(len(self.wall.s)):
            for p, q in (self.wall.ends(i), self.wall.ends(i)[::-1]):
                self.next.setdefault(p, []).append(q)
        self.isobath = {}
        for z, segs in chart['contours']:
            for s in segs:
                for p in (s[:2], s[2:]):
                    self.isobath[tuple(p)] = min(z, self.isobath.get(tuple(p), z))
        self.load(tin)

    def load(self, tin):
        rows = open(tin).read().split()
        n, m = int(rows[0]), int(rows[1])
        v = np.array(rows[2:2 + 3 * n], dtype=float).reshape(n, 3)
        self.vertex, self.depth = v[:, :2].astype(np.int64), v[:, 2]
        t = np.array(rows[2 + 3 * n:2 + 3 * n + 3 * m], dtype=np.int64).reshape(m, 3)
        c = np.array(rows[2 + 3 * n + 3 * m:], dtype=np.int64).reshape(-1, 3)
        z = self.beside_coast(t, c)
        e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
        self.side_z = np.concatenate([z[:, [0, 1]], z[:, [1, 2]], z[:, [2, 0]]])
        self.side = Edges(np.concatenate([self.vertex[e[:, 0]], self.vertex[e[:, 1]]], axis=1))
        corner = self.vertex[t]
        self.face, self.face_z = corner.tolist(), z
        self.face_box = Edges(np.concatenate([corner.min(1), corner.max(1)], axis=1))
        self.known = {tuple(int(x) for x in p): float(z) for p, z in zip(self.vertex, self.depth)}

    def beside_coast(self, t, c):
        """Depths of the corners of every triangle. A coast vertex has 0 m, which tells where the water ends and not how
        deep it is beside a steep coast: in water, undivided by charted lines, where nothing shallower than d is charted
        and something deeper is, it counts as d; so too beside a drying height, where the coast lies above it."""
        coast = np.zeros(len(self.depth), bool)
        coast[c[c[:, 2] == 1][:, :2].ravel()] = True
        lines = {(min(u, v), max(u, v)) for u, v, _ in c.tolist()}
        by_side = {}
        tri = t.tolist()
        for f, (u, v, w) in enumerate(tri):
            for a, b in ((u, v), (v, w), (w, u)):
                key = (a, b) if a < b else (b, a)
                if key not in lines:
                    by_side.setdefault(key, []).append(f)
        near = [[] for _ in tri]
        for pair in by_side.values():
            if len(pair) == 2:
                near[pair[0]].append(pair[1])
                near[pair[1]].append(pair[0])
        z = self.depth[t]
        seen = [False] * len(tri)
        for f in range(len(tri)):
            if seen[f]:
                continue
            seen[f], part = True, [f]
            for g in part:
                for h in near[g]:
                    if not seen[h]:
                        seen[h] = True
                        part.append(h)
            on = coast[t[part]]
            told = z[part][~on]
            if len(told) and told.max() > told.min():
                z[part] = np.where(on, told.min(), z[part])
        return z

    def note(self, kind, k, i, more=''):
        w = self.o + np.array([float(x) for x in self.pts[k][i]]) / self.scale
        self.found.append((kind, k, round(float(w[0]), 1), round(float(w[1]), 1), more))

    def check_land(self, k):
        p = self.pts[k]
        low, high = np.min(p, 0), np.max(p, 0)
        near = self.land.boxed(low, high)
        wall = self.wall.boxed(low, high)
        touched = False
        for i in range(len(p) - 1):
            a, b = p[i], p[i + 1]
            if a == b:
                continue
            box = np.minimum(a, b), np.maximum(a, b)
            hit = self.land.boxed(*box, near)
            cuts = {t for e in hit for t in contacts(a, b, *self.land.ends(e))}
            areas = set(self.area[hit].tolist()) if cuts else set()
            if cuts or i == 0:
                stops = sorted(cuts | {Fraction(0), Fraction(1)})
                middles = [at(a, b, (s + t) / 2) for s, t in zip(stops, stops[1:])]
                rows = [np.nonzero(self.area == g)[0] for g in areas] if cuts else self.around(a)
                bad = any(inside(m, self.land, r) for m in middles for r in rows)
                touched |= bad
                if bad:
                    self.note('land', k, i)
            if any(self.passes(a, b, *self.wall.ends(e)) for e in self.wall.boxed(*box, wall)):
                self.note('land', k, i, 'coast')
        return touched

    def around(self, p):
        """Rows of every area whose box holds p."""
        if not hasattr(self, 'boxes'):
            self.boxes = [(np.nonzero(self.area == g)[0]) for g in range(len(self.c['land']))]
            self.boxes = [(r, self.land.low[r].min(0), self.land.high[r].max(0)) for r in self.boxes if len(r)]
        return [r for r, low, high in self.boxes if (low <= p).all() and (high >= p).all()]

    def passes(self, a, b, p, q):
        """From one side of a coast to the other, inside the stretch a-b."""
        sa, sb, sp, sq = side(p, q, a), side(p, q, b), side(a, b, p), side(a, b, q)
        if sa * sb < 0 and sp * sq < 0:
            return True
        for v, s in ((p, sp), (q, sq)):
            t = contacts(a, b, v, v)
            if s == 0 and t and 0 < t[0] < 1:
                sides = {side(a, b, r) for r in self.next[v]}
                if {1, -1} <= sides:
                    return True
        return False

    def parted(self, p, q):
        """There is land between the two: a triangle of the chart may lie across it where no coast is drawn."""
        rows = self.land.boxed(np.minimum(p, q), np.maximum(p, q))
        return any(0 < t < 1 for e in rows for t in contacts(p, q, *self.land.ends(e)))

    def inside_at(self, p, near):
        """Depth of the chart as triangulated at a vertex of a line inside a triangle, and that triangle. A place as near
        to a side as it is rounded is on the side. Nothing where land parts it from a corner."""
        for f in self.face_box.boxed(p, p, near):
            c = [tuple(v) for v in self.face[f]]
            part = [(b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]) for a, b in ((c[1], c[2]), (c[2], c[0]), (c[0], c[1]))]
            if sum(part) < 0:
                part = [-v for v in part]
            if all(v * v > (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 and v > 0 for v, a, b in zip(part, (c[1], c[2], c[0]), (c[2], c[0], c[1]))):
                if any(self.parted(p, v) for v in c):
                    return None
                return sum(float(v) * float(z) for v, z in zip(part, self.face_z[f])) / float(sum(part)), int(f)
        return None

    def profile(self, a, b, near):
        """Depths of the chart as triangulated along a-b, in order: linear between them."""
        out = []
        for e in self.side.boxed(np.minimum(a, b), np.maximum(a, b), near):
            p, q = self.side.ends(e)
            zp, zq = self.side_z[e]
            for t in contacts(a, b, p, q):
                x, y = at(a, b, t)
                u = Fraction(x - p[0]) / (q[0] - p[0]) if q[0] != p[0] else Fraction(y - p[1]) / (q[1] - p[1])
                out.append((t, zp + (zq - zp) * float(u), int(e)))
        # A coast vertex has a depth per water beside it: at an end of the stretch the water of the line counts.
        end = {t: max(z for s, z, _ in out if s == t) for t in (0, 1) if any(s == t for s, _, _ in out)}
        return sorted((t, end.get(t, z), e) for t, z, e in out)

    def check_up(self, k, bank):
        """`bank`: deepest place reached upstream, per point. Returns it for the end of the line."""
        p = self.pts[k]
        near = self.side.boxed(np.min(p, 0), np.max(p, 0))
        faces = self.face_box.boxed(np.min(p, 0), np.max(p, 0))
        told, climb = -np.inf, None
        for i in range(len(p)):
            on = -np.inf if p[i] in self.next else self.isobath.get(p[i], -np.inf)
            told = max(told, on, bank.get((k, p[i]), -np.inf))
            if i + 1 == len(p) or p[i] == p[i + 1]:
                break
            way = [(t, z, self.side.ends(e), self.side_z[e]) for t, z, e in self.profile(p[i], p[i + 1], near)]
            for t in (0, 1):
                here = self.inside_at(p[i + t], faces)
                if here:
                    way.insert(len(way) * t, (t, here[0], [tuple(v) for v in self.face[here[1]]], self.face_z[here[1]]))
            for t, z, ends, depths in way:
                if at(p[i], p[i + 1], t) in self.next:
                    continue  # a coast tells where the water ends, not how deep it is
                on = self.crossed(p[i], p[i + 1], t)
                least = told - (0.5 + 0.01 * abs(told)) if np.isfinite(told) else -np.inf
                if z < least:
                    cause = self.cause(at(p[i], p[i + 1], t), on, ends, depths, least)
                    climb = climb or {'i': i, 'told': told, 'over': {}}
                    if least - z > climb['over'].get(cause, (0,))[0]:
                        climb['over'][cause] = (least - z, z, at(p[i], p[i + 1], t))
                elif climb:
                    climb = self.end_climb(k, climb)
                told = max(told, on, z)
        if climb:
            self.end_climb(k, climb)
        return told

    def cause(self, place, on, ends, depths, least):
        """Why the chart as triangulated is shallower than `least` on a side of a triangle or inside it, by its corners."""
        if np.isfinite(on) and on < least:
            return 'isobath'
        spots = [r for r in ends if r not in self.isobath and r not in self.next and self.known[r] < least]
        if spots:
            return 'over' if place in spots else 'spot'
        banks = all(r in self.isobath or r in self.next for r in ends)
        return 'dam' if banks and min(depths) == max(depths) else 'slope'

    def end_climb(self, k, climb):
        kind = next(c for c in CLIMBS if c in climb['over'])
        over, z, place = climb['over'][kind]
        w = self.o + np.array([float(x) for x in place]) / self.scale
        self.found.append((kind, k, round(float(w[0]), 1), round(float(w[1]), 1), f'{climb["told"]:.1f}>{z:.1f}', round(over, 2)))
        return None

    def crossed(self, a, b, t):
        x, y = at(a, b, t)
        z = self.lines_at.get((x, y))
        return -np.inf if z is None else z

    def isobaths_on(self, k):
        """Every place where the line meets an isobath, with its depth."""
        p = self.pts[k]
        near = self.iso.boxed(np.min(p, 0), np.max(p, 0))
        self.lines_at = {}
        for i in range(len(p) - 1):
            if p[i] != p[i + 1]:
                for e in self.iso.boxed(np.minimum(p[i], p[i + 1]), np.maximum(p[i], p[i + 1]), near):
                    for t in contacts(p[i], p[i + 1], *self.iso.ends(e)):
                        place = at(p[i], p[i + 1], t)
                        self.lines_at[place] = min(self.iso_z[e], self.lines_at.get(place, self.iso_z[e]))

    def order(self):
        left = [0] * len(self.lines)
        for l in self.lines:
            if l['joins'] >= 0:
                left[l['joins']] += 1
        ready, out = [i for i, n in enumerate(left) if n == 0], []
        while ready:
            out.append(ready.pop())
            j = self.lines[out[-1]]['joins']
            if j >= 0:
                left[j] -= 1
                ready += [j] if left[j] == 0 else []
        return out

    def check_overlap(self, k):
        p = self.pts[k]
        for i in np.nonzero([p[i] in p[:i] for i in range(1, len(p))])[0]:
            self.note('overlap', k, int(i) + 1, 'point twice')
        own = Edges([(*p[i], *p[i + 1]) for i in range(len(p) - 1)])
        for i in range(len(p) - 1):
            if p[i] == p[i + 1]:
                continue
            for e in own.boxed(own.low[i], own.high[i], np.arange(i + 1, len(p) - 1)):
                if own.ends(e)[0] == own.ends(e)[1]:
                    continue
                t = contacts(p[i], p[i + 1], *own.ends(e))
                if len(t) == 2 or (t and e > i + 1):
                    self.note('overlap', k, i, 'itself')

    def check_shared(self):
        rows = [(*p[i], *p[i + 1], k, i) for k, p in enumerate(self.pts) for i in range(len(p) - 1) if p[i] != p[i + 1]]
        rows.sort(key=lambda r: min(r[0], r[2]))
        cells = {}
        size = max(1, int(np.median([max(abs(r[0] - r[2]), abs(r[1] - r[3])) for r in rows])) * 4) if rows else 1
        for n, r in enumerate(rows):
            for x in range(min(r[0], r[2]) // size, max(r[0], r[2]) // size + 1):
                for y in range(min(r[1], r[3]) // size, max(r[1], r[3]) // size + 1):
                    cells.setdefault((x, y), []).append(n)
        seen = set()
        for group in cells.values():
            for i, n in enumerate(group):
                a, b = rows[n][:2], rows[n][2:4]
                for m in group[i + 1:]:
                    r = rows[m]
                    if r[4] == rows[n][4] or (n, m) in seen:
                        continue
                    p, q = r[:2], r[2:4]
                    if side(a, b, p) * side(a, b, q) < 0 and side(p, q, a) * side(p, q, b) < 0:
                        seen.add((n, m))
                        self.note('cross', rows[n][4], rows[n][5], f'line {r[4]}')
                    if side(a, b, r[:2]) == 0 and side(a, b, r[2:4]) == 0 and len(contacts(a, b, r[:2], r[2:4])) == 2:
                        seen.add((n, m))
                        self.note('overlap', rows[n][4], rows[n][5], f'with line {r[4]}')

    def check_beside(self, k, every, owner, place):
        p, w = np.array(self.pts[k], float), np.array(self.width[k])
        if len(p) < 2:
            return
        wide = w.max()
        box = ((np.minimum(every[:, :2], every[:, 2:]) <= p.max(0) + wide / 4) &
               (np.maximum(every[:, :2], every[:, 2:]) >= p.min(0) - wide / 4)).all(1)
        way = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
        run = {}
        for i in range(len(p) - 1):
            mid, width = (p[i] + p[i + 1]) / 2, min(w[i], w[i + 1])
            if width <= 0:
                run = {}
                continue
            far = box & ((owner != k) | (np.abs(place - way[i]) > 2 * width))
            a, b = every[far, :2], every[far, 2:]
            d = b - a
            t = np.clip(((mid - a) * d).sum(1) / np.maximum((d * d).sum(1), 1e-9), 0, 1)
            close = np.hypot(*(a + d * t[:, None] - mid).T) < width / 4
            now = {int(o): run.get(int(o), 0.0) + way[i + 1] - way[i] for o in set(owner[far][close].tolist())}
            for o, length in now.items():
                if length > width >= run.get(o, 0.0):
                    self.note('beside', k, i, f'line {o}' if o != k else 'itself')
            run = now

    def run(self):
        segs = [(*s, z) for z, ss in self.c['contours'] for s in ss]
        self.iso, self.iso_z = Edges([s[:4] for s in segs]), [s[4] for s in segs]
        every = np.array([(*p[i], *p[i + 1]) for p in self.pts for i in range(len(p) - 1)], float).reshape(-1, 4)
        owner = np.array([k for k, p in enumerate(self.pts) for _ in range(len(p) - 1)])
        place = np.concatenate([np.concatenate([[0], np.cumsum(np.hypot(*np.diff(np.array(p, float), axis=0).T))])[:-1]
                                for p in self.pts]) if self.pts else np.zeros(0)
        bank = {}
        for k in self.order():
            l, p = self.lines[k], self.pts[k]
            self.check_land(k)
            self.check_overlap(k)
            self.check_beside(k, every, owner, place)
            if l['joins'] >= 0 and p[-1] not in self.pts[l['joins']]:
                self.note('joins', k, len(p) - 1, f'line {l["joins"]}')
            if l['rank'] > 0:
                self.isobaths_on(k)
                level = self.check_up(k, bank)
                key = (l['joins'], p[-1])
                bank[key] = max(bank.get(key, -np.inf), level)
        self.check_shared()
        return self.found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('chart')
    ap.add_argument('lines')
    ap.add_argument('tin')
    ap.add_argument('--channels')
    ap.add_argument('--list', type=int, default=10)
    a = ap.parse_args()
    checker = Checker(parse_chart(a.chart), read_lines(a.lines), a.tin)
    checker.run()
    forks = ChannelForks(checker, a.tin)
    missed = forks.missed_arms(read_channels(a.channels)) if a.channels else {}
    for k, (over, i, more) in missed.items():
        checker.note('arm', k, i, more)
        checker.found[-1] += (round(over, 2),)
    found = checker.found
    kinds = ('land', *CLIMBS, 'joins', 'overlap', 'cross', 'beside', *(['arm'] if a.channels else []))
    print(' '.join(f'{k} {sum(f[0] == k for f in found)}' for k in kinds))
    over = [r for r in forks.sills() if r > 0]
    print(f'channel lines {len(forks.lines)}, over a sill {len(over)}, highest {max(over, default=0.0):.1f} m')
    for kind in kinds:
        for f in sorted((f for f in found if f[0] == kind), key=lambda f: -f[5] if len(f) > 5 else 0)[:a.list]:
            print('   ', *f)
    return 1 if any(f[0] != 'dam' for f in found) else 0


if __name__ == '__main__':
    sys.exit(main())
