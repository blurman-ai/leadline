#include "geomorph/slope.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

// Compass-пеленг [0,360) направления (dx,dy): N(+y)=0°, E(+x)=90°.
double compass(double dx, double dy)
{
  double a = std::atan2(dx, dy) * 180.0 / kPi;
  if (a < 0.0)
  {
    a += 360.0;
  }
  if (a >= 360.0) // крошечный отрицательный угол при +360 округляется ровно в 360 — держим [0,360)
  {
    a = 0.0;
  }
  return a;
}

} // namespace

FaceSlope faceSlope(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const std::int64_t bax = b.x - a.x;
  const std::int64_t bay = b.y - a.y;
  const std::int64_t cax = c.x - a.x;
  const std::int64_t cay = c.y - a.y;
  const double area2 = static_cast<double>(bax * cay - bay * cax); // 2·знаковая площадь, точно в int64
  const double zba = tin.depth[static_cast<std::size_t>(t.b)] - tin.depth[static_cast<std::size_t>(t.a)];
  const double zca = tin.depth[static_cast<std::size_t>(t.c)] - tin.depth[static_cast<std::size_t>(t.a)];
  const double dzdx = (zba * static_cast<double>(cay) - zca * static_cast<double>(bay)) / area2;
  const double dzdy = (zca * static_cast<double>(bax) - zba * static_cast<double>(cax)) / area2;
  const bool flat = (dzdx == 0.0 && dzdy == 0.0);
  return FaceSlope{dzdx, dzdy, std::atan(std::sqrt(dzdx * dzdx + dzdy * dzdy)), flat ? -1.0 : compass(dzdx, dzdy)};
}

std::vector<FaceSlope> faceSlopes(const TinField &tin)
{
  std::vector<FaceSlope> out;
  out.reserve(tin.ct.mesh.triangles.size());
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    out.push_back(faceSlope(tin, f));
  }
  return out;
}

} // namespace leadline
