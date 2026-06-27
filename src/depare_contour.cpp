#include "depare_contour.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>

namespace leadline
{

namespace
{

using Endpoint = std::pair<std::int64_t, std::int64_t>;
using EdgeKey = std::pair<Endpoint, Endpoint>;

// Undirected edge key: shared segment of two areas matches regardless of ring direction.
EdgeKey edgeKey(const Segment &s)
{
  const Endpoint a{s.a.x, s.a.y};
  const Endpoint b{s.b.x, s.b.y};
  return a <= b ? EdgeKey{a, b} : EdgeKey{b, a};
}

// Range junction accumulated across areas sharing an edge. Levels are discrete serialized
// chart constants (VALDCO/DRVAL), match exactly (not "approximately equal").
struct EdgeMeet
{
  double maxZmin = 0.0;
  double minZmax = 0.0;
  int count = 0;
};

} // namespace

std::vector<Contour> contoursFromDepare(const std::vector<DeparePolygon> &depare)
{
  std::map<EdgeKey, EdgeMeet> edges;
  for (const DeparePolygon &dp : depare)
  {
    for (const Segment &s : dp.boundary)
    {
      EdgeMeet &m = edges[edgeKey(s)];
      m.maxZmin = m.count ? std::max(m.maxZmin, dp.zmin) : dp.zmin;
      m.minZmax = m.count ? std::min(m.minZmax, dp.zmax) : dp.zmax;
      ++m.count;
    }
  }

  std::map<double, std::vector<Segment>> byLevel;
  for (const auto &[key, m] : edges)
  {
    if (m.count == 2 && m.maxZmin == m.minZmax) // exactly two areas meet -> isobath at junction
    {
      byLevel[m.minZmax].push_back(
          Segment{Point{key.first.first, key.first.second}, Point{key.second.first, key.second.second}});
    }
  }

  std::vector<Contour> out;
  out.reserve(byLevel.size());
  for (auto &[level, segs] : byLevel)
  {
    out.push_back(Contour{level, std::move(segs)});
  }
  return out;
}

} // namespace leadline
