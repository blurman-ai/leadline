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

// Intersection point of level with edge (a,b). Division canonized lo→hi by vertex index
// so shared edge of two faces yields byte-identical point (determinism).
Crossing edgeCrossing(const std::vector<Point> &v, EdgeEnd a, EdgeEnd b, double level)
{
  const EdgeEnd lo = (a.idx <= b.idx) ? a : b;
  const EdgeEnd hi = (a.idx <= b.idx) ? b : a;
  const double t = std::clamp((level - lo.z) / (hi.z - lo.z), kTieOffset, 1.0 - kTieOffset);
  const Point &pl = v[static_cast<std::size_t>(lo.idx)];
  const Point &ph = v[static_cast<std::size_t>(hi.idx)];
  return Crossing{static_cast<double>(pl.x) + t * static_cast<double>(ph.x - pl.x),
                  static_cast<double>(pl.y) + t * static_cast<double>(ph.y - pl.y)};
}

// Intersections of level with face edges. Tie-rule z >= level = "above"; straddle on strictly
// opposite sides → no division by zero. Returns number of intersections (0 or 2).
int faceCrossings(const std::vector<Point> &v, const std::array<int, 3> &idx, const std::array<double, 3> &z,
                  double level, std::array<Crossing, 2> &out)
{
  int n = 0;
  for (int k = 0; k < 3; ++k)
  {
    const EdgeEnd a{idx[static_cast<std::size_t>(k)], z[static_cast<std::size_t>(k)]};
    const EdgeEnd b{idx[static_cast<std::size_t>((k + 1) % 3)], z[static_cast<std::size_t>((k + 1) % 3)]};
    if ((a.z < level) == (b.z < level))
    {
      continue; // one side → not straddle
    }
    if (n < 2)
    {
      out[static_cast<std::size_t>(n)] = edgeCrossing(v, a, b, level);
    }
    ++n;
  }
  return n;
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
    if (faceCrossings(v, idx, z, level, pts) == 2 && !sameXy(pts[0], pts[1]))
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
