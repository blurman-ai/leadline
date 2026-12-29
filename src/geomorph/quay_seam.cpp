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

} // namespace
} // namespace leadline
