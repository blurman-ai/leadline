#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "interpolate/ddt.h"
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

constexpr double kScale = 1000.0; // units/meter аналитического Quantizer'а (zScale для ABN)

// Аналитическая сцена (как gate / 041-тест): реальный пайплайн из аналитического дна (канал+банка+
// склон+стена). Достаточно богата на наклонные грани, чтобы DDT было что разворачивать.
TinField makeAnalytic()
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
  return buildTinField(ct, in.depth);
}

bool sameMesh(const Triangulation &a, const Triangulation &b)
{
  if (a.triangles.size() != b.triangles.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.triangles.size(); ++i)
  {
    if (a.triangles[i].a != b.triangles[i].a || a.triangles[i].b != b.triangles[i].b ||
        a.triangles[i].c != b.triangles[i].c)
    {
      return false;
    }
  }
  return true;
}

} // namespace

// Эффект есть: на аналитике пасс реально флипает и снижает суммарный ABN-cost.
LL_TEST(ddt_lowers_abn_on_analytic)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  CHECK(r.flips > 0);
  CHECK(r.abnAfter < r.abnBefore);
}

// Инвариант метода: суммарный ABN-cost МОНОТОННО НЕ РАСТЁТ (критерий flip — полный локальный Δ по
// диагонали+4 внешним рёбрам, не только диагональ → функционал строго падает за flip).
LL_TEST(ddt_abn_monotone_nonincreasing)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale, 0.01, 0.0); // чистый ABN (alignWeight=0): ABN — сам функционал
  CHECK(r.abnAfter <= r.abnBefore);
  // abnAfter, посчитанный заново на итоговом TIN, совпадает с независимым замером (нет дрейфа).
  CHECK(abnCost(r.tin, kScale) == r.abnAfter);
}

// Все итоговые грани CCW и невырождены (flip только на строго выпуклых квадах, точный orient2d).
LL_TEST(ddt_all_faces_ccw)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  const std::vector<Point> &v = r.tin.ct.mesh.vertices;
  for (const Triangle &t : r.tin.ct.mesh.triangles)
  {
    CHECK(orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                   v[static_cast<std::size_t>(t.c)]) > 0);
  }
}

// Originals immutable: вершины (xy) и depth не изменились — нулевое отклонение.
LL_TEST(ddt_originals_zero_deviation)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  REQUIRE(r.tin.ct.mesh.vertices.size() == tin.ct.mesh.vertices.size());
  for (std::size_t i = 0; i < tin.ct.mesh.vertices.size(); ++i)
  {
    CHECK(r.tin.ct.mesh.vertices[i].x == tin.ct.mesh.vertices[i].x);
    CHECK(r.tin.ct.mesh.vertices[i].y == tin.ct.mesh.vertices[i].y);
  }
  REQUIRE(r.tin.depth.size() == tin.depth.size());
  for (std::size_t i = 0; i < tin.depth.size(); ++i)
  {
    CHECK(r.tin.depth[i] == tin.depth[i]);
  }
}

// Legality: список constrained-сегментов CDT не тронут (флипаем только triangles).
LL_TEST(ddt_constrained_list_immutable)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  REQUIRE(r.tin.ct.constrained.size() == tin.ct.constrained.size());
  for (std::size_t i = 0; i < tin.ct.constrained.size(); ++i)
  {
    CHECK(r.tin.ct.constrained[i].u == tin.ct.constrained[i].u);
    CHECK(r.tin.ct.constrained[i].v == tin.ct.constrained[i].v);
    CHECK(r.tin.ct.constrained[i].wall == tin.ct.constrained[i].wall);
  }
}

// Скептик: ни одно constrained/wall-ребро не исчезло как РЕБРО грани (flip их не порвал).
LL_TEST(ddt_constrained_edges_still_present)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);

  auto edgeSet = [](const Triangulation &m)
  {
    std::vector<std::array<int, 2>> es;
    for (const Triangle &t : m.triangles)
    {
      const std::array<std::array<int, 2>, 3> e = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
      for (auto pr : e)
      {
        es.push_back({std::min(pr[0], pr[1]), std::max(pr[0], pr[1])});
      }
    }
    return es;
  };
  const std::vector<std::array<int, 2>> after = edgeSet(r.tin.ct.mesh);

  int missing = 0;
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    const std::array<int, 2> key = {std::min(c.u, c.v), std::max(c.u, c.v)};
    missing += (std::find(after.begin(), after.end(), key) == after.end()) ? 1 : 0;
  }
  CHECK(missing == 0);
}

// Детерминизм: два прогона → байт-идентичный TIN и равное число флипов.
LL_TEST(ddt_deterministic)
{
  const TinField tin = makeAnalytic();
  const DdtResult a = ddtSwap(tin, kScale);
  const DdtResult b = ddtSwap(tin, kScale);
  CHECK(a.flips == b.flips);
  CHECK(sameMesh(a.tin.ct.mesh, b.tin.ct.mesh));
}

// DoD-guard: пасс НЕ создаёт новых щепок (мин-угол < порога) — direction-aware guard блокирует
// косую под-floor щепку, допуская лишь тонкие грани ВДОЛЬ фичи. Число щепок не растёт.
LL_TEST(ddt_guard_no_new_slivers)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  for (double a : {10.0, 20.0, 30.0})
  {
    CHECK(sliverCount(r.tin.ct.mesh, a) <= sliverCount(tin.ct.mesh, a));
  }
}

// Фикс-точка: повторный пасс по уже-DDT-мешу ничего не флипает (сходимость).
LL_TEST(ddt_idempotent_second_pass)
{
  const TinField tin = makeAnalytic();
  const DdtResult once = ddtSwap(tin, kScale);
  const DdtResult twice = ddtSwap(once.tin, kScale);
  CHECK(twice.flips == 0);
  CHECK(sameMesh(twice.tin.ct.mesh, once.tin.ct.mesh));
}
