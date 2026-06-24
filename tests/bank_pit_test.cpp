#include <cmath>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{
// Мини-TIN: плоский треугольник ABC (z=5) + сосед ABD с апексом D глубже (z=7) → банка.
TinField flatFixture(double dDepth)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 1000}, {500, -1000}};
  t.triangles = {{0, 1, 2}, {1, 0, 3}}; // ABC и BAD делят ребро AB
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {5.0, 5.0, 5.0, dDepth});
}
} // namespace

// Ручная фикстура: плоская грань в ГЛУБОКОМ окружении → банка; в МЕЛКОМ → яма (вход→выход).
LL_TEST(bank_pit_classifies_flat_fixture)
{
  const TinField bankTin = flatFixture(7.0); // окружение глубже → банка
  const std::vector<FlatFeature> bank = detectFlatFeatures(bankTin, buildDcel(bankTin.ct));
  REQUIRE(bank.size() == 1);
  CHECK(bank[0].face == 0);
  CHECK(bank[0].level == 5.0);
  CHECK(bank[0].isBank); // окружение (D=7) глубже уровня (5) → банка
  CHECK(bank[0].amp > 1.99 && bank[0].amp < 2.01);

  const TinField pitTin = flatFixture(3.0); // окружение мельче → яма
  const std::vector<FlatFeature> pit = detectFlatFeatures(pitTin, buildDcel(pitTin.ct));
  REQUIRE(pit.size() == 1);
  CHECK(!pit[0].isBank); // окружение (D=3) мельче уровня (5) → яма
}

// Подъём банки по shoal-bias: мелкий соундинг внутри → купол поднимает центроид к нему, углы точны.
LL_TEST(bank_lift_domes_to_shoal_sounding)
{
  const TinField tin = flatFixture(7.0); // ABC плоская z=5, сосед D=7 → банка
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}}; // уровень 5 — изобата (PST-артефакт допустим)
  chart.soundings = {Sounding{Point{500, 300}, 3.0}}; // мелкий (3<5) у центроида (500,333)
  const std::vector<BankLift> lifts = detectBankLifts(tin, buildDcel(tin.ct), chart);
  REQUIRE(lifts.size() == 1);
  CHECK(lifts[0].isBank);
  CHECK(lifts[0].target == 3.0); // shoal-bias: мелчайший соундинг, не среднее

  const std::vector<Point> &V = tin.ct.mesh.vertices;
  // центроид → к target (3); углы → точно уровень (5)
  const Point cen{(V[0].x + V[1].x + V[2].x) / 3, (V[0].y + V[1].y + V[2].y) / 3};
  CHECK(std::fabs(bankDomeAt(tin, lifts[0], cen) - 3.0) < 0.05); // ≈target (целочисл. центроид не точен)
  CHECK(std::fabs(bankDomeAt(tin, lifts[0], V[0]) - 5.0) < 1e-9); // угол A
  CHECK(std::fabs(bankDomeAt(tin, lifts[0], V[1]) - 5.0) < 1e-9); // угол B
  // нет соундинга → не поднимаем (не выдумываем)
  const std::vector<BankLift> none = detectBankLifts(tin, buildDcel(tin.ct), SparseChart{});
  CHECK(none.empty());
}

// Shoal-bias (042 C, ядро): среди НЕСКОЛЬКИХ видимых локальных соундингов цель банки = САМЫЙ МЕЛКИЙ, а
// НЕ ближайший и НЕ средний (Calder-Mayer 2003 / IHO S-44 — безопасную мель срезать нельзя). Разброс
// специально подобран так, что ближайший к центроиду соундинг — НЕ мельчайший: критерий «по расстоянию»
// выбрал бы 4.0, «по среднему» дал бы ~3.0; shoal-bias обязан вернуть мельчайший 2.0.
LL_TEST(bank_lift_target_is_shallowest_not_nearest)
{
  const TinField tin = flatFixture(7.0); // ABC z=5 банка, центроид ≈(500,333)
  const Dcel dcel = buildDcel(tin.ct);
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}};
  // три мелких соундинга, все локальны и видимы; БЛИЖАЙШИЙ (4.0) — не мельчайший
  chart.soundings = {
      Sounding{Point{500, 333}, 4.0}, // ближе всего к центроиду, но НЕ самый мелкий
      Sounding{Point{500, 600}, 3.0}, //
      Sounding{Point{450, 500}, 2.0}, // САМЫЙ МЕЛКИЙ (дальше ближайшего) — shoal-bias цель
  };
  const std::vector<BankLift> lifts = detectBankLifts(tin, dcel, chart);
  REQUIRE(lifts.size() == 1);
  CHECK(lifts[0].isBank);
  const double nearest = 4.0;
  const double mean = (4.0 + 3.0 + 2.0) / 3.0;
  std::fprintf(stderr, "  shoal-bias банка: ближайший=%.1f средн=%.2f shoal-bias=%.1f (уровень=5)\n", nearest, mean,
               lifts[0].target);
  CHECK(lifts[0].target == 2.0); // мельчайший, не ближайший(4.0) и не средний(3.0)

  // Симметрия для ямы: цель = САМЫЙ ГЛУБОКИЙ из видимых локальных, не ближайший
  const TinField pitTin = flatFixture(3.0); // окружение мельче → яма (уровень 5)
  SparseChart pitChart;
  pitChart.contours = {Contour{5.0, {}}};
  pitChart.soundings = {
      Sounding{Point{500, 333}, 6.0}, // ближайший, но НЕ глубочайший
      Sounding{Point{450, 500}, 8.0}, // САМЫЙ ГЛУБОКИЙ — shoal-bias (least-depth симметрия)
  };
  const std::vector<BankLift> pitLifts = detectBankLifts(pitTin, buildDcel(pitTin.ct), pitChart);
  REQUIRE(pitLifts.size() == 1);
  CHECK(!pitLifts[0].isBank);
  CHECK(pitLifts[0].target == 8.0); // глубочайший, не ближайший(6.0)
}

// Ядро B4: контур-стена между гранью и соундингом перекрывает line-of-sight → соундинг НЕ виден → не
// поднимаем. Уберём стену — тот же соундинг виден → подъём к нему. (059 B4 / монотонная полоса.)
LL_TEST(bank_lift_blocked_by_contour_visibility)
{
  const TinField tin = flatFixture(7.0); // ABC z=5 банка, вершины y∈[0,1000]
  const Dcel dcel = buildDcel(tin.ct);
  const Sounding shoal{Point{500, 1400}, 3.0}; // мелкий (3<5), ЛОКАЛЬНО (в пределах kLocalRadius·ребра)

  Contour wall;
  wall.level = 4.0;
  wall.segments = {Segment{Point{-10000, 1100}, Point{10000, 1100}}}; // стена между гранью и соундингом
  SparseChart blocked;
  blocked.soundings = {shoal};
  blocked.contours = {Contour{5.0, {}}, wall};        // уровень-5 изобата + стена
  CHECK(detectBankLifts(tin, dcel, blocked).empty()); // перекрыт контуром → не виден

  SparseChart clear;
  clear.soundings = {shoal};
  clear.contours = {Contour{5.0, {}}};
  const std::vector<BankLift> lifts = detectBankLifts(tin, dcel, clear);
  REQUIRE(lifts.size() == 1);
  CHECK(lifts[0].target == 3.0); // без стены виден → подъём к нему
}

// Фикс 067: плоская грань без ЛОКАЛЬНОГО соундинга — НЕ банка, даже если далёкий соундинг ВИДЕН.
LL_TEST(bank_lift_requires_local_sounding)
{
  const TinField tin = flatFixture(7.0); // ABC z=5 банка, maxEdge≈1118 (cap = 3·maxEdge)
  const Dcel dcel = buildDcel(tin.ct);
  SparseChart chart;
  chart.contours = {Contour{5.0, {}}};
  chart.soundings = {Sounding{Point{500, 9000}, 3.0}}; // мелкий, ВИДЕН, но далеко (>3·ребра) → не банка
  CHECK(detectBankLifts(tin, dcel, chart).empty());
  chart.soundings = {Sounding{Point{500, 1500}, 3.0}}; // тот же соундинг ЛОКАЛЬНО → банка
  REQUIRE(detectBankLifts(tin, dcel, chart).size() == 1);
}

// Footprint банки (042 C/D «связать разумные вершины»): видимые вершины своего контура. На аналитическом
// дне изобаты ОТКРЫТЫЕ (нет замкнутых банок, JOURNEY 23) → footprint ≈ почти весь контур, НЕ локальная дуга.
// Документирует: region-локализация по топологии контура требует РЕАЛЬНОЙ замкнутой изобаты (060). JOURNEY 30.
LL_TEST(bank_footprint_overconnects_on_open_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<BankLift> lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  std::size_t sumFp = 0;
  for (const BankLift &l : lifts)
  {
    sumFp += bankFootprint(mesh.tin, mesh.chart, l.face, l.level).size();
  }
  std::size_t maxLevelVerts = 0;
  for (const Contour &c : mesh.chart.contours)
  {
    maxLevelVerts = c.segments.size() > maxLevelVerts ? c.segments.size() : maxLevelVerts;
  }
  const double avg = lifts.empty() ? 0.0 : static_cast<double>(sumFp) / static_cast<double>(lifts.size());
  std::fprintf(stderr, "  footprint(открытый контур): банок=%zu средний=%.1f vs вершин/уровень≈%zu (≈%.0f%%)\n",
               lifts.size(), avg, maxLevelVerts, maxLevelVerts ? 100.0 * avg / static_cast<double>(maxLevelVerts) : 0);
  REQUIRE(!lifts.empty());
  CHECK(avg > 0.3 * static_cast<double>(maxLevelVerts)); // НЕ локален: открытая изобата → footprint огромен
}

// Замер region-lift предпосылки на реальном дне: связные компоненты плоских граней (соседство по DCEL,
// тот же уровень). Разрозненные одиночки vs связные банки из нескольких граней — основа 042 C/D.
LL_TEST(bank_flat_components_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<FlatFeature> flats = detectFlatFeatures(mesh.tin, mesh.dcel);
  const std::size_t nf = mesh.tin.ct.mesh.triangles.size();
  std::vector<double> levelOf(nf, -1.0);
  std::vector<char> isFlat(nf, 0);
  for (const FlatFeature &f : flats)
  {
    isFlat[static_cast<std::size_t>(f.face)] = 1;
    levelOf[static_cast<std::size_t>(f.face)] = f.level;
  }
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  std::vector<int> comp(nf, -1);
  std::vector<int> sizes;
  for (const FlatFeature &f : flats)
  {
    if (comp[static_cast<std::size_t>(f.face)] >= 0)
    {
      continue;
    }
    std::vector<int> stack{f.face};
    comp[static_cast<std::size_t>(f.face)] = static_cast<int>(sizes.size());
    int sz = 0;
    while (!stack.empty())
    {
      const int cur = stack.back();
      stack.pop_back();
      ++sz;
      for (int e = 0; e < 3; ++e)
      {
        const HalfEdge &edge = he[static_cast<std::size_t>(3 * cur + e)];
        if (edge.twin < 0)
        {
          continue;
        }
        const int nb = he[static_cast<std::size_t>(edge.twin)].face;
        const std::size_t nbu = static_cast<std::size_t>(nb);
        if (isFlat[nbu] && comp[nbu] < 0 && levelOf[nbu] == levelOf[static_cast<std::size_t>(cur)])
        {
          comp[nbu] = comp[static_cast<std::size_t>(cur)];
          stack.push_back(nb);
        }
      }
    }
    sizes.push_back(sz);
  }
  int multi = 0;
  int maxSz = 0;
  for (const int s : sizes)
  {
    multi += s > 1 ? 1 : 0;
    maxSz = s > maxSz ? s : maxSz;
  }
  std::fprintf(stderr, "  плоские компоненты: всего=%zu (из %zu граней), многогранных=%d, макс размер=%d\n",
               sizes.size(), flats.size(), multi, maxSz);
  CHECK(!sizes.empty());
}

// 061 region-lift: купол СВЯЗНЫЙ над регионом замкнутой петли (не точечный). Квадратное кольцо 1000×1000,
// уровень 10, amp 4. Проверяем: пик в центре = level−amp; СОСЕДНИЕ внутренние узлы ВСЕ приподняты (связно,
// не одиночный пик); на контуре → level (bracket, originals-exact); вне петли → level; детерминизм.
LL_TEST(region_dome_connected_over_loop)
{
  std::vector<Point> ring = {Point{0, 0}, Point{1000, 0}, Point{1000, 1000}, Point{0, 1000}};
  ContourLoop loop;
  loop.level = 10.0;
  loop.ring = ring;
  const double amp = 4.0;
  const RegionDome dome = buildRegionDome(loop, amp);
  CHECK(dome.center.x == 500 && dome.center.y == 500); // центроид кольца
  CHECK(dome.level == 10.0);

  // пик в центре = level − amp = 6
  CHECK(std::fabs(regionDomeAt(dome, ring, Point{500, 500}) - 6.0) < 1e-9);

  // СВЯЗНОСТЬ: пройдём сетку 9×9 внутри петли, посчитаем сколько узлов приподнято. Должны быть подняты ВСЕ
  // (не точечно) — кроме точек у самой границы. Считаем строго внутренние (не на контуре).
  int inside = 0;
  int lifted = 0;
  for (int gy = 1; gy <= 9; ++gy)
  {
    for (int gx = 1; gx <= 9; ++gx)
    {
      const Point q{gx * 100, gy * 100}; // 100..900, все строго внутри
      if (!pointInLoop(ring, q))
      {
        continue;
      }
      ++inside;
      if (regionDomeAt(dome, ring, q) < loop.level - 1e-9)
      {
        ++lifted;
      }
    }
  }
  std::fprintf(stderr, "  region-dome связность: внутренних узлов=%d приподнято=%d\n", inside, lifted);
  REQUIRE(inside == 81);
  CHECK(lifted == 81); // ВСЕ внутренние узлы приподняты → связный купол, не точечный бугор

  // гладко к 0 на контуре: точка вплотную к ребру (y≈1000) → подъём почти 0
  const double nearEdge = loop.level - regionDomeAt(dome, ring, Point{500, 990});
  CHECK(nearEdge >= 0.0 && nearEdge < 0.2); // ~0 у границы

  // монотонность профиля по радиусу: центр поднят сильнее, чем середина к границе
  const double atCenter = loop.level - regionDomeAt(dome, ring, Point{500, 500});
  const double atMid = loop.level - regionDomeAt(dome, ring, Point{500, 750});
  CHECK(atCenter > atMid && atMid > nearEdge); // монотонный спад center→edge

  // вне петли → level (не трогаем оригиналы вне региона)
  CHECK(std::fabs(regionDomeAt(dome, ring, Point{2000, 2000}) - 10.0) < 1e-12);

  // bracket: всюду внутри подъём в [level−amp, level], т.е. zregion ∈ [6,10]
  for (int gy = 1; gy <= 9; ++gy)
  {
    for (int gx = 1; gx <= 9; ++gx)
    {
      const double z = regionDomeAt(dome, ring, Point{gx * 100, gy * 100});
      CHECK(z >= loop.level - amp - 1e-9 && z <= loop.level + 1e-9);
    }
  }

  // детерминизм: тот же вход → тот же выход
  CHECK(regionDomeAt(dome, ring, Point{300, 400}) == regionDomeAt(dome, ring, Point{300, 400}));
  // amp ≤ 0 → плоско (нет shoal-bias = нечего поднимать)
  const RegionDome flat = buildRegionDome(loop, 0.0);
  CHECK(std::fabs(regionDomeAt(flat, ring, Point{500, 500}) - 10.0) < 1e-12);
}

// Замер на реальном дне + детерминизм. Печать — отчёт (есть ли плоские грани на фикстуре).
LL_TEST(bank_pit_on_seabed_deterministic)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<FlatFeature> a = detectFlatFeatures(mesh.tin, mesh.dcel);
  const std::vector<FlatFeature> b = detectFlatFeatures(mesh.tin, mesh.dcel);
  int banks = 0;
  int pits = 0;
  for (const FlatFeature &f : a)
  {
    (f.isBank ? banks : pits)++;
  }
  const std::vector<BankLift> lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  int lb = 0;
  int lp = 0;
  double maxAmp = 0.0;
  for (const BankLift &l : lifts)
  {
    (l.isBank ? lb : lp)++;
    const double amp = l.target > l.level ? l.target - l.level : l.level - l.target;
    maxAmp = amp > maxAmp ? amp : maxAmp;
  }
  std::fprintf(stderr,
               "  bank/pit на дне: плоских=%zu (банки=%d ямы=%d)  С ПОДЪЁМОМ (есть соундинг)=%zu "
               "(банки=%d ямы=%d) maxAmp=%.2fм\n",
               a.size(), banks, pits, lifts.size(), lb, lp, maxAmp);
  CHECK(a.size() == b.size()); // детерминизм
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].face == b[i].face && a[i].isBank == b[i].isBank);
  }
}
