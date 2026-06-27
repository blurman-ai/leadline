#include "tin_field.h"

#include <cassert>
#include <cstddef>
#include <utility>

#include "point.h"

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

std::array<double, 3> faceDepths(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  return {tin.depth[static_cast<std::size_t>(t.a)], tin.depth[static_cast<std::size_t>(t.b)],
          tin.depth[static_cast<std::size_t>(t.c)]};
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

Point faceCentroid(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return Point{
      (v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x + v[static_cast<std::size_t>(t.c)].x) /
          3,
      (v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y + v[static_cast<std::size_t>(t.c)].y) /
          3};
}

} // namespace leadline
