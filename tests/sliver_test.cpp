#include <cstdio>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

// Известная щепка → один Steiner в середине длинного ребра; нормальный треугольник → ничего.
LL_TEST(sliver_steiner_finds_thin_triangle)
{
  Triangulation thin;
  thin.vertices = {{0, 0}, {1000, 0}, {500, 20}}; // основание 1000, высота 20 → мин. угол ~2°
  thin.triangles = {{0, 1, 2}};
  const std::vector<Point> st = sliverSteiner(thin, 10.0);
  REQUIRE(st.size() == 1);
  CHECK(st[0].x == 500 && st[0].y == 0); // середина длинного ребра (0,0)-(1000,0)

  Triangulation fat;
  fat.vertices = {{0, 0}, {1000, 0}, {500, 866}}; // ~равносторонний → не щепка
  fat.triangles = {{0, 1, 2}};
  CHECK(sliverSteiner(fat, 10.0).empty());
}

// Замер на реальном дне: щепки есть, кандидаты считаются, детерминизм.
LL_TEST(sliver_steiner_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<Point> st = sliverSteiner(mesh.tin.ct.mesh, 10.0);
  std::fprintf(stderr, "  sliver-Steiner на дне: граней=%zu кандидатов=%zu\n", mesh.tin.ct.mesh.triangles.size(),
               st.size());
  CHECK(!st.empty()); // щепки есть → кандидаты есть
  CHECK(sliverSteiner(mesh.tin.ct.mesh, 10.0).size() == st.size()); // детерминизм
}

// СКЕПТИК поймал: на аналитическом дне у щепок длинные рёбра ВНУТРЕННИЕ (через разрыв к дальней точке), а
// НЕ контурные → контур-сплит refineSliverConstraints здесь NO-OP. Это безопасно (меш не сломан) и
// ДОКУМЕНТИРУЕТ, что нужен ВТОРОЙ механизм — floating-Steiner на внутренних рёбрах (072, Z из геоморфолинии).
LL_TEST(sliver_refine_noop_when_slivers_interior)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  const CdtInput in2 = refineSliverConstraints(in, ct1.mesh, 10.0);
  const ConstrainedTriangulation ct2 = delaunayConstrained(in2.nodes, in2.constraints);
  const int s2 = sliverCount(ct2.mesh, 10.0);

  std::fprintf(stderr, "  sliver-refine: щепок ДО=%d ПОСЛЕ=%d  узлов %zu→%zu  граней %zu→%zu\n", s1, s2,
               in.nodes.size(), in2.nodes.size(), ct1.mesh.triangles.size(), ct2.mesh.triangles.size());
  CHECK(s2 == s1); // контур-сплит — no-op: щепки на ВНУТРЕННИХ рёбрах
  CHECK(in2.nodes.size() == in.nodes.size()); // ничего не вставлено (нет контурных длинных рёбер у щепок)
}

// Конструктив: щепка, у которой ДЛИННОЕ ребро — КОНТУР (грубо нарезанный, точка рядом). Тогда
// refineSliverConstraints разбивает контур (Z=уровень обоих концов — определён), щепка лечится. Это тот
// случай, что бывает на реальных картах (контур грубее плотности данных, идея автора — задача 072).
LL_TEST(sliver_refine_splits_contour_long_edge)
{
  CdtInput in;
  in.nodes = {{0, 0}, {2000, 0}, {1000, 30}}; // длинный контур (0,0)-(2000,0) + близкая точка → щепка
  in.depth = {5.0, 5.0, 3.0};
  in.wallNode = {false, false, false};
  in.constraints = {ConstraintSegment{0, 1, false}}; // контур-ребро = ДЛИННОЕ ребро щепки
  Triangulation mesh; // меш-щепку строим напрямую (чисто тестим логику refine)
  mesh.vertices = in.nodes;
  mesh.triangles = {{0, 1, 2}};
  REQUIRE(sliverCount(mesh, 10.0) == 1); // мин. угол ~1.7° → щепка

  const CdtInput in2 = refineSliverConstraints(in, mesh, 10.0);
  CHECK(in2.nodes.size() == 4);       // вставлен узел-середина контура
  CHECK(in2.constraints.size() == 2); // контур (0,1) разбит на (0,m),(m,1)
  CHECK(in2.depth.back() == 5.0); // Z середины = уровень контура (оба конца 5) — определён, НЕ floating
  CHECK(in2.nodes.back().x == 1000 && in2.nodes.back().y == 0); // ровно середина контурного ребра
}

// СКЕПТИК-КЛЮЧ ОПРОВЕРГ: вставка midpoint во ВНУТРЕННИЕ длинные рёбра щепок их НЕ снижает, а УВЕЛИЧИВАЕТ
// (794→1069) — новая точка плодит новые тонкие грани. Edge-midpoint — не то место Steiner (нужен
// circumcenter, Ruppert; но он вне грида — запрещено v1). Тест ДОКУМЕНТИРУЕТ тупик (JOURNEY 41).
LL_TEST(sliver_refine_interior_WORSENS_slivers_edge_midpoint_dead_end)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  const CdtInput in2 = refineSliversInterior(in, ct1.mesh, 10.0);
  const ConstrainedTriangulation ct2 = delaunayConstrained(in2.nodes, in2.constraints);
  const int s2 = sliverCount(ct2.mesh, 10.0);

  std::fprintf(stderr, "  interior-refine: щепок ДО=%d ПОСЛЕ=%d  узлов %zu→%zu (вставлено %zu)\n", s1, s2,
               in.nodes.size(), in2.nodes.size(), in2.nodes.size() - in.nodes.size());
  CHECK(in2.nodes.size() > in.nodes.size()); // внутренние длинные рёбра есть → вставка была
  CHECK(s2 > s1); // ОПРОВЕРГНУТО: edge-midpoint УХУДШАЕТ (плодит щепки) — circumcenter нужен, но вне грида v1
}

// ИДЕЯ АВТОРА (фэн): вставка ОДНОЙ целой точки в СЕРЕДИНУ веера щепок вокруг вершины — снижает ли щепки?
// СКЕПТИК: фат-регион веера ДОЛЖЕН иметь место под целую точку (в отличие от тонкой щепки). Меряем число.
LL_TEST(sliver_refine_fan_center_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  int s3 = s1;
  for (const int k : {3, 4, 5}) // порог «фэна» — подбираем
  {
    const CdtInput in2 = refineSliverFans(in, ct1.mesh, 10.0, k);
    const ConstrainedTriangulation ct2 = delaunayConstrained(in2.nodes, in2.constraints);
    const int s2 = sliverCount(ct2.mesh, 10.0);
    if (k == 3)
    {
      s3 = s2;
    }
    std::fprintf(stderr, "  fan-center k=%d: щепок %d→%d  (вставлено %zu)  %s\n", k, s1, s2,
                 in2.nodes.size() - in.nodes.size(), s2 < s1 ? "ЛУЧШЕ" : (s2 == s1 ? "no-op" : "хуже"));
  }
  // ИДЕЯ ФЭНА РАБОТАЕТ и grid-safe (без Шевчука). С guard «не близко к фикс-ребру» (инвариант автора) win
  // меньше (≈−20% вместо −47%: веера на аналитике прижаты к контурам → консервативно отвергаем), но БЕЗОПАСНО.
  CHECK(s3 < s1 * 17 / 20); // k=3 снижает щепки заметно (>15%) даже с консервативным guard
}

// ИТЕРАЦИЯ (свип tools/sliver_probe): один проход фэн-центра снимает ~21%; цикл {refine→rebuild CDT} до
// фикс-точки видит НОВЫЕ веера после ретриангуляции и снижает сильнее. Дефолты k=3 (единственный сходящийся:
// k=2 расходится без фикс-точки) + margin=0.05 (лучший сходящийся) дают 794→406 (−49%) на аналитике.
LL_TEST(sliver_refine_fan_iter_strong_reduction)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  const CdtInput out = refineSliverFansIter(in, 10.0); // дефолты: k=3, margin=0.05, maxPasses=12
  const ConstrainedTriangulation ct2 = delaunayConstrained(out.nodes, out.constraints);
  const int s2 = sliverCount(ct2.mesh, 10.0);

  std::fprintf(stderr, "  fan-ITER: щепок %d→%d (−%.0f%%)  вставлено %zu  узлов %zu→%zu\n", s1, s2,
               100.0 * (s1 - s2) / s1, out.nodes.size() - in.nodes.size(), in.nodes.size(), out.nodes.size());
  CHECK(s2 < s1 * 3 / 5); // итерация снимает >40% (одиночный проход — лишь ~21%)
  REQUIRE(out.nodes.size() >= in.nodes.size());
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(out.nodes[i] == in.nodes[i]); // ИНВАРИАНТ: оригиналы неизменны (только ADD)
  }
}

// ИНВАРИАНТ: итерация СХОДИТСЯ к фикс-точке (повторный прогон не добавляет узлов) → детерминизм/останов.
LL_TEST(sliver_refine_fan_iter_reaches_fixed_point)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const CdtInput out1 = refineSliverFansIter(in, 10.0, 3, 0.05, 30);
  const CdtInput out2 = refineSliverFansIter(out1, 10.0, 3, 0.05, 30); // ещё проходы из достигнутого состояния
  std::fprintf(stderr, "  fan-ITER фикс-точка: узлов %zu → %zu → %zu\n", in.nodes.size(), out1.nodes.size(),
               out2.nodes.size());
  CHECK(out2.nodes.size() == out1.nodes.size()); // дальше не растёт — фикс-точка достигнута
}
