#include <cmath>
#include <cstdio>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

// Сшивка квадратной петли из 4 отрезков + point-in-polygon (вход→выход).
LL_TEST(contour_loop_stitch_and_inside)
{
  SparseChart chart;
  Contour c;
  c.level = 5.0;
  const Point a{0, 0};
  const Point b{1000, 0};
  const Point d{1000, 1000};
  const Point e{0, 1000};
  c.segments = {Segment{a, b}, Segment{b, d}, Segment{d, e}, Segment{e, a}};
  chart.contours = {c};
  const std::vector<ContourLoop> loops = stitchLoops(chart);
  REQUIRE(loops.size() == 1);
  CHECK(loops[0].level == 5.0);
  CHECK(loops[0].ring.size() == 4);
  CHECK(pointInLoop(loops[0].ring, Point{500, 500}));    // внутри
  CHECK(!pointInLoop(loops[0].ring, Point{2000, 2000})); // снаружи
  CHECK(!pointInLoop(loops[0].ring, Point{-5, 500}));    // снаружи слева

  // открытая цепочка (3 отрезка, не замкнута) → не петля
  SparseChart open;
  Contour oc;
  oc.level = 5.0;
  oc.segments = {Segment{a, b}, Segment{b, d}};
  open.contours = {oc};
  CHECK(stitchLoops(open).empty());
}

// Замер на реальном дне: сколько замкнутых петель и сколько охватывают хотя бы один соундинг.
LL_TEST(contour_loop_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<ContourLoop> loops = stitchLoops(mesh.chart);
  int withSounding = 0;
  for (const ContourLoop &l : loops)
  {
    for (const Sounding &s : mesh.chart.soundings)
    {
      if (pointInLoop(l.ring, s.pos))
      {
        ++withSounding;
        break;
      }
    }
  }
  std::fprintf(stderr, "  contour-loops на дне: замкнутых=%zu  с соундингом внутри=%d  соундингов=%zu\n", loops.size(),
               withSounding, mesh.chart.soundings.size());
  CHECK(stitchLoops(mesh.chart).size() == loops.size()); // детерминизм
}

// 061: region-купол строится ИЗ петли (stitchLoops → buildRegionDome → regionDomeAt). Замкнутый шестиуг.
// Проверяем гладкость профиля (нулевая производная на границе: подъём вблизи контура → 0 квадратично, нет
// складки 057), exact на вершинах кольца, центр петли = пик.
LL_TEST(region_dome_from_stitched_loop_smooth)
{
  SparseChart chart;
  Contour c;
  c.level = 12.0;
  // правильный шестиугольник вокруг (0,0), радиус 600
  std::vector<Point> hex;
  for (int i = 0; i < 6; ++i)
  {
    const double a = M_PI / 3.0 * i;
    hex.push_back(
        Point{static_cast<std::int64_t>(600.0 * std::cos(a)), static_cast<std::int64_t>(600.0 * std::sin(a))});
  }
  for (int i = 0; i < 6; ++i)
  {
    c.segments.push_back(Segment{hex[i], hex[(i + 1) % 6]});
  }
  chart.contours = {c};
  const std::vector<ContourLoop> loops = stitchLoops(chart);
  REQUIRE(loops.size() == 1);

  const double amp = 3.0;
  const RegionDome dome = buildRegionDome(loops[0], amp);
  const std::vector<Point> &ring = loops[0].ring;

  // вершины кольца → level точно (originals-exact на границе; pointInLoop на самой вершине = вне)
  for (const Point &v : ring)
  {
    CHECK(std::fabs(regionDomeAt(dome, ring, v) - c.level) < 1e-12);
  }

  // центр (центроид ≈ 0,0) — пик
  CHECK(std::fabs(regionDomeAt(dome, ring, dome.center) - (c.level - amp)) < 1e-9);

  // ГЛАДКОСТЬ у границы: разность подъёма на двух близких точках у контура мала (квадратичный спад
  // (1−t²)² → производная 0 на t=1). Берём точки на луче +x: r=590 и r=595 (граница r=600).
  const double up590 = c.level - regionDomeAt(dome, ring, Point{590, 0});
  const double up595 = c.level - regionDomeAt(dome, ring, Point{595, 0});
  std::fprintf(stderr, "  region-dome у границы: подъём@590=%.4f @595=%.4f (квадратичный спад к 0)\n", up590, up595);
  CHECK(up590 > up595);        // монотонно к 0
  CHECK(up595 < 0.05);         // у самого контура почти 0
  CHECK(up590 - up595 < 0.05); // малый шаг → малая разница (гладко, без складки)
  // детерминизм
  CHECK(regionDomeAt(dome, ring, Point{100, 100}) == regionDomeAt(dome, ring, Point{100, 100}));
}
