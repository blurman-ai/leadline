#!/usr/bin/env python3
"""Качает батиметрические тайлы EMODnet (WCS, public) по сетке европейских морей, конвертирует elevation→
глубину и пишет метрический .grid (вход пайплайна). ТОЛЬКО загрузка/конвертация — никакой геометрии.
Фильтр: морские (мало суши), с вариацией глубин. Резюмируемо (пропускает готовые). Пишет manifest.

Usage: python3 tools/fetch_tiles.py <out_dir> <target_count>
"""
import math
import os
import socket
import sys
import time
import urllib.request

socket.setdefaulttimeout(45)  # urlretrieve иначе висит вечно на медленном тайле

import numpy as np
import rasterio

WCS = ("https://ows.emodnet-bathymetry.eu/wcs?service=WCS&version=2.0.1&request=GetCoverage"
       "&coverageId=emodnet__mean&subset=Lat({la0},{la1})&subset=Long({lo0},{lo1})&format=image/tiff")


def seeds():
    # сетка боксов по европейским морям; многие попадут на сушу/nodata — отфильтруем.
    out = []
    la = 34.0
    while la < 68.0:
        lo = -12.0
        while lo < 29.0:
            out.append((la, lo))
            lo += 2.0
        la += 1.3
    return out


def fetch(la, lo, box_la=0.12, box_lo=0.20, timeout=70):
    url = WCS.format(la0=la, la1=la + box_la, lo0=lo, lo1=lo + box_lo)
    path = f"/tmp/_tile_{os.getpid()}.tif"  # уникально per-process (иначе два инстанса портят файл)
    urllib.request.urlretrieve(url, path)
    with rasterio.open(path) as d:
        a = d.read(1).astype(float)
        res = d.res
    return a, res


def to_grid(elev, res, la):
    # depth = -elevation; маска суши/nodata
    elev = np.where(np.isfinite(elev), elev, 1e30)
    depth = -elev
    sea = depth > 2.0  # глубже 2 м — море
    if sea.mean() < 0.75:
        return None  # >25% суша/мелководье — пропуск
    if depth[sea].max() - depth[sea].min() < 5.0:
        return None  # плоско — неинтересно
    # засыпать редкие сухие/nodata ячейки ближайшим морским средним (чтобы grid был полон)
    fill = float(np.median(depth[sea]))
    depth = np.where(sea, depth, fill)
    dy = res[1] * 111320.0
    dx = res[0] * 111320.0 * math.cos(math.radians(la))
    return depth, dx, dy


def write_grid(path, depth, dx, dy):
    ny, nx = depth.shape
    with open(path, "w") as f:
        f.write(f"{nx} {ny} 0 0 {dx:.6f} {dy:.6f}\n")
        for j in range(ny):
            f.write(" ".join(f"{v:.4f}" for v in depth[j]) + "\n")


def main():
    out_dir, target = sys.argv[1], int(sys.argv[2])
    os.makedirs(out_dir, exist_ok=True)
    man = open(os.path.join(out_dir, "manifest.txt"), "a")
    have = len([n for n in os.listdir(out_dir) if n.endswith(".grid")])
    idx = have
    for (la, lo) in seeds():
        if idx >= target:
            break
        # имя по ЛОКАЦИИ (race-safe: одна локация → одно имя → дубль невозможен даже при многих инстансах)
        name = f"tile_{la:+06.2f}_{lo:+07.2f}.grid".replace("+", "p").replace("-", "m")
        path = os.path.join(out_dir, name)
        if os.path.exists(path):
            continue
        try:
            elev, res = fetch(la, lo)
            g = to_grid(elev, res, la)
            if g is None:
                print(f"skip la={la:.1f} lo={lo:.1f} (суша/плоско)", flush=True)
                continue
            depth, dx, dy = g
            write_grid(path, depth, dx, dy)
            line = (f"{name} la={la:.2f} lo={lo:.2f} nx={depth.shape[1]} ny={depth.shape[0]} "
                    f"depth={depth.min():.0f}..{depth.max():.0f}")
            man.write(line + "\n")
            man.flush()
            print("WROTE", line, flush=True)
            idx += 1
        except Exception as e:
            print(f"FAIL la={la:.1f} lo={lo:.1f}: {e}", flush=True)
        time.sleep(0.3)
    man.close()
    print(f"done: {idx} tiles in {out_dir}", flush=True)


if __name__ == "__main__":
    main()
