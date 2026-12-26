#!/usr/bin/env python3
"""Ingest a NOAA ENC (S-57) cell into a leadline sparse.chart of REAL chart objects.

INGEST BOUNDARY ONLY (BRIEF §4, CLAUDE.md §4): reads DEPCNT / SOUNDG / DEPARE / COALNE / SLCONS
via pyogrio (bundled GDAL/OGR S-57 driver), projects lon/lat -> a local metric frame,
quantizes to the integer grid, and writes our sparse.chart. No geometry logic here;
S-57 object semantics come from the public IHO S-57 catalogue.

Usage: ingest_s57.py <cell.000> <out.chart> [scale] [minlon minlat maxlon maxlat]
"""
import math
import sys

import numpy as np
import pyogrio
import shapely

from s57_slcons import is_hard_wall_slcons_part, is_open_pier_line, is_submerged_slcons


def read_layer(path, layer, cols, bbox):
    _, _, geom, fields = pyogrio.raw.read(path, layer=layer, columns=cols, bbox=bbox)
    fmap = {c: np.asarray(fields[i]) for i, c in enumerate(cols)}
    geoms = [shapely.from_wkb(g) if g is not None else None for g in geom]
    return geoms, fmap


def lines_of(g):
    if g is None:
        return []
    t = g.geom_type
    if t == "LineString":
        return [list(g.coords)]
    if t == "MultiLineString":
        return [list(p.coords) for p in g.geoms]
    if t == "Polygon":
        return [list(g.exterior.coords)] + [list(r.coords) for r in g.interiors]
    if t == "MultiPolygon":
        out = []
        for poly in g.geoms:
            out += [list(poly.exterior.coords)] + [list(r.coords) for r in poly.interiors]
        return out
    return []


def points_of(g):
    if g is None:
        return []
    if g.geom_type == "Point":
        return [(g.x, g.y, g.z if g.has_z else 0.0)]
    if g.geom_type == "MultiPoint":
        return [(p.x, p.y, p.z if p.has_z else 0.0) for p in g.geoms]
    return []


def safe_float(v, default=0.0):
    try:
        f = float(v)
        return f if math.isfinite(f) else default
    except (TypeError, ValueError):
        return default


def main():
    path, out = sys.argv[1], sys.argv[2]
    scale = float(sys.argv[3]) if len(sys.argv) > 3 else 100.0
    bbox = None
    if len(sys.argv) >= 8:
        minlon, minlat, maxlon, maxlat = (float(x) for x in sys.argv[4:8])
        bbox = (minlon, maxlon, minlat, maxlat)  # GDAL raw.read bbox order: xmin,xmax,ymin,ymax

    depcnt, depf = read_layer(path, "DEPCNT", ["VALDCO"], bbox)
    soundg, _ = read_layer(path, "SOUNDG", ["RCID"], bbox)
    depare, darf = read_layer(path, "DEPARE", ["DRVAL1", "DRVAL2"], bbox)
    coalne, _coaf = read_layer(path, "COALNE", ["CATCOA"], bbox)
    slcons, slcf = read_layer(path, "SLCONS", ["CATSLC", "WATLEV", "HEIGHT", "VERLEN"], bbox)

    xs, ys = [], []
    for g in depcnt + depare:
        for line in lines_of(g):
            for (x, y, *_) in line:
                xs.append(x)
                ys.append(y)
    lon0, lat0 = min(xs), min(ys)
    latc = 0.5 * (min(ys) + max(ys))
    mlon, mlat = 111320.0 * math.cos(math.radians(latc)), 111320.0

    def to_grid(x, y):
        return int(round((x - lon0) * mlon * scale)), int(round((y - lat0) * mlat * scale))

    def segments(coords):
        gp = [to_grid(x, y) for (x, y, *_) in coords]
        return [(a[0], a[1], b[0], b[1]) for a, b in zip(gp, gp[1:]) if a != b]

    nc = ns = nd = nw = 0
    with open(out, "w") as f:
        f.write("# leadline sparse chart v1 (NOAA ENC S-57)\n")
        f.write(f"META {scale} 0 0\n")
        for g, val in zip(depcnt, depf["VALDCO"]):
            segs = [s for line in lines_of(g) for s in segments(line)]
            if segs:
                f.write(f"CONTOUR {safe_float(val)} {len(segs)}\n")
                f.writelines(f"{s[0]} {s[1]} {s[2]} {s[3]}\n" for s in segs)
                nc += 1
        pts = [(gx, gy, z) for g in soundg for (x, y, z) in points_of(g) for gx, gy in [to_grid(x, y)]]
        f.write(f"SOUNDING {len(pts)}\n")
        f.writelines(f"{p[0]} {p[1]} {p[2]}\n" for p in pts)
        ns = len(pts)
        for g, z1, z2 in zip(depare, darf["DRVAL1"], darf["DRVAL2"]):
            segs = [s for ring in lines_of(g) for s in segments(ring)]
            if segs:
                f.write(f"DEPARE {safe_float(z1)} {safe_float(z2)} {len(segs)}\n")
                f.writelines(f"{s[0]} {s[1]} {s[2]} {s[3]}\n" for s in segs)
                nd += 1
        for g in coalne:
            for line in lines_of(g):
                gp = [to_grid(x, y) for (x, y, *_) in line]
                if len(gp) >= 2:
                    f.write(f"WALL COASTLINE 0 {len(gp)}\n")
                    f.writelines(f"{p[0]} {p[1]}\n" for p in gp)
                    nw += 1
        ignored_open_pier_rows = 0
        ignored_open_pier_lines = 0
        ignored_submerged_rows = 0
        ignored_submerged_lines = 0
        for g, cat, watlev, height, verlen in zip(slcons, slcf["CATSLC"], slcf["WATLEV"],
                                                  slcf["HEIGHT"], slcf["VERLEN"]):
            geom_type = g.geom_type if g is not None else ""
            lines = lines_of(g)
            if is_submerged_slcons(watlev) and is_hard_wall_slcons_part(cat, geom_type):
                ignored_submerged_rows += 1
                ignored_submerged_lines += len(lines)
                continue
            if is_open_pier_line(cat, geom_type):
                ignored_open_pier_rows += 1
                ignored_open_pier_lines += len(lines)
                continue
            if not is_hard_wall_slcons_part(cat, geom_type, watlev):
                continue
            top = next((v for v in (safe_float(height, float("nan")), safe_float(verlen, float("nan")))
                        if math.isfinite(v)), 3.0)
            for line in lines:
                gp = [to_grid(x, y) for (x, y, *_) in line]
                if len(gp) >= 2:
                    f.write(f"WALL QUAY {top:.17g} {len(gp)}\n")
                    f.writelines(f"{p[0]} {p[1]}\n" for p in gp)
                    nw += 1

    print(f"wrote {out}: {nc} contours, {ns} soundings, {nd} DEPARE, {nw} walls "
          f"(origin {lon0:.4f},{lat0:.4f}; ignored_open_pier rows={ignored_open_pier_rows} "
          f"lines={ignored_open_pier_lines}; ignored_submerged_watlev3 rows={ignored_submerged_rows} "
          f"lines={ignored_submerged_lines})")


if __name__ == "__main__":
    main()
