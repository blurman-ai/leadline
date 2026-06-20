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

// Изотропные гауссовы веса (для кривизны направление не навязываем).
std::vector<double> isoWeights(const TinField &tin, const std::vector<int> &nodes, Point q, double h)
{
  std::vector<double> w;
  w.reserve(nodes.size());
  for (const int v : nodes)
  {
    const double d = dist(tin.ct.mesh.vertices[static_cast<std::size_t>(v)], q) / h;
    w.push_back(std::exp(-0.5 * d * d));
  }
  return w;
}

// Знаковая plan-кривизна из коэффициентов фита [a,b,c,d,e,f]; масштаб (2/h)/g2^1.5>0 знак не меняет.
double planCurvFromQuad(const std::array<double, 6> &c)
{
  const double b = c[1];
  const double cy = c[2];
  const double g2 = b * b + cy * cy;
  if (g2 <= 0.0) // нет градиента -> склон/плоско, кривизны не заявляем
  {
    return 0.0;
  }
  return (c[3] * cy * cy - c[4] * b * cy + c[5] * b * b) / std::pow(g2, 1.5);
}

} // namespace

double planCurvatureAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const double h = faceH(tin, face);
  const std::vector<int> nodes = kRingNodes(af, dcel, {t.a, t.b, t.c}, af.params.kRing);
  const std::optional<std::array<double, 6>> c = fitLocalQuad(tin, nodes, isoWeights(tin, nodes, q, h), q, h);
  return c ? planCurvFromQuad(*c) : 0.0;
}

} // namespace leadline
