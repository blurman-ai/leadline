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

} // namespace
} // namespace leadline
