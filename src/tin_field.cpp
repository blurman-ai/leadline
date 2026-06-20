#include "tin_field.h"

#include <cassert>
#include <cstddef>
#include <utility>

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

} // namespace leadline
