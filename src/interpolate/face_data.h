#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// 2D point in grid units (double) — working type for face-local interpolation math.
struct V2
{
  double x;
  double y;
};

// Twice the signed area of (a,b,c); building block for barycentric weights and orientation.
inline double det(const V2 &a, const V2 &b, const V2 &c)
{
  return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

// Gradient·vector, g = (dz/dx, dz/dy).
inline double gdot(const std::array<double, 2> &g, const V2 &v) { return g[0] * v.x + g[1] * v.y; }

// Per-face vertex positions (grid), depths, and vertex-gradients — the common input every
// face-local interpolant (coons/nielson/clough-tocher/powell-sabin) reads from the TIN.
struct FaceData
{
  std::array<V2, 3> u;                    // corner positions (grid)
  std::array<double, 3> f;                // corner depths
  std::array<std::array<double, 2>, 3> g; // corner gradients (dz/dx, dz/dy)
};

inline FaceData faceData(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  FaceData fd;
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(idx[i])];
    fd.u[i] = {static_cast<double>(p.x), static_cast<double>(p.y)};
    fd.f[i] = tin.depth[static_cast<std::size_t>(idx[i])];
    fd.g[i] = vgrad[static_cast<std::size_t>(idx[i])];
  }
  return fd;
}

// Barycentric weights of q within the face triangle.
inline std::array<double, 3> baryW(const FaceData &fd, const V2 &q)
{
  const double d = det(fd.u[0], fd.u[1], fd.u[2]);
  return {det(q, fd.u[1], fd.u[2]) / d, det(fd.u[0], q, fd.u[2]) / d, det(fd.u[0], fd.u[1], q) / d};
}

} // namespace leadline
