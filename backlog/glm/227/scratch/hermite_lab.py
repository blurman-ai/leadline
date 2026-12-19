#!/usr/bin/env python3
# hermite_lab.py (#227): clean cross-strip Hermite lab.
#
# Purpose: separate the NORMAL RULE from the SOLVER. The chart (contours + soundings) gives, at
# every contour vertex, the evidence a rule may read: the adjacent rung levels, the local strip
# widths to the shallower and deeper rung, and nearby soundings. A rule maps that evidence to a
# cross-strip normal slope (depth per metre). The lab then evaluates the ONE thing that decides
# overshoot on a smooth interpolant: the cubic Hermite profile across the strip with the rule's
# end slopes. Excursion outside the rung bracket is the overshoot, measured in metres.
#
# The instrument (overshoot meter) is validated FIRST on synthetic strips with known answers:
# linear/FC-limited slopes must give exactly 0 excursion; slopes beyond the Fritsch-Carlson
# monotone region [0, 3*Delta] (Fritsch & Carlson 1980, SIAM J. Numer. Anal. 17(2):238-246) or
# pointing the wrong way must give > 0.
#
# All depths <= 50 m (assignment). Coordinates: chart grid -> world metres (world = grid/scale).
import json
import math
import sys
from collections import defaultdict

import numpy as np


# ---------------------------------------------------------------- chart parsing
def parse_chart(path):
    sx = sy = None
    levels = {}          # level -> list of polylines (each np.array Kx2 world metres)
    soundings = []       # Kx3 world (x, y, z)
    cur_contour = None
    cur_depare = None
    segs = []
    with open(path) as f:
        for line in f:
            t = line.split()
            if not t:
                continue
            if t[0] == "META":
                sx, sy = float(t[1]), float(t[2])
            elif t[0] == "CONTOUR":
                if cur_contour is not None:
                    levels[cur_contour] = chain_segments(segs)
                cur_contour = float(t[1])  # level in metres (may be fractional, e.g. US3EC08M 5.4)
                segs = []
            elif t[0] == "SOUNDING":
                if cur_contour is not None:
                    levels[cur_contour] = chain_segments(segs)
                cur_contour = None
            elif t[0] == "DEPARE" or t[0] == "WALL" or t[0] == "LNDARE":
                if cur_contour is not None:
                    levels[cur_contour] = chain_segments(segs)
                cur_contour = None
            elif cur_contour is not None and len(t) == 4:
                x1, y1, x2, y2 = map(int, t)
                segs.append((x1 / sx, y1 / sy, x2 / sx, y2 / sy))
            elif cur_contour is None and len(t) == 3:
                try:
                    x, y, z = float(t[0]), float(t[1]), float(t[2])
                except ValueError:
                    continue
                soundings.append((x / sx, y / sy, z))
    if cur_contour is not None:
        levels[cur_contour] = chain_segments(segs)
    return levels, np.array(soundings) if soundings else np.zeros((0, 3))


def chain_segments(segs):
    """Join unit segments into polylines by shared endpoints."""
    out = []
    used = [False] * len(segs)
    segs = [((round(s[0], 3), round(s[1], 3)), (round(s[2], 3), round(s[3], 3))) for s in segs]
    adj = defaultdict(list)
    for i, (a, b) in enumerate(segs):
        adj[a].append(i)
        adj[b].append(i)
    for i in range(len(segs)):
        if used[i]:
            continue
        # walk one chain
        a, b = segs[i]
        used[i] = True
        chain = [a, b]
        # extend forward from b
        while True:
            cands = [j for j in adj[chain[-1]] if not used[j]]
            if not cands:
                break
            j = cands[0]
            used[j] = True
            p, q = segs[j]
            nxt = q if p == chain[-1] else p
            chain.append(nxt)
        # extend backward from chain[0]
        while True:
            cands = [j for j in adj[chain[0]] if not used[j]]
            if not cands:
                break
            j = cands[0]
            used[j] = True
            p, q = segs[j]
            nxt = q if p == chain[0] else p
            chain.insert(0, nxt)
        out.append(np.array(chain, dtype=float))
    return out


# ---------------------------------------------------------------- strip evidence
def point_polyline_dist(px, py, poly):
    """min distance from point to polyline (world metres), plus the argmin point."""
    x, y = poly[:, 0], poly[:, 1]
    x2, y2 = poly[1:, 0], poly[1:, 1]
    x1, y1 = poly[:-1, 0], poly[:-1, 1]
    dx, dy = x2 - x1, y2 - y1
    L2 = dx * dx + dy * dy
    L2[L2 == 0] = 1e-12
    tt = np.clip(((px - x1) * dx + (py - y1) * dy) / L2, 0.0, 1.0)
    cx, cy = x1 + tt * dx, y1 + tt * dy
    d = np.hypot(px - cx, py - cy)
    k = int(np.argmin(d))
    return float(d[k]), (float(cx[k]), float(cy[k]))


class Rung:
    def __init__(self, level, polys):
        self.level = level
        self.polys = polys
        self.tree = None
        # merge all polylines into one array of segments for brute distance
        segs = []
        for poly in polys:
            segs.append(np.hstack([poly[:-1], poly[1:]]))
        self.segs = np.vstack(segs) if segs else np.zeros((0, 4))

    def dist(self, px, py):
        if len(self.segs) == 0:
            return float("inf"), (0.0, 0.0)
        x1, y1, x2, y2 = self.segs[:, 0], self.segs[:, 1], self.segs[:, 2], self.segs[:, 3]
        dx, dy = x2 - x1, y2 - y1
        L2 = dx * dx + dy * dy
        L2[L2 == 0] = 1e-12
        tt = np.clip(((px - x1) * dx + (py - y1) * dy) / L2, 0.0, 1.0)
        cx, cy = x1 + tt * dx, y1 + tt * dy
        d = np.hypot(px - cx, py - cy)
        k = int(np.argmin(d))
        return float(d[k]), (float(cx[k]), float(cy[k]))


def build_rungs(levels, max_depth=50.0):
    ls = sorted(l for l in levels if 0 < l <= max_depth)
    return [Rung(l, levels[l]) for l in ls], ls


def rung_vertices(rung):
    """Every polyline vertex of the rung (world coords) with its local link length."""
    pts = []
    for poly in rung.polys:
        d = np.hypot(np.diff(poly[:, 0]), np.diff(poly[:, 1]))
        for i in range(len(poly)):
            link = 0.0
            if i > 0:
                link = d[i - 1]
            elif i < len(poly) - 1:
                link = d[i]
            pts.append((poly[i, 0], poly[i, 1], link))
    return pts


# ---------------------------------------------------------------- Hermite overshoot meter
def hermite_profile(L1, L2, m0, m1, n=257):
    """Cubic Hermite p(t), p(0)=L1 (shallow), p(1)=L2 (deep), dz/dt = m0 at 0, m1 at 1.
    Returns (t_grid, p_grid, excursion_below_L1, excursion_above_L2, n_interior_extrema,
    relief_amplitude). relief_amplitude = max over interior extrema of the distance to the
    NEARER bracket edge, in metres: relief invented inside a bare strip even when the curve
    never leaves [L1, L2] (an invented S-wiggle draws false intermediate isobaths)."""
    D = L2 - L1
    # p(t) = L1 + m0 t + (3D - 2 m0 - m1) t^2 + (m0 + m1 - 2D) t^3
    c0, c1, c2, c3 = L1, m0, 3 * D - 2 * m0 - m1, m0 + m1 - 2 * D
    t = np.linspace(0.0, 1.0, n)
    p = c0 + c1 * t + c2 * t * t + c3 * t * t * t
    # interior extrema: p'(t)=0, quadratic
    a = 3 * c3
    b = 2 * c2
    roots = []
    if abs(a) > 1e-15:
        disc = b * b - 4 * a * c1
        if disc > 0:
            sq = math.sqrt(disc)
            roots = [(-b + sq) / (2 * a), (-b - sq) / (2 * a)]
    elif abs(b) > 1e-15:
        roots = [-c1 / b]
    ext = [r for r in roots if 1e-9 < r < 1 - 1e-9]
    pe = [c0 + c1 * r + c2 * r * r + c3 * r ** 3 for r in ext]
    lo = min([p.min()] + pe)
    hi = max([p.max()] + pe)
    relief = 0.0
    for v in pe:
        relief = max(relief, min(v - L1, L2 - v))
    return t, p, L1 - lo, hi - L2, len(ext), relief


def validate_meter():
    """Synthetic known-answer validation. Returns list of (case, ok, detail).
    Closed-form exact monotone region (m0, m1 >= 0), derived by hand (upward parabola p'):
      monotone iff m0+m1 <= 2D, or (3D-2m0-m1)^2 <= 3 m0 (m0+m1-2D).
    The FC box [0,3D]^2 is a conservative subset of it."""
    cases = []
    D = 10.0
    # truth-like: linear
    t, p, ebl, eab, ne, rf = hermite_profile(0, D, D, D)
    cases.append(("linear m=D,D", abs(ebl) < 1e-9 and abs(eab) < 1e-9 and ne == 0,
                  f"exc {ebl:.2e}/{eab:.2e}"))
    # FC region boundary: m0=3D, m1=0 must be exactly monotone (0 excursion)
    t, p, ebl, eab, ne, rf = hermite_profile(0, D, 3 * D, 0.0)
    cases.append(("FC edge m0=3D", abs(ebl) < 1e-9 and abs(eab) < 1e-9, f"exc {ebl:.2e}/{eab:.2e}"))
    t, p, ebl, eab, ne, rf = hermite_profile(0, D, 0.0, 3 * D)
    cases.append(("FC edge m1=3D", abs(ebl) < 1e-9 and abs(eab) < 1e-9, f"exc {ebl:.2e}/{eab:.2e}"))
    # corridor interior sweep: all of [0,3D]^2 (Fritsch-Carlson sufficient box)
    worst = 0.0
    for m0 in np.linspace(0, 3 * D, 31):
        for m1 in np.linspace(0, 3 * D, 31):
            _, _, ebl, eab, _, _ = hermite_profile(0, D, m0, m1)
            worst = max(worst, ebl, eab)
    cases.append(("FC corridor sweep 31x31", worst < 1e-6, f"worst exc {worst:.2e}"))
    # known overshoot: flat far end forces the steep near end outside the strip
    _, _, ebl, eab, _, _ = hermite_profile(0, D, 4 * D, 0.0)
    cases.append(("m0=4D,m1=0 overshoots", eab > 0.05, f"above {eab:.3f}"))
    _, _, ebl, eab, _, _ = hermite_profile(0, D, 6 * D, 0.0)
    cases.append(("m0=6D big overshoot", eab > 0.5, f"above {eab:.3f}"))
    _, _, ebl, eab, _, _ = hermite_profile(0, D, D, 6 * D)
    cases.append(("m1=6D overshoots", ebl > 0.5, f"below {ebl:.3f}"))
    # wrong-way slope dives below the shallow rung
    _, _, ebl, eab, _, _ = hermite_profile(0, D, -0.5 * D, D)
    cases.append(("wrong-way m0<0", ebl > 0.1, f"below {ebl:.3f}"))
    # (5D, D): no excursion (exact region allows it) but an invented S-wiggle mid-strip
    _, _, ebl, eab, ne, rf = hermite_profile(0, D, 5 * D, D)
    cases.append(("m0=5D,m1=D in-wiggle", ebl < 1e-9 and eab < 1e-9 and ne >= 1 and rf > 0.4,
                  f"exc 0/{eab:.2e}, n_ext {ne}, relief {rf:.3f}"))
    return cases


# ---------------------------------------------------------------- normal rules
# Evidence at a contour vertex of rung level L (depth, positive down):
#   d_sh, L_sh : width and level of the shallower neighbouring rung (or None)
#   d_dp, L_dp : width and level of the deeper neighbouring rung (or None)
#   del_sh     = (L - L_sh)/d_sh  average slope of the shallow strip (map units)
#   del_dp     = (L_dp - L)/d_dp  average slope of the deep strip
# A rule returns ONE map-unit slope s >= 0 at the vertex (the normal magnitude), or a pair
# (s_sh_strip, s_dp_strip) when the rule sets strip-specific slopes (power profile).

def r_harm(ev):
    """P1 tension path: harmonic mean of the two side secants (no cap)."""
    a, b = ev["del_sh"], ev["del_dp"]
    if a is None:
        a = b
    if b is None:
        b = a
    if a is None or b is None or a + b <= 0:
        return None
    return 2 * a * b / (a + b)


def r_harm_cap3(ev):
    """P1 + FC limiter: harmonic mean capped at 3x the flatter side secant (corridor)."""
    s = r_harm(ev)
    if s is None:
        return None
    a = ev["del_sh"] if ev["del_sh"] is not None else ev["del_dp"]
    b = ev["del_dp"] if ev["del_dp"] is not None else ev["del_sh"]
    return min(s, 3 * min(a, b))


def r_max_side(ev):
    """#216 QP spirit: the steeper side's secant."""
    a, b = ev["del_sh"], ev["del_dp"]
    if a is None:
        return b
    if b is None:
        return a
    return max(a, b)


def r_max_cap3(ev):
    """steeper side capped at the corridor (3x the flatter side)."""
    s = r_max_side(ev)
    a = ev["del_sh"] if ev["del_sh"] is not None else ev["del_dp"]
    b = ev["del_dp"] if ev["del_dp"] is not None else ev["del_sh"]
    if s is None or a is None or b is None:
        return s
    return min(s, 3 * min(a, b))


def r_harm_p3worst(ev):
    """P1 x P3 ceiling: harmonic mean x 2.5 (the plan-curvature modulation clamp upper end)."""
    s = r_harm(ev)
    return None if s is None else 2.5 * s


def r_flat_floor(ev, c=1.0):
    """Prompt example rule: a steep descent the chart ends on a flat floor must not carry its
    slope past the rung. Trigger: the deep side is markedly flatter (del_dp < del_sh).
    At the vertex the slope toward the DEEP strip is capped at c x the deep side's own secant."""
    a, b = ev["del_sh"], ev["del_dp"]
    if a is None or b is None:
        return r_harm_cap3(ev)
    s_harm = 2 * a * b / (a + b)
    if b < 0.4 * a:  # deep side markedly flatter: flat floor / shelf plain beyond the rung
        return min(s_harm, c * b)
    return min(s_harm, 3 * min(a, b))


def r_power(ev, p):
    """P2/P10 Dean profile in Hermite form: strip-specific end slopes from z^p-space linearity.
    m0 = (1/p) z1 (r^p - 1), m1 = (1/p) z2 (1 - r^{-p}), dimensionless (per strip width);
    map-unit: divide by the strip width."""
    out = {}
    a, b = ev["del_sh"], ev["del_dp"]
    if a is not None and ev["L_sh"] is not None:
        z1, z2, w = ev["L_sh"], ev["L"], ev["d_sh"]
        m0 = (z1 * ((z2 / z1) ** p - 1)) / p
        out["sh"] = m0 / w if w > 0 else None
    if b is not None and ev["L_dp"] is not None:
        z1, z2, w = ev["L"], ev["L_dp"], ev["d_dp"]
        m1 = (z2 * (1 - (z1 / z2) ** p)) / p
        out["dp"] = m1 / w if w > 0 else None
    return out if out else None


RULES = {
    "harm": ("P1 harmonic mean, uncapped", r_harm),
    "harm_cap3": ("P1 + FC corridor cap", r_harm_cap3),
    "max_side": ("steeper side (QP #216 spirit)", r_max_side),
    "max_cap3": ("steeper side + corridor cap", r_max_cap3),
    "harm_p3worst": ("harm x 2.5 (P3 ceiling)", r_harm_p3worst),
    "flat_floor_c1": ("flat-floor rule c=1", r_flat_floor),
    "power_p15": ("Dean power p=1.5", lambda ev: r_power(ev, 1.5)),
    "power_p17": ("Dean power p=1.7", lambda ev: r_power(ev, 1.7)),
}


def _edge_harm(ev, which="max"):
    a = ev.get(f"edge_sh_{which}")
    b = ev.get(f"edge_dp_{which}")
    if a is None:
        a = ev["del_sh"]
    if b is None:
        b = ev["del_dp"]
    if a is None or b is None or a + b <= 0:
        return None
    return 2 * a * b / (a + b)


def r_harm_edge(ev):
    """P1 as coded: MAX over TIN edges per side, then harmonic mean (no cap)."""
    return _edge_harm(ev, "max")


def r_harm_edge_cap(ev):
    """P1 as coded + FC corridor cap at 3x the flatter side SECANT."""
    s = r_harm_edge(ev)
    a, b = ev["del_sh"], ev["del_dp"]
    if s is None or a is None or b is None:
        return s
    return min(s, 3 * min(a, b))


def r_steeper_edge(ev):
    a = ev.get("edge_sh_max")
    b = ev.get("edge_dp_max")
    if a is None:
        return b
    if b is None:
        return a
    return max(a, b)


def r_steeper_edge_cap(ev):
    s = r_steeper_edge(ev)
    a, b = ev["del_sh"], ev["del_dp"]
    if s is None or a is None or b is None:
        return s
    return min(s, 3 * min(a, b))


def r_harm_edge_med(ev):
    """QP-accumulation-like evidence: median face slope per side, harmonic mean."""
    return _edge_harm(ev, "med")


EDGE_RULES = {
    "harm_edge": ("P1 as coded: max-edge harm, no cap", r_harm_edge),
    "harm_edge_cap": ("max-edge harm + corridor cap", r_harm_edge_cap),
    "steeper_edge": ("steeper max-edge (QP spirit)", r_steeper_edge),
    "steeper_edge_cap": ("steeper max-edge + corridor cap", r_steeper_edge_cap),
    "harm_edge_med": ("median-edge harm (QP accum-like)", r_harm_edge_med),
    "side_cap": ("per-side: min(edge_max_side, 3*del_side)", lambda ev: {
        "sh": (min(ev["edge_sh_max"] if ev.get("edge_sh_max") is not None else ev["del_sh"],
                   3.0 * ev["del_sh"]) if ev["del_sh"] is not None else None),
        "dp": (min(ev["edge_dp_max"] if ev.get("edge_dp_max") is not None else ev["del_dp"],
                   3.0 * ev["del_dp"]) if ev["del_dp"] is not None else None),
    }),
    "side_secant": ("per-side arrival tangent: del_side", lambda ev: {
        "sh": ev["del_sh"], "dp": ev["del_dp"]}),
}


# ---------------------------------------------------------------- vertex census
def vertex_edge_evidence(rows, rungs, snd, k=12):
    """TIN-edge-slope proxy at each contour vertex (what computeContourSlopes / QP face
    accumulation actually read): slopes to the k nearest TIN vertices (soundings + contour
    vertices of OTHER rungs; same-rung neighbours have ~0 slope and are included as the
    constrained path is). Records max and median slope per side."""
    # all TIN vertices: soundings + contour vertices (all rungs, dedup by rounded position)
    tin_pts = [(p[0], p[1], p[2]) for p in snd]
    for rung in rungs:
        for poly in rung.polys:
            for (x, y) in poly:
                tin_pts.append((x, y, float(rung.level)))
    tin = np.array(tin_pts)
    for ev in rows:
        px, py, L = ev["x"], ev["y"], ev["L"]
        dd = np.hypot(tin[:, 0] - px, tin[:, 1] - py)
        kk = min(k, len(tin))
        nb = np.argpartition(dd, kk - 1)[:kk]
        res = {}
        for side, sign in (("dp", +1.0), ("sh", -1.0)):
            sl = []
            for j in nb:
                d = max(float(dd[j]), 1.0)
                dz = sign * (tin[j, 2] - L)
                if dz > 1e-9:
                    sl.append(dz / d)
            res[f"edge_{side}_max"] = max(sl) if sl else None
            res[f"edge_{side}_med"] = float(np.median(sl)) if len(sl) >= 3 else None
        ev.update(res)
    return rows


def vertex_evidence(rungs, ls, snd, max_hop=3.0, snd_r=None):
    """For every vertex of every rung <= 50 m: adjacent-rung widths and secants, sounding support.
    max_hop: skip rungs whose nearest point is farther than max_hop x the local strip scale
    (a missing far rung is the 'chart ends the descent' case, kept as None)."""
    rows = []
    for k, rung in enumerate(rungs):
        L = rung.level
        sh_rung = rungs[k - 1] if k > 0 else None
        dp_rung = rungs[k + 1] if k + 1 < len(rungs) else None
        for (px, py, link) in rung_vertices(rung):
            ev = {"L": L, "x": px, "y": py, "link": link}
            for side, other in (("sh", sh_rung), ("dp", dp_rung)):
                if other is None:
                    ev[f"d_{side}"] = None
                    ev[f"L_{side}"] = None
                    ev[f"del_{side}"] = None
                else:
                    d, _ = other.dist(px, py)
                    if d < 0.5:  # rungs touch here (data junction, not a strip)
                        ev[f"d_{side}"] = None
                        ev[f"L_{side}"] = None
                        ev[f"del_{side}"] = None
                    else:
                        ev[f"d_{side}"] = d
                        ev[f"L_{side}"] = other.level
                        ev[f"del_{side}"] = (L - other.level) / d if side == "sh" else (other.level - L) / d
            # soundings: nearest on each side, steepest slope from vertex
            if len(snd):
                dd = np.hypot(snd[:, 0] - px, snd[:, 1] - py)
                near = dd < (snd_r if snd_r else 400.0)
                ev["n_snd"] = int(near.sum())
                if near.any():
                    z = snd[near, 2]
                    ddz = np.maximum(dd[near], 1.0)
                    slopes = np.abs(z - L) / ddz
                    deepm = z > L
                    ev["snd_dp_max"] = float(slopes[deepm].max()) if deepm.any() else None
                    ev["snd_sh_max"] = float(slopes[~deepm].max()) if (~deepm).any() else None
                else:
                    ev["snd_dp_max"] = None
                    ev["snd_sh_max"] = None
            else:
                ev["n_snd"] = 0
            rows.append(ev)
    return rows


def evaluate_census(rows, rules=None):
    """Per vertex, per rule: strip-specific Hermite excursion with the rule's slope at THIS end
    and the strip's own secant (Delta) at the opposite end. Single-end contribution census."""
    rules = rules or RULES
    out = []
    for ev in rows:
        for side in ("sh", "dp"):
            if ev[f"del_{side}"] is None:
                continue
            # the strip on this side: from vertex level L toward the neighbouring rung
            if side == "sh":
                L1, L2, w = ev["L_sh"], ev["L"], ev["d_sh"]
            else:
                L1, L2, w = ev["L"], ev["L_dp"], ev["d_dp"]
            D = L2 - L1
            for rname, (_, fn) in rules.items():
                r = fn(ev)
                m_map = None
                if isinstance(r, dict):
                    m_map = r.get(side)
                elif r is not None:
                    m_map = r
                if m_map is None:
                    continue
                if rname.endswith("_cap") or rname == "flat_floor_c1":
                    # corridor cap applies PER STRIP FED, always (also one-sided vertices)
                    m_map = min(m_map, 3.0 * ev[f"del_{side}"])
                m_dim = m_map * w  # dimensionless dz/dt across this strip
                _, _, ebl, eab, ne, rf = hermite_profile(L1, L2, m_dim, D)
                exc = max(ebl, eab)
                out.append({"rule": rname, "L": ev["L"], "side": side, "D": D, "w": w,
                            "x": ev["x"], "y": ev["y"], "n_snd": ev.get("n_snd", 0),
                            "del_this": ev[f"del_{side}"], "del_other": ev[f"del_{'dp' if side == 'sh' else 'sh'}"],
                            "m_map": m_map, "m_dim": m_dim, "exc": exc, "relief": rf, "n_ext": ne})
    return out


def situation_of(row):
    """Chart-readable situation class from the side secants (both present required)."""
    a, b = row.get("del_sh"), row.get("del_dp")
    if a is None or b is None:
        return "one_side"
    r = b / a if a > 0 else 0.0
    if r > 2.5:
        return "steep_shallow_vs_flat"  # rungs converge below: shelf-break-like rollover
    if r < 0.4:
        return "flat_shallow_vs_steep"  # steepening below
    return "uniform"


def summarize(census):
    by_rule = defaultdict(list)
    for c in census:
        by_rule[c["rule"]].append(c)
    print(f"{'rule':<16} {'n':>6} {'exc>0%':>7} {'p95':>8} {'max':>8} {'relP95':>8} {'slopeKeepMed':>13}")
    for rname, items in sorted(by_rule.items()):
        exc = np.array([c["exc"] for c in items])
        rel = np.array([c["relief"] for c in items])
        keep = np.array([c["m_dim"] / c["D"] if c["D"] > 0 else 0 for c in items])
        n_over = (exc > 1e-9).sum()
        print(f"{rname:<16} {len(items):>6} {100.0 * n_over / len(items):>6.1f}% "
              f"{np.percentile(exc, 95):>8.3f} {exc.max():>8.3f} {np.percentile(rel, 95):>8.3f} "
              f"{np.median(keep):>13.3f}")


def worst_sites(census, rows, k=12):
    """Top-k excursion sites with full evidence for plan inspection."""
    by_rule = defaultdict(list)
    idx = defaultdict(list)
    for i, r in enumerate(rows):
        for side in ("sh", "dp"):
            idx[(round(r["x"], 1), round(r["y"], 1), r["L"], side)].append(r)
    for c in census:
        if c["rule"] == "max_side" and c["exc"] > 1e-9:
            by_rule["max_side"].append(c)
    by_rule["max_side"].sort(key=lambda c: -c["exc"])
    out = []
    for c in by_rule["max_side"][:k]:
        out.append(c)
        print(f"  exc {c['exc']:>9.1f} m  L={c['L']:.0f} side={c['side']} D={c['D']:.0f} w={c['w']:.0f} "
              f"m_map={c['m_map']:.3f} del_this={c['del_this']:.4f} del_other={c['del_other']}")
    return out


def plot_site(chart, levels, snd, site, path, half=1500.0):
    """Plan view of one site: contours (level-labelled), soundings, the vertex."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    fig, ax = plt.subplots(figsize=(9, 9))
    for L, polys in sorted(levels.items()):
        if L > 200:
            continue
        for poly in polys:
            ax.plot(poly[:, 0], poly[:, 1], lw=0.8, label=f"L={L:.0f}")
        mid = polys[len(polys) // 2]
        ax.annotate(f"{L:.0f}", (mid[len(mid) // 2, 0], mid[len(mid) // 2, 1]), fontsize=7, color="grey")
    ax.scatter(snd[:, 0], snd[:, 1], s=4, c=snd[:, 2], cmap="viridis_r")
    ax.plot(site["x"], site["y"], "r*", ms=14)
    ax.set_title(f"L={site['L']:.0f} side={site['side']} exc={site['exc']:.1f} m "
                 f"w={site['w']:.0f} del_this={site['del_this']:.4f}")
    ax.set_aspect("equal")
    ax.legend(loc="upper right", fontsize=6)
    fig.savefig(path, dpi=110)
    plt.close(fig)


def main():
    chart = sys.argv[1] if len(sys.argv) > 1 else \
        "/home/localadm/projects/leadline/data-local/crossband_typed_194/GR4APP12.chart"
    mode = sys.argv[2] if len(sys.argv) > 2 else "all"
    if mode in ("all", "validate"):
        print("== meter validation (synthetic, known answers) ==")
        ok = True
        for name, good, detail in validate_meter():
            print(f"  [{'PASS' if good else 'FAIL'}] {name}: {detail}")
            ok = ok and good
        if not ok:
            sys.exit(2)
    if mode in ("all", "census", "worst", "edge"):
        levels, snd = parse_chart(chart)
        rungs, ls = build_rungs(levels, max_depth=50.0)
        print(f"== census {chart.split('/')[-1]}: rungs {ls}, soundings {len(snd)} ==")
        rows = vertex_evidence(rungs, ls, snd)
        # situation distribution
        sit = defaultdict(int)
        for r in rows:
            sit[situation_of(r)] += 1
        print("  situations:", dict(sit))
        census = evaluate_census(rows)
        summarize(census)
        # situation breakdown for the two most interesting rules
        for rname in ("harm", "max_side", "power_p15"):
            items = [c for c in census if c["rule"] == rname]
            # attach situation per vertex: rebuild by matching is expensive; approximate via L+side
            print(f"  -- {rname} by level --")
            bl = defaultdict(list)
            for c in items:
                bl[c["L"]].append(c["exc"])
            for L in sorted(bl):
                exc = np.array(bl[L])
                print(f"     L={L:>5.0f} n={len(exc):>5} over={100 * (exc > 1e-9).mean():>5.1f}% "
                      f"p95={np.percentile(exc, 95):>7.3f} max={exc.max():>7.3f}")
        if mode == "worst":
            tops = worst_sites(census, rows)
            if tops:
                import os
                os.makedirs("backlog/glm/227/scratch/sites", exist_ok=True)
                plot_site(chart, levels, snd, tops[0], "backlog/glm/227/scratch/sites/worst1.png")
                print("  plotted worst site -> backlog/glm/227/scratch/sites/worst1.png")
        if mode in ("edge", "worst"):
            print("== edge-evidence census (TIN max-edge slopes, k=12 proxy) ==")
            vertex_edge_evidence(rows, rungs, snd)
            edge_census = evaluate_census(rows, rules=EDGE_RULES)
            summarize(edge_census)
            # per-side keep for the edge rules: how much of the strip's own secant survives
            bl = defaultdict(list)
            for c in edge_census:
                bl[c["rule"]].append(c)
            for rname, items in sorted(bl.items()):
                exc = np.array([c["exc"] for c in items])
                over = exc > 1e-9
                if over.any():
                    worst = items[int(np.argmax(exc))]
                    print(f"  {rname}: worst site L={worst['L']:.0f} {worst['side']} "
                          f"exc={worst['exc']:.1f} m del_this={worst['del_this']:.4f} "
                          f"m_map={worst['m_map']:.3f} w={worst['w']:.0f}")


if __name__ == "__main__":
    main()


# ---------------------------------------------------------------- closed rings
def find_closed_rings(levels, max_depth=50.0):
    """Closed polylines per level (first==last point) that do not touch the chart bbox."""
    out = []
    allpts = [p for polys in levels.values() for poly in polys for p in poly]
    xmin, xmax = min(p[0] for p in allpts), max(p[0] for p in allpts)
    ymin, ymax = min(p[1] for p in allpts), max(p[1] for p in allpts)
    pad = 1e-6
    for L, polys in sorted(levels.items()):
        if not (0 < L <= max_depth):
            continue
        for poly in polys:
            if len(poly) < 4:
                continue
            closed = np.allclose(poly[0], poly[-1], atol=1e-6)
            touches = (poly[:, 0].min() <= xmin + pad or poly[:, 0].max() >= xmax - pad or
                       poly[:, 1].min() <= ymin + pad or poly[:, 1].max() >= ymax - pad)
            if closed and not touches:
                out.append((L, poly))
    return out


def ring_interior_stats(L, poly, snd):
    """Even-odd test: soundings strictly inside the ring; their depth vs the ring level."""
    from matplotlib.path import Path
    path = Path(poly)
    if len(snd) == 0:
        return 0, None, None
    inside = path.contains_points(snd[:, :2])
    n = int(inside.sum())
    if n == 0:
        return 0, None, None
    zs = snd[inside, 2]
    # ring interior direction: bank (shallower inside) or pit (deeper inside)?
    return n, float(zs.min()), float(zs.max())


def ring_census(chart):
    levels, snd = parse_chart(chart)
    rings = find_closed_rings(levels)
    print(f"== closed rings {chart.split('/')[-1]}: {len(rings)} rings <= 50 m ==")
    out = []
    for L, poly in rings:
        n, zmin, zmax = ring_interior_stats(L, poly, snd)
        # outer evidence: distance to the next outer rung (shallower for a bank, deeper for a pit)
        # decided by interior soundings; without them try both
        per = float(np.sum(np.hypot(np.diff(poly[:, 0]), np.diff(poly[:, 1]))))
        out.append({"L": L, "n_verts": len(poly) - 1, "perimeter": per, "n_snd": n,
                    "zmin_in": zmin, "zmax_in": zmax})
    by = defaultdict(int)
    for r in out:
        key = (r["n_snd"] == 0)
        by[key] += 1
    print(f"  rings with NO soundings inside: {by[True]} / {len(out)}")
    empty = [r for r in out if r["n_snd"] == 0]
    empty.sort(key=lambda r: -r["n_verts"])
    for r in empty[:10]:
        print(f"    L={r['L']:.0f} verts={r['n_verts']:>4} per={r['perimeter']:>8.0f} m")
    return out, levels, snd
