#include "geomorph/channel_chords.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>

#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"

namespace leadline
{

// Closed ring edge i runs from ring[i] to the next vertex.
std::vector<std::pair<Point, Point>> ringEdges(const std::vector<Point> &ring)
{
  std::vector<std::pair<Point, Point>> out;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    out.emplace_back(ring[i], ring[(i + 1) % ring.size()]);
  }
  return out;
}

namespace
{

AreaIndex insideOf(const std::vector<Point> &ring)
{
  std::vector<AreaIndex::Edge> boundary;
  for (const auto &[a, b] : ringEdges(ring))
  {
    boundary.push_back({a, b, 0});
  }
  return AreaIndex(boundary);
}

} // namespace

RingMesh triangulateRing(const std::vector<Point> &ring)
{
  RingMesh out;
  std::map<std::pair<std::int64_t, std::int64_t>, int> ids;
  std::vector<Point> points;
  std::vector<int> at;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const auto [it, fresh] = ids.emplace(std::make_pair(ring[i].x, ring[i].y), static_cast<int>(points.size()));
    if (fresh)
    {
      points.push_back(ring[i]);
      out.first.push_back(static_cast<int>(i));
    }
    at.push_back(it->second);
  }
  std::vector<ConstraintSegment> edges;
  for (std::size_t i = 0; i < at.size(); ++i)
  {
    const int next = at[(i + 1) % at.size()];
    if (at[i] != next)
    {
      edges.push_back({at[i], next, false});
      out.edges.emplace_back(std::minmax(at[i], next));
    }
  }
  out.ct = delaunayConstrained(points, edges);
  return out;
}

std::vector<int> waterTriangles(const IsobathPair &pair, const RingMesh &ring)
{
  const AreaIndex water = insideOf(pair.ring);
  const std::vector<Point> &v = ring.ct.mesh.vertices;
  std::vector<int> out;
  for (std::size_t t = 0; t < ring.ct.mesh.triangles.size(); ++t)
  {
    const Triangle &c = ring.ct.mesh.triangles[t];
    if (water.holdsCentroid(v[c.a], v[c.b], v[c.c]))
    {
      out.push_back(static_cast<int>(t));
    }
  }
  return out;
}

std::vector<Chord> chordsAcross(const IsobathPair &pair, const RingMesh &ring)
{
  const int far = static_cast<int>(pair.farEnd);
  const int count = static_cast<int>(pair.ring.size());
  std::set<Chord> found;
  for (const int i : waterTriangles(pair, ring))
  {
    const Triangle &t = ring.ct.mesh.triangles[static_cast<std::size_t>(i)];
    for (const auto &[p, q] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      const auto [a, b] = std::minmax(ring.first[static_cast<std::size_t>(p)], ring.first[static_cast<std::size_t>(q)]);
      if (a < far && b >= far && b - a != 1 && b - a != count - 1)
      {
        found.insert({a, b});
      }
    }
  }
  // The near bank runs away from the near end and the far bank comes back, so a - b grows along the channel.
  std::vector<Chord> out(found.begin(), found.end());
  std::sort(out.begin(), out.end(), [](const Chord &p, const Chord &q)
            { return std::make_tuple(p.first - p.second, p.first) < std::make_tuple(q.first - q.second, q.first); });
  return out;
}

} // namespace leadline
