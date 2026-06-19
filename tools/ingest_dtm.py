#!/usr/bin/env python3
"""Ingest a real bathymetry GeoTIFF (EMODnet / GEBCO) into leadline truth.grid.

INGEST BOUNDARY ONLY (CLAUDE.md §4, BRIEF §4): reads the raster via rasterio
(bundled GDAL), converts elevation -> positive depth and lon/lat -> a local metric
frame, and writes the text grid the C++ pipeline consumes. No geometry logic here;
GDAL never reaches the geometry core.

Usage: ingest_dtm.py <in.tif> <out.grid>
"""
import math
import sys

import numpy as np
import rasterio


def main():
    src_path, out_path = sys.argv[1], sys.argv[2]
    ds = rasterio.open(src_path)
    elev = ds.read(1).astype("float64")
    if ds.nodata is not None:
        elev = np.where(elev == ds.nodata, np.nan, elev)

    depth = -elev  # EMODnet/GEBCO elevation: below sea level is negative -> depth positive down
    if np.isnan(depth).any():
        depth = np.where(np.isnan(depth), np.nanmax(depth), depth)  # rare for our tiles

    ny, nx = depth.shape
    b = ds.bounds  # left, bottom, right, top (degrees, EPSG:4326)
    lat0 = 0.5 * (b.bottom + b.top)
    m_per_deg_lat = 111320.0
    m_per_deg_lon = 111320.0 * math.cos(math.radians(lat0))
    dx = (b.right - b.left) / nx * m_per_deg_lon
    dy = (b.top - b.bottom) / ny * m_per_deg_lat

    depth = depth[::-1, :]  # raster row 0 is north; our grid j=0 is the south (y0) edge

    with open(out_path, "w") as f:
        f.write(f"{nx} {ny} 0 0 {dx:.6f} {dy:.6f}\n")
        for j in range(ny):
            f.write(" ".join(f"{depth[j, i]:.4f}" for i in range(nx)))
            f.write("\n")

    print(f"wrote {out_path}: {nx}x{ny}, depth {depth.min():.1f}..{depth.max():.1f} m, "
          f"cell {dx:.1f}x{dy:.1f} m (lat0={lat0:.3f})")


if __name__ == "__main__":
    main()
