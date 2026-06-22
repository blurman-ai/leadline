#include "geomorph/carve.h"

#include <algorithm>
#include <utility>

namespace leadline
{

namespace
{

// DEPARE-bracket исходной глубины d по уровням контуров: [наиб. level ≤ d, наим. level ≥ d].
// Возвращает верхнюю границу (наим. level ≥ d) — потолок, выше которого carved-target ушёл бы из
// bracket (12 м между 10/15 не должен стать > 15). Если уровня ≥ d нет — потолок не ограничивает.
double bracketCeil(double d, const std::vector<double> &sortedLevels)
{
  for (const double lv : sortedLevels)
  {
    if (lv >= d)
    {
      return lv;
    }
  }
  return d; // глубже всех контуров: bracket открыт снизу, потолок = сама глубина
}

// Ориентировать путь исток→outlet: исток мельче (меньшая глубина), outlet глубже. Tie-break по
// индексу вершины для детерминизма (равные концевые глубины → меньший индекс = исток).
std::vector<int> orientDescending(const std::vector<int> &verts, const std::vector<double> &depth)
{
  if (verts.size() < 2)
  {
    return verts;
  }
  const int a = verts.front();
  const int b = verts.back();
  const double za = depth[static_cast<std::size_t>(a)];
  const double zb = depth[static_cast<std::size_t>(b)];
  const bool reverse = (zb < za) || (zb == za && b < a);
  if (!reverse)
  {
    return verts;
  }
  std::vector<int> out(verts.rbegin(), verts.rend());
  return out;
}

// Помечен ли уже отрезок (u,v) среди constraints (в любом порядке концов).
bool hasConstraint(const std::vector<ConstraintSegment> &cs, int u, int v)
{
  for (const ConstraintSegment &s : cs)
  {
    if ((s.u == u && s.v == v) || (s.u == v && s.v == u))
    {
      return true;
    }
  }
  return false;
}

// Существует ли в TIN ребро (u,v) как полуребро DCEL. Тальвег из traceNetwork идёт по рёбрам TIN,
// но проверяем явно: помечаем constrained только реальное ребро (несмежные концы дробили бы CDT).
bool isTinEdge(const Dcel &dcel, int u, int v)
{
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(he)].origin == u && halfEdgeDest(dcel, he) == v)
    {
      return true;
    }
  }
  return false;
}

// Descending-chain профиль одной линии: running-max глубины (исток→outlet), clamp в bracket.
// Исходные узлы не двигаем — targetDepth информативна (где нужна Steiner-вставка), origDepth точна.
CarvedChain buildChain(const std::vector<int> &ordered, const std::vector<double> &depth,
                       const std::vector<double> &sortedLevels, int &violations, int &bracketBad)
{
  CarvedChain chain;
  double runMax = -1e300; // монотонная огибающая глубины (ANUDEM descending chain, §6.2)
  for (const int v : ordered)
  {
    const double d = depth[static_cast<std::size_t>(v)];
    double target = std::max(runMax, d); // монотонный спуск: target не мельче предыдущего
    const double ceil = bracketCeil(d, sortedLevels);
    if (target > ceil) // clamp в DEPARE-bracket: не уносим тальвег глубже объемлющего контура
    {
      target = ceil;
      ++bracketBad; // диагностика: монотонность уперлась в bracket (target не достиг runMax)
    }
    CarvePoint p;
    p.vertex = v;
    p.origDepth = d;
    p.targetDepth = target;
    p.violated = d < target; // исходная вершина мельче огибающей → ложный барьер (нужна Steiner)
    if (p.violated)
    {
      ++violations;
    }
    runMax = std::max(runMax, target);
    chain.points.push_back(p);
  }
  return chain;
}

// Пометить рёбра упорядоченной цепочки как constrained immutable break-edges (только реальные рёбра
// TIN, без дублей). Дробление несмежных концов не вводим — защита Steiner-explosion (§6.7).
void markChainEdges(const Dcel &dcel, const std::vector<int> &ordered, CarveResult &res)
{
  for (std::size_t i = 0; i + 1 < ordered.size(); ++i)
  {
    const int u = ordered[i];
    const int v = ordered[i + 1];
    if (isTinEdge(dcel, u, v) && !hasConstraint(res.input.constraints, u, v))
    {
      res.input.constraints.push_back(ConstraintSegment{u, v, false});
      ++res.edgesMarked;
    }
  }
}

} // namespace

CarveResult carveThalwegs(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &network,
                          const CdtInput &in, const std::vector<double> &levels)
{
  CarveResult res;
  res.input = in;

  const std::vector<double> &depth = tin.depth; // depth-bearing TIN, выровнен с вершинами/узлами
  std::vector<double> sortedLevels = levels;
  std::sort(sortedLevels.begin(), sortedLevels.end());

  for (const SurfacePath &path : network)
  {
    if (!path.isChannel || path.vertices.size() < 2)
    {
      continue;
    }
    const std::vector<int> ordered = orientDescending(path.vertices, depth);
    res.chains.push_back(
        buildChain(ordered, depth, sortedLevels, res.monotonicityViolationsBefore, res.bracketViolations));
    markChainEdges(dcel, ordered, res);
  }

  // Исходные узлы не двигаем (ZERO tolerance) → монотонность после == до. Честная фиксация:
  // устранение нарушений требует Steiner-вставки на тальвеге (следующий шаг, за рамками 029).
  res.monotonicityViolationsAfter = res.monotonicityViolationsBefore;
  return res;
}

} // namespace leadline
