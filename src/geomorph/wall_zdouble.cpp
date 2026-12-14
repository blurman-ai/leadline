#include "geomorph/wall_zdouble.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "dcel_ops.h"
#include "predicates.h"

namespace leadline
{

namespace
{

// Nearest non-wall neighbors of node on opposite sides of wall line (indices; -1 if none).
struct SidePair
{
  int pos = -1; // orient2d > 0
  int neg = -1; // orient2d < 0
};

std::int64_t sqDist(const Point &a, const Point &b)
{
  const std::int64_t dx = a.x - b.x;
  const std::int64_t dy = a.y - b.y;
  return dx * dx + dy * dy;
}

// Signed doubled area (a,b,c), exact in __int128 — P1 weights (as in sample.cpp).
__int128 det2(const Point &a, const Point &b, const Point &c)
{
  return static_cast<__int128>(b.x - a.x) * (c.y - a.y) - static_cast<__int128>(b.y - a.y) * (c.x - a.x);
}

// Nodes incident to at least one wall half-edge (origin or dest).
std::vector<bool> markWallNodes(const Dcel &dcel)
{
  std::vector<bool> isWall(dcel.vertices.size(), false);
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(h)].wall)
    {
      isWall[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(h)].origin)] = true;
      isWall[static_cast<std::size_t>(halfEdgeDest(dcel, h))] = true;
    }
  }
  return isWall;
}

// Reference wall-neighbor of node v (defines wall line): smallest dest of wall half-edge from v; -1 if none.
int wallRefNeighbor(const Dcel &dcel, int v)
{
  int u = -1;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
    if (e.origin == v && e.wall)
    {
      const int d = halfEdgeDest(dcel, h);
      u = (u < 0) ? d : std::min(u, d);
    }
  }
  return u;
}

// Nearest non-wall neighbor of v on each side of line (v->u). Side = sign of exact orient2d;
// wall-neighbor/collinear (side==0) skipped. Ties → smaller index (determinism).
SidePair nearestPerSide(const Dcel &dcel, const std::vector<bool> &isWall, int v, int u)
{
  const Point &pv = dcel.vertices[static_cast<std::size_t>(v)];
  const Point &pu = dcel.vertices[static_cast<std::size_t>(u)];
  SidePair best;
  std::int64_t posD2 = 0, negD2 = 0;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(h)].origin != v)
    {
      continue;
    }
    const int w = halfEdgeDest(dcel, h);
    const Point &pw = dcel.vertices[static_cast<std::size_t>(w)];
    const int side = isWall[static_cast<std::size_t>(w)] ? 0 : orient2d(pv, pu, pw);
    if (side == 0)
    {
      continue;
    }
    int &bw = side > 0 ? best.pos : best.neg;
    std::int64_t &bd = side > 0 ? posD2 : negD2;
    const std::int64_t d2 = sqDist(pv, pw);
    if (bw < 0 || d2 < bd || (d2 == bd && w < bw))
    {
      bw = w;
      bd = d2;
    }
  }
  return best;
}

// Geometric-side depths of one wall node. The typed dry-side depth is pinned in the TIN at the wall
// node itself; the wet side is the deeper nearest non-wall neighbour. Without a chart-encoded side
// orientation, the deeper neighbour chooses the wet side deterministically (ties -> positive side).
struct GeometricSideDepths
{
  double pos = 0.0;
  double neg = 0.0;
  double water = 0.0;
  double dry = 0.0;
};

GeometricSideDepths geometricSideDepths(const TinField &tin, const SidePair &s, int v)
{
  GeometricSideDepths out;
  out.dry = tin.depth[static_cast<std::size_t>(v)];
  const double posData = s.pos >= 0 ? tin.depth[static_cast<std::size_t>(s.pos)] : out.dry;
  const double negData = s.neg >= 0 ? tin.depth[static_cast<std::size_t>(s.neg)] : out.dry;
  const bool posWet = s.pos >= 0 && (s.neg < 0 || posData >= negData);
  const bool negWet = s.neg >= 0 && !posWet;
  out.water = posWet ? posData : (negWet ? negData : out.dry);
  out.pos = posWet ? out.water : out.dry;
  out.neg = negWet ? out.water : out.dry;
  return out;
}

// Side-dependent depth of one wall node: typed dry side against the deeper wet side; no wet neighbour
// → fallback to single-z.
WallSideDepth resolveNode(const Dcel &dcel, const TinField &tin, const std::vector<bool> &isWall, int v)
{
  WallSideDepth r;
  r.node = v;
  const int u = wallRefNeighbor(dcel, v);
  const SidePair s = (u >= 0) ? nearestPerSide(dcel, isWall, v, u) : SidePair{};
  if (u >= 0 && (s.pos >= 0 || s.neg >= 0))
  {
    const GeometricSideDepths sides = geometricSideDepths(tin, s, v);
    r.water = sides.water;
    r.back = sides.dry;
    r.resolved = true;
  }
  else
  {
    r.water = r.back = tin.depth[static_cast<std::size_t>(v)]; // both sides empty → single-z (= naive)
  }
  return r;
}

} // namespace

std::vector<WallSideDepth> wallSideDepths(const Dcel &dcel, const TinField &tin)
{
  const std::vector<bool> isWall = markWallNodes(dcel);
  std::vector<WallSideDepth> out;
  for (int v = 0; v < static_cast<int>(dcel.vertices.size()); ++v)
  {
    if (isWall[static_cast<std::size_t>(v)])
    {
      out.push_back(resolveNode(dcel, tin, isWall, v));
    }
  }
  return out;
}

WallField buildWallField(const Dcel &dcel, const TinField &tin)
{
  const std::vector<bool> isWall = markWallNodes(dcel);
  const std::size_t n = dcel.vertices.size();
  WallField wf;
  wf.ref.assign(n, -1);
  wf.posZ.assign(n, 0.0);
  wf.negZ.assign(n, 0.0);
  for (int v = 0; v < static_cast<int>(n); ++v)
  {
    if (!isWall[static_cast<std::size_t>(v)])
    {
      continue;
    }
    const int u = wallRefNeighbor(dcel, v);
    const SidePair s = (u >= 0) ? nearestPerSide(dcel, isWall, v, u) : SidePair{};
    if (u < 0 || (s.pos < 0 && s.neg < 0))
    {
      continue; // no wall direction or both sides empty → ref=-1 (fallback to naive)
    }
    const GeometricSideDepths sides = geometricSideDepths(tin, s, v);
    wf.ref[static_cast<std::size_t>(v)] = u;
    wf.posZ[static_cast<std::size_t>(v)] = sides.pos;
    wf.negZ[static_cast<std::size_t>(v)] = sides.neg;
  }
  return wf;
}

namespace
{

// z of corner of face with centroid cen: at wall-node substitute posZ/negZ by geometric side (node→ref).
double cornerZ(const TinField &tin, const WallField &wf, int corner, const Point &cen)
{
  if (wf.ref[static_cast<std::size_t>(corner)] < 0)
  {
    return tin.depth[static_cast<std::size_t>(corner)];
  }
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const int side = orient2d(v[static_cast<std::size_t>(corner)],
                            v[static_cast<std::size_t>(wf.ref[static_cast<std::size_t>(corner)])], cen);
  if (side == 0)
  {
    return tin.depth[static_cast<std::size_t>(corner)];
  }
  return side > 0 ? wf.posZ[static_cast<std::size_t>(corner)] : wf.negZ[static_cast<std::size_t>(corner)];
}

} // namespace

double wallBaryDepth(const TinField &tin, const WallField &wf, int face, Point q)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const Point cen{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
  const double za = cornerZ(tin, wf, t.a, cen);
  const double zb = cornerZ(tin, wf, t.b, cen);
  const double zc = cornerZ(tin, wf, t.c, cen);
  return (static_cast<double>(det2(q, b, c)) * za + static_cast<double>(det2(a, q, c)) * zb +
          static_cast<double>(det2(a, b, q)) * zc) /
         static_cast<double>(det2(a, b, c));
}

} // namespace leadline
