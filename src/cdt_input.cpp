#include "cdt_input.h"

#include <cstdint>
#include <map>
#include <utility>

namespace leadline
{

namespace
{

using NodeIndex = std::map<std::pair<std::int64_t, std::int64_t>, int>;

// Вернуть индекс узла p, создав его при первом появлении (дедуп по точной координате).
int addNode(CdtInput &in, NodeIndex &idx, const Point &p, double d)
{
  const auto key = std::make_pair(p.x, p.y);
  const auto it = idx.find(key);
  if (it != idx.end())
  {
    return it->second;
  }
  const int id = static_cast<int>(in.nodes.size());
  in.nodes.push_back(p);
  in.depth.push_back(d);
  idx.emplace(key, id);
  return id;
}

void addConstraint(CdtInput &in, NodeIndex &idx, const Segment &seg, double d, bool wall)
{
  const int ia = addNode(in, idx, seg.a, d);
  const int ib = addNode(in, idx, seg.b, d);
  if (ia != ib) // вырожденный (нулевой длины) сегмент пропускаем
  {
    in.constraints.push_back(ConstraintSegment{ia, ib, wall});
  }
}

} // namespace

CdtInput cdtInputFromChart(const SparseChart &chart)
{
  CdtInput in;
  NodeIndex idx;
  for (const Sounding &s : chart.soundings)
  {
    addNode(in, idx, s.pos, s.depth);
  }
  for (const Contour &c : chart.contours)
  {
    for (const Segment &seg : c.segments)
    {
      addConstraint(in, idx, seg, c.level, false);
    }
  }
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      addConstraint(in, idx, Segment{w.line[i], w.line[i + 1]}, 0.0, true);
    }
  }
  return in;
}

} // namespace leadline
