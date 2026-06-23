#include "geomorph/carve.h"

#include <algorithm>
#include <utility>

#include "cdt.h"
#include "tin_field.h"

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

// Breach-around вокруг барьерного УЗЛА v: два Steiner (s1 на ребре prev→v, s2 на ребре v→next)
// проводят descending chain prev→s1→s2→next, МИНУЯ мелкий узел v (его двигать нельзя — ZERO dev).
// ANUDEM §6.4 шаг 5–6: цепочка из вставленных вершин, понижается только она. На реальном (не
// коллинеарном) тальвеге отрезок s1–s2 не задевает v (проверено orient на дне). Глубина s1=s2=
// монотонная огибающая в bracket. midpoint целочислен (snap ≤1 клетки, v2-relax DECISIONS).
struct BreachAround
{
  int prev = -1, bar = -1, next = -1; // узлы тальвега: исток, барьер, выход
  Point s1, s2;                       // Steiner на (prev,bar) и (bar,next)
  double depth = 0;                   // монотонная descending-chain цель в bracket (обоим Steiner)
};

// План обхода барьеров: ориентированные цепочки каналов + breach-around по их барьерам, плюс индексы
// вставленных Steiner-узлов (s1Id[k]/s2Id[k] для breaches[k]; -1, если breach пропущен).
struct BreachPlan
{
  std::vector<std::vector<int>> orderedChains;
  std::vector<BreachAround> breaches;
  std::vector<int> s1Id, s2Id;
};

Point midpoint(const Point &a, const Point &b) { return Point{(a.x + b.x) / 2, (a.y + b.y) / 2}; }

// Собрать breach-around для барьерных УЗЛОВ цепочки (исходная вершина мельче монотонной огибающей,
// clamp в bracket). Концы цепочки не обходим (нет prev/next). Детерминирован (порядок цепочки).
void collectBreaches(const std::vector<int> &ordered, const std::vector<Point> &verts, const std::vector<double> &depth,
                     const std::vector<double> &sortedLevels, std::vector<BreachAround> &out)
{
  double runMax = -1e300;
  for (std::size_t i = 0; i < ordered.size(); ++i)
  {
    const int v = ordered[i];
    const double d = depth[static_cast<std::size_t>(v)];
    const double target = std::min(std::max(runMax, d), bracketCeil(d, sortedLevels));
    if (i > 0 && i + 1 < ordered.size() && d < target) // барьер на внутреннем узле → обход
    {
      const std::size_t p = static_cast<std::size_t>(ordered[i - 1]);
      const std::size_t n = static_cast<std::size_t>(ordered[i + 1]);
      const std::size_t b = static_cast<std::size_t>(v);
      out.push_back(BreachAround{ordered[i - 1], v, ordered[i + 1], midpoint(verts[p], verts[b]),
                                 midpoint(verts[b], verts[n]), target});
    }
    runMax = std::max(runMax, target);
  }
}

// Добавить ОДИН breach-around (2 Steiner-узла + цепочку prev→s1→s2→next) к CdtInput in-place.
void pushBreach(CdtInput &io, const BreachAround &b, int &s1, int &s2)
{
  s1 = static_cast<int>(io.nodes.size());
  io.nodes.push_back(b.s1);
  io.depth.push_back(b.depth);
  io.wallNode.push_back(false);
  s2 = static_cast<int>(io.nodes.size());
  io.nodes.push_back(b.s2);
  io.depth.push_back(b.depth);
  io.wallNode.push_back(false);
  io.constraints.push_back(ConstraintSegment{b.prev, s1, false});
  io.constraints.push_back(ConstraintSegment{s1, s2, false});
  io.constraints.push_back(ConstraintSegment{s2, b.next, false});
}

// Применить breach-around инкрементально: каждый breach добавляется, лишь если CDT пересобирается
// без crossing-constraint (s1–s2/цепочка не режет контур или другой тальвег). Иначе breach
// ПРОПУСКАЕТСЯ — барьер остаётся (over-carving не форсируем, §6.7), plan.s1Id[k]=-1. Возвращает
// число вставленных Steiner-вершин (2 на принятый breach).
int applyBreaches(const CdtInput &in, BreachPlan &plan, CdtInput &out)
{
  out = in;
  int inserted = 0;
  for (const BreachAround &b : plan.breaches)
  {
    CdtInput trial = out;
    int s1 = -1, s2 = -1;
    pushBreach(trial, b, s1, s2);
    bool ok = true;
    try
    {
      (void)delaunayConstrained(trial.nodes, trial.constraints);
    }
    catch (const std::exception &)
    {
      ok = false;
    }
    plan.s1Id.push_back(ok ? s1 : -1);
    plan.s2Id.push_back(ok ? s2 : -1);
    if (ok)
    {
      out = std::move(trial);
      inserted += 2;
    }
  }
  return inserted;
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
  // устранение нарушений требует Steiner-вставки на тальвеге (carveThalwegsSteiner ниже).
  res.monotonicityViolationsAfter = res.monotonicityViolationsBefore;
  return res;
}

namespace
{

// after-цепочка: барьерный узел bar заменяется обходом s1,s2 (сопоставление по тройке prev,bar,next).
// Пропущенный breach (s1Id==-1) оставляет узел bar в цепочке (барьер не устранён, честно).
std::vector<int> chainWithBreach(const std::vector<int> &ordered, const std::vector<BreachAround> &br,
                                 const std::vector<int> &s1Id, const std::vector<int> &s2Id)
{
  std::vector<int> out;
  for (std::size_t i = 0; i < ordered.size(); ++i)
  {
    int k = -1;
    for (std::size_t j = 0; j < br.size(); ++j)
    {
      if (br[j].bar == ordered[i] && i > 0 && i + 1 < ordered.size() && br[j].prev == ordered[i - 1] &&
          br[j].next == ordered[i + 1])
      {
        k = static_cast<int>(j);
      }
    }
    if (k >= 0 && s1Id[static_cast<std::size_t>(k)] >= 0)
    {
      out.push_back(s1Id[static_cast<std::size_t>(k)]);
      out.push_back(s2Id[static_cast<std::size_t>(k)]);
    }
    else
    {
      out.push_back(ordered[i]);
    }
  }
  return out;
}

// Ориентировать каналы сети исток→outlet и собрать breach-around по их барьерным узлам в план.
void collectChainBreaches(const TinField &tin, const std::vector<SurfacePath> &network,
                          const std::vector<double> &sortedLevels, BreachPlan &plan)
{
  for (const SurfacePath &path : network)
  {
    if (!path.isChannel || path.vertices.size() < 2)
    {
      continue;
    }
    std::vector<int> ordered = orientDescending(path.vertices, tin.depth);
    collectBreaches(ordered, tin.ct.mesh.vertices, tin.depth, sortedLevels, plan.breaches);
    plan.orderedChains.push_back(std::move(ordered));
  }
}

// After-проход: по каждой ориентированной цепочке построить профиль с обходом барьеров (s1,s2 вместо
// мелкого узла) и просуммировать оставшиеся нарушения монотонности. Возвращает violationsAfter.
int buildAfterChains(const BreachPlan &plan, const std::vector<double> &depth, const std::vector<double> &sortedLevels,
                     std::vector<CarvedChain> &chainsAfter)
{
  int after = 0;
  int bracketBad = 0;
  for (const std::vector<int> &ordered : plan.orderedChains)
  {
    const std::vector<int> withB = chainWithBreach(ordered, plan.breaches, plan.s1Id, plan.s2Id);
    chainsAfter.push_back(buildChain(withB, depth, sortedLevels, after, bracketBad));
  }
  return after;
}

} // namespace

SteinerCarveResult carveThalwegsSteiner(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &network,
                                        const CdtInput &in, const std::vector<double> &levels)
{
  SteinerCarveResult res;
  std::vector<double> sortedLevels = levels;
  std::sort(sortedLevels.begin(), sortedLevels.end());

  const CarveResult diag = carveThalwegs(tin, dcel, network, in, levels);
  res.chainsBefore = diag.chains;
  res.violationsBefore = diag.monotonicityViolationsBefore;
  res.bracketViolations = diag.bracketViolations;

  // Глубина поверхности авторитетна из tin.depth (before меряет по ней) — синхронизируем вход,
  // чтобы after-проход мерил монотонность по тем же глубинам исходных узлов (а не по in.depth).
  CdtInput synced = in;
  synced.depth = tin.depth;

  BreachPlan plan;
  collectChainBreaches(tin, network, sortedLevels, plan);

  // Пересборка TIN с breach-around узлами (публичный delaunayConstrained, ядро не трогаем).
  // Breach, дающий crossing-constraint, пропускается (барьер остаётся — over-carving не форсируем).
  res.steinerInserted = applyBreaches(synced, plan, res.input);
  const ConstrainedTriangulation ct = delaunayConstrained(res.input.nodes, res.input.constraints);
  const TinField tin2 = buildTinField(ct, res.input.depth);
  res.input.nodes = tin2.ct.mesh.vertices; // снимок фактической геометрии (исходные на местах)

  res.violationsAfter = buildAfterChains(plan, res.input.depth, sortedLevels, res.chainsAfter);
  return res;
}

} // namespace leadline
