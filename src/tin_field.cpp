#include <cassert>
#include <cstddef>
#include <utility>

#include "point.h"
#include "tin_build.h"
#include "tin_face.h"

namespace leadline
{

TinField buildTinField(ConstrainedTriangulation ct, std::vector<double> depth)
{
  assert(depth.size() == ct.mesh.vertices.size());
  TinField tin;
  tin.ct = std::move(ct);
  tin.depth = std::move(depth);
  return tin;
}

P1Triangle faceTriangle(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return P1Triangle{v[static_cast<std::size_t>(t.a)],         v[static_cast<std::size_t>(t.b)],
                    v[static_cast<std::size_t>(t.c)],         tin.depth[static_cast<std::size_t>(t.a)],
                    tin.depth[static_cast<std::size_t>(t.b)], tin.depth[static_cast<std::size_t>(t.c)]};
}

std::array<double, 3> faceDepths(const TinField &tin, int face)
{
  const P1Triangle tri = faceTriangle(tin, face);
  return {tri.za, tri.zb, tri.zc};
}

double faceMeanEdge(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const auto &v = tin.ct.mesh.vertices;
  return (dist(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]) +
          dist(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]) +
          dist(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)])) /
         3.0;
}

Point centroid(const P1Triangle &tri)
{
  return Point{(tri.a.x + tri.b.x + tri.c.x) / 3, (tri.a.y + tri.b.y + tri.c.y) / 3};
}

Point faceCentroid(const TinField &tin, int face) { return centroid(faceTriangle(tin, face)); }

} // namespace leadline
