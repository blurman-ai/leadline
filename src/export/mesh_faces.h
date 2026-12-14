#pragma once

#include <cstddef>
#include <vector>

#include "debug/probe.h"
#include "stage4_mesh.h"

namespace leadline
{

// World-space vertices of one TIN face, appended as 3 Vec3 (x, y, depth) to dst.
// Single source for the gallery and viewer feature-face builders.
inline void pushWorldFace(std::vector<Vec3> &dst, const Stage4Mesh &mesh, int face)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  for (const int vi : {t.a, t.b, t.c})
  {
    const Point &p = v[static_cast<std::size_t>(vi)];
    dst.push_back({mesh.quant.toWorldX(p.x), mesh.quant.toWorldY(p.y), mesh.tin.depth[static_cast<std::size_t>(vi)]});
  }
}

} // namespace leadline
