#include "preprocess/contour_collapse.h"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>
#include <vector>

namespace leadline
{

namespace
{

// Чебышёв-расстояние пары узлов в grid-units (max |dx|,|dy|).
std::int64_t chebyshev(const Point &a, const Point &b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }

// Кандидат на слияние: НЕ-стенное контурное ребро, равная глубина концов, Чебышёв <= 1.
bool isMergeableNeedle(const CdtInput &in, const ConstraintSegment &c)
{
  if (c.wall)
  {
    return false;
  }
  const std::size_t u = static_cast<std::size_t>(c.u);
  const std::size_t v = static_cast<std::size_t>(c.v);
  if (in.wallNode[u] || in.wallNode[v] || in.depth[u] != in.depth[v])
  {
    return false;
  }
  return chebyshev(in.nodes[u], in.nodes[v]) <= 1;
}

// Один проход: слить мёрджабл-иглы. Узел участвует не более одного раза (touched) -> смещение
// любого оригинала <= 1 клетки. Меньший индекс остаётся якорем (move=больший индекс).
void planMerges(const CdtInput &in, std::vector<int> &remap, CollapseStats &stats)
{
  std::vector<bool> touched(in.nodes.size(), false);
  for (const ConstraintSegment &c : in.constraints)
  {
    if (!isMergeableNeedle(in, c))
    {
      continue;
    }
    const int keep = std::min(c.u, c.v);
    const int move = std::max(c.u, c.v);
    if (touched[static_cast<std::size_t>(keep)] || touched[static_cast<std::size_t>(move)])
    {
      continue;
    }
    touched[static_cast<std::size_t>(keep)] = true;
    touched[static_cast<std::size_t>(move)] = true;
    remap[static_cast<std::size_t>(move)] = keep;
    ++stats.mergedPairs;
    stats.maxDisplacement = std::max(stats.maxDisplacement, chebyshev(in.nodes[static_cast<std::size_t>(keep)],
                                                                      in.nodes[static_cast<std::size_t>(move)]));
  }
}

// Перенумеровать выжившие узлы (remap[i]==i) в плотный диапазон, перенести глубину/wall-флаг.
std::vector<int> compactNodes(const CdtInput &in, const std::vector<int> &remap, CdtInput &out)
{
  std::vector<int> dense(in.nodes.size(), -1);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    if (remap[i] != static_cast<int>(i))
    {
      continue;
    }
    dense[i] = static_cast<int>(out.nodes.size());
    out.nodes.push_back(in.nodes[i]);
    out.depth.push_back(in.depth[i]);
    out.wallNode.push_back(in.wallNode[i]);
  }
  return dense;
}

// Перенести constraints через remap+dense, отбросить вырожденные и дубликаты.
void rebuildConstraints(const CdtInput &in, const std::vector<int> &remap, const std::vector<int> &dense, CdtInput &out)
{
  std::set<std::pair<int, int>> seen;
  for (const ConstraintSegment &c : in.constraints)
  {
    const int ru = dense[static_cast<std::size_t>(remap[static_cast<std::size_t>(c.u)])];
    const int rv = dense[static_cast<std::size_t>(remap[static_cast<std::size_t>(c.v)])];
    if (ru == rv)
    {
      continue;
    }
    const std::pair<int, int> key{std::min(ru, rv), std::max(ru, rv)};
    if (!seen.insert(key).second)
    {
      continue;
    }
    out.constraints.push_back(ConstraintSegment{ru, rv, c.wall});
  }
}

} // namespace

CollapseResult collapseContourNeedles(const CdtInput &in)
{
  CollapseResult res;
  std::vector<int> remap(in.nodes.size());
  for (std::size_t i = 0; i < remap.size(); ++i)
  {
    remap[i] = static_cast<int>(i);
  }
  planMerges(in, remap, res.stats);
  const std::vector<int> dense = compactNodes(in, remap, res.input);
  rebuildConstraints(in, remap, dense, res.input);
  return res;
}

} // namespace leadline
