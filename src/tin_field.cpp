#include "tin_field.h"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <utility>

#include "point.h"

namespace leadline
{

namespace
{

double edgeLen(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return std::sqrt(dx * dx + dy * dy);
}

} // namespace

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
  return (edgeLen(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]) +
          edgeLen(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]) +
          edgeLen(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)])) /
         3.0;
}

} // namespace leadline
