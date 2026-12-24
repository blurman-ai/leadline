#include "geomorph/water_faces.h"

#include <cstddef>

#include "chart_reader.h"
#include "dcel_ops.h"
#include "geomorph/ring_topology.h"
#include "tin_field.h"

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

// Half-edges of face f are 3 f, 3 f + 1 and 3 f + 2.
bool onOpenEdge(const Dcel &dcel, std::size_t f)
{
  const auto open = [&](std::size_t he) { return dcel.halfEdges[he].twin < 0 && !dcel.halfEdges[he].constrained; };
  return open(3 * f) || open(3 * f + 1) || open(3 * f + 2);
}

} // namespace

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
