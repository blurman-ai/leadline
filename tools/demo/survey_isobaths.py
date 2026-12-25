"""Position in plan of the isobaths of a surface against the isobaths of a survey (metres). Used by survey_check.py.

The rules, fixed before the first run:
  levels: every whole metre from 2 m, and the levels of the chart itself. The latter are the same lines in every surface,
  so they say how far the chart lies from the survey: the floor of the comparison;
  isobaths of the survey: level lines of its grid without smoothing; pieces shorter than 30 m are bedforms and are dropped;
  main measure, "miss": from each point of an isobath of the survey (every 5 m) to the nearest isobath of the surface of
  the same level. The surface has no gaps, so gaps of the survey do not spoil it. Cut at 100 m: farther means "no such isobath";
  reverse measure, "false": points of an isobath of the surface where the survey covers the whole circle of 10 m around
  and has no isobath of this level in it.
"""
import contourpy
import numpy as np
import shapely
from scipy.ndimage import distance_transform_edt
from scipy.spatial import cKDTree

FAR, SHORT, STEP, CIRCLE, BLOCK = 100.0, 30.0, 5.0, 10.0, 512


def level_segments(surface, level):
    """Exact level line of the piecewise linear surface over its water faces."""
    v, f, _ = surface
    t = v[f[f[:, 3] == 0][:, :3]]
    above = t[:, :, 2] > level + 1e-7  # a vertex on the level counts as shallow, so no face is flat on it
    ends, count = np.full((len(t), 2, 2), np.nan), np.zeros(len(t), int)
    for i, j in ((0, 1), (1, 2), (2, 0)):
        k = np.nonzero(above[:, i] != above[:, j])[0]
        a, b = t[k, i], t[k, j]
        s = np.clip((level - a[:, 2]) / (b[:, 2] - a[:, 2]), 0, 1)[:, None]
        ends[k, count[k]] = a[:, :2] + s * (b[:, :2] - a[:, :2])
        count[k] += 1
    return ends[count == 2]


def spread(lines, step):
    """Points every `step` metres along lines; each stands for about the same length."""
    lines = [l for l in lines if l.length > 0]
    out = [shapely.get_coordinates(shapely.line_interpolate_point(l, np.arange(step / 2, max(l.length, step * 0.51), step)))
           for l in lines]
    return np.concatenate(out) if out else np.empty((0, 2))


def survey_lines(survey, level):
    """Level lines of the grid, block by block where there is data; blocks share their edge nodes, so pieces join exactly."""
    lines, z = [], survey.depth
    for r in range(0, z.shape[0] - 1, BLOCK):
        for c in range(0, z.shape[1] - 1, BLOCK):
            part = z[r:r + BLOCK + 1, c:c + BLOCK + 1]
            above = part > level
            if above.any() and (part <= level).any():
                gen = contourpy.contour_generator(z=np.ma.masked_invalid(part), line_type="Separate")
                lines += [shapely.linestrings(l + [c, r]) for l in gen.lines(level) if len(l) > 1]
    whole = shapely.get_parts(shapely.line_merge(shapely.multilinestrings(lines))) if lines else []
    whole = shapely.transform(whole, lambda q: survey.origin + survey.step * q) if len(whole) else []
    return [l for l in whole if l.length >= SHORT]


def compare(chart, survey, surf, names, inside):
    """Rows (level, survey points, surface, miss of every point, number tested for "false", false)."""
    open_water = distance_transform_edt(np.isfinite(survey.depth)) * survey.step
    top = np.floor(np.nanquantile(survey.depth, 0.999))
    own = [lv for lv, _ in chart.c["contours"] if lv > 0]
    # the levels of the chart are taken from the chart: a bottom that is flat on such a level has no crossing to find
    drawn = {lv: np.array(ss, float).reshape(-1, 2, 2) / chart.k for lv, ss in chart.c["contours"] if lv > 0}
    rows = []
    for level in sorted({*map(float, range(2, int(top) + 1)), *own}):
        lines = survey_lines(survey, level)
        at = spread(lines, STEP)
        if len(at):
            at = at[inside(at)]
        if len(at) < 40:
            continue
        truth = cKDTree(spread(lines, 1.0))
        for name in names:
            seg = drawn[level] if level in drawn else level_segments(surf[name], level)
            seg = seg[np.hypot(*(seg[:, 0] - seg[:, 1]).T) > 0]
            if not len(seg):
                rows.append((level, at, name, np.full(len(at), FAR), 0, 0))
                continue
            line = shapely.linestrings(chart.to_survey(seg.reshape(-1, 2)).reshape(-1, 2, 2))
            # exact distance to the segments, not to points on them
            miss = np.full(len(at), FAR)
            q, _, d = (lambda r: (r[0][0], r[0][1], r[1]))(
                shapely.STRtree(line).query_nearest(shapely.points(at), max_distance=FAR, return_distance=True))
            miss[q] = d
            mine = shapely.get_coordinates(shapely.segmentize(shapely.line_merge(shapely.multilinestrings(line)), 1.0))
            i = np.rint((mine - survey.origin) / survey.step).astype(int)
            ok = ((i >= 0) & (i < survey.depth.shape[::-1])).all(1)
            mine, i = mine[ok], i[ok]
            mine = mine[open_water[i[:, 1], i[:, 0]] > CIRCLE]
            wrong = truth.query(mine)[0] > CIRCLE if len(mine) else np.zeros(0, bool)
            rows.append((level, at, name, miss, len(mine), int(wrong.sum())))
    return rows, own


def report(rows, own, names, gain, block_size):
    print("\nISOBATHS IN PLAN: distance from the isobath of the survey to the same isobath of the surface, m")
    print(f"  {'level':<7}{'survey km':>9}   " + "".join(f"{n:^30}" for n in names))
    print(f"  {'':<16}   " + "  median   p90  none  false  " * len(names))
    for level in sorted({r[0] for r in rows}):
        rs = [next(r for r in rows if r[0] == level and r[2] == n) for n in names]
        cells = "".join(f"{np.median(r[3]):8.1f}{np.quantile(r[3], 0.9):6.1f}{100 * (r[3] >= FAR).mean():5.0f}%"
                        f"{100 * r[5] / max(r[4], 1):6.0f}%  " for r in rs)
        print(f"  {level:<5g}{'*' if level in own else ' '} {len(rs[0][1]) * STEP / 1000:>9.1f}   {cells}")
    print("  * a level of the chart itself, one and the same line in all surfaces: how far the chart is from the survey")
    print(f"  none = no such isobath within {FAR:g} m; false = the survey has no such isobath within {CIRCLE:g} m, for sure")
    new = [r for r in rows if r[0] not in own]
    all_ = {n: np.concatenate([r[3] for r in new if r[2] == n]) for n in names}
    at = np.concatenate([r[1] for r in new if r[2] == names[0]])
    print("  ALL LEVELS THE CHART DOES NOT DRAW:")
    for n in names:
        tested, wrong = (sum(r[k] for r in new if r[2] == n) for k in (4, 5))
        m = all_[n]
        print(f"    {n:<7} median {np.median(m):5.1f}  p90 {np.quantile(m, 0.9):5.1f}  within 10 m {100 * (m < 10).mean():3.0f} %  "
              f"none {100 * (m >= FAR).mean():3.0f} %  false {100 * wrong / max(tested, 1):3.0f} % of {tested} m tested")
    block = np.floor(at / block_size).astype(int)
    for a, b in ((names[0], names[2]), (names[1], names[2])):
        g, lo, hi, k = gain(all_[a], all_[b], block)
        print(f"    mean distance of {b} less than of {a} by {g:+.1f} m, 95 % {lo:+.1f}..{hi:+.1f} ({k} blocks)")
