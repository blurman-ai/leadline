#include <cmath>
#include <cstdio>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

// Stitching square loop from 4 segments + point-in-polygon (inside→outside).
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
  CHECK(pointInLoop(loops[0].ring, Point{500, 500}));    // inside
  CHECK(!pointInLoop(loops[0].ring, Point{2000, 2000})); // outside
  CHECK(!pointInLoop(loops[0].ring, Point{-5, 500}));    // outside on the left

  // open chain (3 segments, not closed) → not a loop
  SparseChart open;
  Contour oc;
  oc.level = 5.0;
  oc.segments = {Segment{a, b}, Segment{b, d}};
  open.contours = {oc};
  CHECK(stitchLoops(open).empty());
}

// Measurement on real seabed: how many closed loops and how many enclose at least one sounding.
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
  std::fprintf(stderr, "  contour-loops on seabed: closed=%zu  with-sounding-inside=%d  soundings=%zu\n", loops.size(),
               withSounding, mesh.chart.soundings.size());
  CHECK(stitchLoops(mesh.chart).size() == loops.size()); // determinism
}

// 061: region-dome is built FROM loop (stitchLoops → buildRegionDome → regionDomeAt). Closed hexagon.
// Check profile smoothness (zero derivative at boundary: rise near contour → 0 quadratically, no
// crease 057), exact at ring vertices, loop center = peak.
LL_TEST(region_dome_from_stitched_loop_smooth)
{
  SparseChart chart;
  Contour c;
  c.level = 12.0;
  // regular hexagon around (0,0), radius 600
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

  // ring vertices → level exactly (originals-exact at boundary; pointInLoop on vertex = outside)
  for (const Point &v : ring)
  {
    CHECK(std::fabs(regionDomeAt(dome, ring, v) - c.level) < 1e-12);
  }

  // center (centroid ≈ 0,0) — peak
  CHECK(std::fabs(regionDomeAt(dome, ring, dome.center) - (c.level - amp)) < 1e-9);

  // SMOOTHNESS at boundary: difference in rise at two nearby points near contour is small (quadratic decay
  // (1−t²)² → derivative 0 at t=1). We take points on +x ray: r=590 and r=595 (boundary r=600).
  const double up590 = c.level - regionDomeAt(dome, ring, Point{590, 0});
  const double up595 = c.level - regionDomeAt(dome, ring, Point{595, 0});
  std::fprintf(stderr, "  region-dome at boundary: rise@590=%.4f @595=%.4f (quadratic decay to 0)\n", up590, up595);
  CHECK(up590 > up595);        // monotonic to 0
  CHECK(up595 < 0.05);         // near the contour almost 0
  CHECK(up590 - up595 < 0.05); // small step → small difference (smooth, no crease)
  // determinism
  CHECK(regionDomeAt(dome, ring, Point{100, 100}) == regionDomeAt(dome, ring, Point{100, 100}));
}
