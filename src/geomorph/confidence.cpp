#include "geomorph/confidence.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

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

} // namespace

double referenceScale(const TinField &tin)
{
  const auto &v = tin.ct.mesh.vertices;
  double sum = 0.0;
  int n = 0;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    sum += dist(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]);
    sum += dist(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]);
    sum += dist(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)]);
    n += 3;
  }
  return (n > 0) ? sum / n : 1.0;
}

double confidenceAt(const TinField &tin, int face, Point q, double dRef)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const auto &v = tin.ct.mesh.vertices;
  const double d = std::min({dist(v[static_cast<std::size_t>(t.a)], q), dist(v[static_cast<std::size_t>(t.b)], q),
                             dist(v[static_cast<std::size_t>(t.c)], q)});
  const double r = d / dRef;
  return std::exp(-r * r);
}

} // namespace leadline
