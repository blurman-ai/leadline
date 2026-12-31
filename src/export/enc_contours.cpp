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

struct LevelEdges
{
  std::vector<std::size_t> source;
  std::vector<Ends> ends;
  Junctions junctions;
  std::vector<bool> used;
};

LevelEdges prepare(const SparseChart &chart, const IsoLevel &level, std::size_t &collapsed)
{
  LevelEdges edges;
  for (std::size_t i = 0; i < level.segs.size(); ++i)
  {
    const IsoSeg &s = level.segs[i];
    if (!validConfidence(s))
      throw std::invalid_argument("ENC export: missing or invalid contour confidence");
    const Point a = project(chart, s.ax, s.ay);
    const Point b = project(chart, s.bx, s.by);
    if (a == b)
    {
      ++collapsed;
      continue;
    }
    edges.junctions[key(a)].push_back(edges.ends.size());
    edges.junctions[key(b)].push_back(edges.ends.size());
    edges.source.push_back(i);
    edges.ends.emplace_back(a, b);
  }
  edges.used.resize(edges.ends.size());
  return edges;
}

} // namespace
} // namespace leadline
