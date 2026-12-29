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

std::vector<int> removeUnknown(TinField &tin)
{
  removeUnknownFaces(tin);
  std::vector<int> remap(tin.depth.size(), -1);
  tin.quayFeet.resize(tin.depth.size(), QuayFoot::None);
  int kept = 0;
  for (int v = 0; v < static_cast<int>(tin.depth.size()); ++v)
  {
    if (tin.quayFeet[v] == QuayFoot::Unknown)
      continue;
    remap[v] = kept;
    tin.quayFeet[kept] = tin.quayFeet[v];
    if (!tin.limited.empty())
      tin.limited[kept] = tin.limited[v];
    tin.depth[kept] = tin.depth[v];
    tin.ct.mesh.vertices[kept++] = tin.ct.mesh.vertices[v];
  }
  if (!tin.limited.empty())
    tin.limited.resize(kept);
  tin.quayFeet.resize(kept);
  tin.depth.resize(kept);
  tin.ct.mesh.vertices.resize(kept);
  for (Triangle &t : tin.ct.mesh.triangles)
    t = {remap[t.a], remap[t.b], remap[t.c]};
  return remap;
}

} // namespace

void addQuaySkin(TinField &tin)
{
  if (tin.quayPanels.empty())
    return;
  const std::vector<int> remap = removeUnknown(tin);
  tin.ct.constrained.clear(); // display mesh has no planar traversal contract
  for (const QuayPanel &panel : tin.quayPanels)
    if (remap[panel.a] >= 0 && remap[panel.b] >= 0)
      appendPanel(tin, {remap[panel.a], remap[panel.b], panel.topDepth, panel.face});
  tin.quayPanels.clear();
}

} // namespace leadline
