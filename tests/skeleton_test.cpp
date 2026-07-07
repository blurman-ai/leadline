#include <cstddef>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/flat_correct.h"
#include "geomorph/skeleton.h"
#include "point.h"
#include "seabed_fixture.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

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

// Flat triangle ABC (z=5) sharing edge AB with neighbour ABD. D deeper (7) → ABC is a shoal bank;
// D shallower (3) → ABC is a channel-bottom pit. Two faces: 0 = the flat, 1 = the sloping neighbour.
TinField makeFlatPocket(double dDepth)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 1000}, {500, -1000}};
  t.triangles = {{0, 1, 2}, {1, 0, 3}};
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {5.0, 5.0, 5.0, dDepth});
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

// Thalweg = skeleton BUILT on the channel-bottom flat only. Filter tested directly with hand-placed
// segments (independent of which faces contourSkeleton emits on): a deep pit-flat keeps its axis; a
// shoal bank drops it; the sloping neighbour face is never kept. Sign is the whole point — a thalweg
// runs down the deep pocket, not along a shoal.
LL_TEST(thalweg_keeps_pit_drops_bank_and_slope)
{
  const AxisSegment onFlat{Point{400, 300}, Point{500, 400}, 0};   // face 0 = the flat pocket
  const AxisSegment onSlope{Point{600, 100}, Point{600, -100}, 1}; // face 1 = the sloping neighbour

  const TinField pit = makeFlatPocket(3.0); // surroundings shallower → ABC is a channel-bottom pit
  const std::vector<AxisSegment> kept = thalwegOnFlats(pit, buildDcel(pit.ct), {onFlat, onSlope});
  REQUIRE(kept.size() == 1);
  CHECK(kept[0].face == 0); // pit-flat kept; slope face dropped

  const TinField bank = makeFlatPocket(7.0); // surroundings deeper → ABC is a shoal bank
  CHECK(thalwegOnFlats(bank, buildDcel(bank.ct), {onFlat, onSlope}).empty()); // bank + slope both dropped
}

// On the real analytic seabed: thalwegOnFlats is a pure filter of the raw medial axis that keeps ONLY
// channel-bottom (flat-face) segments — dropping the parallel per-strip slope axes the raw skeleton
// carries. So every kept segment lies on a flat face, and the result is a subset. Determinism holds.
// (Bank-vs-pit sign is pinned by the manual fixture above.)
LL_TEST(thalweg_on_seabed_is_flat_subset)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<AxisSegment> raw = contourSkeleton(mesh.tin, mesh.dcel);
  const std::vector<AxisSegment> thal = thalwegOnFlats(mesh.tin, mesh.dcel, raw);
  std::fprintf(stderr, "  thalweg-on-flats: raw=%zu thalweg=%zu\n", raw.size(), thal.size());
  CHECK(thal.size() <= raw.size()); // pure filter → subset
  for (const AxisSegment &s : thal)
  {
    REQUIRE(s.face >= 0);
    CHECK(isFlatFace(mesh.tin, s.face)); // never a slope face — only channel-bottom flats
  }
  const std::vector<AxisSegment> thal2 = thalwegOnFlats(mesh.tin, mesh.dcel, raw);
  REQUIRE(thal.size() == thal2.size());
  for (std::size_t i = 0; i < thal.size(); ++i)
  {
    CHECK(thal[i].face == thal2[i].face);
  }
}
