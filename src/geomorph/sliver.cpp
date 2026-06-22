#include "geomorph/sliver.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <utility>

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

// Угол при вершине a между рёбрами a→b и a→c (градусы), через atan2(|cross|, dot) — устойчив к тупым углам.
double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x);
  const double uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x);
  const double vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

double minAngle(const Point &a, const Point &b, const Point &c)
{
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

double len2(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return dx * dx + dy * dy;
}

// Середина самого длинного ребра грани (целочисленная).
Point longestEdgeMid(const Point &a, const Point &b, const Point &c)
{
  const double ab = len2(a, b);
  const double bc = len2(b, c);
  const double ca = len2(c, a);
  const Point &p = (ab >= bc && ab >= ca) ? a : (bc >= ca ? b : c);
  const Point &q = (ab >= bc && ab >= ca) ? b : (bc >= ca ? c : a);
  return Point{(p.x + q.x) / 2, (p.y + q.y) / 2};
}

} // namespace

std::vector<Point> sliverSteiner(const Triangulation &mesh, double minAngleDeg)
{
  std::set<std::pair<std::int64_t, std::int64_t>> seen;
  std::vector<Point> out;
  for (const Triangle &t : mesh.triangles)
  {
    const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
    if (minAngle(a, b, c) >= minAngleDeg)
    {
      continue;
    }
    const Point m = longestEdgeMid(a, b, c);
    if (seen.insert({m.x, m.y}).second)
    {
      out.push_back(m);
    }
  }
  return out;
}

} // namespace leadline
