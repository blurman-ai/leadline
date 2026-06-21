#include <cstdio>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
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
