// ОСТАТОК щепок ПОСЛЕ кластер-рефайнмента (077): почему ~3.5k spanning-щепок выживают на плотном чарте?
// Классифицируем КАЖДУЮ оставшуюся spanning-щепку (min-угол < 10°, перепад глубины > eps) финального меша:
//   - PINNED: острый кончик (апекс = min-угол вершина) на КОНСТРЕЙНД-ребре → мы их НЕ трогаем by design
//             (правило автора «прижатые к контуру не трогать» — без bloat-каскада);
//   - FREE:   апекс свободен → подлинный остаток алгоритма.
// Различитель «реальный крутой склон vs почти-плоский артефакт» — ВЕЛИЧИНА перепада глубины поперёк щепки
// (span). FREE-щепки с большим span между двумя контурами = настоящий крутой склон; с микро-span = артефакт.
// ИНСТРУМЕНТ (ungated), ядро геометрии не трогаем — повторяет путь buildInsertDemo (collapse→iter→CDT).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "preprocess/contour_collapse.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kMinAngleDeg = 10.0;
constexpr double kSpanEps = 1e-3;

double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x), uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x), vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

// Индекс вершины грани с наименьшим углом (острый кончик = апекс).
int apexVertex(const Triangle &t, const Triangulation &m)
{
  const Point &a = m.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = m.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = m.vertices[static_cast<std::size_t>(t.c)];
  const double aa = angleAt(a, b, c), ab = angleAt(b, c, a), ac = angleAt(c, a, b);
  if (aa <= ab && aa <= ac)
  {
    return t.a;
  }
  return (ab <= ac) ? t.b : t.c;
}

std::vector<bool> fixedMask(const CdtInput &in)
{
  std::vector<bool> mask(in.nodes.size(), false);
  for (const ConstraintSegment &c : in.constraints)
  {
    mask[static_cast<std::size_t>(c.u)] = true;
    mask[static_cast<std::size_t>(c.v)] = true;
  }
  return mask;
}

double triSpan(const Triangle &t, const std::vector<double> &d)
{
  const double da = d[static_cast<std::size_t>(t.a)], db = d[static_cast<std::size_t>(t.b)];
  const double dc = d[static_cast<std::size_t>(t.c)];
  return std::max({da, db, dc}) - std::min({da, db, dc});
}

double triMinAngle(const Triangle &t, const Triangulation &m)
{
  const Point &a = m.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = m.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = m.vertices[static_cast<std::size_t>(t.c)];
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

// Гистограмма перепада глубины (м): <0.5 (почти-плоские артефакты) .. >5 (крутой склон).
struct SpanBuckets
{
  int lt05 = 0, b05_2 = 0, b2_5 = 0, gt5 = 0;
  void add(double s)
  {
    if (s < 0.5)
    {
      ++lt05;
    }
    else if (s < 2.0)
    {
      ++b05_2;
    }
    else if (s < 5.0)
    {
      ++b2_5;
    }
    else
    {
      ++gt5;
    }
  }
};

struct Residue
{
  int pinned = 0; // апекс на фикс-ребре → by design не трогаем
  int freeAllFixed = 0; // апекс свободен, но ВСЕ 3 вершины на контуре → межконтурная щель
  int freeInterior = 0; // апекс свободен, есть нефиксированная вершина
  SpanBuckets freeSpan; // распределение перепада по FREE-щепкам (реальность склона)
};

Residue classify(const Triangulation &m, const CdtInput &in)
{
  const std::vector<bool> fixed = fixedMask(in);
  Residue r;
  for (const Triangle &t : m.triangles)
  {
    if (triMinAngle(t, m) >= kMinAngleDeg || triSpan(t, in.depth) <= kSpanEps)
    {
      continue;
    }
    if (fixed[static_cast<std::size_t>(apexVertex(t, m))])
    {
      ++r.pinned;
      continue;
    }
    const bool allFixed = fixed[static_cast<std::size_t>(t.a)] && fixed[static_cast<std::size_t>(t.b)] &&
                          fixed[static_cast<std::size_t>(t.c)];
    (allFixed ? r.freeAllFixed : r.freeInterior) += 1;
    r.freeSpan.add(triSpan(t, in.depth));
  }
  return r;
}

void report(const std::string &name, const Residue &r)
{
  const int total = r.pinned + r.freeAllFixed + r.freeInterior;
  const int freeTot = r.freeAllFixed + r.freeInterior;
  std::printf("%-10s spanning-остаток=%d | PINNED(апекс на контуре)=%d  FREE=%d "
              "[все3-на-контуре=%d interior=%d]\n",
              name.c_str(), total, r.pinned, freeTot, r.freeAllFixed, r.freeInterior);
  std::printf("           FREE по перепаду глубины: <0.5м=%d  0.5-2м=%d  2-5м=%d  >5м=%d\n", r.freeSpan.lt05,
              r.freeSpan.b05_2, r.freeSpan.b2_5, r.freeSpan.gt5);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sliver_residue <chart> [chart...]\n");
    return 2;
  }
  for (int i = 1; i < argc; ++i)
  {
    try
    {
      const SparseChart chart = readChart(argv[i]);
      CdtInput in = collapseContourNeedles(cdtInputFromChart(chart)).input;
      ConstrainedTriangulation baseCT = delaunayConstrained(in.nodes, in.constraints);
      resolveWallNodeDepth(buildDcel(baseCT), in);
      CdtInput aug = refineSliverClustersIter(in, kMinAngleDeg, 30.0, 0.05, 12);
      ConstrainedTriangulation afterCT = delaunayConstrained(aug.nodes, aug.constraints);
      resolveWallNodeDepth(buildDcel(afterCT), aug);
      std::string name(argv[i]);
      name = name.substr(name.find_last_of('/') + 1);
      report(name, classify(afterCT.mesh, aug));
    }
    catch (const std::exception &e)
    {
      std::fprintf(stderr, "%s: %s\n", argv[i], e.what());
    }
  }
  return 0;
}
