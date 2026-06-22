#!/ usr / bin / env python3
"""Реальная NOAA ENC (S-57 .000) → leadline sparse.chart. Читает DEPCNT (изобаты, VALDCO) и SOUNDG
(промеры, глубина в Z) через GDAL/pyogrio, проецирует lon/lat в локальный метрический целочисл. грид
(дециметры), пишет наш формат. ТОЛЬКО чтение/проекция — никакой геометрии densify.

Usage: OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" python3 tools/enc_to_chart.py <.000> <out.chart>
"""
import math
import sys

import numpy as np
import pyogrio

SCALE = 10.0  # грид-единиц на метр (дециметр) — точность 0.1 м, координаты целые


def main():
    src, out = sys.argv[1], sys.argv[2]
    dc = pyogrio.read_dataframe(src, layer="DEPCNT", columns=["VALDCO"])
    sg = pyogrio.read_dataframe(src, layer="SOUNDG")
    da = pyogrio.read_dataframe(src, layer="DEPARE", columns=["DRVAL1", "DRVAL2"])
    la = pyogrio.read_dataframe(src, layer="LNDARE")
    dc = dc[dc.VALDCO.notna()]

#общий bbox + локальная равнопромежуточная проекция(метры от центра)
    minx, miny, maxx, maxy = dc.total_bounds
    lat0 = math.radians((miny + maxy) / 2)
    mx = 111320.0 * math.cos(lat0)
    my = 111320.0

    def grid(lon, lat):
        return (round((lon - minx) * mx * SCALE), round((lat - miny) * my * SCALE))

#изобаты : группировать сегменты по уровню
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

#DEPARE : диапазон[DRVAL1, DRVAL2] + внешнее кольцо полигона как граничные сегменты.
#MultiPolygon->.geoms; пропускаем записи без DRVAL.
    depares = []
    for geom, lo, hi in zip(da.geometry, da.DRVAL1, da.DRVAL2):
        if geom is None or lo is None or hi is None:
            continue
        if not (np.isfinite(lo) and np.isfinite(hi)):
            continue
        polys = geom.geoms if geom.geom_type == "MultiPolygon" else [geom]
        for poly in polys:
#exterior + interior(дыры - острова) кольца в один список сегментов : even - odd ray - cast
#тогда сам исключает точки в дырах(иначе глубокая арея ложно накрывает мелкий островок).
            segs = []
            for ring in [poly.exterior, *poly.interiors]:
                g = [grid(x, y) for x, y in ring.coords]
                segs += [(a, b) for a, b in zip(g, g[1:]) if a != b]
            if segs:
                depares.append((float(lo), float(hi), segs))

#LNDARE : суша.Полигон(exterior + interior - дыры) → граничные сегменты, как DEPARE.
#Маска суши в продукте : над сушей глубину НЕ интерполируем(иначе чушь).
    lands = []
    for geom in la.geometry:
        if geom is None:
            continue
        polys = geom.geoms if geom.geom_type == "MultiPolygon" else [geom]
        for poly in polys:
            if poly.geom_type != "Polygon":
                continue
            segs = []
            for ring in [poly.exterior, *poly.interiors]:
                g = [grid(x, y) for x, y in ring.coords]
                segs += [(a, b) for a, b in zip(g, g[1:]) if a != b]
            if segs:
                lands.append(segs)

    with open(out, "w") as f:
        f.write("# leadline sparse chart v1 (real NOAA ENC)\n")
        f.write(f"META {SCALE:g} 0 0\n")
        ncs = 0
        for lvl, segs in sorted(by_level.items()):
            f.write(f"CONTOUR {lvl:g} {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")
            ncs += len(segs)
        pts = [(grid(p.x, p.y), float(p.z)) for p in sg.geometry if p is not None]
        f.write(f"SOUNDING {len(pts)}\n")
        for (x, y), d in pts:
            f.write(f"{x} {y} {d}\n")
        for lo, hi, segs in depares:
            f.write(f"DEPARE {lo:g} {hi:g} {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")
        for segs in lands:
            f.write(f"LAND {len(segs)}\n")
            for (ax, ay), (bx, by) in segs:
                f.write(f"{ax} {ay} {bx} {by}\n")

    print(f"wrote {out}: уровней={len(by_level)} ({sorted(by_level)}) сегментов={ncs} соундингов={len(pts)} "
          f"depare={len(depares)} land={len(lands)}")
    print(f"экстент грид: {round((maxx-minx)*mx*SCALE)} x {round((maxy-miny)*my*SCALE)} (дм)")


if __name__ == "__main__":
    main()
