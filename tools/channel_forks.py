"""#281 what a channel line of <out>.iso.thalwegs does with the water beside it; shares no code with src/. For check_thalwegs.py.

A channel line has no direction and may go over a sill between two pools, so a climb is no fault of it: sills() gives numbers.
  arm:  inside the banks of the channel the chart leads from the line to a sounding that is farther from every line than the
        water is wide there. All that way it is deeper than the shallower one of the two ways along the line of the same
        length, by more than 0.5 m + 1 % (CATZOC A1): the main line should go on there. One per line, the worst. The way
        follows the sides of the chart triangles, so it is not deeper than told; near an end of a line there is no fork,
        nor where the deep water has a channel line of its own. A channel line that joins another one is held against it alike.
Limits: this is no independent proof of the rule. It takes from the lines themselves which one ends on which (`joins`), how
wide the water is and where another line runs; water with any other channel line in it is passed over, though that line may be
a wrong one. It does not ask whether there is a fork at all, so a trough beside the axis of a wide channel (#272) is told
too, and it does not see a longer arm of equal depth. Rings and distances are in floating point here.
"""
import heapq
import numpy as np
from matplotlib.path import Path


def surely(z):
    return z - (0.5 + 0.01 * np.abs(z))


def read_channels(path):
    """Rings of the pairs that are channels, from isobath_channel_probe."""
    rings, use = {}, {}
    for row in open(path):
        t = row.split()
        if t[0] == 'PAIR':
            use[int(t[1])] = int(t[16]) >= 0
        elif t[0] == 'RINGPT':
            rings.setdefault(int(t[1]), []).append((int(t[2]), int(t[3])))
    return [r for k, r in rings.items() if use[k] and len(r) > 3]


class ChannelForks:
    def __init__(self, checker, tin):
        self.c = checker
        self.lines = [k for k, l in enumerate(checker.lines) if l['rank'] == 0 and len(checker.pts[k]) > 1]
        rows = open(tin).read().split()
        n, m = int(rows[0]), int(rows[1])
        t = np.array(rows[2 + 3 * n:2 + 3 * n + 3 * m], dtype=np.int64).reshape(m, 3)
        e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
        self.edge = np.unique(np.sort(e, 1), axis=0)
        self.at = checker.vertex / checker.scale
        self.way, self.prof = {}, {}
        for k in self.lines:
            p = np.array(checker.pts[k], float) / checker.scale
            self.way[k] = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
            self.prof[k] = self.profile(k)
        self.v = np.array([p for k in self.lines for p in checker.pts[k]], float).reshape(-1, 2)
        self.owner = np.array([(k, i) for k in self.lines for i in range(len(checker.pts[k]))]).reshape(-1, 2)
        self.width = np.array([w for k in self.lines for w in checker.width[k]]) / checker.scale[0]

    def profile(self, k):
        c, p = self.c, self.c.pts[k]
        near = c.side.boxed(np.min(p, 0), np.max(p, 0))
        out = []
        for i in range(len(p) - 1):
            if p[i] != p[i + 1]:
                step = self.way[k][i + 1] - self.way[k][i]
                out += [(self.way[k][i] + float(t) * step, z) for t, z, _ in c.profile(p[i], p[i + 1], near)]
        return np.array(out, float).reshape(-1, 2)

    def sills(self):
        """Per channel line how much it has to come up, in the direction where that is less."""
        def rise(z):
            return max(0.0, float((surely(np.maximum.accumulate(z)) - z).max()))
        return [min(rise(q[:, 1]), rise(q[::-1, 1])) if len(q) else 0.0 for q in self.prof.values()]

    def widest(self, k, i, length):
        """Where a narrow channel comes out into a wide one the water beside it is that of the wide one and no arm."""
        return max(w for w, s in zip(self.c.width[k], self.way[k]) if abs(s - self.way[k][i]) <= length) / self.c.scale[0]

    def shallower_side(self, k, i, length, width):
        s, q = self.way[k], self.prof[k]
        if min(s[i], s[-1] - s[i]) < width or not len(q):
            return None
        d = q[:, 0] - s[i]
        sides = [q[(d <= 0) & (d >= -length), 1], q[(d >= 0) & (d <= length), 1]]
        return min(z.min() for z in sides) if all(len(z) for z in sides) else None

    def deepest_way(self, q, f, width, nodes, near):
        """Greatest least depth of a way from node q to the water around place f that goes no farther away than q is."""
        far = np.hypot(*(self.at[q] - f))
        best, heap = {q: self.c.depth[q]}, [(-self.c.depth[q], q)]
        while heap:
            z, a = heapq.heappop(heap)
            if -z < best[a]:
                continue
            if np.hypot(*(self.at[a] - f)) <= width / 2:
                return -z
            for b in near.get(a, ()):
                if nodes[b] and np.hypot(*(self.at[b] - f)) <= far:
                    w = min(-z, self.c.depth[b])
                    if w > best.get(b, -np.inf):
                        best[b] = w
                        heapq.heappush(heap, (-w, b))
        return None

    def has_line(self, q, z, k, mine, near):
        """Water as deep as z leads from node q to another channel line: a side channel comes down into it."""
        other = mine[self.owner[mine, 0] != k]
        place, half, seen, heap = self.v[other] / self.c.scale, self.width[other] / 2, {q}, [q]
        while heap and len(other):
            a = heap.pop()
            if (np.hypot(*(place - self.at[a]).T) <= half).any():
                return True
            for b in near.get(a, ()):
                if b not in seen and self.c.depth[b] >= z:
                    seen.add(b)
                    heap.append(b)
        return False

    def wrong_turns(self):
        """Channel lines that leave a deeper one aside where it joins them."""
        out = {}
        for b in self.lines:
            k = self.c.lines[b]['joins']
            if k not in self.way or self.c.pts[b][-1] not in self.c.pts[k]:
                continue
            i, q, s = self.c.pts[k].index(self.c.pts[b][-1]), self.prof[b], self.way[b]
            wide = max(self.c.width[k][i], self.c.width[b][-1]) / self.c.scale[0]
            side = self.shallower_side(k, i, wide, wide)
            z = q[q[:, 0] >= s[-1] - wide, 1] if len(q) else q
            if side is not None and len(z) and s[-1] > wide and surely(z.min()) > side + max(0.0, out.get(k, (0.0,))[0]):
                out[k] = (float(surely(z.min()) - side), i, f'line {b}: {z.min():.1f}>{side:.1f}')
        return out

    def missed_arms(self, rings):
        worst = self.wrong_turns()
        for ring in rings:
            for k, over in self.missed_in(ring).items():
                worst[k] = max(worst.get(k, over), over)
        return worst

    def missed_in(self, ring):
        c, r = self.c, np.array(ring, float)
        path, low, high = Path(np.concatenate([r, r[:1]])), r.min(0), r.max(0)
        mine = np.nonzero(((self.v >= low) & (self.v <= high)).all(1))[0]
        mine = mine[path.contains_points(self.v[mine])] if len(mine) else mine
        nodes = ((c.vertex >= low) & (c.vertex <= high)).all(1)
        rows = np.nonzero(nodes)[0]
        nodes[rows] = path.contains_points(c.vertex[rows].astype(float))
        rows = np.nonzero(nodes)[0]
        if not len(mine) or not len(rows):
            return {}
        e = self.edge[nodes[self.edge].all(1)]
        e = e[path.contains_points(c.vertex[e].mean(1))] if len(e) else e
        near = {}
        for a, b in e.tolist():
            near.setdefault(a, []).append(b)
            near.setdefault(b, []).append(a)
        place = self.v[mine] / c.scale
        out = {}
        for q in rows[np.argsort(-c.depth[rows])].tolist():
            d = np.hypot(*(place - self.at[q]).T)
            j = mine[int(d.argmin())]
            k, i = self.owner[j].tolist()
            if (d <= self.width[mine]).any() or d.min() <= self.widest(k, i, d.min()):
                continue
            side = self.shallower_side(k, i, d.min(), self.width[j])
            if side is None or surely(c.depth[q]) - side <= max(0.0, out.get(k, (0.0,))[0]):
                continue
            z = self.deepest_way(q, self.v[j] / c.scale, self.width[j], nodes, near)
            if z is not None and self.has_line(q, z, k, mine, near):
                continue
            if z is not None and surely(z) - side > max(0.0, out.get(k, (0.0,))[0]):
                out[k] = (float(surely(z) - side), i, f'{z:.1f}>{side:.1f}')
        return out
