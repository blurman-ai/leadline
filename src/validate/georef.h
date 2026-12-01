#pragma once

#include <cstdio>
#include <fstream>
#include <string>

namespace leadline
{

// Absolute georeference carried in a chart's FIRST line (written by tools/enc_to_chart.py since
// task 149; readChart consumes the line as an ignored header): world_x = (lon_deg - lon0) * mx.
// lon0/lat0 are the cell's S-57 integer degrees (deg * 1e7), mx/my are metres per degree.
struct ChartGeoref
{
  double lon0 = 0.0;
  double lat0 = 0.0;
  double mx = 0.0;
  double my = 0.0;
};

// Parse the first line of `path`; false when the chart predates the GEOREF header.
inline bool readChartGeoref(const std::string &path, ChartGeoref &g)
{
  std::ifstream in(path);
  std::string line;
  if (!std::getline(in, line))
  {
    return false;
  }
  const std::size_t pos = line.find("GEOREF");
  if (pos == std::string::npos)
  {
    return false;
  }
  return std::sscanf(line.c_str() + pos, "GEOREF lon0=%lf lat0=%lf mx=%lf my=%lf", &g.lon0, &g.lat0, &g.mx, &g.my) == 4;
}

// Per-axis affine mapping a point from `from` world metres into `to` world metres (both frames
// anchored at their own cell corner): x_to = sx * x_from + tx, with
// sx = mx_to / mx_from and tx = (lon0_from - lon0_to) * 1e-7 * mx_to (S-57 integer degrees).
struct GeorefAffine
{
  double sx = 1.0;
  double tx = 0.0;
  double sy = 1.0;
  double ty = 0.0;
};

inline GeorefAffine georefAffine(const ChartGeoref &to, const ChartGeoref &from)
{
  GeorefAffine a;
  a.sx = to.mx / from.mx;
  a.tx = (from.lon0 - to.lon0) * 1e-7 * to.mx;
  a.sy = to.my / from.my;
  a.ty = (from.lat0 - to.lat0) * 1e-7 * to.my;
  return a;
}

} // namespace leadline
