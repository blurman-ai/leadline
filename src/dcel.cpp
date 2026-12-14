#include <array>
#include <cstddef>
#include <map>
#include <utility>

#include "dcel_ops.h"

namespace leadline
{

namespace
{

using DirMap = std::map<std::pair<int, int>, int>;

const HalfEdge &heAt(const Dcel &d, int he) { return d.halfEdges[static_cast<std::size_t>(he)]; }
HalfEdge &heAt(Dcel &d, int he) { return d.halfEdges[static_cast<std::size_t>(he)]; }

// Three half-edges per triangle: origin, face, next (CCW cycle). twin/flags — later.
void buildHalfEdges(const ConstrainedTriangulation &ct, Dcel &d)
{
  for (int ti = 0; ti < static_cast<int>(ct.mesh.triangles.size()); ++ti)
  {
    const Triangle &t = ct.mesh.triangles[static_cast<std::size_t>(ti)];
    const std::array<int, 3> v = {t.a, t.b, t.c};
    const int base = 3 * ti;
    for (int k = 0; k < 3; ++k)
    {
      HalfEdge &he = heAt(d, base + k);
      he.origin = v[static_cast<std::size_t>(k)];
      he.face = ti;
      he.next = base + (k + 1) % 3;
    }
  }
}

// (origin, dest) -> half-edge index. dest is retrieved via already-set next.
DirMap buildDirMap(const Dcel &d)
{
  DirMap dir;
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    dir[{heAt(d, he).origin, halfEdgeDest(d, he)}] = he;
  }
  return dir;
}

void pairTwins(Dcel &d, const DirMap &dir)
{
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const auto it = dir.find({halfEdgeDest(d, he), heAt(d, he).origin});
    heAt(d, he).twin = (it != dir.end()) ? it->second : -1;
  }
}

void applyFlags(const ConstrainedTriangulation &ct, Dcel &d, const DirMap &dir)
{
  for (const ConstraintSegment &c : ct.constrained)
  {
    for (const auto &key : {std::make_pair(c.u, c.v), std::make_pair(c.v, c.u)})
    {
      const auto it = dir.find(key);
      if (it != dir.end())
      {
        heAt(d, it->second).constrained = true;
        heAt(d, it->second).wall = c.wall;
      }
    }
  }
}

} // namespace

int halfEdgeDest(const Dcel &dcel, int he) { return heAt(dcel, heAt(dcel, he).next).origin; }

int apexOf(const Dcel &dcel, int he) { return heAt(dcel, heAt(dcel, heAt(dcel, he).next).next).origin; }

int neighborFace(const Dcel &dcel, int he)
{
  const HalfEdge &h = heAt(dcel, he);
  if (h.wall || h.twin < 0)
  {
    return -1;
  }
  return heAt(dcel, h.twin).face;
}

Dcel buildDcel(const ConstrainedTriangulation &ct)
{
  Dcel d;
  d.vertices = ct.mesh.vertices;
  d.halfEdges.resize(3 * ct.mesh.triangles.size());
  buildHalfEdges(ct, d);
  const DirMap dir = buildDirMap(d);
  pairTwins(d, dir);
  applyFlags(ct, d, dir);
  return d;
}

std::map<std::pair<std::int64_t, std::int64_t>, int> vertexIndex(const Dcel &dcel)
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> m;
  for (std::size_t i = 0; i < dcel.vertices.size(); ++i)
  {
    m[{dcel.vertices[i].x, dcel.vertices[i].y}] = static_cast<int>(i);
  }
  return m;
}

} // namespace leadline
