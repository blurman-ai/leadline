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


class _Empty:
    """Заглушка для ОТСУТСТВУЮЩЕГО опционального S-57 слоя: пустые .geometry/.DRVAL1/.DRVAL2 — итерации
    по нему дают ноль строк. Многие ячейки не содержат DRGARE/LNDARE/COALNE/DEPARE — это норма, не ошибка."""

    geometry = []
    DRVAL1 = []
    DRVAL2 = []
    VALDCO = []


def read_opt(src, layer, columns=None):
    """Опциональный слой: пусто, если его нет (а не краш всей конвертации)."""
    try:
        return pyogrio.read_dataframe(src, layer=layer, columns=columns)
    except Exception:  # noqa: BLE001 — DataLayerError и пр.: слой просто отсутствует
        return _Empty()


def union_bounds(*dfs):
    """Объединённый bbox (minx,miny,maxx,maxy) по доступным слоям; None, если геометрии нет."""
    boxes = [df.total_bounds for df in dfs if len(getattr(df, "geometry", []))]
    if not boxes:
        return None
    return (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))


def main():
    src, out = sys.argv[1], sys.argv[2]
    dc = read_opt(src, "DEPCNT", ["VALDCO"])  # изобаты: если есть; DEPARE-only ячейки тоже конвертируем
    sg = read_opt(src, "SOUNDG")
    da = read_opt(src, "DEPARE", ["DRVAL1", "DRVAL2"])
    dr = read_opt(src, "DRGARE", ["DRVAL1", "DRVAL2"])
    la = read_opt(src, "LNDARE")
    co = read_opt(src, "COALNE")
    if len(dc.geometry):
        dc = dc[dc.VALDCO.notna()]

#общий bbox: по DEPCNT, если есть (порядок координат неизменен — детерминизм); иначе по DEPARE/суше/
#промерам (DEPARE-only ячейка). Изобаты затем восстановит C++ contoursFromDepare из границ DEPARE.
    bounds = dc.total_bounds if len(dc.geometry) else union_bounds(da, dr, la, co, sg)
    if bounds is None or not all(math.isfinite(v) for v in bounds):
        sys.exit(f"нет геометрии для проекции: {src} (ни DEPCNT, ни DEPARE/LNDARE/COALNE/SOUNDG)")
    minx, miny, maxx, maxy = bounds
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

#DEPARE / DRGARE : диапазон[DRVAL1, DRVAL2] + кольца полигона как граничные сегменты.
#exterior + interior(дыры - острова) в один список : even - odd ray - cast сам исключает дыры
#(иначе глубокая арея ложно накрывает вложенный мелкий островок).
    def poly_segs(poly):
        segs = []
        for ring in [poly.exterior, *poly.interiors]:
            g = [grid(x, y) for x, y in ring.coords]
            segs += [(a, b) for a, b in zip(g, g[1:]) if a != b]
        return segs

    def read_depth_areas(df, drgare):
#drgare = True : драгированная арея гарантирует ГЛУБИНУ >= DRVAL1; DRVAL2 в ENC пуст
#(NaN), поэтому верхнюю границу полосы приравниваем DRVAL1(точка - полоса).Это переиспользует
#DEPARE - машинерию, не вводя нового типа блока.
        out = []
        for geom, lo, hi in zip(df.geometry, df.DRVAL1, df.DRVAL2):
            if geom is None or lo is None or not np.isfinite(lo):
                continue
            if hi is None or not np.isfinite(hi):
                if not drgare:
                    continue
                hi = lo  # DRGARE без DRVAL2: полоса [DRVAL1, DRVAL1]
            polys = geom.geoms if geom.geom_type == "MultiPolygon" else [geom]
            for poly in polys:
                segs = poly_segs(poly)
                if segs:
                    out.append((float(lo), float(hi), segs))
        return out

    depares = read_depth_areas(da, drgare=False)
    drgares = read_depth_areas(dr, drgare=True)
    depares += drgares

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
            segs = poly_segs(poly)
            if segs:
                lands.append(segs)

#COALNE : береговая линия как жёсткий land / water break - line.Наша Wall — ровно полилиния - разлом,
#переиспользуем её(стены и контуры обрабатываются вниз по пайплайну по - разному).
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

    print(f"wrote {out}: уровней={len(by_level)} ({sorted(by_level)}) сегментов={ncs} соундингов={len(snds)} "
          f"depare={len(depares)} (drgare={len(drgares)}) land={len(lands)} coalne={len(coastlines)}")
    print(f"экстент грид: {round((maxx-minx)*mx*SCALE)} x {round((maxy-miny)*my*SCALE)} (дм)")


if __name__ == "__main__":
    main()
