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

void QuayDepths::indexObservations(const SparseChart &chart, const TinField &base)
{
  const auto observations = waterSoundings(chart);
  for (const auto &[k, s] : observations)
    charted_.emplace(k, s.depth);
  for (const Contour &c : chart.contours)
    for (const Segment &seg : c.segments)
      if (!seg.restored)
        for (Point p : {seg.a, seg.b})
          if (const auto [it, inserted] = charted_.emplace(key(p), c.level); !inserted)
            it->second = std::min(it->second, c.level);
  const Dcel dcel = buildDcel(base.ct);
  for (std::size_t i = 0; i < dcel.halfEdges.size(); ++i)
  {
    const HalfEdge &e = dcel.halfEdges[i];
    const Point a = dcel.vertices[e.origin];
    const Point b = dcel.vertices[halfEdgeDest(dcel, static_cast<int>(i))];
    if (const auto it = observations.find(key(b)); it != observations.end())
      adjacent_[key(a)].push_back(it->second);
    if (const auto it = observations.find(key(a)); it != observations.end())
      adjacent_[key(b)].push_back(it->second);
  }
}

std::optional<double> QuayDepths::top(Point a, Point b) const
{
  std::optional<double> out;
  for (const auto &[segment, depth] : walls_)
    if (covers(segment, a, b))
      offer(out, depth);
  return out;
}

std::optional<double> QuayDepths::charted(Point p) const
{
  const auto it = charted_.find(key(p));
  return it == charted_.end() ? std::nullopt : std::optional<double>(it->second);
}

std::optional<double> QuayDepths::areaDepth(Point a, Point b, bool dredged) const
{
  const Point mid{a.x + b.x, a.y + b.y};
  std::optional<double> out;
  for (const Area &area : areas_)
  {
    if (area.source->dredged == dredged &&
        within({2 * area.min.x, 2 * area.min.y}, {2 * area.max.x, 2 * area.max.y}, mid) &&
        inside(area.source->boundary, a, b))
      offer(out, std::max(0.0, area.source->zmin));
  }
  return out;
}

std::optional<double> QuayDepths::soundingDepth(Point a, Point b, Point end) const
{
  std::optional<double> depth;
  if (const auto it = adjacent_.find(key(end)); it != adjacent_.end())
    for (const Sounding &s : it->second)
      if (orient2d(a, b, s.pos) > 0)
        offer(depth, s.depth);
  return depth;
}

std::optional<double> QuayDepths::dredged(Point a, Point b) const { return areaDepth(a, b, true); }

std::optional<double> QuayDepths::foot(Point a, Point b, Point end) const
{
  if (const auto sounding = soundingDepth(a, b, end))
    return sounding;
  return areaDepth(a, b, false);
}

} // namespace leadline
