#include "cdt_input.h"

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "depare_contour.h"

namespace leadline
{

namespace
{

using NodeIndex = std::map<std::pair<std::int64_t, std::int64_t>, int>;

// Вернуть индекс узла p, создав его при первом появлении (дедуп по точной координате).
// isWall помечает узел стеной ТОЛЬКО при создании — совпавший с соундингом/контуром остаётся не-стенным.
int addNode(CdtInput &in, NodeIndex &idx, const Point &p, double d, bool isWall)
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
  in.wallNode.push_back(isWall);
  idx.emplace(key, id);
  return id;
}

void addConstraint(CdtInput &in, NodeIndex &idx, const Segment &seg, double d, bool wall)
{
  const int ia = addNode(in, idx, seg.a, d, wall);
  const int ib = addNode(in, idx, seg.b, d, wall);
  if (ia != ib) // вырожденный (нулевой длины) сегмент пропускаем
  {
    in.constraints.push_back(ConstraintSegment{ia, ib, wall});
  }
}

std::int64_t sqDist(const Point &a, const Point &b)
{
  const std::int64_t dx = a.x - b.x;
  const std::int64_t dy = a.y - b.y;
  return dx * dx + dy * dy;
}

// Ближайший НЕ-стенной сосед узла v по one-ring (полурёбра с началом v); ties -> меньший индекс.
int oneRingNearestNonWall(const Dcel &dcel, const std::vector<bool> &wallNode, int v)
{
  int best = -1;
  std::int64_t bestD2 = 0;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(h)].origin != v)
    {
      continue;
    }
    const int w = halfEdgeDest(dcel, h);
    if (wallNode[static_cast<std::size_t>(w)])
    {
      continue;
    }
    const std::int64_t d2 =
        sqDist(dcel.vertices[static_cast<std::size_t>(v)], dcel.vertices[static_cast<std::size_t>(w)]);
    if (best < 0 || d2 < bestD2 || (d2 == bestD2 && w < best))
    {
      best = w;
      bestD2 = d2;
    }
  }
  return best;
}

} // namespace

CdtInput cdtInputFromChart(const SparseChart &chart)
{
  CdtInput in;
  NodeIndex idx;
  for (const Sounding &s : chart.soundings)
  {
    addNode(in, idx, s.pos, s.depth, false);
  }
  // Изобаты: исходные DEPCNT. Если их нет — восстановить из границ депт-арей (S-57 UOC §5.4.3):
  // ребро двух смежных DEPARE = изобата на стыке диапазонов. Так DEPARE-only чарты тоже несут TIN.
  std::vector<Contour> fromDepare;
  if (chart.contours.empty())
  {
    fromDepare = contoursFromDepare(chart.depare);
  }
  const std::vector<Contour> &contours = chart.contours.empty() ? fromDepare : chart.contours;
  for (const Contour &c : contours)
  {
    for (const Segment &seg : c.segments)
    {
      addConstraint(in, idx, seg, c.level, false);
    }
  }
  // 094 ВРЕМЕННО ОТКЛЮЧЕНО: наив-TIN строится ТОЛЬКО из соундингов и изобат — не должен знать про
  // стену (как и про полки/вершины дем). Стена как констрейнт даёт узлы-стены -> resolveWallNodeDepth
  // копирует в них глубину соседа (терраса) и зазор до контура (сливеры). Стену детектим ПОТОМ по
  // сгущению изобат + излому нормалей, а не вкладываем. Код оставлен для геоморф-разговора (054).
  for (const Wall &w : chart.walls) // EXPERIMENT wall-ON
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      addConstraint(in, idx, Segment{w.line[i], w.line[i + 1]}, 0.0, true);
    }
  }
  return in;
}

void resolveWallNodeDepth(const Dcel &dcel, CdtInput &in)
{
  for (int v = 0; v < static_cast<int>(in.wallNode.size()); ++v)
  {
    if (!in.wallNode[static_cast<std::size_t>(v)])
    {
      continue;
    }
    const int best = oneRingNearestNonWall(dcel, in.wallNode, v);
    if (best >= 0)
    {
      in.depth[static_cast<std::size_t>(v)] = in.depth[static_cast<std::size_t>(best)];
    }
  }
}

} // namespace leadline
