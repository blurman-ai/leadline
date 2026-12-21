#pragma once

// Chart georeference: the absolute WGS84 anchor carried in a chart's first header line
// (tools/enc_to_chart.py writes it for real ENC since #149). world_x = (lon_deg - lon0_deg) * mx,
// with lon0_deg = lon0Int * 1e-7: S-57 stores integer degrees times 1e7, so the integer is kept
// exact. mx/my are metres per degree.
//
// This is an OUTPUT-side mapping only: the pipeline grid, its predicates and every depth stay in
// the chart's integer frame (AGENTS.md rule 2). worldToLonLat is one-way.

#include <cstdint>
#include <cstdio>
#include <string>

namespace leadline
{

struct ChartGeoref
{
  bool present = false;
  std::int64_t lon0Int = 0;
  std::int64_t lat0Int = 0;
  double mx = 1.0;
  double my = 1.0;
};

inline bool operator==(const ChartGeoref &a, const ChartGeoref &b)
{
  return a.present == b.present && a.lon0Int == b.lon0Int && a.lat0Int == b.lat0Int && a.mx == b.mx && a.my == b.my;
}

// Parse "GEOREF lon0=<int> lat0=<int> mx=<double> my=<double>" from a header line. Returns false and
// leaves `g` untouched when the line carries no valid GEOREF payload.
inline bool parseChartGeoref(const std::string &line, ChartGeoref &g)
{
  const std::size_t pos = line.find("GEOREF");
  if (pos == std::string::npos)
    return false;
  long long lon0 = 0;
  long long lat0 = 0;
  double mx = 0.0;
  double my = 0.0;
  if (std::sscanf(line.c_str() + pos, "GEOREF lon0=%lld lat0=%lld mx=%lf my=%lf", &lon0, &lat0, &mx, &my) != 4)
    return false;
  if (!(mx > 0.0) || !(my > 0.0))
    return false;
  g.present = true;
  g.lon0Int = static_cast<std::int64_t>(lon0);
  g.lat0Int = static_cast<std::int64_t>(lat0);
  g.mx = mx;
  g.my = my;
  return true;
}

// Header payload written after the chart version line, e.g.
// "GEOREF lon0=-740450000 lat0=406600000 mx=84454.3 my=111320". Empty when absent.
inline std::string chartGeorefPayload(const ChartGeoref &g)
{
  if (!g.present)
    return {};
  char buffer[160];
  std::snprintf(buffer, sizeof buffer, "GEOREF lon0=%lld lat0=%lld mx=%.17g my=%.17g",
                static_cast<long long>(g.lon0Int), static_cast<long long>(g.lat0Int), g.mx, g.my);
  return buffer;
}

struct LonLat
{
  double lon = 0.0;
  double lat = 0.0;
};

// Chart-world metres -> WGS84 degrees. Output only; never feeds back into the pipeline.
inline LonLat worldToLonLat(const ChartGeoref &g, double wx, double wy)
{
  return {static_cast<double>(g.lon0Int) * 1e-7 + wx / g.mx, static_cast<double>(g.lat0Int) * 1e-7 + wy / g.my};
}

} // namespace leadline
