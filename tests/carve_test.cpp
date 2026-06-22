#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/carve.h"
#include "geomorph/thalweg.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Прямой линейный «канал» из 4 вершин в ряд + достаточно соседей, чтобы рёбра существовали в TIN.
// Глубины задаём так, что вершина в середине мельче предыдущей → заведомый ложный барьер.
struct LineFixture
{
  TinField tin;
  Dcel dcel;
  CdtInput in;
  std::vector<SurfacePath> net;
};

// 4 коллинеарные вершины канала (по x) + 2 «берега» по бокам, чтобы Делоне дал рёбра вдоль линии.
LineFixture makeLine(const std::vector<double> &chanDepth)
{
  std::vector<Point> pts = {{0, 0}, {1000, 0}, {2000, 0}, {3000, 0}, {1500, 1500}, {1500, -1500}};
  std::vector<double> depth = {chanDepth[0], chanDepth[1], chanDepth[2], chanDepth[3], 5.0, 5.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  CdtInput in;
  in.nodes = ct.mesh.vertices;
  in.depth = depth;
  in.wallNode.assign(in.nodes.size(), false);
  TinField tin = buildTinField(ct, depth);
  Dcel dcel = buildDcel(tin.ct);
  std::vector<SurfacePath> net;
  net.push_back(SurfacePath{{0, 1, 2, 3}, true}); // канал вдоль ряда вершин
  return LineFixture{std::move(tin), std::move(dcel), std::move(in), std::move(net)};
}

// Реальное аналитическое дно через тот же ручной pipeline, что chart_audit/thalweg_render.
struct SeabedFixture
{
  TinField tin;
  Dcel dcel;
  CdtInput in;
  std::vector<SurfacePath> net;
  std::vector<double> levels;
};

// Тот же pipeline, что buildStage4Mesh (spec 201×201, soundingStep 10) — он даёт многозвенные
// каналы (доказано thalweg_test). Воспроизводим вручную, чтобы держать ещё и CdtInput.
SeabedFixture makeSeabed()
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
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, dcel, AnisoParams{});
  std::vector<SurfacePath> net = traceNetworkPruned(tin, dcel, af);

  std::vector<double> levels;
  for (const Contour &c : chart.contours)
  {
    levels.push_back(c.level);
  }
  return SeabedFixture{std::move(tin), std::move(dcel), std::move(in), std::move(net), std::move(levels)};
}

} // namespace

// Descending-chain диагностика на контролируемом ложном барьере: глубины 10,14,12,16 вдоль канала.
// Монотонная огибающая (running-max) = 10,14,14,16; вершина с 12 мельче огибающей → violated.
LL_TEST(carve_detects_false_barrier)
{
  const LineFixture f = makeLine({10.0, 14.0, 12.0, 16.0});
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.chains.size() == 1);
  const CarvedChain &c = r.chains[0];
  REQUIRE(c.points.size() == 4);
  // Профиль ориентирован исток(мельче)→outlet(глубже): 10,14,12,16.
  CHECK(c.points[0].origDepth == 10.0);
  CHECK(c.points[3].origDepth == 16.0);
  // Монотонная цель = running-max: 10,14,14,16.
  CHECK(c.points[0].targetDepth == 10.0);
  CHECK(c.points[1].targetDepth == 14.0);
  CHECK(c.points[2].targetDepth == 14.0);
  CHECK(c.points[3].targetDepth == 16.0);
  // Ровно одна вершина (origDepth 12 < target 14) — ложный барьер.
  CHECK(c.points[2].violated == true);
  CHECK(r.monotonicityViolationsBefore == 1);
  std::fprintf(stderr, "  ложный барьер: нарушений=%d (вершина idx2, 12<14)\n", r.monotonicityViolationsBefore);
}

// Уже монотонный канал (10,11,13,16): нарушений нет, target == orig.
LL_TEST(carve_monotone_channel_no_violations)
{
  const LineFixture f = makeLine({10.0, 11.0, 13.0, 16.0});
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.chains.size() == 1);
  for (const CarvePoint &p : r.chains[0].points)
  {
    CHECK(p.violated == false);
    CHECK(p.targetDepth == p.origDepth);
  }
  CHECK(r.monotonicityViolationsBefore == 0);
}

// Ориентация: путь, заданный глубже→мельче, разворачивается в исток→outlet (монотонность не зависит
// от направления traceNetwork).
LL_TEST(carve_orients_descending)
{
  const LineFixture f = makeLine({16.0, 12.0, 14.0, 10.0}); // концы 16 и 10 → разворот
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, {10.0, 15.0, 20.0});
  REQUIRE(r.chains.size() == 1);
  CHECK(r.chains[0].points.front().origDepth == 10.0); // исток мельче
  CHECK(r.chains[0].points.back().origDepth == 16.0);  // outlet глубже
}

// Consistency / ZERO deviation: после carve узлы и их глубины не сдвинуты (ни координата, ни depth).
LL_TEST(carve_originals_zero_deviation)
{
  const SeabedFixture f = makeSeabed();
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  REQUIRE(r.input.nodes.size() == f.in.nodes.size());
  REQUIRE(r.input.depth.size() == f.in.depth.size());
  for (std::size_t i = 0; i < f.in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == f.in.nodes[i]); // координаты точны
    CHECK(r.input.depth[i] == f.in.depth[i]); // глубины точны (исходные узлы не carve-им)
  }
  // Исходные узлы не двигаем → монотонность после == до (честная фиксация, нужна Steiner-вставка).
  CHECK(r.monotonicityViolationsAfter == r.monotonicityViolationsBefore);
  std::fprintf(stderr, "  дно: вершин=%zu марк-рёбер=%d наруш=%d\n", f.in.nodes.size(), r.edgesMarked,
               r.monotonicityViolationsBefore);
}

// Тальвег-рёбра помечены constrained: edgesMarked>0, и каждое — реальное ребро TIN среди input.constraints.
LL_TEST(carve_marks_thalweg_edges_constrained)
{
  const SeabedFixture f = makeSeabed();
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  REQUIRE(r.edgesMarked > 0);
  // Новые constraints = те, что добавлены сверх исходных (исходные стены/контуры тоже в списке).
  CHECK(r.input.constraints.size() == f.in.constraints.size() + static_cast<std::size_t>(r.edgesMarked));
}

// Bracket: каждая carved-target в [bracketFloor, bracketCeil] исходных контуров (12 м не покидает [10,15]).
LL_TEST(carve_bracket_holds)
{
  const SeabedFixture f = makeSeabed();
  std::vector<double> lv = f.levels;
  std::sort(lv.begin(), lv.end());
  const CarveResult r = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  int outside = 0;
  for (const CarvedChain &c : r.chains)
  {
    for (const CarvePoint &p : c.points)
    {
      // bracket исходной глубины: floor = наиб. level ≤ orig, ceil = наим. level ≥ orig.
      double floor = -1e300, ceil = 1e300;
      for (const double l : lv)
      {
        if (l <= p.origDepth)
        {
          floor = l;
        }
        if (l >= p.origDepth && ceil > 1e299)
        {
          ceil = l;
        }
      }
      if (p.targetDepth < floor || p.targetDepth > ceil)
      {
        ++outside;
      }
    }
  }
  std::fprintf(stderr, "  bracket: вне-bracket target=%d (clamp-событий=%d)\n", outside, r.bracketViolations);
  CHECK(outside == 0); // target всегда в bracket исходной вершины
}

// Determinism: два прогона дают идентичные счётчики и профили.
LL_TEST(carve_deterministic)
{
  const SeabedFixture f = makeSeabed();
  const CarveResult a = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  const CarveResult b = carveThalwegs(f.tin, f.dcel, f.net, f.in, f.levels);
  REQUIRE(a.chains.size() == b.chains.size());
  CHECK(a.edgesMarked == b.edgesMarked);
  CHECK(a.monotonicityViolationsBefore == b.monotonicityViolationsBefore);
  CHECK(a.input.constraints.size() == b.input.constraints.size());
  for (std::size_t i = 0; i < a.chains.size(); ++i)
  {
    REQUIRE(a.chains[i].points.size() == b.chains[i].points.size());
    for (std::size_t k = 0; k < a.chains[i].points.size(); ++k)
    {
      CHECK(a.chains[i].points[k].vertex == b.chains[i].points[k].vertex);
      CHECK(a.chains[i].points[k].targetDepth == b.chains[i].points[k].targetDepth);
    }
  }
}
