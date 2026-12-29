#!/usr/bin/env python3
"""Metric-distortion audit for real-ENC sparse charts (task 134).

The chart grid remains exact S-57 integers. This tool audits only the read-only interpretation of that
grid in metres: the legacy spherical equirectangular conversion written in GEOREF, WGS84 local meridian/
parallel derivatives at the cell mean latitude, and a local transverse-Mercator projection. Geodesic truth
and the projection come from the public PROJ executables (`geod` and `proj`); the diagnostic is optional
and never changes ingest output.
"""
import argparse
import itertools
import json
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import asdict, dataclass

COMF = 1e7
WGS84_A = 6378137.0
WGS84_F = 1.0 / 298.257223563
WGS84_E2 = WGS84_F * (2.0 - WGS84_F)


@dataclass
class Cell:
    name: str
    lon_min: float
    lat_min: float
    lon_max: float
    lat_max: float
    mx: float
    my: float

    @property
    def lon_mid(self):
        return 0.5 * (self.lon_min + self.lon_max)

    @property
    def lat_mid(self):
        return 0.5 * (self.lat_min + self.lat_max)


@dataclass
class ProbeRow:
    label: str
    geodesic_m: float
    model_m: float
    error_m: float
    error_pct: float


def _run(cmd, text):
    proc = subprocess.run(cmd, input=text, text=True, capture_output=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError(f"{' '.join(cmd)} failed ({proc.returncode}): {proc.stderr.strip()}")
    return proc.stdout


def require_proj():
    missing = [exe for exe in ("geod", "proj") if shutil.which(exe) is None]
    if missing:
        raise RuntimeError("metric audit needs PROJ executables missing from PATH: " + ", ".join(missing))


def geodesic_distances(pairs, ellps="WGS84", units=None):
    """Inverse geodesic distances by PROJ geod. Input rows are (lat1, lon1, lat2, lon2), degrees."""
    cmd = ["geod", f"+ellps={ellps}", "-I", "-f", "%.12f", "-F", "%.9f"]
    if units:
        cmd.append(f"+units={units}")
    text = "".join(f"{a[0]:.12f} {a[1]:.12f} {a[2]:.12f} {a[3]:.12f}\n" for a in pairs)
    lines = _run(cmd, text).splitlines()
    if len(lines) != len(pairs):
        raise RuntimeError(f"geod returned {len(lines)} rows for {len(pairs)} input pairs")
    return [float(line.split()[-1]) for line in lines]


def tmerc_points(points, lon0, lat0):
    """Forward project (lon, lat) degrees with a WGS84 transverse Mercator centred on the cell."""
    cmd = [
        "proj", "+proj=tmerc", f"+lon_0={lon0:.12f}", f"+lat_0={lat0:.12f}", "+k=1",
        "+x_0=0", "+y_0=0", "+ellps=WGS84", "+units=m", "-f", "%.9f"
    ]
    text = "".join(f"{lon:.12f} {lat:.12f}\n" for lon, lat in points)
    rows = []
    lines = _run(cmd, text).splitlines()
    if len(lines) != len(points):
        raise RuntimeError(f"proj returned {len(lines)} rows for {len(points)} input points")
    for line in lines:
        x, y = (float(v) for v in line.split()[:2])
        rows.append((x, y))
    return rows


def wgs84_axis_scales(lat_deg):
    """Metres per degree of longitude/latitude from WGS84 radii of curvature at lat_deg."""
    lat = math.radians(lat_deg)
    sin_lat = math.sin(lat)
    denom = math.sqrt(1.0 - WGS84_E2 * sin_lat * sin_lat)
    meridian_radius = WGS84_A * (1.0 - WGS84_E2) / denom**3
    prime_vertical = WGS84_A / denom
    return (math.pi / 180.0) * prime_vertical * math.cos(lat), (math.pi / 180.0) * meridian_radius


def _integer_prefix(tokens, count):
    try:
        return [int(v) for v in tokens[:count]]
    except ValueError:
        return None


def chart_path_for(path):
    """Audit the ingest artifact for a cell path; a .000 input resolves to its sibling .chart."""
    if not path.endswith(".000"):
        return path
    chart = path[:-4] + ".chart"
    if not os.path.exists(chart):
        raise ValueError(f"{path}: sibling .chart is missing; run enc_to_chart.py first")
    return chart


def _scan_contour_extent(path):
    """Min/max grid coordinates over CONTOUR blocks only.

    enc_to_chart.py chooses the ingest bbox from DEPCNT whenever contours exist. Other layers may extend outside it
    (negative or oversized grid coordinates are legitimate), so scanning every numeric line would measure
    the wrong cell.
    """
    in_contour = False
    min_x = min_y = max_x = max_y = None
    with open(path) as handle:
        for line in handle:
            tokens = line.split()
            if not tokens:
                continue
            if tokens[0] in {"CONTOUR", "SOUNDING", "DEPARE", "DRGARE", "LAND", "WALL", "META"}:
                in_contour = tokens[0] == "CONTOUR"
                continue
            if not in_contour or len(tokens) < 4:
                continue
            vals = _integer_prefix(tokens, 4)
            if vals is None:
                continue
            for x, y in ((vals[0], vals[1]), (vals[2], vals[3])):
                min_x = x if min_x is None else min(min_x, x)
                min_y = y if min_y is None else min(min_y, y)
                max_x = x if max_x is None else max(max_x, x)
                max_y = y if max_y is None else max(max_y, y)
    return min_x, min_y, max_x, max_y


def read_chart_cell(path):
    """Recover the GEOREF conversion and charted bbox from a one-to-one sparse.chart."""
    with open(path) as handle:
        header = handle.readline()
        meta = handle.readline().split()
    match = re.search(r"GEOREF lon0=(-?\d+) lat0=(-?\d+) mx=([0-9.eE+-]+) my=([0-9.eE+-]+)", header)
    if not match or len(meta) < 5 or meta[0] != "META":
        raise ValueError(f"{path}: missing GEOREF or per-axis META; reconvert with current enc_to_chart.py")
    lon0, lat0 = int(match.group(1)), int(match.group(2))
    mx, my = float(match.group(3)), float(match.group(4))
    scale_x, scale_y = float(meta[1]), float(meta[2])
    rx_float, ry_float = scale_x * 1e-7 * mx, scale_y * 1e-7 * my
    rx, ry = round(rx_float), round(ry_float)
    if min(rx, ry) < 1 or max(abs(rx_float - rx), abs(ry_float - ry)) > 1e-5:
        raise ValueError(
            f"{path}: cannot recover integer rescale rx/ry ({rx_float}, {ry_float})")

    min_x, min_y, max_x, max_y = _scan_contour_extent(path)
    if min_x is None:
        raise ValueError(f"{path}: no CONTOUR geometry; standalone bbox recovery is unsafe for a DEPARE-only chart — "
                         "use enc_to_chart.py --metric-audit at ingest time")
    if min_x != 0 or min_y != 0 or max_x <= 0 or max_y <= 0 or max_x % rx or max_y % ry:
        raise ValueError(f"{path}: bad contour extent/rescale min=({min_x},{min_y}) max=({max_x},{max_y}), "
                         f"rx/ry=({rx},{ry})")
    cell = Cell(os.path.basename(path), lon0 / COMF, lat0 / COMF,
                (lon0 + max_x // rx) / COMF, (lat0 + max_y // ry) / COMF, mx, my)
    _check_current_georef(path, cell)
    return cell


def _check_current_georef(path, cell):
    expected_mx = 111320.0 * math.cos(math.radians(cell.lat_mid))
    if abs(cell.mx - expected_mx) > 1e-5 or abs(cell.my - 111320.0) > 1e-9:
        raise ValueError(f"{path}: GEOREF mx/my inconsistent with recovered contour bbox "
                         f"(mx {cell.mx} vs {expected_mx}, my {cell.my})")


def _lattice(cell, divisions):
    points = []
    for iy in range(divisions + 1):
        lat = cell.lat_min + (cell.lat_max - cell.lat_min) * iy / divisions
        for ix in range(divisions + 1):
            lon = cell.lon_min + (cell.lon_max - cell.lon_min) * ix / divisions
            points.append((lon, lat))
    return points


def _rows_for(pairs, truth, xy):
    rows = []
    for (p1, p2), distance in zip(pairs, truth):
        x1, y1 = xy[p1[0], p1[1]]
        x2, y2 = xy[p2[0], p2[1]]
        model = math.hypot(x2 - x1, y2 - y1)
        error = model - distance
        rows.append(ProbeRow(_pair_label(p1, p2), distance, model, error, 100.0 * error / distance))
    return rows


def _pair_label(p1, p2):
    return f"({p1[0]:.7f},{p1[1]:.7f})->({p2[0]:.7f},{p2[1]:.7f})"


def _candidate_xy(cell, points):
    current = {(lon, lat): ((lon - cell.lon_min) * cell.mx, (lat - cell.lat_min) * cell.my)
               for lon, lat in points}
    dmx, dmy = wgs84_axis_scales(cell.lat_mid)
    derivative = {(lon, lat): ((lon - cell.lon_min) * dmx, (lat - cell.lat_min) * dmy)
                  for lon, lat in points}
    projected = tmerc_points(points, cell.lon_mid, cell.lat_mid)
    tmerc = {point: xy for point, xy in zip(points, projected)}
    return {"current_equirectangular": current, "wgs84_axis_derivatives": derivative, "local_tmerc": tmerc}


def _span_probes(cell):
    sw = (cell.lon_min, cell.lat_min)
    se = (cell.lon_max, cell.lat_min)
    ne = (cell.lon_max, cell.lat_max)
    nw = (cell.lon_min, cell.lat_max)
    return [("south_edge", sw, se), ("east_edge", se, ne), ("north_edge", nw, ne),
            ("west_edge", sw, nw), ("diagonal_sw_ne", sw, ne), ("diagonal_nw_se", nw, se)]


def audit_cell(cell, divisions=16):
    require_proj()
    points = _lattice(cell, divisions)
    indexed = list(itertools.combinations(points, 2))
    truth = geodesic_distances([(p1[1], p1[0], p2[1], p2[0]) for p1, p2 in indexed])
    candidates = _candidate_xy(cell, points)
    spans = _span_probes(cell)
    span_truth = geodesic_distances([(p1[1], p1[0], p2[1], p2[0]) for _, p1, p2 in spans])
    out = {
        "cell": asdict(cell),
        "bbox": {"lon_span_deg": cell.lon_max - cell.lon_min, "lat_span_deg": cell.lat_max - cell.lat_min,
                 "lat_mid": cell.lat_mid},
        "lattice_divisions": divisions,
        "lattice_pair_count": len(indexed),
        "method": {"geodesic": "PROJ geod +ellps=WGS84 inverse (Karney/GeographicLib)",
                   "local_projection": "PROJ +proj=tmerc, WGS84, cell-centred, k0=1"},
        "candidates": {},
    }
    for name, xy in candidates.items():
        out["candidates"][name] = _candidate_result(indexed, truth, xy, spans, span_truth)
    return out


def _candidate_result(indexed, truth, xy, spans, span_truth):
    rows = _rows_for(indexed, truth, xy)
    worst = max(rows, key=lambda row: abs(row.error_m))
    worst_rel = max(rows, key=lambda row: abs(row.error_pct))
    span_rows = _rows_for([(p1, p2) for _, p1, p2 in spans], span_truth, dict(xy))
    for spec, row in zip(spans, span_rows):
        row.label = spec[0]
    return {
        "worst_abs": asdict(worst),
        "worst_rel": asdict(worst_rel),
        "max_positive_m": max(row.error_m for row in rows),
        "max_negative_m": min(row.error_m for row in rows),
        "spans": [asdict(row) for row in span_rows],
    }


def fmt_metres(value):
    if abs(value) < 0.01:
        return f"{value * 1000.0:+.2f} mm"
    return f"{value:+.3f} m"


def audit_line(result):
    parts = []
    for name, data in result["candidates"].items():
        worst = data["worst_abs"]
        parts.append(f"{name}: worst {fmt_metres(worst['error_m'])} ({worst['error_pct']:+.4f}%)")
    return f"metric-audit {result['cell']['name']}: " + "; ".join(parts)


def markdown_report(results):
    divisions = results[0]["lattice_divisions"] if results else 0
    pair_count = results[0]["lattice_pair_count"] if results else 0
    lines = [
        f"Dense lattice: {divisions} divisions/axis ({pair_count} point pairs per cell); "
        "full bbox edges/diagonals are reported separately.",
        "",
        "| cell | lat mid | span lon×lat (deg) | geodesic W×H (km) | current worst sampled | "
        "WGS84-axis worst sampled | local-TM worst sampled |",
        "|---|---:|---:|---:|---:|---:|---:|",
    ]
    for result in results:
        cell = result["cell"]
        bbox = result["bbox"]
        cols = []
        for name in ("current_equirectangular", "wgs84_axis_derivatives", "local_tmerc"):
            worst = result["candidates"][name]["worst_abs"]
            cols.append(f"{fmt_metres(worst['error_m'])} ({worst['error_pct']:+.4f}%)")
        spans = result["candidates"]["current_equirectangular"]["spans"]
        width_km = 0.5 * (spans[0]["geodesic_m"] + spans[2]["geodesic_m"]) / 1000.0
        height_km = 0.5 * (spans[1]["geodesic_m"] + spans[3]["geodesic_m"]) / 1000.0
        lines.append(f"| {cell['name']} | {bbox['lat_mid']:.4f} | "
                     f"{bbox['lon_span_deg']:.4f}×{bbox['lat_span_deg']:.4f} | {width_km:.1f}×{height_km:.1f} | "
                     + " | ".join(cols) + " |")
    lines.extend(_worst_summary_lines(results))
    lines.extend(_worst_span_lines(results))
    return "\n".join(lines)


def _worst_summary_lines(results):
    lines = ["", "Worst cell per candidate (dense-lattice absolute signed deviation):"]
    for name in ("current_equirectangular", "wgs84_axis_derivatives", "local_tmerc"):
        result = max(results, key=lambda r: abs(r["candidates"][name]["worst_abs"]["error_m"]))
        worst = result["candidates"][name]["worst_abs"]
        lines.append(f"- **{name}**: `{result['cell']['name']}` {fmt_metres(worst['error_m'])} "
                     f"({worst['error_pct']:+.4f}%) at `{worst['label']}`")
    return lines


def _worst_span_lines(results):
    names = ("current_equirectangular", "wgs84_axis_derivatives", "local_tmerc")
    worst_cell = max(results, key=lambda r: abs(r["candidates"]["current_equirectangular"]["worst_abs"]["error_m"]))
    lines = ["", f"Required bbox span detail for worst current cell `{worst_cell['cell']['name']}`:",
             "| probe | current | WGS84-axis derivatives | local transverse Mercator |",
             "|---|---:|---:|---:|"]
    spans = worst_cell["candidates"]["current_equirectangular"]["spans"]
    for i, span in enumerate(spans):
        cols = []
        for name in names:
            row = worst_cell["candidates"][name]["spans"][i]
            cols.append(f"{fmt_metres(row['error_m'])} ({row['error_pct']:+.4f}%)")
        lines.append(f"| {span['label']} | " + " | ".join(cols) + " |")
    return lines


def self_test():
    require_proj()
    boston = (42.25, -(71 + 7 / 60))
    portland = (45 + 31 / 60, -(123 + 41 / 60))
    miles = geodesic_distances([(*boston, *portland)], ellps="clrk66", units="us-mi")[0]
    if abs(miles - 2587.504) > 0.001:
        raise AssertionError(f"PROJ documented Boston-Portland oracle mismatch: {miles}")
    x_scale, y_scale = wgs84_axis_scales(0.0)
    if abs(x_scale - 111319.490793) > 1e-5 or abs(y_scale - 110574.27582159435) > 1e-8:
        raise AssertionError(f"WGS84 axis derivative self-test failed: {x_scale}, {y_scale}")
    with tempfile.NamedTemporaryFile("w", suffix=".chart") as fixture:
        mx = 111320.0 * math.cos(math.radians(20.00001))
        scale_x, scale_y = 1.0 / (1e-7 * mx), 1.0 / (1e-7 * 111320.0)
        fixture.write("# leadline sparse chart v1 (real ENC) GEOREF lon0=100000000 lat0=200000000 "
                      f"mx={mx:.17g} my=111320\n")
        fixture.write(f"META {scale_x:.10g} {scale_y:.10g} 0 0\nCONTOUR 10 1\n0 0 100 200\nSOUNDING 1\n100 200 10\n")
        fixture.flush()
        cell = read_chart_cell(fixture.name)
    expected = (10.0, 20.0, 10.00001, 20.00002)
    got = (cell.lon_min, cell.lat_min, cell.lon_max, cell.lat_max)
    if max(abs(a - b) for a, b in zip(expected, got)) > 1e-12:
        raise AssertionError(f"chart-cell recovery self-test failed: {got}")
    print("enc_metric_audit self-test: OK")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("charts", nargs="*", help="sparse.chart files, or .000 cells with a sibling .chart")
    parser.add_argument("--lattice", type=int, default=16, help="inclusive lattice divisions per axis (default 16)")
    parser.add_argument("--json", action="store_true", help="emit machine-readable JSON instead of Markdown")
    parser.add_argument("--self-test", action="store_true", help="run parser/geodesy fixture checks and exit")
    args = parser.parse_args(argv)
    if args.self_test:
        self_test()
        return 0
    if not args.charts:
        parser.error("at least one .chart path is required (or --self-test)")
    if args.lattice < 2:
        parser.error("--lattice must be >= 2")
    results = [audit_cell(read_chart_cell(chart_path_for(path)), args.lattice) for path in args.charts]
    if args.json:
        print(json.dumps(results, indent=2, sort_keys=True))
    else:
        print(markdown_report(results))
    return 0


if __name__ == "__main__":
    sys.exit(main())
