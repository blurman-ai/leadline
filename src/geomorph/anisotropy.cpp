#include "geomorph/anisotropy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace leadline
{

namespace
{

// Удвоенная площадь грани f (положительна — грани CDT ориентированы CCW).
double faceArea2(const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  return static_cast<double>((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
}

} // namespace

DirectionField solve2x2(double a, double b, double d)
{
  const double tr = a + d;
  const double diff = a - d;
  const double s = std::sqrt(diff * diff + 4.0 * b * b); // λ1−λ2
  const double theta = (diff == 0.0 && b == 0.0) ? 0.0 : 0.5 * std::atan2(2.0 * b, diff);
  const double coherence = (tr > 0.0) ? s / tr : 0.0;
  return DirectionField{theta, coherence};
}

std::vector<DirectionField> vertexDirections(const TinField &tin, const Dcel &dcel,
                                             const std::vector<FaceSlope> &faceGrads)
{
  const std::size_t nv = tin.ct.mesh.vertices.size();
  std::vector<double> sxx(nv, 0.0);
  std::vector<double> sxy(nv, 0.0);
  std::vector<double> syy(nv, 0.0);
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const int v = dcel.halfEdges[static_cast<std::size_t>(he)].origin;
    const int f = dcel.halfEdges[static_cast<std::size_t>(he)].face;
    const double w = faceArea2(tin, f);
    const double gx = faceGrads[static_cast<std::size_t>(f)].dzdx;
    const double gy = faceGrads[static_cast<std::size_t>(f)].dzdy;
    sxx[static_cast<std::size_t>(v)] += w * gx * gx;
    sxy[static_cast<std::size_t>(v)] += w * gx * gy;
    syy[static_cast<std::size_t>(v)] += w * gy * gy;
  }
  std::vector<DirectionField> dirs;
  dirs.reserve(nv);
  for (std::size_t v = 0; v < nv; ++v)
  {
    dirs.push_back(solve2x2(sxx[v], sxy[v], syy[v]));
  }
  return dirs;
}

} // namespace leadline
