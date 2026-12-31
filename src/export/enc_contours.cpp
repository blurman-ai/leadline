#include "export/enc_contours.h"

#include <cmath>
#include <map>
#include <stdexcept>
#include <utility>

#include "geomorph/segment_index.h"

namespace leadline
{
namespace
{
using Ends = std::pair<Point, Point>;
using Key = std::pair<std::int64_t, std::int64_t>;
using Junctions = std::map<Key, std::vector<std::size_t>>;

Key key(Point p) { return {p.x, p.y}; }

Point project(const SparseChart &chart, double x, double y)
{
  const double wx = chart.originX + x / chart.scaleX;
  const double wy = chart.originY + y / chart.scaleY;
  const LonLat p = worldToLonLat(chart.georef, wx, wy);
  if (!(std::abs(p.lon) <= 180.0 && std::abs(p.lat) <= 90.0))
    throw std::invalid_argument("ENC export: GEOREF maps a contour vertex outside WGS84 bounds");
  return {std::llround(p.lon * kEncFactor), std::llround(p.lat * kEncFactor)};
}

bool validConfidence(const IsoSeg &s)
{
  return s.hasConfidence && s.minConfidence >= 0 && s.meanConfidence >= s.minConfidence && s.meanConfidence <= 1;
}

} // namespace
} // namespace leadline
