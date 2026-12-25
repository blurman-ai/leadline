#include "validate/isobath_invariants.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

#include "land_mask.h"

namespace leadline
{

namespace
{

using EdgeKey = std::pair<int, int>;

EdgeKey edgeKey(int u, int v) { return u < v ? EdgeKey{u, v} : EdgeKey{v, u}; }

struct EdgeInfo
{
  int faces = 0;
  bool wall = false;
  bool landAdjacent = false;
};

struct EndInfo
{
  int degree = 0;
  int face = -1;
};

std::map<EdgeKey, EdgeInfo> buildEdgeInfo(const TinField &tin, const std::vector<bool> &landMask)
{
  std::map<EdgeKey, EdgeInfo> edges;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    const Triangle &t = tris[static_cast<std::size_t>(f)];
    const std::array<EdgeKey, 3> keys = {edgeKey(t.a, t.b), edgeKey(t.b, t.c), edgeKey(t.c, t.a)};
    const bool land = f < static_cast<int>(landMask.size()) && landMask[static_cast<std::size_t>(f)];
    for (const EdgeKey &k : keys)
    {
      EdgeInfo &e = edges[k];
      ++e.faces;
      e.landAdjacent = e.landAdjacent || land;
    }
  }
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    if (c.wall)
    {
      edges[edgeKey(c.u, c.v)].wall = true;
    }
  }
  return edges;
}

// Pixel-space tolerance for "point lies on edge": crossings are interpolated doubles on a grid of
// integer coordinates, so the residual is ~1e-8 cell; 1e-6 is comfortably above rounding noise.
constexpr double kOnEdgeTol = 1e-6;

bool pointOnEdge(double px, double py, const Point &a, const Point &b)
{
  const double ax = static_cast<double>(a.x);
  const double ay = static_cast<double>(a.y);
  const double dx = static_cast<double>(b.x) - ax;
  const double dy = static_cast<double>(b.y) - ay;
  const double len2 = dx * dx + dy * dy;
  if (len2 <= 0.0)
  {
    return false;
  }
  const double cross = dx * (py - ay) - dy * (px - ax);
  if (std::fabs(cross) > kOnEdgeTol * std::sqrt(len2))
  {
    return false;
  }
  const double t = ((px - ax) * dx + (py - ay) * dy) / len2;
  return t >= -kOnEdgeTol && t <= 1.0 + kOnEdgeTol;
}

bool edgeLegit(const EdgeInfo &e) { return e.faces <= 1 || e.wall || e.landAdjacent; }

// A degree-1 end is legitimate only where the isobath is allowed to stop: outer TIN boundary,
// wall break-line, or the boundary of a land-masked face. The end always lies on an edge of the
// face that produced its single segment, so testing that triangle's three edges is sufficient.
bool endpointLegit(const TinField &tin, const std::map<EdgeKey, EdgeInfo> &edges, int face, double px, double py)
{
  if (face < 0 || face >= static_cast<int>(tin.ct.mesh.triangles.size()))
  {
    return false;
  }
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::array<EdgeKey, 3> keys = {edgeKey(t.a, t.b), edgeKey(t.b, t.c), edgeKey(t.c, t.a)};
  for (const EdgeKey &k : keys)
  {
    const Point &a = v[static_cast<std::size_t>(k.first)];
    const Point &b = v[static_cast<std::size_t>(k.second)];
    if (pointOnEdge(px, py, a, b) && edgeLegit(edges.at(k)))
    {
      return true;
    }
  }
  return false;
}

double normZero(double v) { return v == 0.0 ? 0.0 : v; }

bool segmentOnLand(const LandQuery &land, const IsoSeg &s)
{
  const double mx = 0.5 * (s.ax + s.bx);
  const double my = 0.5 * (s.ay + s.by);
  return land.contains(mx, my) || land.contains(s.ax, s.ay) || land.contains(s.bx, s.by);
}

void addEnd(std::map<std::pair<double, double>, EndInfo> &ends, double x, double y, int face)
{
  EndInfo &e = ends[std::make_pair(normZero(x), normZero(y))];
  ++e.degree;
  e.face = face;
}

// The crossings are rounded, so on a quay the test of the point alone answers at random. A face without land inside
// proves its segments off land; the exact mask is taken from the chart here, never from the slicer.
long segmentsOnLand(const TinField &tin, const SparseChart &chart, const std::vector<IsoLevel> &isos)
{
  const LandQuery land(chart.land);
  std::vector<int> suspects;
  for (const IsoLevel &level : isos)
  {
    for (const IsoSeg &s : level.segs)
    {
      if (level.level > 0.0 && segmentOnLand(land, s))
      {
        suspects.push_back(s.face);
      }
    }
  }
  if (suspects.empty())
  {
    return 0;
  }
  const std::vector<bool> overlap = landFaceMask(tin, chart);
  return static_cast<long>(std::count_if(suspects.begin(), suspects.end(),
                                         [&overlap](int f) { return f < 0 || overlap[static_cast<std::size_t>(f)]; }));
}

void accumulateLevel(const TinField &tin, const std::map<EdgeKey, EdgeInfo> &edges, const IsoLevel &level,
                     IsobathInvariantStats &out)
{
  ++out.levels;
  out.segments += static_cast<long>(level.segs.size());
  std::map<std::pair<double, double>, EndInfo> ends;
  for (const IsoSeg &s : level.segs)
  {
    addEnd(ends, s.ax, s.ay, s.face);
    addEnd(ends, s.bx, s.by, s.face);
  }
  for (const auto &kv : ends)
  {
    if (kv.second.degree != 1)
    {
      continue;
    }
    ++out.endpoints;
    if (!endpointLegit(tin, edges, kv.second.face, kv.first.first, kv.first.second))
    {
      ++out.danglingInteriorEnds;
    }
  }
}

} // namespace

IsobathInvariantStats checkIsobathInvariants(const TinField &tin, const SparseChart &chart,
                                             const std::vector<IsoLevel> &isos, const std::vector<bool> &landMask)
{
  const std::vector<bool> mask = landMask.empty() ? isobathFaceMask(tin, chart) : landMask;
  const std::map<EdgeKey, EdgeInfo> edges = buildEdgeInfo(tin, mask);
  IsobathInvariantStats out;
  out.isobathOnLand = segmentsOnLand(tin, chart, isos);
  for (const IsoLevel &level : isos)
  {
    accumulateLevel(tin, edges, level, out);
  }
  return out;
}

} // namespace leadline
