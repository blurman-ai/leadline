#pragma once

// Lab-side helpers over the chart's canonical georeference (src/georef.h): read the first header
// line of a chart and map a point between two charts' world frames. Product code uses the
// SparseChart::georef field directly; these functions exist for the crossband lab tools.

#include <fstream>
#include <string>

#include "georef.h"

namespace leadline
{

// Parse the first line of `path`; false when the chart predates the GEOREF header.
inline bool readChartGeoref(const std::string &path, ChartGeoref &g)
{
  std::ifstream in(path);
  std::string line;
  if (!std::getline(in, line))
    return false;
  return parseChartGeoref(line, g);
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
  a.tx = static_cast<double>(from.lon0Int - to.lon0Int) * 1e-7 * to.mx;
  a.sy = to.my / from.my;
  a.ty = static_cast<double>(from.lat0Int - to.lat0Int) * 1e-7 * to.my;
  return a;
}

} // namespace leadline
