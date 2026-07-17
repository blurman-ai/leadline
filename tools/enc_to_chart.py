#!/ usr / bin / env python3
"""Real NOAA ENC (S-57 .000) → leadline sparse.chart. Read DEPCNT (isobaths, VALDCO) and SOUNDG
(soundings, depth in Z) via GDAL/pyogrio, project lon/lat to local metric integer grid
(centimeters), write our format. READ/project only — no densify geometry.

Usage: OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" python3 tools/enc_to_chart.py <.000> <out.chart>
"""
import math
import sys

import numpy as np
import pyogrio

# Centimetre grid. NOT a free parameter (task 129): at the old decimetre grid, round() moved chart
# vertices up to 5 cm and flipped them across features they legitimately only TOUCH in the ENC —
# manufacturing crossing constraints that the source does not contain (5 of 577 cells died in the CDT;
# proven against raw S-57 with exact rational arithmetic). Ceiling: coords must stay within kGridMax
# (2^29, grid.h) so inCircle is exact in __int128 — the widest cell (US3HA04M, ~655 km) reaches 6.5e7
# at cm and would overflow at mm. So cm is the finest uniform grid that keeps predicates exact.
SCALE = 100.0  # grid units per meter (centimeter) — 0.01 m precision, coords integer


class _Empty:
    """Stub for missing optional S-57 layer: empty .geometry/.DRVAL1/.DRVAL2 — iteration
    yields zero rows. Many cells lack DRGARE/LNDARE/COALNE/DEPARE — normal, not an error."""

    geometry = []
    DRVAL1 = []
    DRVAL2 = []
    VALDCO = []


def read_opt(src, layer, columns=None):
    """Optional layer: empty if missing (no crash). """
    try:
        return pyogrio.read_dataframe(src, layer=layer, columns=columns)
    except Exception:  # noqa: BLE001 — DataLayerError etc.: layer simply absent
        return _Empty()


def union_bounds(*dfs):
    """Union bbox (minx,miny,maxx,maxy) across available layers; None if no geometry."""
    boxes = [df.total_bounds for df in dfs if len(getattr(df, "geometry", []))]
    if not boxes:
        return None
    return (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))


def main():
    src, out = sys.argv[1], sys.argv[2]
    dc = read_opt(src, "DEPCNT", ["VALDCO"])  # isobaths if present; also convert DEPARE-only cells
    sg = read_opt(src, "SOUNDG")
    da = read_opt(src, "DEPARE", ["DRVAL1", "DRVAL2"])
    dr = read_opt(src, "DRGARE", ["DRVAL1", "DRVAL2"])
    la = read_opt(src, "LNDARE")
    co = read_opt(src, "COALNE")
    if len(dc.geometry):
        dc = dc[dc.VALDCO.notna()]

# Overall bbox: by DEPCNT if present (coord order unchanged — deterministic); else by DEPARE/land/
# soundings (DEPARE-only cell). Isobaths will be reconstructed by C++ contoursFromDepare from DEPARE bounds.
    bounds = dc.total_bounds if len(dc.geometry) else union_bounds(da, dr, la, co, sg)
    if bounds is None or not all(math.isfinite(v) for v in bounds):
        sys.exit(f"no geometry for projection: {src} (neither DEPCNT, nor DEPARE/LNDARE/COALNE/SOUNDG)")
    minx, miny, maxx, maxy = bounds
    lat0 = math.radians((miny + maxy) / 2)
    mx = 111320.0 * math.cos(lat0)
    my = 111320.0

    def grid(lon, lat):
        return (round((lon - minx) * mx * SCALE), round((lat - miny) * my * SCALE))

# Isobaths: group segments by level
    by_level = {}
    for geom, lvl in zip(dc.geometry, dc.VALDCO):
        if geom is None:
            continue
        lines = geom.geoms if geom.geom_type == "MultiLineString" else [geom]
        for ln in lines:
            xy = [grid(x, y) for x, y in ln.coords]
            segs = by_level.setdefault(round(float(lvl), 2), [])
            for a, b in zip(xy, xy[1:]):
                if a != b:
                    segs.append((a, b))

# DEPARE / DRGARE: range [DRVAL1, DRVAL2] + polygon rings as boundary segments.
# Exterior + interior (holes = islands) in one list: even-odd ray-cast itself excludes holes
# (else deep area falsely covers nested shallow island).
    def poly_segs(poly):
        segs = []
        for ring in [poly.exterior, *poly.interiors]:
            g = [grid(x, y) for x, y in ring.coords]
            segs += [(a, b) for a, b in zip(g, g[1:]) if a != b]
        return segs

    def read_depth_areas(df, drgare):
        # drgare = True: dredged area guarantees depth >= DRVAL1; DRVAL2 in ENC is empty
        # (NaN), so set upper strip bound to DRVAL1 (point = strip). Reuses
        # DEPARE machinery, no new block type.
        out = []
        for geom, lo, hi in zip(df.geometry, df.DRVAL1, df.DRVAL2):
            if geom is None or lo is None or not np.isfinite(lo):
                continue
            if hi is None or not np.isfinite(hi):
                if not drgare:
                    continue
                hi = lo  # DRGARE w/o DRVAL2: strip [DRVAL1, DRVAL1]
            polys = geom.geoms if geom.geom_type == "MultiPolygon" else [geom]
            for poly in polys:
                segs = poly_segs(poly)
                if segs:
                    out.append((float(lo), float(hi), segs))
        return out

    depares = read_depth_areas(da, drgare=False)
    drgares = read_depth_areas(dr, drgare=True)
    depares += drgares

# LNDARE: land. Polygon (exterior + interior = holes) → boundary segments, like DEPARE.
# Land mask in product: do NOT interpolate depth over land (else nonsense).
    lands = []
    for geom in la.geometry:
        if geom is None:
            continue
        polys = geom.geoms if geom.geom_type == "MultiPolygon" else [geom]
        for poly in polys:
            if poly.geom_type != "Polygon":
                continue
            segs = poly_segs(poly)
            if segs:
                lands.append(segs)

# COALNE: coastline as hard land/water break line. Our Wall is exactly a polyline-break,
# reuse it (walls and contours are handled downstream differently).
    coastlines = []
    for geom in co.geometry:
        if geom is None:
            continue
        lines = geom.geoms if geom.geom_type == "MultiLineString" else [geom]
        for ln in lines:
            pts = [grid(x, y) for x, y in ln.coords]
            pts = [p for i, p in enumerate(pts) if i == 0 or p != pts[i - 1]]
            if len(pts) >= 2:
                coastlines.append(pts)

    with open(out, "w") as f:
        f.write("# leadline sparse chart v1 (real NOAA ENC)\n")
        f.write(f"META {SCALE:g} 0 0\n")
        ncs = 0
        for lvl, segs in sorted(by_level.items()):
            f.write(f"CONTOUR {lvl:g} {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")
            ncs += len(segs)
        snds = [(grid(p.x, p.y), float(p.z)) for p in sg.geometry if p is not None]
        f.write(f"SOUNDING {len(snds)}\n")
        for (x, y), d in snds:
            f.write(f"{x} {y} {d}\n")
        for lo, hi, segs in depares:
            f.write(f"DEPARE {lo:g} {hi:g} {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")
        for segs in lands:
            f.write(f"LAND {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")
        for pts in coastlines:
            f.write(f"WALL {len(pts)}\n")
            for x, y in pts:
                f.write(f"{x} {y}\n")

    print(f"wrote {out}: levels={len(by_level)} ({sorted(by_level)}) segments={ncs} soundings={len(snds)} "
          f"depare={len(depares)} (drgare={len(drgares)}) land={len(lands)} coalne={len(coastlines)}")
    print(f"grid extent: {round((maxx-minx)*mx*SCALE)} x {round((maxy-miny)*my*SCALE)} (cm)")


if __name__ == "__main__":
    main()
