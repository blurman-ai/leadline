#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/flat_correct.h"
#include "interpolate/refine.h"
#include "interpolate/sample.h"
#include "point.h"
#include "predicates.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// CdtInput, выровненный с TinField по индексам (узлы = вершины, без ограничений). Для синтетических
// сцен, построенных delaunayConstrained(pts, {}).
CdtInput inputFor(const TinField &tin)
{
  CdtInput in;
  in.nodes = tin.ct.mesh.vertices;
  in.depth = tin.depth;
  in.wallNode.assign(in.nodes.size(), false);
  return in;
}

// Замкнутый плоский «карман»: квадрат из 4 вершин одного уровня. swap бессилен (нет смены уровня) —
// нужна вставка (flat_correct.h §040). Делоне делит на 2 плоские грани.
TinField makeFlatPocket()
{
  std::vector<Point> pts = {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}};
  std::vector<double> depth = {10.0, 10.0, 10.0, 10.0};
  return buildTinField(delaunayConstrained(pts, {}), depth);
}

// Сцена с НЕ-плоскими крупными гранями: квадрат с разными глубинами по углам.
TinField makeSlope()
{
  std::vector<Point> pts = {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}};
  std::vector<double> depth = {10.0, 12.0, 16.0, 14.0};
  return buildTinField(delaunayConstrained(pts, {}), depth);
}

// Реальный пайплайн из аналитического дна (как gate / probe). Возвращает TIN и выровненный по
// индексам CdtInput (in.nodes == ct.mesh.vertices; resolveWallNodeDepth меняет только глубину).
struct Analytic
{
  TinField tin;
  CdtInput in;
};

Analytic makeAnalytic()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  return Analytic{buildTinField(ct, in.depth), std::move(in)};
}

// Каждая Steiner-вершина (индекс >= origCount) лежит строго ВНУТРИ какой-то грани результата: знак
// orient2d по 3 рёбрам одинаков и не ноль. (Сама вершина — узел сетки, но по построению центроид.)
int strictlyInsideOriginalFace(const TinField &before, const Dcel &dcel, const Point &p)
{
  const int f = locateFace(dcel, p, 0);
  if (f < 0)
  {
    return -1;
  }
  const Triangle &t = before.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const Point &a = before.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = before.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = before.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const bool inside = orient2d(a, b, p) > 0 && orient2d(b, c, p) > 0 && orient2d(c, a, p) > 0;
  return inside ? f : -1;
}

} // namespace

// Находка 040: чисто-плоский карман центроидом НЕ разбить — центроид плоской грани наследует ту же
// глубину, новые грани снова плоские (число не падает). Геометрия бессильна без градиента; карман
// добивает интерполяция глубины Стадии 4. Тест фиксирует ограничение явно.
LL_TEST(refine_flat_pocket_not_reduced_by_centroid)
{
  const TinField tin = makeFlatPocket();
  REQUIRE(flatFaceCount(tin) == 2);
  RefineParams p;
  p.refineFlat = true; // диагностический режим
  p.maxMeanEdge = 0.0;
  const RefineResult r = refine(tin, inputFor(tin), p);
  CHECK(r.stats.inserted >= 1);
  CHECK(r.stats.bracketViolations == 0); // глубина центроида = тот же уровень → в bracket [d,d]
  CHECK(r.stats.flatAfter >= r.stats.flatBefore); // НЕ уменьшилось (честная находка)
}

// Крупная НЕ-плоская грань (разные уровни): дробление центроидом снимает плоские грани вокруг —
// число плоских падает. Здесь Steiner-вставка реально работает.
LL_TEST(refine_large_nonflat_reduces_flat)
{
  const TinField tin = makeSlope();
  RefineParams p;
  p.refineFlat = false;
  p.maxMeanEdge = 1000.0;
  const RefineResult r = refine(tin, inputFor(tin), p);
  CHECK(r.stats.inserted >= 1);
  CHECK(r.stats.flatAfter <= r.stats.flatBefore);
}

// Оригиналы immutable: каждая исходная вершина присутствует в результате с НУЛЕВЫМ отклонением
// координаты и глубины (первые origCount узлов не двинуты, не переупорядочены).
LL_TEST(refine_originals_exact_synth)
{
  const TinField tin = makeSlope();
  const CdtInput in = inputFor(tin);
  RefineParams p;
  p.refineFlat = false;
  p.maxMeanEdge = 1000.0; // крупные грани — все грани квадрата велики
  const RefineResult r = refine(tin, in, p);
  REQUIRE(r.stats.inserted >= 1);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == in.nodes[i]);
    CHECK(r.input.depth[i] == in.depth[i]);
  }
}

// Каждая Steiner-вершина строго внутри исходной грани (exact orient2d) и её глубина в bracket этой
// грани (выпуклая барицентрика). Ноль построенных пересечений (центроид — целая точка внутри).
LL_TEST(refine_inside_and_bracket)
{
  const TinField tin = makeSlope();
  const CdtInput in = inputFor(tin);
  const Dcel dcel = buildDcel(tin.ct);
  RefineParams p;
  p.refineFlat = false;
  p.maxMeanEdge = 1000.0;
  const RefineResult r = refine(tin, in, p);
  REQUIRE(r.stats.inserted >= 1);
  CHECK(r.stats.bracketViolations == 0);
  for (std::size_t i = in.nodes.size(); i < r.input.nodes.size(); ++i)
  {
    const Point &s = r.input.nodes[i];
    const int f = strictlyInsideOriginalFace(tin, dcel, s);
    CHECK(f >= 0);
    if (f >= 0)
    {
      const std::array<double, 3> d = faceDepths(tin, f);
      const double lo = std::min({d[0], d[1], d[2]});
      const double hi = std::max({d[0], d[1], d[2]});
      CHECK(r.input.depth[i] >= lo && r.input.depth[i] <= hi);
    }
  }
}

// Реальное дно: оригиналы exact, bracket=0, плоских граней не больше, есть вставки.
LL_TEST(refine_real_chart_invariants)
{
  const Analytic a = makeAnalytic();
  const Dcel dcel = buildDcel(a.tin.ct);
  RefineParams p;
  p.refineFlat = false; // крупные грани реального чарта (где данных мало)
  p.maxMeanEdge = 40000.0;
  const RefineResult r = refine(a.tin, a.in, p);
  CHECK(r.stats.inserted >= 1);
  CHECK(r.stats.bracketViolations == 0);
  CHECK(r.stats.flatAfter < r.stats.flatBefore); // дробление крупных граней снимает ложные террасы
  for (std::size_t i = 0; i < a.in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == a.in.nodes[i]);
    CHECK(r.input.depth[i] == a.in.depth[i]);
  }
  for (std::size_t i = a.in.nodes.size(); i < r.input.nodes.size(); ++i)
  {
    const int f = strictlyInsideOriginalFace(a.tin, dcel, r.input.nodes[i]);
    CHECK(f >= 0);
  }
}

// Детерминизм: два прогона на одной сцене дают идентичный TIN (узлы, глубины, треугольники).
LL_TEST(refine_deterministic)
{
  const TinField tin = makeSlope();
  const CdtInput in = inputFor(tin);
  RefineParams p;
  p.maxMeanEdge = 1000.0;
  const RefineResult a = refine(tin, in, p);
  const RefineResult b = refine(tin, in, p);
  REQUIRE(a.input.nodes.size() == b.input.nodes.size());
  for (std::size_t i = 0; i < a.input.nodes.size(); ++i)
  {
    CHECK(a.input.nodes[i] == b.input.nodes[i]);
    CHECK(a.input.depth[i] == b.input.depth[i]);
  }
  REQUIRE(a.tin.ct.mesh.triangles.size() == b.tin.ct.mesh.triangles.size());
  for (std::size_t i = 0; i < a.tin.ct.mesh.triangles.size(); ++i)
  {
    CHECK(a.tin.ct.mesh.triangles[i].a == b.tin.ct.mesh.triangles[i].a);
    CHECK(a.tin.ct.mesh.triangles[i].b == b.tin.ct.mesh.triangles[i].b);
    CHECK(a.tin.ct.mesh.triangles[i].c == b.tin.ct.mesh.triangles[i].c);
  }
}
