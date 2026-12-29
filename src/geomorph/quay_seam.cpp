#include "geomorph/quay_seam.h"

#include <algorithm>
#include <array>
#include <map>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

#include "dcel_ops.h"

namespace leadline
{
namespace
{

int root(std::vector<int> &parent, int i)
{
  while (parent[i] != i)
  {
    i = parent[i] = parent[parent[i]];
  }
  return i;
}

using Tops = std::map<int, double>;

Tops quayEdges(const Dcel &dcel, const QuayDepths &depths)
{
  Tops out;
  for (int i = 0; i < static_cast<int>(dcel.halfEdges.size()); ++i)
  {
    const HalfEdge &e = dcel.halfEdges[i];
    if (e.wall)
      if (const auto top = depths.top(dcel.vertices[e.origin], dcel.vertices[halfEdgeDest(dcel, i)]))
        out.emplace(i, *top);
  }
  return out;
}

std::vector<int> cornerFans(const Dcel &dcel, const Tops &tops, const std::vector<bool> &land)
{
  std::vector<int> parent(dcel.halfEdges.size());
  std::iota(parent.begin(), parent.end(), 0);
  for (int i = 0; i < static_cast<int>(parent.size()); ++i)
  {
    const HalfEdge &e = dcel.halfEdges[i];
    if (e.twin < 0 || e.wall || tops.count(i) != 0)
      continue;
    const HalfEdge &twin = dcel.halfEdges[e.twin];
    if (land[e.face] == land[twin.face])
      parent[root(parent, i)] = root(parent, twin.next);
  }
  for (int i = 0; i < static_cast<int>(parent.size()); ++i)
    parent[i] = root(parent, i);
  return parent;
}

struct Fan
{
  int original;
  int node = -1;
  QuayFoot kind = QuayFoot::None;
  std::optional<double> depth;
};

void offer(Fan &fan, QuayFoot kind, std::optional<double> depth)
{
  const auto rank = [](QuayFoot source)
  {
    switch (source)
    {
    case QuayFoot::Charted:
      return 3;
    case QuayFoot::Dredged:
      return 2;
    case QuayFoot::Inferred:
      return 1;
    default:
      return 0;
    }
  };
  if (!fan.depth || rank(kind) > rank(fan.kind) || (kind == fan.kind && depth && *depth < *fan.depth))
  {
    fan.kind = kind;
    fan.depth = depth;
  }
}

std::map<int, Fan> quayFans(const Dcel &dcel, const QuayDepths &depths, const Tops &tops, const std::vector<int> &roots,
                            const std::vector<bool> &land)
{
  std::map<int, Fan> fans;
  for (const auto &[i, top] : tops)
  {
    const HalfEdge &e = dcel.halfEdges[i];
    const Point a = dcel.vertices[e.origin];
    const Point b = dcel.vertices[halfEdgeDest(dcel, i)];
    for (int corner : {i, e.next})
    {
      const int v = dcel.halfEdges[corner].origin;
      Fan &fan = fans.try_emplace(roots[corner], Fan{v, -1, QuayFoot::None, std::nullopt}).first->second;
      if (land[e.face])
        offer(fan, QuayFoot::None, top);
      else if (const auto z = depths.charted(dcel.vertices[v]))
        offer(fan, QuayFoot::Charted, z);
      else if (const auto z = depths.dredged(a, b))
        offer(fan, QuayFoot::Dredged, z);
      else if (const auto z = depths.foot(a, b, dcel.vertices[v]))
        offer(fan, QuayFoot::Inferred, z);
      else
        offer(fan, QuayFoot::Unknown, std::nullopt);
    }
  }
  return fans;
}

int addFanNodes(TinField &out, std::map<int, Fan> &fans, int firstNew)
{
  auto &pts = out.ct.mesh.vertices;
  const int oldSize = static_cast<int>(pts.size());
  out.quayFeet.resize(oldSize, QuayFoot::None);
  const auto append = [&](Fan &fan)
  {
    fan.node = static_cast<int>(pts.size());
    const Point p = pts[fan.original];
    const double z = fan.depth ? *fan.depth : out.depth[fan.original];
    pts.push_back(p);
    out.depth.push_back(z);
    out.quayFeet.push_back(fan.kind);
  };
  for (auto &[_, fan] : fans)
    if (!inferredQuayFoot(fan.kind))
      append(fan);
  const int fixed = static_cast<int>(pts.size()) - oldSize;
  std::rotate(pts.begin() + firstNew, pts.begin() + oldSize, pts.end());
  std::rotate(out.depth.begin() + firstNew, out.depth.begin() + oldSize, out.depth.end());
  std::rotate(out.quayFeet.begin() + firstNew, out.quayFeet.begin() + oldSize, out.quayFeet.end());
  for (auto &[_, fan] : fans)
    if (inferredQuayFoot(fan.kind))
      append(fan);
    else
      fan.node += firstNew - oldSize;
  return fixed;
}

struct Seam
{
  const Dcel &dcel;
  const Tops &tops;
  const std::vector<int> &roots;
  const std::vector<bool> &land;
};

TinField duplicateCorners(const TinField &tin, const Seam &seam, std::map<int, Fan> &fans, int firstNew)
{
  const auto &[dcel, tops, roots, land] = seam;
  TinField out = tin;
  const int fixed = addFanNodes(out, fans, firstNew);
  const auto node = [&](int corner)
  {
    const auto it = fans.find(roots[corner]);
    const int v = dcel.halfEdges[corner].origin;
    return it != fans.end() ? it->second.node : v + (v < firstNew ? 0 : fixed);
  };
  auto &triangles = out.ct.mesh.triangles;
  out.ct.constrained.clear();
  for (int i = 0; i < static_cast<int>(dcel.halfEdges.size()); i += 3)
    triangles[i / 3] = {node(i), node(i + 1), node(i + 2)};
  for (int i = 0; i < static_cast<int>(dcel.halfEdges.size()); ++i)
  {
    const HalfEdge &e = dcel.halfEdges[i];
    if (e.constrained && (e.twin < i || node(i) != node(dcel.halfEdges[e.twin].next) || node(e.next) != node(e.twin)))
      out.ct.constrained.push_back({node(i), node(e.next), e.wall});
    const auto top = tops.find(i);
    if (top != tops.end() && !land[e.face])
      out.quayPanels.push_back({node(i), node(e.next), top->second, e.face});
  }
  return out;
}

} // namespace

TinField splitQuaySeam(const TinField &tin, const QuayDepths &depths, const std::vector<bool> &land, int firstNew)
{
  if (depths.empty())
    return tin;
  const Dcel dcel = buildDcel(tin.ct);
  const Tops tops = quayEdges(dcel, depths);
  if (tops.empty())
    return tin;
  const std::vector<int> roots = cornerFans(dcel, tops, land);
  auto fans = quayFans(dcel, depths, tops, roots, land);
  return duplicateCorners(tin, {dcel, tops, roots, land}, fans, firstNew);
}

} // namespace leadline
