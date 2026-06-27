#include <cstddef>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/skeleton.h"
#include "point.h"
#include "test_harness.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

// Corridor: lower isobath y=0 (b0,b1,b2), upper y=1000 (t0,t1,t2). Chords connect bottom↔top —
// medial axis must run exactly at y=500 (midpoint).
TinField makeCorridor()
{
  const std::vector<Point> pts = {{0, 0}, {1000, 0}, {2000, 0}, {0, 1000}, {1000, 1000}, {2000, 1000}};
  const std::vector<double> depth = {10, 10, 10, 20, 20, 20};
  const std::vector<ConstraintSegment> cons = {{0, 1, false}, {1, 2, false}, {3, 4, false}, {4, 5, false}};
  return buildTinField(delaunayConstrained(pts, cons), depth);
}

} // namespace

// Axis inside corridor and exactly centered: for a straight corridor this is equivalent to y==500 (exact).
LL_TEST(skeleton_corridor_centerline)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<AxisSegment> axis = contourSkeleton(tin, dcel);
  REQUIRE(!axis.empty());
  for (const AxisSegment &s : axis)
  {
    CHECK(s.a.y == 500);
    CHECK(s.b.y == 500);
  }
}

// Pruning by connected components: both corridor segments share endpoint (1000,500) -> ONE component
// of total length 1000 grid-units. Cut/kept WHOLE (branch atomicity), threshold doesn't split it in half.
LL_TEST(skeleton_prune_components)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<AxisSegment> axis = contourSkeleton(tin, dcel);
  REQUIRE(axis.size() == 2);
  CHECK(pruneSkeletonComponents(axis, 0.0).size() == 2);   // don't cut anything
  CHECK(pruneSkeletonComponents(axis, 800.0).size() == 2); // component (1000) >= threshold -> intact
  CHECK(pruneSkeletonComponents(axis, 5000.0).empty());    // component below threshold -> cut whole
}

// Stitching + Douglas-Peucker: collinear corridor axis (3 points at y=500) stitches into ONE polyline and
// thins to 2 endpoints — vertex at intermediate chord intersection removed ("not at every intersection").
LL_TEST(skeleton_polyline_simplify)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<std::vector<Point>> polys = skeletonPolylines(contourSkeleton(tin, dcel), 10.0);
  REQUIRE(polys.size() == 1);
  CHECK(polys[0].size() == 2);
  CHECK(polys[0].front().y == 500);
  CHECK(polys[0].back().y == 500);
}

LL_TEST(skeleton_deterministic)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<AxisSegment> a = contourSkeleton(tin, dcel);
  const std::vector<AxisSegment> b = contourSkeleton(tin, dcel);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].a == b[i].a);
    CHECK(a[i].b == b[i].b);
    CHECK(a[i].face == b[i].face);
  }
}

// Pure soundings without constraints → no contour vertices → no chords → empty axis (soundings don't carry skeleton).
LL_TEST(skeleton_no_contours_empty)
{
  const std::vector<Point> pts = {{0, 0}, {1000, 0}, {500, 800}, {1500, 600}};
  const std::vector<double> depth = {12, 13, 11, 14};
  const TinField tin = buildTinField(delaunayConstrained(pts, {}), depth);
  const Dcel dcel = buildDcel(tin.ct);
  CHECK(contourSkeleton(tin, dcel).empty());
}
