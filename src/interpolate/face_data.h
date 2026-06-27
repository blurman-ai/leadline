#pragma once

#include <algorithm>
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

// Barycentric weights of q in a micro-triangle — any type M with V2 corners a,b,c
// (Clough-Tocher / Powell-Sabin macro-element patches).
template <typename M> std::array<double, 3> microBary(const M &m, const V2 &q)
{
  const double d = det(m.a, m.b, m.c);
  return {det(q, m.b, m.c) / d, det(m.a, q, m.c) / d, det(m.a, m.b, q) / d};
}

// Index of the micro-patch best containing q (max of min-barycentric), with its weights in uvw.
template <std::size_t N, typename M>
std::size_t pickMicro(const std::array<M, N> &micros, const V2 &q, std::array<double, 3> &uvw)
{
  std::size_t best = 0;
  double bestMin = -1e300;
  for (std::size_t i = 0; i < N; ++i)
  {
    const std::array<double, 3> w = microBary(micros[i], q);
    const double mn = std::min({w[0], w[1], w[2]});
    if (mn > bestMin)
    {
      bestMin = mn;
      best = i;
      uvw = w;
    }
  }
  return best;
}

} // namespace leadline
