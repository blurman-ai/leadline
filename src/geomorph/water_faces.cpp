#include "geomorph/water_faces.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include "cdt.h"
#include "chart_reader.h"
#include "dcel_ops.h"
#include "geomorph/ring_topology.h"
#include "predicates.h"
#include "tin_build.h"

namespace leadline
{

namespace
{

std::size_t idx(int i) { return static_cast<std::size_t>(i); }

template <typename Areas> AreaIndex coverOf(const Areas &areas)
{
  std::vector<AreaIndex::Edge> edges;
  for (std::size_t area = 0; area < areas.size(); ++area)
  {
    for (const Segment &s : areas[area].boundary)
    {
      edges.push_back({s.a, s.b, static_cast<int>(area)});
    }
  }
  return AreaIndex(edges);
}

bool holds(const AreaIndex &area, const TinField &base, std::size_t f)
{
  const Triangle &t = base.ct.mesh.triangles[f];
  const std::vector<Point> &v = base.ct.mesh.vertices;
  return area.holdsCentroid(v[idx(t.a)], v[idx(t.b)], v[idx(t.c)]);
}

using Key = std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t>;

Key keyOf(Point a, Point b)
{
  const bool swap = std::tie(b.x, b.y) < std::tie(a.x, a.y);
  return swap ? Key{b.x, b.y, a.x, a.y} : Key{a.x, a.y, b.x, b.y};
}

// Half-edges of face f are 3 f, 3 f + 1 and 3 f + 2.
bool onOpenEdge(const Dcel &dcel, std::size_t f)
{
  const auto open = [&](std::size_t he) { return dcel.halfEdges[he].twin < 0 && !dcel.halfEdges[he].constrained; };
  return open(3 * f) || open(3 * f + 1) || open(3 * f + 2);
}

std::map<std::pair<std::int64_t, std::int64_t>, int> numbersOf(const std::vector<Point> &points)
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> out;
  for (std::size_t v = 0; v < points.size(); ++v)
  {
    out.emplace(std::pair{points[v].x, points[v].y}, static_cast<int>(v));
  }
  return out;
}

// Edges of land along which the chart draws no coast, but for those that cross a charted line.
std::vector<Segment> landWithoutCoast(const SparseChart &chart, const TinField &base)
{
  std::vector<std::pair<Point, Point>> lines;
  std::set<Key> coast;
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    lines.emplace_back(base.ct.mesh.vertices[idx(c.u)], base.ct.mesh.vertices[idx(c.v)]);
    if (c.wall)
    {
      coast.insert(keyOf(lines.back().first, lines.back().second));
    }
  }
  SegmentIndex index;
  index.build(lines);
  std::vector<Segment> out;
  for (const LandArea &area : chart.land)
  {
    for (const Segment &s : area.boundary)
    {
      const auto crosses = [&](std::size_t i) { return segProperlyCross(s.a, s.b, lines[i].first, lines[i].second); };
      if (s.a != s.b && coast.insert(keyOf(s.a, s.b)).second && !index.anyAlong(s.a, s.b, crosses))
      {
        out.push_back(s);
      }
    }
  }
  return out;
}

// The faces that no charted line parts from this one.
std::vector<int> undivided(const Dcel &dcel, int from, std::vector<char> &seen)
{
  std::vector<int> out{from};
  seen[idx(from)] = 1;
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    for (int he = 3 * out[i]; he < 3 * out[i] + 3; ++he)
    {
      const HalfEdge &side = dcel.halfEdges[idx(he)];
      const int g = side.constrained || side.twin < 0 ? -1 : side.twin / 3;
      if (g >= 0 && seen[idx(g)] == 0)
      {
        seen[idx(g)] = 1;
        out.push_back(g);
      }
    }
  }
  return out;
}

// The shallowest depth charted in the water, if there is a deeper one too; minus infinity otherwise.
double leastOf(const TinField &base, const std::vector<int> &faces, const std::vector<char> &coast)
{
  double least = std::numeric_limits<double>::infinity();
  double most = -least;
  for (const int f : faces)
  {
    const Triangle &t = base.ct.mesh.triangles[idx(f)];
    for (const int v : {t.a, t.b, t.c})
    {
      least = coast[idx(v)] != 0 ? least : std::min(least, base.depth[idx(v)]);
      most = coast[idx(v)] != 0 ? most : std::max(most, base.depth[idx(v)]);
    }
  }
  return most > least ? least : -std::numeric_limits<double>::infinity();
}

} // namespace

std::optional<TinField> withLandEdges(const SparseChart &chart, const TinField &base)
{
  const std::vector<Segment> edges = landWithoutCoast(chart, base);
  if (edges.empty())
  {
    return std::nullopt;
  }
  std::vector<Point> points = base.ct.mesh.vertices;
  std::vector<ConstraintSegment> lines = base.ct.constrained;
  auto number = numbersOf(points);
  const auto numberOf = [&](Point p)
  {
    const auto [it, fresh] = number.emplace(std::pair{p.x, p.y}, static_cast<int>(points.size()));
    if (fresh)
    {
      points.push_back(p);
    }
    return it->second;
  };
  for (const Segment &s : edges)
  {
    const int from = numberOf(s.a);
    lines.push_back({from, numberOf(s.b), true});
  }
  std::vector<double> depth = base.depth;
  depth.resize(points.size(), 0.0);
  return buildTinField(delaunayConstrained(points, lines), std::move(depth));
}

std::vector<std::array<double, 3>> cornerDepths(const TinField &base)
{
  const Dcel dcel = buildDcel(base.ct);
  std::vector<char> coast(base.depth.size(), 0);
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    coast[idx(c.u)] = c.wall ? 1 : coast[idx(c.u)];
    coast[idx(c.v)] = c.wall ? 1 : coast[idx(c.v)];
  }
  std::vector<std::array<double, 3>> out(base.ct.mesh.triangles.size());
  std::vector<char> seen(out.size(), 0);
  for (std::size_t f = 0; f < out.size(); ++f)
  {
    if (seen[f] != 0)
    {
      continue;
    }
    const std::vector<int> part = undivided(dcel, static_cast<int>(f), seen);
    const double least = leastOf(base, part, coast);
    for (const int g : part)
    {
      const Triangle &t = base.ct.mesh.triangles[idx(g)];
      const auto depth = [&](int v)
      { return coast[idx(v)] != 0 ? std::max(base.depth[idx(v)], least) : base.depth[idx(v)]; };
      out[idx(g)] = {depth(t.a), depth(t.b), depth(t.c)};
    }
  }
  return out;
}

std::vector<char> offLand(const SparseChart &chart, const TinField &base)
{
  const AreaIndex land = coverOf(chart.land);
  std::vector<char> out;
  for (std::size_t f = 0; f < base.ct.mesh.triangles.size(); ++f)
  {
    out.push_back(holds(land, base, f) ? 0 : 1);
  }
  return out;
}

std::vector<char> surveyedWater(const SparseChart &chart, const TinField &base, const Dcel &dcel,
                                std::vector<char> water)
{
  const AreaIndex survey = coverOf(chart.depare); // only what is charted, never a depth (as in #119)
  std::vector<int> outside;
  for (std::size_t f = 0; f < water.size(); ++f)
  {
    if (water[f] != 0 && onOpenEdge(dcel, f))
    {
      water[f] = 0;
      outside.push_back(static_cast<int>(f));
    }
  }
  while (!outside.empty() && !survey.empty())
  {
    const int f = outside.back();
    outside.pop_back();
    for (int he = 3 * f; he < 3 * f + 3; ++he)
    {
      const int twin = dcel.halfEdges[idx(he)].twin;
      const int g = twin < 0 ? -1 : twin / 3;
      if (g >= 0 && water[idx(g)] != 0 && !holds(survey, base, idx(g)))
      {
        water[idx(g)] = 0;
        outside.push_back(g);
      }
    }
  }
  return water;
}

} // namespace leadline
