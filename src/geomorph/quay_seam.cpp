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

} // namespace
} // namespace leadline
