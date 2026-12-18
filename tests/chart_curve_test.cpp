#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

#include "chart.h"
#include "chart_curve.h"
#include "predicates.h"
#include "test_harness.h"

using leadline::Contour;
using leadline::CurveOptions;
using leadline::curveSourceIsobaths;
using leadline::CurveSourceStats;
using leadline::Point;
using leadline::Segment;
using leadline::Sounding;
using leadline::SparseChart;

namespace
{

// Closed polygon contour (an octagon-ish ring of radius r around the origin) on a 1-unit = 1 m grid.
Contour ring(double level, double r, int n)
{
  Contour c;
  c.level = level;
  std::vector<Point> p;
  for (int i = 0; i < n; ++i)
  {
    const double a = 2.0 * 3.14159265358979323846 * i / n;
    p.push_back(Point{static_cast<std::int64_t>(std::lround(r * std::cos(a))),
                      static_cast<std::int64_t>(std::lround(r * std::sin(a)))});
  }
  for (int i = 0; i < n; ++i)
  {
    c.segments.push_back(Segment{p[static_cast<std::size_t>(i)], p[static_cast<std::size_t>((i + 1) % n)]});
  }
  return c;
}

std::set<std::pair<std::int64_t, std::int64_t>> vertices(const Contour &c)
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

// Every original vertex survives, the level is unchanged and new points are added on a coarse ring.
LL_TEST(chart_curve_keeps_original_vertices_and_level)
{
  SparseChart chart;
  chart.contours = {ring(10.0, 1000.0, 8)};
  CurveSourceStats st;
  const SparseChart out = curveSourceIsobaths(chart, &st);
  REQUIRE(out.contours.size() == 1);
  CHECK(out.contours[0].level == 10.0);
  const auto before = vertices(chart.contours[0]);
  const auto after = vertices(out.contours[0]);
  for (const auto &v : before)
  {
    CHECK(after.count(v) == 1);
  }
  CHECK(st.curved == 8);
  CHECK(st.pointsAdded > 0);
  CHECK(after.size() == before.size() + static_cast<std::size_t>(st.pointsAdded));
}

// Density guard: on a regular ring every span equals the local step, so at most one point per span.
LL_TEST(chart_curve_density_guard_caps_points_per_span)
{
  SparseChart chart;
  chart.contours = {ring(10.0, 1000.0, 8)};
  CurveSourceStats st;
  (void)curveSourceIsobaths(chart, &st);
  CHECK(st.pointsAdded <= st.curved);
  CHECK(st.pointsAdded <= st.sourceVertices);
}

// A sounding inside the lens between a span and its curve keeps that span straight.
LL_TEST(chart_curve_sounding_in_lens_keeps_span_straight)
{
  SparseChart chart;
  chart.contours = {ring(10.0, 1000.0, 8)};
  // Midpoint of the span from (1000,0) to (707,707) lies at radius ~924; the curve bulges outwards.
  chart.soundings = {Sounding{Point{885, 367}, 12.0}};
  CurveSourceStats st;
  (void)curveSourceIsobaths(chart, &st);
  CHECK(st.sounding >= 1);
  CHECK(st.curved == 8 - st.sounding);
}

// Two close concentric rings: the outer curve may not cross or touch the inner ring.
LL_TEST(chart_curve_never_crosses_another_isobath)
{
  SparseChart chart;
  chart.contours = {ring(10.0, 1000.0, 8), ring(20.0, 1060.0, 8)};
  CurveSourceStats st;
  const SparseChart out = curveSourceIsobaths(chart, &st);
  for (const Segment &a : out.contours[0].segments)
  {
    for (const Segment &b : out.contours[1].segments)
    {
      CHECK(!leadline::segProperlyCross(a.a, a.b, b.a, b.b));
    }
  }
}

// Off by default and level-0 lines (coastline) are never curved.
LL_TEST(chart_curve_leaves_level_zero_alone)
{
  SparseChart chart;
  chart.contours = {ring(0.0, 1000.0, 8)};
  CurveSourceStats st;
  const SparseChart out = curveSourceIsobaths(chart, &st);
  CHECK(st.spans == 0);
  CHECK(out.contours[0].segments.size() == 8);
}

// #231 chord control: the same spans get new vertices, but each lies on its span's straight chord (to grid rounding).
LL_TEST(chart_curve_chord_control_keeps_new_vertices_on_the_chord)
{
  SparseChart chart;
  chart.contours = {ring(10.0, 1000.0, 8)};
  CurveSourceStats st;
  CurveOptions opt;
  opt.chordControl = true;
  const SparseChart out = curveSourceIsobaths(chart, &st, opt);
  CHECK(st.curved == 8);
  CHECK(st.pointsAdded > 0);
  const auto original = vertices(chart.contours[0]);
  for (const Segment &s : out.contours[0].segments)
  {
    for (const Point &p : {s.a, s.b})
    {
      if (original.count({p.x, p.y}) != 0)
      {
        continue;
      }
      double best = 1e18;
      for (const Segment &c : chart.contours[0].segments)
      {
        const double dx = static_cast<double>(c.b.x - c.a.x);
        const double dy = static_cast<double>(c.b.y - c.a.y);
        const double cross = dx * static_cast<double>(p.y - c.a.y) - dy * static_cast<double>(p.x - c.a.x);
        best = std::min(best, std::fabs(cross) / std::hypot(dx, dy));
      }
      CHECK(best <= 1.0);
    }
  }
}
