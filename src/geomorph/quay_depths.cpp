#include "geomorph/quay_depths.h"

#include <algorithm>
#include <cmath>

#include "dcel_ops.h"
#include "predicates.h"

namespace leadline
{
namespace
{

auto key(Point p) { return std::pair{p.x, p.y}; }

bool within(Point a, Point b, Point p)
{
  return std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) && std::min(a.y, b.y) <= p.y &&
         p.y <= std::max(a.y, b.y);
}

bool covers(const Segment &s, Point a, Point b)
{
  return within(s.a, s.b, a) && within(s.a, s.b, b) && orient2d(s.a, s.b, a) == 0 && orient2d(s.a, s.b, b) == 0;
}

void offer(std::optional<double> &out, double depth)
{
  if (!out || depth < *out)
    out = depth;
}

// Test the edge midpoint displaced infinitesimally to the left. Signs at the midpoint
// use doubled coordinates, with the displacement breaking only exact ties.
bool inside(const std::vector<Segment> &boundary, Point a, Point b)
{
  const Point mid{a.x + b.x, a.y + b.y};
  const Point left{a.y - b.y, b.x - a.x};
  bool hit = false;
  for (const Segment &s : boundary)
  {
    const Point u{2 * s.a.x, 2 * s.a.y};
    const Point v{2 * s.b.x, 2 * s.b.y};
    const auto above = [&](Point p) { return p.y > mid.y || (p.y == mid.y && left.y < 0); };
    if (above(u) == above(v))
      continue;
    const int side = orient2d(u, v, mid);
    const int shift = orient2d({0, 0}, {v.x - u.x, v.y - u.y}, left);
    if (((side == 0 ? shift : side) > 0) == (v.y > u.y))
      hit = !hit;
  }
  return hit;
}

std::map<std::pair<std::int64_t, std::int64_t>, Sounding> waterSoundings(const SparseChart &chart)
{
  std::map<std::pair<std::int64_t, std::int64_t>, Sounding> out;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic || s.depth < 0.0 || !std::isfinite(s.depth))
      continue;
    const auto [it, added] = out.emplace(key(s.pos), s);
    if (!added && s.depth < it->second.depth)
      it->second = s;
  }
  return out;
}

} // namespace

QuayDepths::QuayDepths(const SparseChart &chart, const TinField &base)
{
  for (const Wall &w : chart.walls)
    if (w.type == WallType::Quay)
      for (std::size_t i = 1; i < w.line.size(); ++i)
        if (w.line[i - 1] != w.line[i])
          walls_.push_back({{w.line[i - 1], w.line[i]}, wallDryDepth(w)});
  if (!empty())
  {
    indexAreas(chart);
    indexObservations(chart, base);
  }
}

void QuayDepths::indexAreas(const SparseChart &chart)
{
  for (const DeparePolygon &d : chart.depare)
  {
    if (d.boundary.empty() || !std::isfinite(d.zmin))
      continue;
    Point lo = d.boundary.front().a;
    Point hi = lo;
    for (const Segment &s : d.boundary)
      for (Point p : {s.a, s.b})
      {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
      }
    areas_.push_back({&d, lo, hi});
  }
}

} // namespace leadline
