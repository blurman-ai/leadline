#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <vector>

#include "chart_ops.h"
#include "contour_generalize.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "test_harness.h"

using leadline::buildSparseChart;
using leadline::ChartBuildOptions;
using leadline::Contour;
using leadline::generalizeContour;
using leadline::GridSpec;
using leadline::Point;
using leadline::Quantizer;
using leadline::sampleSeabed;
using leadline::SeabedParams;
using leadline::Segment;
using leadline::SparseChart;
using leadline::TruthField;

namespace
{

// Polyline of points -> contour of sequential segments (like stitched marching-squares arc).
Contour polyline(const std::vector<Point> &pts)
{
  Contour c;
  c.level = 12.0;
  for (std::size_t k = 0; k + 1 < pts.size(); ++k)
  {
    c.segments.push_back(Segment{pts[k], pts[k + 1]});
  }
  return c;
}

std::set<std::pair<std::int64_t, std::int64_t>> vertexSet(const Contour &c)
{
  std::set<std::pair<std::int64_t, std::int64_t>> v;
  for (const Segment &s : c.segments)
  {
    v.insert({s.a.x, s.a.y});
    v.insert({s.b.x, s.b.y});
  }
  return v;
}

} // namespace

// Invariant 1: remaining vertices are in the original set (originals-exact, 0 new points).
LL_TEST(generalize_keeps_only_original_vertices)
{
  const Contour src = polyline({{0, 0}, {10, 2}, {20, -3}, {30, 1}, {40, 50}, {50, 0}});
  const std::set<std::pair<std::int64_t, std::int64_t>> orig = vertexSet(src);
  const Contour gen = generalizeContour(src, 5);
  for (const auto &v : vertexSet(gen))
  {
    CHECK(orig.count(v) == 1); // no new points
  }
}

// Invariant 1b (086 / DECISIONS 2026-06-27): with corner-smoothing ON, no corner sharper than 120°
// (deflection > 60°) remains; cut points are integer (Point type), endpoints are fixed, and smoothing
// actually fired (vertex count grew beyond the subset).
LL_TEST(generalize_smooth_corners_removes_sharp_angles)
{
  const Contour src = polyline({{0, 0}, {1000, 0}, {1000, 1000}}); // sharp 90° corner
  const Contour gen = generalizeContour(src, 1, {}, 0, /*smoothCorners=*/true);
  REQUIRE(gen.segments.size() >= 2);
  CHECK((gen.segments.front().a == Point{0, 0}));       // endpoints preserved
  CHECK((gen.segments.back().b == Point{1000, 1000}));  // endpoints preserved
  CHECK(vertexSet(gen).size() > vertexSet(src).size()); // smoothing added cut points
  double worst = 0.0;
  for (std::size_t i = 1; i < gen.segments.size(); ++i)
  {
    const Point &u = gen.segments[i - 1].a;
    const Point &v = gen.segments[i].a;
    const Point &w = gen.segments[i].b;
    const double ax = static_cast<double>(v.x - u.x);
    const double ay = static_cast<double>(v.y - u.y);
    const double bx = static_cast<double>(w.x - v.x);
    const double by = static_cast<double>(w.y - v.y);
    worst = std::max(worst, std::abs(std::atan2(ax * by - ay * bx, ax * bx + ay * by)) * 180.0 / 3.141592653589793);
  }
  CHECK(worst <= 60.5);
}

// Invariant 2: on a straight contour, Douglas-Peucker keeps only two endpoints.
LL_TEST(generalize_straight_line_keeps_two_endpoints)
{
  std::vector<Point> pts;
  for (std::int64_t x = 0; x <= 10; ++x)
  {
    pts.push_back({x, 0});
  }
  const Contour gen = generalizeContour(polyline(pts), 1);
  REQUIRE(gen.segments.size() == 1);
  CHECK((gen.segments[0].a == Point{0, 0}));
  CHECK((gen.segments[0].b == Point{10, 0}));
}

// Invariant 4: vertex count is monotonically non-increasing as ε grows.
LL_TEST(generalize_vertex_count_monotonic_in_epsilon)
{
  std::vector<Point> pts; // zigzag with decreasing amplitude
  for (std::int64_t k = 0; k <= 40; ++k)
  {
    const std::int64_t amp = 100 - 2 * k;
    pts.push_back({k * 10, (k % 2 == 0) ? amp : -amp});
  }
  const Contour src = polyline(pts);
  std::size_t prev = vertexSet(src).size();
  for (std::int64_t eps : {1, 20, 60, 200, 1000})
  {
    const std::size_t n = vertexSet(generalizeContour(src, eps)).size();
    CHECK(n <= prev);
    prev = n;
  }
}

// eps<=0 -> contour unchanged (backward compatibility).
LL_TEST(generalize_zero_epsilon_is_identity)
{
  const Contour src = polyline({{0, 0}, {10, 7}, {20, -4}, {30, 0}});
  const Contour gen = generalizeContour(src, 0);
  CHECK(gen.segments.size() == src.segments.size());
}

// Invariant 3: generalization moves synthetic data from "grid-uniform" mode into real chart corridor.
// On smooth analytic seabed, median does NOT fall in [10,20] (DP on smooth arc gives gap 5→30+ m,
// see task 086 / JOURNEY §58): achievable and meaningful — median in real chart corridor [15,80] m
// (between NOAA ~5–16 and EMODnet ~62) AND appeared spread p75/p25 ≥ 2 (dense on bends, sparse
// on straights), which raw uniform input lacks.
LL_TEST(generalize_synthetic_median_edge_in_real_corridor)
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.targetScaleDenom = 5000.0; // 0.3 mm × 5k = 1.5 m (harbor scale)
  const SparseChart chart = buildSparseChart(truth, quant, opts);

  std::vector<double> len;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const double d =
          std::hypot(static_cast<double>(s.b.x - s.a.x), static_cast<double>(s.b.y - s.a.y)) / chart.scaleX;
      if (d > 0.0)
      {
        len.push_back(d);
      }
    }
  }
  REQUIRE(len.size() >= 4);
  std::sort(len.begin(), len.end());
  const double med = len[len.size() / 2];
  const double p25 = len[len.size() / 4];
  const double p75 = len[(3 * len.size()) / 4];
  CHECK(med >= 15.0);      // de-densification from 5 m grid step
  CHECK(med <= 80.0);      // in real chart corridor
  CHECK(p75 >= 2.0 * p25); // real spread appeared (dense on bends, sparse on straights)
}
