#include "export/quay_skin.h"

#include <algorithm>
#include <vector>

#include "land_mask.h"

namespace leadline
{
namespace
{

int addTop(TinField &tin, int end, double depth)
{
  const int i = static_cast<int>(tin.depth.size());
  const Point p = tin.ct.mesh.vertices[end];
  tin.ct.mesh.vertices.push_back(p);
  tin.depth.push_back(depth);
  return i;
}

void appendPanel(TinField &tin, const QuayPanel &panel)
{
  const int a = panel.a;
  const int b = panel.b;
  const double top = panel.topDepth;
  const int ta = tin.depth[a] == top ? a : addTop(tin, a, top);
  const int tb = tin.depth[b] == top ? b : addTop(tin, b, top);
  if (a != ta)
    tin.ct.mesh.triangles.push_back({a, ta, b});
  if (b != tb)
    tin.ct.mesh.triangles.push_back({ta, tb, b});
}

void removeUnknownFaces(TinField &tin)
{
  auto &triangles = tin.ct.mesh.triangles;
  std::vector<Triangle> visible;
  visible.reserve(triangles.size());
  for (int i = 0; i < static_cast<int>(triangles.size()); ++i)
    if (!unknownQuayFace(tin, i))
      visible.push_back(triangles[i]);
  triangles = std::move(visible);
}

} // namespace
} // namespace leadline
