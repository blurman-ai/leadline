#include "geomorph/water_mesh.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>

#include "cdt.h"
#include "geomorph/segment_index.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using EdgeKey = std::pair<int, int>;

EdgeKey keyOf(int u, int v) { return {std::min(u, v), std::max(u, v)}; }

struct ShoreGraph
{
  std::vector<Point> vertices;
  std::vector<ConstraintSegment> constraints;
  std::map<EdgeKey, int> edgeByEnds;
};

ShoreGraph shoreGraph(const std::vector<ShoreEdge> &shore)
{
  ShoreGraph out;
  std::map<std::pair<std::int64_t, std::int64_t>, int> ids;
  const auto idOf = [&](Point p)
  {
    const auto [it, fresh] = ids.emplace(std::make_pair(p.x, p.y), static_cast<int>(out.vertices.size()));
    if (fresh)
    {
      out.vertices.push_back(p);
    }
    return it->second;
  };
  for (std::size_t i = 0; i < shore.size(); ++i)
  {
    const int u = idOf(shore[i].a);
    const int v = idOf(shore[i].b);
    if (u != v && out.edgeByEnds.emplace(keyOf(u, v), static_cast<int>(i)).second)
    {
      out.constraints.push_back({u, v, false});
    }
  }
  return out;
}

Point tripled(Point p) { return {3 * p.x, 3 * p.y}; }

// Exact even-odd membership in any land area. Coordinates are tripled so that the centroid of a grid
// triangle is a grid point; it is strictly inside its triangle and therefore on no shore edge.
class LandParity
{
public:
  explicit LandParity(const std::vector<ShoreEdge> &shore)
  {
    std::vector<std::pair<Point, Point>> segs;
    for (const ShoreEdge &e : shore)
    {
      if (e.landArea >= 0)
      {
        segs.push_back({tripled(e.a), tripled(e.b)});
        area_.push_back(e.landArea);
        maxX_ = std::max({maxX_, segs.back().first.x, segs.back().second.x});
      }
    }
    segs_ = segs;
    index_.build(segs);
  }

  [[nodiscard]] bool contains(Point triple) const
  {
    std::map<int, bool> odd;
    const auto visit = [&](std::size_t i)
    {
      const auto [a, b] = segs_[i];
      if ((a.y <= triple.y) != (b.y <= triple.y) && (orient2d(a, b, triple) > 0) == (b.y > a.y))
      {
        odd[area_[i]] = !odd[area_[i]];
      }
      return false;
    };
    static_cast<void>(index_.anyAlong(triple, {std::max(triple.x, maxX_), triple.y}, visit));
    return std::any_of(odd.begin(), odd.end(), [](const auto &entry) { return entry.second; });
  }

private:
  std::vector<std::pair<Point, Point>> segs_;
  std::vector<int> area_;
  std::int64_t maxX_ = std::numeric_limits<std::int64_t>::min();
  SegmentIndex index_;
};

// Triangles reachable from `seed` without crossing a shore edge.
std::vector<int> connectedFaces(const WaterMesh &mesh, int seed, std::vector<char> &seen)
{
  std::vector<int> out{seed};
  seen[static_cast<std::size_t>(seed)] = 1;
  for (std::size_t k = 0; k < out.size(); ++k)
  {
    for (int he = 3 * out[k]; he < 3 * out[k] + 3; ++he)
    {
      const int twin = mesh.at(he).twin;
      if (!mesh.isShore(he) && twin >= 0 && !seen[static_cast<std::size_t>(mesh.at(twin).face)])
      {
        seen[static_cast<std::size_t>(mesh.at(twin).face)] = 1;
        out.push_back(mesh.at(twin).face);
      }
    }
  }
  return out;
}

// Walls that close around a region without any charted land on either side say nothing about what is
// inside: the outline of a pier looks the same as the shore of a dock.
bool sideKnown(const WaterMesh &mesh, const std::vector<ShoreEdge> &shore, const std::vector<int> &faces)
{
  return std::any_of(faces.begin(), faces.end(),
                     [&](int face)
                     {
                       bool known = false;
                       for (int he = 3 * face; he < 3 * face + 3; ++he)
                       {
                         const int edge = mesh.shore[static_cast<std::size_t>(he)];
                         known = known || (edge == WaterMesh::kFree && mesh.at(he).twin < 0) ||
                                 (edge >= 0 && shore[static_cast<std::size_t>(edge)].landArea >= 0);
                       }
                       return known;
                     });
}

// Connected triangles lie on one side of every shore edge, so one exact test decides them all.
void classifyWater(const std::vector<ShoreEdge> &shore, WaterMesh &mesh)
{
  const LandParity land(shore);
  const int faces = static_cast<int>(mesh.dcel.halfEdges.size() / 3);
  std::vector<char> seen(static_cast<std::size_t>(faces), 0);
  mesh.water.assign(static_cast<std::size_t>(faces), 0);
  for (int seed = 0; seed < faces; ++seed)
  {
    if (!seen[static_cast<std::size_t>(seed)])
    {
      const std::vector<int> region = connectedFaces(mesh, seed, seen);
      const Point a = mesh.origin(3 * seed), b = mesh.origin(3 * seed + 1), c = mesh.origin(3 * seed + 2);
      const bool water = sideKnown(mesh, shore, region) && !land.contains({a.x + b.x + c.x, a.y + b.y + c.y});
      std::for_each(region.begin(), region.end(),
                    [&](int face) { mesh.water[static_cast<std::size_t>(face)] = water ? 1 : 0; });
    }
  }
}

double sideLength(const WaterMesh &mesh, const GridMetric &metric, int he)
{
  return metric.distance(mesh.origin(he), mesh.origin(mesh.at(he).next));
}

int newStation(WaterMesh &mesh, int walk, double arcM)
{
  mesh.stations.push_back({walk, -1, -1, arcM});
  return static_cast<int>(mesh.stations.size()) - 1;
}

// Give `station` to every corner between the shore edge that starts at `he` and the end of the
// triangulation behind it.
void labelBackward(WaterMesh &mesh, int he, int station)
{
  for (int e = he; e >= 0;)
  {
    mesh.stationOf[static_cast<std::size_t>(e)] = station;
    const int into = mesh.at(mesh.at(e).next).next;
    e = mesh.isShore(into) ? -1 : mesh.at(into).twin;
  }
}

// Shore half-edge that continues the walk behind `he`, or -1 where the triangulation ends. `corner` is
// called for every water corner between the two.
template <typename Corner> int nextShore(const WaterMesh &mesh, int he, const Corner &corner)
{
  int e = mesh.at(he).next;
  corner(e);
  while (!mesh.isShore(e))
  {
    if (mesh.at(e).twin < 0)
    {
      return -1;
    }
    e = mesh.at(mesh.at(e).twin).next;
    corner(e);
  }
  return e;
}

bool hasPredecessor(const WaterMesh &mesh, int he)
{
  for (int e = he; e >= 0;)
  {
    const int into = mesh.at(mesh.at(e).next).next;
    if (mesh.isShore(into))
    {
      return true;
    }
    e = mesh.at(into).twin;
  }
  return false;
}

void followWalk(WaterMesh &mesh, const GridMetric &metric, int first)
{
  const int walk = static_cast<int>(mesh.walkLengthM.size());
  mesh.walkLengthM.push_back(0.0);
  const int start = newStation(mesh, walk, 0.0);
  labelBackward(mesh, first, start);
  int station = start;
  double arc = 0.0;
  for (int he = first; he >= 0;)
  {
    arc += sideLength(mesh, metric, he);
    const int following = nextShore(mesh, he, [](int) {});
    const int end = following == first ? start : newStation(mesh, walk, arc);
    nextShore(mesh, he, [&](int corner) { mesh.stationOf[static_cast<std::size_t>(corner)] = end; });
    mesh.stations[static_cast<std::size_t>(station)].side = he;
    mesh.stations[static_cast<std::size_t>(station)].next = end;
    mesh.walkLengthM.back() = following == first ? arc : 0.0;
    station = end;
    he = following == first ? -1 : following;
  }
}

void buildWalks(WaterMesh &mesh, const GridMetric &metric)
{
  const int count = static_cast<int>(mesh.dcel.halfEdges.size());
  mesh.stationOf.assign(static_cast<std::size_t>(count), -1);
  const auto pending = [&](int he)
  { return mesh.water[static_cast<std::size_t>(he / 3)] && mesh.stationOf[static_cast<std::size_t>(he)] < 0; };
  for (const bool openOnly : {true, false})
  {
    for (int he = 0; he < count; ++he)
    {
      if (pending(he) && mesh.isShore(he) && (!openOnly || !hasPredecessor(mesh, he)))
      {
        followWalk(mesh, metric, he);
      }
    }
  }
  // A corner with no shore edge in its water sector is a contact in one point.
  for (int he = 0; he < count; ++he)
  {
    if (pending(he))
    {
      mesh.stationOf[static_cast<std::size_t>(he)] = newStation(mesh, static_cast<int>(mesh.walkLengthM.size()), 0.0);
      mesh.walkLengthM.push_back(0.0);
    }
  }
}

} // namespace

double WaterMesh::shoreBehindM(int he) const
{
  const Station &a = stations[static_cast<std::size_t>(stationOf[static_cast<std::size_t>(he)])];
  const Station &b = stations[static_cast<std::size_t>(stationOf[static_cast<std::size_t>(at(he).next)])];
  const double length = a.walk == b.walk ? walkLengthM[static_cast<std::size_t>(a.walk)] : 0.0;
  if (a.walk != b.walk || (b.arcM < a.arcM && length <= 0.0))
  {
    return std::numeric_limits<double>::infinity();
  }
  return b.arcM >= a.arcM ? b.arcM - a.arcM : b.arcM - a.arcM + length;
}

WaterMesh buildWaterMesh(const std::vector<ShoreEdge> &shore, const GridMetric &metric)
{
  WaterMesh mesh;
  const ShoreGraph graph = shoreGraph(shore);
  const ConstrainedTriangulation ct = delaunayConstrained(graph.vertices, graph.constraints);
  mesh.dcel = buildDcel(ct);
  mesh.shore.assign(mesh.dcel.halfEdges.size(), WaterMesh::kFree);
  for (std::size_t he = 0; he < mesh.dcel.halfEdges.size(); ++he)
  {
    const HalfEdge &h = mesh.dcel.halfEdges[he];
    if (h.constrained)
    {
      const auto it = graph.edgeByEnds.find(keyOf(h.origin, mesh.at(h.next).origin));
      mesh.shore[he] = it == graph.edgeByEnds.end() ? WaterMesh::kSplitShore : it->second;
    }
  }
  classifyWater(shore, mesh);
  buildWalks(mesh, metric);
  return mesh;
}

} // namespace leadline
