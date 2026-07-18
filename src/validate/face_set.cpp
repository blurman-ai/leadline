#include "validate/face_set.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "interpolate/sample.h"

namespace leadline
{

std::vector<int> faceSetOfWorldSamples(const Stage4Mesh &mesh, const std::vector<std::array<double, 2>> &pts)
{
  std::vector<int> order;
  std::vector<char> seen(mesh.tin.ct.mesh.triangles.size(), 0);
  int hint = 0;
  for (const std::array<double, 2> &wp : pts)
  {
    const Point g = mesh.quant.toGrid(wp[0], wp[1]);
    const int f = locateFace(mesh.dcel, g, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    if (!seen[static_cast<std::size_t>(f)])
    {
      seen[static_cast<std::size_t>(f)] = 1;
      order.push_back(f);
    }
  }
  return order;
}

std::vector<std::array<double, 2>> samplePolylinesAt1m(const Stage4Mesh &mesh,
                                                       const std::vector<std::vector<Point>> &polys)
{
  constexpr double kStepM = 1.0;
  std::vector<std::array<double, 2>> pts;
  for (const std::vector<Point> &poly : polys)
  {
    for (std::size_t k = 0; k + 1 < poly.size(); ++k)
    {
      const double ax = mesh.quant.toWorldX(poly[k].x);
      const double ay = mesh.quant.toWorldY(poly[k].y);
      const double bx = mesh.quant.toWorldX(poly[k + 1].x);
      const double by = mesh.quant.toWorldY(poly[k + 1].y);
      const int nSteps = std::max(1, static_cast<int>(std::hypot(bx - ax, by - ay) / kStepM));
      for (int s = 0; s <= nSteps; ++s)
      {
        const double t = static_cast<double>(s) / nSteps;
        pts.push_back({ax + (bx - ax) * t, ay + (by - ay) * t});
      }
    }
  }
  return pts;
}

} // namespace leadline
