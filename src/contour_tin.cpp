#include "contour_tin.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <set>
#include <utility>

#include "predicates.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

struct Crossing
{
  double x;
  double y;
};

bool sameXy(const Crossing &a, const Crossing &b) { return a.x == b.x && a.y == b.y; }

// Edge endpoint: vertex index + its depth.
struct EdgeEnd
{
  int idx;
  double z;
};

// Symbolic tie perturbation: when level equals an endpoint depth (t == 0 or 1), the crossing would
// sit exactly on a TIN vertex. A whole edge of vertices at the level (a plateau: soundings and
// contour nodes often carry exact chart depths) then has no straddle, so the contour terminates
// there with an odd degree — a degree-1 "dangling" end in open water (#151). Nudging t by a
// relative 1e-9 moves each crossing just inside its edge: the plateau is skirted, adjacent faces
// still share the byte-identical point (canonized lo→hi), and the sub-micron shift is far below
// any output tolerance.
constexpr double kTieOffset = 1e-9;

// Intersection point of level with edge (a,b). Division canonized lo->hi by vertex index
// so shared edge of two faces yields byte-identical point (determinism). An edge whose two ends both
// sit exactly on the level straddles only when the ends got different symbolic sides (#223): its
// crossing is pinned next to the end classified above, the vertex that still carries the tie.
// One level walk: mesh vertices, the level and the symbolic side of every vertex.
struct LevelWalk
{
  const std::vector<Point> &v;
  const std::vector<char> &below;
  double level;
};

Crossing edgeCrossing(const LevelWalk &w, EdgeEnd a, EdgeEnd b)
{
  const std::vector<Point> &v = w.v;
  const double level = w.level;
  const EdgeEnd lo = (a.idx <= b.idx) ? a : b;
  const EdgeEnd hi = (a.idx <= b.idx) ? b : a;
  double t = 0.0;
  if (lo.z == hi.z)
  {
    t = w.below[static_cast<std::size_t>(lo.idx)] != 0 ? 1.0 - kTieOffset : kTieOffset;
  }
  else
  {
    t = std::clamp((level - lo.z) / (hi.z - lo.z), kTieOffset, 1.0 - kTieOffset);
  }
  const Point &pl = v[static_cast<std::size_t>(lo.idx)];
  const Point &ph = v[static_cast<std::size_t>(hi.idx)];
  return Crossing{static_cast<double>(pl.x) + t * static_cast<double>(ph.x - pl.x),
                  static_cast<double>(pl.y) + t * static_cast<double>(ph.y - pl.y)};
}

// Intersections of level with face edges. below[v] is the symbolic side of vertex v (see
// vertexBelowLevel); straddle on strictly opposite sides. Returns number of intersections (0 or 2).
int faceCrossings(const LevelWalk &w, const std::array<int, 3> &idx, const std::array<double, 3> &z,
                  std::array<Crossing, 2> &out)
{
  int n = 0;
  for (int k = 0; k < 3; ++k)
  {
    const auto ka = static_cast<std::size_t>(k);
    const auto kb = static_cast<std::size_t>((k + 1) % 3);
    if (w.below[static_cast<std::size_t>(idx[ka])] == w.below[static_cast<std::size_t>(idx[kb])])
    {
      continue; // one side -> not straddle
    }
    if (n < 2)
    {
      out[static_cast<std::size_t>(n)] = edgeCrossing(w, EdgeEnd{idx[ka], z[ka]}, EdgeEnd{idx[kb], z[kb]});
    }
    ++n;
  }
  return n;
}

// Per vertex: bit 1 = some off-level neighbour lies below level, bit 2 = some lies above.
std::vector<char> offLevelNeighbourSides(const TinField &tin, double level)
{
  std::vector<char> sides(tin.depth.size(), 0);
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const std::array<int, 3> idx = {t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      const auto a = static_cast<std::size_t>(idx[static_cast<std::size_t>(k)]);
      const auto b = static_cast<std::size_t>(idx[static_cast<std::size_t>((k + 1) % 3)]);
      const double za = tin.depth[a];
      const double zb = tin.depth[b];
      if (za == level && zb != level)
      {
        sides[a] |= static_cast<char>(zb < level ? 1 : 2);
      }
      else if (zb == level && za != level)
      {
        sides[b] |= static_cast<char>(za < level ? 1 : 2);
      }
    }
  }
  return sides;
}

// Symbolic side of every vertex for the level walk (#151, #223). Off-level vertices keep their sign;
// an exact-level vertex takes the default tie "z >= level = above", except a free vertex (a sounding
// or an inserted node, not on a chart constraint) whose off-level neighbours all lie below. Such a
// vertex only touches the level: around it the level set has zero area. Walking it as "above" draws a
// zero-width there-and-back sliver along every chain of such vertices (the 93-180 degree spikes of
// #223 on JP44 hidden 10 m), so it is classified with its neighbours. Constrained vertices keep the
// default so source contours are reproduced exactly. One sign per vertex in every face keeps the walk
// a closed 1-manifold (#151). Consistent per-vertex perturbation: Edelsbrunner & Mucke 1990,
// Simulation of Simplicity.
std::vector<char> vertexBelowLevel(const TinField &tin, double level)
{
  const std::size_t n = tin.depth.size();
  std::vector<char> pinned(n, 0);
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    pinned[static_cast<std::size_t>(c.u)] = 1;
    pinned[static_cast<std::size_t>(c.v)] = 1;
  }
  const std::vector<char> sides = offLevelNeighbourSides(tin, level);
  std::vector<char> below(n, 0);
  for (std::size_t i = 0; i < n; ++i)
  {
    const double z = tin.depth[i];
    const bool touchesOnly = z == level && pinned[i] == 0 && sides[i] == 1;
    below[i] = static_cast<char>(z < level || touchesOnly);
  }
  return below;
}

struct ExactEdgeScan
{
  const TinField &tin;
  double level = 0.0;
  std::set<std::pair<int, int>> emitted;
};

void exactEdgeSegment(const ExactEdgeScan &scan, int a, int b, int face, IsoLevel &out)
{
  const Point &pa = scan.tin.ct.mesh.vertices[static_cast<std::size_t>(a)];
  const Point &pb = scan.tin.ct.mesh.vertices[static_cast<std::size_t>(b)];
  out.segs.push_back(IsoSeg{static_cast<double>(pa.x), static_cast<double>(pa.y), static_cast<double>(pb.x),
                            static_cast<double>(pb.y), face});
}

void exactEdgesInFace(ExactEdgeScan &scan, int f, IsoLevel &out)
{
  const Triangle &t = scan.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  const std::array<double, 3> z = faceDepths(scan.tin, f);
  if (z[0] == scan.level && z[1] == scan.level && z[2] == scan.level)
  {
    return;
  }
  for (int k = 0; k < 3; ++k)
  {
    const int a = idx[static_cast<std::size_t>(k)];
    const int b = idx[static_cast<std::size_t>((k + 1) % 3)];
    const bool exact =
        z[static_cast<std::size_t>(k)] == scan.level && z[static_cast<std::size_t>((k + 1) % 3)] == scan.level;
    if (exact && scan.emitted.insert(std::minmax(a, b)).second)
    {
      exactEdgeSegment(scan, a, b, f, out);
    }
  }
}

} // namespace

IsoLevel contourLevel(const TinField &tin, double level) { return contourLevel(tin, level, {}); }

IsoLevel contourLevel(const TinField &tin, double level, const std::vector<bool> &skipFace)
{
  IsoLevel out;
  out.level = level;
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  const std::vector<char> below = vertexBelowLevel(tin, level);
  const LevelWalk walk{v, below, level};
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    if (static_cast<std::size_t>(f) < skipFace.size() && skipFace[static_cast<std::size_t>(f)])
    {
      continue;
    }
    const Triangle &t = tris[static_cast<std::size_t>(f)];
    assert(orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                    v[static_cast<std::size_t>(t.c)]) != 0); // trip-wire: zero-area face
    const std::array<double, 3> z = faceDepths(tin, f);
    const std::array<int, 3> idx = {t.a, t.b, t.c};
    std::array<Crossing, 2> pts{};
    if (faceCrossings(walk, idx, z, pts) == 2 && !sameXy(pts[0], pts[1]))
    {
      out.segs.push_back(IsoSeg{pts[0].x, pts[0].y, pts[1].x, pts[1].y, f});
    }
  }
  return out;
}

IsoLevel contourLevelExactEdges(const TinField &tin, double level)
{
  IsoLevel out = contourLevel(tin, level);
  ExactEdgeScan scan{tin, level, {}};
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    exactEdgesInFace(scan, f, out);
  }
  return out;
}

std::vector<IsoLevel> contourLevels(const TinField &tin, const std::vector<double> &levels)
{
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  for (const double level : levels)
  {
    out.push_back(contourLevel(tin, level));
  }
  return out;
}

} // namespace leadline
