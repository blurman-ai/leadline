"""Can the chart alone tell on which side of a channel the deepest water runs? (#265)

Everything the rules see comes from the ENC; the survey is only the answer. Rules and scores: backlog/claude/265/LEDGER.md.

usage: channel_side.py OUT.npz NAME YEAR CELL.000[,CELL.000 ...] SURVEY.bag [...]     soundings of YEAR and later are not used
       channel_side.py --score NAME.npz [...]
"""
import os
import re
import sys

import h5py
import numpy as np

os.environ["OGR_S57_OPTIONS"] = "SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON,RETURN_PRIMITIVES=OFF"
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from channel_sections import BEND, BETA, X, axes, interval, read, turn  # noqa: E402

OFF, MOVE, WINDOW, RATIO, COVER = 0.1, 0.2, 2.0, 1.5, 0.8
SIGNS = "SABGN"


def survey_crs(path):
    from pyproj import CRS
    with h5py.File(path, "r") as f:
        meta = b"".join(f["BAG_root/metadata"][:].tolist()).decode("utf8", "replace").replace("&quot;", '"')
    return CRS.from_wkt(next(w for w in re.findall(r">([^<]*CS\[[^<]*)<", meta) if not w.startswith("VERT")))


def paint(cells, crs, origin, cell, shape):
    """Upper limit of the charted depth area in every cell of the grid, NaN on land; dredged areas; soundings."""
    import pyogrio
    from PIL import Image, ImageDraw
    from pyproj import Transformer
    to = Transformer.from_crs(4326, crs, always_xy=True)
    flat = lambda ring: [tuple(q) for q in (np.column_stack(to.transform(*np.array(ring.coords)[:, :2].T)) - origin) / cell]  # noqa: E731,E501
    level, dredged, sounding, lines = Image.new("F", shape[::-1], -99.0), Image.new("L", shape[::-1], 0), [], set()
    for path in cells:
        have = {n for n, _ in pyogrio.list_layers(path)}
        areas = []
        for layer in ("DEPARE", "DRGARE"):
            if layer not in have:
                continue
            d = pyogrio.read_dataframe(path, layer=layer)
            for g, lo in zip(d.geometry, d.DRVAL1):
                if g is not None and np.isfinite(lo):
                    areas += [(p.area, p, float(lo), layer == "DRGARE") for p in getattr(g, "geoms", [g])
                              if p.geom_type == "Polygon"]
        for _, p, lo, dug in sorted(areas, key=lambda a: -a[0]):  # what lies in a hole is smaller and comes later
            for ring, value in [(p.exterior, lo)] + [(r, -99.0) for r in p.interiors]:
                q = flat(ring)
                ImageDraw.Draw(level).polygon(q, fill=value)
                ImageDraw.Draw(dredged).polygon(q, fill=int(dug and value > -99))
        if "DEPCNT" in have:
            lines |= {float(v) for v in pyogrio.read_dataframe(path, layer="DEPCNT").VALDCO.dropna()}
        if "SOUNDG" in have:
            d = pyogrio.read_dataframe(path, layer="SOUNDG")
            year = [int(str(s)[:4]) if str(s)[:4].isdigit() else 0 for s in d.get("SORDAT", [0] * len(d))]
            x, y = to.transform(d.geometry.x.values, d.geometry.y.values)
            sounding.append(np.column_stack([x - origin[0], y - origin[1], d.DEPTH.values, year]))
    return np.array(level), np.array(dredged) > 0, np.concatenate(sounding), sorted(v for v in lines if v > 0)


def at(grid, p, cell):
    i = np.floor(p / cell).astype(int)
    ok = ((i >= 0) & (i < grid.shape[::-1])).all(-1)
    out = np.full(p.shape[:-1], np.nan)
    out[ok] = grid[i[ok][:, 1], i[ok][:, 0]]
    return out


def collect(cells, path, year):
    depth, cell, origin = read(path)
    level, dredged, sounding, levels = paint(cells, survey_crs(path), origin, cell, depth.shape)
    print(f"  levels {levels}, soundings {len(sounding)}, dropped as of {year} or later {(sounding[:, 3] >= year).sum()}")
    sounding = sounding[sounding[:, 3] < year]
    rows = []
    for n, wall in enumerate(levels):
        below, above = (levels[n + 1] if n + 1 < len(levels) else np.inf), (levels[n - 1] if n else 0.0)
        for part, width, q, along in axes(level, cell, wall - 0.01):
            right = np.column_stack([along[:, 1], -along[:, 0]])
            reach = np.arange(0, 3 * width, cell / 2)
            side = [at(level, q[:, None] + way * reach[None, :, None] * right[:, None], cell) for way in (-1, 1)]
            wet = [np.nan_to_num(s, nan=-99) >= wall - 0.01 for s in side]
            end = np.array([np.where(w.all(1), 0, w.argmin(1)) for w in wet]) * cell / 2      # wall, left and right
            up = [np.nan_to_num(s, nan=-99) >= above - 0.01 for s in side]
            bank = np.array([np.where(u.all(1), 0, u.argmin(1)) for u in up]) * cell / 2      # the next shallower line
            # soundings of this trough: place along the axis and across it, 0 at the left wall and 1 at the right one
            gap = np.hypot(*(sounding[:, None, :2] - q[None]).transpose(2, 0, 1)) if len(sounding) else np.empty((0, 1))
            own = gap.argmin(1) if len(sounding) else np.zeros(0, int)
            lateral = ((sounding[:, :2] - q[own]) * right[own]).sum(1)
            across = (lateral + end[0, own]) / np.maximum(end.sum(0)[own], cell)
            use = (across > 0) & (across < 1) & (gap[np.arange(len(own)), own] < 1.5 * width) & (sounding[:, 2] >= wall)
            for j in range(10, len(q) - 10, 5):
                w = end[:, j].sum()
                if not end[:, j].all() or w < 4 * cell or w > 3 * width:
                    continue
                p = q[j] + (X[:, None] * w - end[0, j]) * right[j]
                z = at(depth, p, cell)
                good = np.isfinite(z)
                if good.mean() < COVER:
                    continue
                z = np.interp(X, X[good], z[good])
                if z.max() - wall < 1.0:
                    continue
                inner = at(level, p, cell) >= below - 0.01
                dug = at(dredged.astype(float), p, cell) > 0
                near = np.nonzero(use & (np.abs(own - j) * width / 10 <= WINDOW * width))[0]
                sign = dict.fromkeys(SIGNS, 0)
                deepest = np.nan
                if len(near):
                    k = near[np.lexsort((np.abs(own[near] - j), -sounding[near, 2]))[0]]
                    deepest = sounding[k, 2]
                    sign["S"] = said(across[k])
                gaps = bank[:, j] - end[:, j]
                if bank[:, j].all() and max(gaps) >= RATIO * max(min(gaps), cell):
                    sign["A"] = 1 if gaps[1] < gaps[0] else -1
                r = turn(q, j, 55, width / 10)
                if np.isfinite(r) and abs(r) / width < BEND:
                    sign["B"] = 1 if r > 0 else -1  # the axis turns left, the outer bank is on the right
                if dug.any() and not dug.all():
                    sign["G"] = said(X[dug].mean())
                if inner.any():
                    sign["N"] = said(X[inner].mean())
                rows.append(dict(wall=wall, nested=inner.mean() > 0.05, piece=n * 10**8 + part * 1000 + j // 100, w=w, z=z,
                                 chart=deepest, x=p.mean(0)[0] + origin[0], y=p.mean(0)[1] + origin[1], **sign))
    return rows


def said(x):
    return 0 if abs(x - 0.5) < OFF else int(np.sign(x - 0.5))


def shape(kind, move):
    """Section h on X with the deepest place moved by `move` (share of the width, + to the right)."""
    a = 0.5 - abs(move)
    near = 1 - X if move >= 0 else X
    if kind == "wedge":
        return np.minimum(near / a, (1 - near) / (1 - a))
    row = [np.interp(a, BETA[:, 0], BETA[:, k]) for k in range(1, 5)]
    pdf = lambda x, p, q: x**(p - 1) * (1 - x)**(q - 1)  # noqa: E731
    from scipy.special import beta
    return np.minimum(1, row[3] * (pdf(near, row[0], row[1]) / beta(row[0], row[1])
                                   + pdf(near, row[2], row[2]) / beta(row[2], row[2])))


def rules(d):
    s = {k: d[k].astype(int) for k in SIGNS}
    others = np.stack([s["S"], s["A"], s["G"]])
    agree = (others == s["B"]).any(0) & ~(others == -s["B"]).any(0)
    votes = others.sum(0) + s["B"]
    return {"S deepest sounding": s["S"], "A steep bank": s["A"], "B outer bank": s["B"], "G dredged area": s["G"],
            "N deeper isobath": s["N"], "T bend and a sign": np.where(agree, s["B"], 0),
            "M two votes": np.where(np.abs(votes) >= 2, np.sign(votes), 0)}


def effect(d, m, relief, said_by):
    """Change against the wedge in the middle where the rule speaks: error, and share deeper by more than 1 m."""
    print("\n  CHANGE AGAINST THE WEDGE IN THE MIDDLE where the rule speaks; minus = better; 95 % by pieces")
    for text, size in (("true depth", relief), ("depth of the charted sounding", d["chart"] - d["wall"])):
        for name in ("S deepest sounding", "T bend and a sign", "M two votes"):
            k = m & np.isfinite(size) & (size > 0) & (said_by[name] != 0)
            real = d["z"][k] - d["wall"][k, None]
            model = lambda kind, move: np.stack([shape(kind, move * v) for v in said_by[name][k]]) * size[k, None] - real  # noqa: E731,E501
            e = {"now": model("wedge", 0), "wedge": model("wedge", MOVE), "beta": model("beta", MOVE)}
            for a, b in (("now", "wedge"), ("now", "beta"), ("wedge", "beta")):
                far = (np.abs(e[b]) - np.abs(e[a])).mean(1)
                deep = 100 * ((e[b] > 1).mean(1) - (e[a] > 1).mean(1))
                where = d["place"][k]
                f, g = interval(far, d["piece"][k]), interval(deep, d["piece"][k])
                each = ", ".join(f"{p} {far[where == p].mean():+.2f} m {deep[where == p].mean():+.1f}" for p in np.unique(where))
                print(f"  {text}, {name}, {a} -> {b}: error {far.mean():+.2f} m ({f[0]:+.2f}..{f[1]:+.2f}), deeper by > 1 m "
                      f"{deep.mean():+.1f} points ({g[0]:+.1f}..{g[1]:+.1f}); {each}")


def score(paths):
    parts = []
    for n, path in enumerate(paths):
        d = dict(np.load(path))
        d["piece"] = d["piece"] + n * 10**12
        d["place"] = np.full(len(d["w"]), os.path.basename(path)[5:-4])
        parts.append(d)
    d = {k: np.concatenate([p[k] for p in parts]) for k in parts[0]}
    relief = d["z"].max(1) - d["wall"]
    h = (d["z"] - d["wall"][:, None]) / relief[:, None]
    low = h >= 0.9
    s = (low * X).sum(1) / low.sum(1) - 0.5
    truth = np.where(np.abs(s) > OFF, np.sign(s), 0).astype(int)
    said_by = rules(d)
    for title, m in (("INNERMOST TROUGHS", ~d["nested"]), ("A DEEPER ISOBATH INSIDE", d["nested"])):
        print(f"\n{title}: {m.sum()} sections, {len(np.unique(d['piece'][m]))} pieces; bed off the middle on "
              f"{100 * (truth[m] != 0).mean():.0f} %")
        print("  places: " + ", ".join(f"{p} {(m & (d['place'] == p)).sum()}" for p in np.unique(d["place"])))
        for name, side in said_by.items():
            k = m & (side != 0)
            if k.sum() < 10:
                continue
            hit = (truth * side)[k]
            lo, hi = interval(hit.astype(float), d["piece"][k])
            each = "; ".join(f"{p} {(hit[d['place'][k] == p] > 0).sum()}:{(hit[d['place'][k] == p] < 0).sum()}"
                             for p in np.unique(d["place"][k]))
            print(f"  {name:<20} speaks {100 * k.sum() / m.sum():3.0f} % ({len(np.unique(d['piece'][k]))} pieces)  right "
                  f"{100 * (hit > 0).mean():3.0f} %  middle {100 * (hit == 0).mean():3.0f} %  wrong "
                  f"{100 * (hit < 0).mean():3.0f} %  right-wrong {100 * hit.mean():+4.0f} ({100 * lo:+.0f}..{100 * hi:+.0f})"
                  f"   right:wrong by place {each}")
        if title.startswith("A"):
            continue
        effect(d, m, relief, said_by)
        for text, size in (("true depth", relief), ("depth of the charted sounding", d["chart"] - d["wall"])):
            ok = m & np.isfinite(size) & (size > 0)
            print(f"\n  COST, {text}, {ok.sum()} sections: mean error, m | deeper than the survey by > 1 m, %")
            print(f"  {'rule, sections':<38}{'wedge middle':>16}{'beta middle':>16}{'wedge moved':>16}{'beta moved':>16}")
            for name, side in said_by.items():
                for what, k in ((name, ok & (side != 0)), ("   side right", ok & (side * truth > 0)),
                                ("   bed in the middle", ok & (side != 0) & (truth == 0)),
                                ("   side wrong", ok & (side * truth < 0))):
                    if k.sum() < 10:
                        continue
                    text_ = ""
                    for kind, move in (("wedge", 0), ("beta", 0), ("wedge", MOVE), ("beta", MOVE)):
                        e = (np.stack([shape(kind, move * v) for v in side[k]]) * size[k, None]
                             - (d["z"][k] - d["wall"][k, None]))
                        text_ += f"{np.abs(e).mean():9.2f} {100 * (e > 1).mean():5.1f} "
                    print(f"  {what + ', ' + str(k.sum()):<38}{text_}")


def main():
    if sys.argv[1] == "--score":
        return score(sys.argv[2:])
    out, name, year, cells, *bags = sys.argv[1:]
    rows = []
    for n, bag in enumerate(bags):
        rows += [dict(r, piece=r["piece"] + n * 10**10) for r in collect(cells.split(","), bag, int(year))]
    print(f"{name}: {len(rows)} sections with an answer, {sum(not r['nested'] for r in rows)} in innermost troughs")
    if rows:
        np.savez_compressed(out, **{k: np.array([r[k] for r in rows]) for k in rows[0]})


if __name__ == "__main__":
    main()
