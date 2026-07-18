#!/usr/bin/env python3
"""SCALE-BAND SUBSET RATE (#127b go/no-go промер).

Does the IHO "ladder" hold in OUR ENC corpus? The ladder rule (S-4/S-67; Skopeliti 2020,
docs/refs/SCALE_BANDS_CROSS_SCALE_TRANSFER_DIGEST.md) says sounding generalization is elimination-
only: "any sounding portrayed on a smaller scale chart should also be depicted on larger scale
charts." So a coastal (band-3) chart's soundings should be a strict SUBSET of the harbour (band-5)
chart covering the same water — same position, same depth. If that holds, a prior learned on the
detailed chart has a defined relationship to the coarse one; if it does NOT (NOAA National Charting
Plan warns the legacy corpus was compiled independently across scales), the whole cross-band transfer
premise collapses and nothing downstream is worth building. This is the one number that decides it.

Reads RAW ENC lon/lat directly (like tools/enc_to_chart.py ingest) — NOT our .chart files, whose
per-chart local projection (enc_to_chart.py line 71: origin = each chart's own SW corner, scale =
each chart's own centre latitude) makes cross-chart coordinates meaningless (backlog #133/#134). This
measures in the source's own units, which is the only honest frame for a cross-chart question.

NO pipeline geometry is computed here (CLAUDE.md: Python reads/reports only) — this is a premise
measurement on raw input, deterministic, no RNG.

Usage: scale_band_subset.py <coarse-cell> <fine-cell>   e.g. US3CA14M US5CA13M
"""
import glob
import math
import sys

import numpy as np
import pyogrio
from shapely import get_coordinates


def enc_base(cell):
    m = glob.glob(f"data/enc/ENC_ROOT/{cell}/{cell}.000")
    return m[0] if m else None


def soundings(cell):
    """All SOUNDG points of a cell as (lon, lat, depth) — depth is the geometry Z (S-57 25D)."""
    path = enc_base(cell)
    if not path:
        sys.exit(f"no .000 base file for {cell}")
    df = pyogrio.read_dataframe(path, layer="SOUNDG")
    if len(df) == 0:
        return np.empty((0, 3))
    chunks = [get_coordinates(g, include_z=True) for g in df.geometry.values]
    return np.vstack([c for c in chunks if len(c)])


def metres_per_deg(lat):
    """Local metres-per-degree at latitude lat (lon shrinks by cos lat)."""
    return 111320.0 * math.cos(math.radians(lat)), 110540.0


def main():
    if len(sys.argv) < 3:
        sys.exit(f"usage: {sys.argv[0]} <coarse-cell> <fine-cell>   e.g. US3CA14M US5CA13M")
    coarse_cell, fine_cell = sys.argv[1], sys.argv[2]
    coarse = soundings(coarse_cell)
    fine = soundings(fine_cell)
    print(f"=== scale-band subset: coarse {coarse_cell} ({len(coarse)} pts) "
          f"vs fine {fine_cell} ({len(fine)} pts) ===")
    if len(coarse) == 0 or len(fine) == 0:
        sys.exit("one cell has no soundings")

    # Restrict the coarse soundings to the fine cell's footprint — only there can the ladder be tested.
    lo = fine[:, :2].min(axis=0)
    hi = fine[:, :2].max(axis=0)
    inside = coarse[(coarse[:, 0] >= lo[0]) & (coarse[:, 0] <= hi[0]) &
                    (coarse[:, 1] >= lo[1]) & (coarse[:, 1] <= hi[1])]
    print(f"coarse soundings inside the fine footprint: {len(inside)} of {len(coarse)}")
    if len(inside) == 0:
        sys.exit("no coarse soundings fall inside the fine cell — cells do not truly overlap")

    mx, my = metres_per_deg(float(fine[:, 1].mean()))
    matched = 0
    pos_res = []   # metres to the nearest fine sounding
    depth_res = []  # |depth diff| at that nearest fine sounding, for near-coincident positions
    for lon, lat, dep in inside:
        dxm = (fine[:, 0] - lon) * mx
        dym = (fine[:, 1] - lat) * my
        d2 = dxm * dxm + dym * dym
        j = int(np.argmin(d2))
        dist_m = math.sqrt(d2[j])
        pos_res.append(dist_m)
        # A ladder "same sounding" match: co-located (<= 5 m, well under any chart-scale separation)
        # AND same depth (<= 0.1 m; soundings may be rounded but not to a different value).
        if dist_m <= 5.0:
            ddep = abs(float(fine[j, 2]) - float(dep))
            depth_res.append(ddep)
            if ddep <= 0.1:
                matched += 1

    pos_res = np.array(pos_res)
    print(f"\nnearest-fine-sounding distance for each coarse point (metres):")
    for q in (50, 90, 100):
        print(f"  p{q:<3d} = {np.percentile(pos_res, q):8.1f} m")
    print(f"  min  = {pos_res.min():8.1f} m   (a true ladder subset => ~0 m for most)")
    co_located = int((pos_res <= 5.0).sum())
    print(f"\nco-located (<=5 m) coarse points: {co_located} of {len(inside)} "
          f"({100.0 * co_located / len(inside):.0f}%)")
    if depth_res:
        dr = np.array(depth_res)
        print(f"  of those, |depth diff|: median {np.median(dr):.2f} m, p90 {np.percentile(dr, 90):.2f} m, "
              f"max {dr.max():.2f} m")
    print(f"\n>>> SUBSET RATE (co-located AND depth-match): {matched} of {len(inside)} "
          f"= {100.0 * matched / len(inside):.0f}%   (ladder predicts ~100%)")


if __name__ == "__main__":
    main()
