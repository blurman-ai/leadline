#include "geomorph/curvature.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include "interpolate/local_quad.h"

namespace leadline
{

namespace
{

double dist(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return std::sqrt(dx * dx + dy * dy);
}

double faceH(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const auto &v = tin.ct.mesh.vertices;
  return (dist(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]) +
          dist(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]) +
          dist(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)])) /
         3.0;
}

} // namespace

double planCurvatureAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> corner = {t.a, t.b, t.c};
  const double h = faceH(tin, face);
  const std::vector<int> nodes = kRingNodes(af, dcel, corner, af.params.kRing);
  std::vector<double> w; // изотропные веса (для кривизны направление не навязываем)
  w.reserve(nodes.size());
  for (const int v : nodes)
  {
    const double d = dist(tin.ct.mesh.vertices[static_cast<std::size_t>(v)], q) / h;
    w.push_back(std::exp(-0.5 * d * d));
  }
  const std::optional<std::array<double, 6>> c = fitLocalQuad(tin, nodes, w, q, h);
  if (!c)
  {
    return 0.0;
  }
  const double b = (*c)[1];  // ∂z/∂sx
  const double cy = (*c)[2]; // ∂z/∂sy
  const double d = (*c)[3];  // ½ ∂²z/∂sx²
  const double e = (*c)[4];  // ∂²z/∂sx∂sy
  const double f = (*c)[5];  // ½ ∂²z/∂sy²
  const double g2 = b * b + cy * cy;
  if (g2 <= 0.0) // нет градиента -> склон/плоско, кривизны не заявляем
  {
    return 0.0;
  }
  // plan curvature: знак = sign(d·cy² − e·b·cy + f·b²); положительный масштаб (2/h)/g2^1.5 знак не меняет.
  return (d * cy * cy - e * b * cy + f * b * b) / std::pow(g2, 1.5);
}

} // namespace leadline
