#!/usr/bin/env python3
"""Real NOAA ENC (S-57 .000) → leadline sparse.chart. Read DEPCNT (isobaths, VALDCO) and SOUNDG
(soundings, depth in Z) via GDAL/pyogrio, carry the source's OWN lon/lat integers (COMF=1e-7 deg)
shifted to zero and exact-integer-rescaled to near-isotropy — a one-to-one transfer (task 133), no
re-quantization. READ only — no densify geometry. Fails loudly if the transfer is not injective.

Usage: OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" \
  python3 tools/enc_to_chart.py [--metric-audit] <.000> <out.chart>
"""
import math
import os
import sys

import numpy as np
import pyogrio

from s57_slcons import is_hard_wall_slcons_part, is_open_pier_line, is_submerged_slcons

# ONE-TO-ONE ingest (task 133). S-57 stores coordinates as integers * 1e-7 deg (COMF). We carry THOSE
# integers, shifted to zero — no re-quantization, so the transfer is injective (distinct source vertices
# stay distinct) and every orient2d sign is the source's own. The old cm grid re-rounded on top of an
# already-quantized chart and still merged 31 vertices corpus-wide (#129 was a stopgap).
#
# lon/lat is anisotropic (1e-7 deg lat = 1.11 cm; lon = 1.11*cos(lat) cm), so we scale the axes by exact
# INTEGERS a/b ~ cos(lat0) to make the grid near-isotropic for Delaunay WHILE STAYING EXACT (integer
# multiply is injective, order-preserving). Bound: a*span_x, b*span_y <= kGridMax so inCircle is exact.
COMF = 1e7  # S-57 coordinate multiplication factor — verified exact on this corpus (STOP if not, below)
KGRIDMAX = 1 << 29  # grid.h: |coord| <= 2^29 keeps inCircle exact in __int128


def to_int(deg):
    """Recover the exact S-57 integer (deg / 1e-7). STOP if COMF != 1e7 — the design rests on it (§8)."""
    v = deg * COMF
    r = round(v)
    if abs(v - r) > 1e-3:
        sys.exit(f"COMF != 1e7 (|{deg}*1e7 - round| = {abs(v - r):.3g}) — task 133 rests on COMF=1e7, STOP")
    return r


def choose_rescale(span_x, span_y, cos_lat0):
    """Integers a,b with a/b ~ cos(lat0), a*span_x and b*span_y within kGridMax. Exact + injective."""
    amax = KGRIDMAX // max(span_x, 1)
    bmax = KGRIDMAX // max(span_y, 1)
    if amax < 1 or bmax < 1:
        sys.exit(f"span exceeds kGridMax at a=b=1 (spans {span_x} x {span_y}) — cannot ingest exactly, STOP")
    best = None
    for b in range(1, min(bmax, 20000) + 1):
        a = round(cos_lat0 * b)
        if 1 <= a <= amax:
            err = abs(a / b - cos_lat0)
            if best is None or err < best[0]:
                best = (err, a, b)
    return (best[1], best[2]) if best else (1, 1)


def iter_parts(geom, want):
    """Yield every part of `geom` whose geom_type is in `want`, descending into Multi* and
    GeometryCollection. S-57 DEPARE/LNDARE carry LineString / Point / GeometryCollection alongside
    Polygon (task 149) — callers decide which parts they can represent and skip the rest."""
    if geom is None:
        return
    t = geom.geom_type
    if t in want:
        yield geom
    elif t.startswith("Multi") or t == "GeometryCollection":
        for part in geom.geoms:
            yield from iter_parts(part, want)


class _Empty:
    """Stub for missing optional S-57 layer: empty columns — iteration yields zero rows.
    Many cells lack DRGARE/LNDARE/COALNE/SLCONS/DEPARE — normal, not an error."""

    geometry = []
    DRVAL1 = []
    DRVAL2 = []
    VALDCO = []
    CATSLC = []
    WATLEV = []
    HEIGHT = []
    VERLEN = []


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
    args = sys.argv[1:]
    metric_audit = "--metric-audit" in args
    if metric_audit:
        args.remove("--metric-audit")
    if len(args) != 2:
        sys.exit(__doc__)
    src, out = args[0], args[1]
    dc = read_opt(src, "DEPCNT", ["VALDCO"])  # isobaths if present; also convert DEPARE-only cells
    sg = read_opt(src, "SOUNDG")
    da = read_opt(src, "DEPARE", ["DRVAL1", "DRVAL2"])
    dr = read_opt(src, "DRGARE", ["DRVAL1", "DRVAL2"])
    la = read_opt(src, "LNDARE")
    co = read_opt(src, "COALNE")
    sl = read_opt(src, "SLCONS", ["CATSLC", "WATLEV", "HEIGHT", "VERLEN"])
    if len(dc.geometry):
        dc = dc[dc.VALDCO.notna()]

# Overall bbox: by DEPCNT if present (coord order unchanged — deterministic); else by DEPARE/land/
# soundings (DEPARE-only cell). Isobaths will be reconstructed by C++ restoreDepareIsobaths from DEPARE bounds.
    bounds = dc.total_bounds if len(dc.geometry) else union_bounds(da, dr, la, co, sl, sg)
    if bounds is None or not all(math.isfinite(v) for v in bounds):
        sys.exit(f"no geometry for projection: {src} (neither DEPCNT, nor DEPARE/LNDARE/COALNE/SOUNDG)")
    minx, miny, maxx, maxy = bounds
    lat0 = math.radians((miny + maxy) / 2)
    cos_lat0 = math.cos(lat0)
    lon0_int, lat0_int = to_int(minx), to_int(miny)
    span_x, span_y = to_int(maxx) - lon0_int, to_int(maxy) - lat0_int
    rx, ry = choose_rescale(span_x, span_y, cos_lat0)
    # World metres per grid unit are per-axis (equirectangular metric kept — the PROJECTION is task 134):
    # world_x = grid_x / rx * 1e-7 * (111320*cos_lat0)  ->  scaleX = grid units per metre = rx / (1e-7 * mx).
    mx, my = 111320.0 * cos_lat0, 111320.0
    scale_x, scale_y = rx / (1e-7 * mx), ry / (1e-7 * my)
    src_pts, grid_pts = set(), set()  # collapsed probe (§5): distinct source vs distinct grid vertices

    def grid(lon, lat):
        li, la = to_int(lon), to_int(lat)
        gx, gy = (li - lon0_int) * rx, (la - lat0_int) * ry
        src_pts.add((li, la))
        grid_pts.add((gx, gy))
        return (gx, gy)

# Isobaths: group segments by level
    by_level = {}
    for geom, lvl in zip(dc.geometry, dc.VALDCO):
        lines = iter_parts(geom, {"LineString"})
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
        # (NaN), so set upper strip bound to DRVAL1 (point = strip). Shares
        # DEPARE geometry while retaining its source object class. Non-polygon parts (task 149: Band 5 cells
        # store open DEPARE boundary LineStrings alongside polygons) are counted and
        # skipped: an open line cannot bound a depth range — write nothing we cannot defend.
        out = []
        skipped = 0
        for geom, lo, hi in zip(df.geometry, df.DRVAL1, df.DRVAL2):
            if geom is None or lo is None or not np.isfinite(lo):
                continue
            if hi is None or not np.isfinite(hi):
                if not drgare:
                    continue
                hi = lo  # DRGARE w/o DRVAL2: strip [DRVAL1, DRVAL1]
            for poly in iter_parts(geom, {"Polygon"}):
                segs = poly_segs(poly)
                if segs:
                    out.append((float(lo), float(hi), segs))
            skipped += sum(1 for _ in iter_parts(geom, {"LineString", "Point"}))
        return out, skipped

    depares, depare_skipped = read_depth_areas(da, drgare=False)
    drgares, drgare_skipped = read_depth_areas(dr, drgare=True)
    skipped_nonpolygon = depare_skipped + drgare_skipped

# LNDARE: land. Polygon (exterior + interior = holes) → boundary segments, like DEPARE.
# Land mask in product: do NOT interpolate depth over land (else nonsense). Points / lines
# in the layer (task 149, e.g. GR3CFQQK's 18 LNDARE points) carry no area to mask — skipped.
    lands = []
    land_skipped = 0
    for geom in la.geometry:
        polys = list(iter_parts(geom, {"Polygon"}))
        for poly in polys:
            segs = poly_segs(poly)
            if segs:
                lands.append(segs)
        if not polys:  # count unrepresentable geometry once per feature (task 149 visibility)
            land_skipped += sum(1 for _ in iter_parts(geom, {"LineString", "Point"}))

# COALNE/SLCONS: hard land/water break lines. The chart carries the source type; geometry never
# infers coastline from quay. Quay dry-side height uses HEIGHT, then VERLEN, then the author-approved
# 3 m default only when the feature carries neither.
    def line_parts(geom):
        for part in iter_parts(geom, {"LineString", "Polygon"}):
            rings = [part.exterior, *part.interiors] if part.geom_type == "Polygon" else [part]
            for ring in rings:
                pts = [grid(x, y) for x, y in ring.coords]
                pts = [p for i, p in enumerate(pts) if i == 0 or p != pts[i - 1]]
                if len(pts) >= 2:
                    yield part.geom_type, pts

    def quay_height(height, verlen):
        for value in (height, verlen):
            try:
                out = float(value)
                if math.isfinite(out):
                    return out
            except (TypeError, ValueError):
                pass
        return 3.0

    coastlines = []
    for geom in co.geometry:
        coastlines.extend((pts, "COASTLINE", 0.0) for _geom_type, pts in line_parts(geom))
    quays = []
    ignored_open_pier_rows = 0
    ignored_open_pier_lines = 0
    ignored_submerged_rows = 0
    ignored_submerged_lines = 0
    for geom, cat, watlev, height, verlen in zip(sl.geometry, sl.CATSLC, sl.WATLEV, sl.HEIGHT, sl.VERLEN):
        z = quay_height(height, verlen)
        ignored_in_row = 0
        submerged_in_row = 0
        for geom_type, pts in line_parts(geom):
            if is_submerged_slcons(watlev) and is_hard_wall_slcons_part(cat, geom_type):
                submerged_in_row += 1
                continue
            if is_open_pier_line(cat, geom_type):
                ignored_in_row += 1
                continue
            if is_hard_wall_slcons_part(cat, geom_type, watlev):
                quays.append((pts, "QUAY", z))
        ignored_open_pier_lines += ignored_in_row
        if ignored_in_row:
            ignored_open_pier_rows += 1
        ignored_submerged_lines += submerged_in_row
        if submerged_in_row:
            ignored_submerged_rows += 1
    walls = coastlines + quays

    with open(out, "w") as f:
        # Line 1 is ignored by readChart (consumed as the header) — carries the absolute
        # georeference for cross-band alignment (task 149): world_x = (lon - lon0)*mx exactly.
        f.write(f"# leadline sparse chart v1 (real ENC) GEOREF lon0={lon0_int} lat0={lat0_int} "
                f"mx={mx:.17g} my={my:.17g}\n")
        f.write(f"META {scale_x:.10g} {scale_y:.10g} 0 0\n")
        ncs = 0
        for lvl, segs in sorted(by_level.items()):
            f.write(f"CONTOUR {lvl:g} {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")
            ncs += len(segs)
        snds = [(grid(p.x, p.y), float(p.z))
                for g in sg.geometry for p in iter_parts(g, {"Point"})]
        f.write(f"SOUNDING {len(snds)}\n")
        for (x, y), d in snds:
            f.write(f"{x} {y} {d}\n")
        for kind, areas in (("DEPARE", depares), ("DRGARE", drgares)):
            for lo, hi, segs in areas:
                f.write(f"{kind} {lo:g} {hi:g} {len(segs)}\n")
                for (ax, ay), (bx, by) in segs:
                    f.write(f"{ax} {ay} {bx} {by}\n")
        for segs in lands:
            f.write(f"LAND {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")
        for pts, wall_type, dry_height in walls:
            f.write(f"WALL {wall_type} {dry_height:.17g} {len(pts)}\n")
            for x, y in pts:
                f.write(f"{x} {y}\n")

    collapsed = len(src_pts) - len(grid_pts)
    aniso = abs(scale_x - scale_y) / max(scale_x, scale_y)
    gx_max, gy_max = span_x * rx, span_y * ry
    print(f"wrote {out}: levels={len(by_level)} ({sorted(by_level)}) segments={ncs} soundings={len(snds)} "
          f"depare={len(depares)} (drgare={len(drgares)}) land={len(lands)} coalne={len(coastlines)} slcons={len(quays)} "
          f"ignored_open_pier(rows={ignored_open_pier_rows} lines={ignored_open_pier_lines}) "
          f"ignored_submerged_watlev3(rows={ignored_submerged_rows} lines={ignored_submerged_lines}) "
          f"skipped_nonpolygon(depare/land)={skipped_nonpolygon + land_skipped}")
    print(f"grid: native S-57 ints, rescale a/b={rx}/{ry} (cos_lat0={cos_lat0:.4f}), "
          f"scaleX={scale_x:.4g} scaleY={scale_y:.4g} grid/m, residual-aniso={100 * aniso:.2f}%, "
          f"extent {gx_max} x {gy_max} (kGridMax {KGRIDMAX})")
    # The task's whole invariant (§5): the transfer must be injective. This is not a tolerance, it's a count.
    print(f"collapsed={collapsed}  (distinct source vertices {len(src_pts)} -> distinct grid {len(grid_pts)})")
    if collapsed != 0:
        sys.exit(f"INJECTIVITY VIOLATED: {collapsed} source vertices merged — task 133 acceptance is collapsed=0, STOP")
    if gx_max > KGRIDMAX or gy_max > KGRIDMAX:
        sys.exit(f"grid extent {gx_max} x {gy_max} exceeds kGridMax {KGRIDMAX} — inCircle not exact, STOP")
    if metric_audit:
        from enc_metric_audit import Cell, audit_cell, audit_line  # optional diagnostic, task 134
        print(audit_line(audit_cell(Cell(os.path.basename(src), minx, miny, maxx, maxy, mx, my))))


if __name__ == "__main__":
    main()
