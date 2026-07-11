#include <cmath>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>

#include "chart.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/refine.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/point_probe.h"

using namespace leadline;

namespace
{

// Same small-scene pattern as tests/upscale_audit_test.cpp's makeScene, plus the truth field the
// scoreWindow tests (commit 7/8) also need.
struct Scene
{
  TruthField truth;
  Stage4Mesh mesh;
};

Scene makeScene()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  return Scene{std::move(truth), std::move(mesh)};
}

// Commit 5 has no pickers yet (pickNextProduction/pickAtWorld land commit 6) — an EXPLICIT pick:
// centroid of the first strictly-inside face, mirroring interpolate/refine.cpp's own centroid
// insertion-safety check.
PointPick explicitPick(const Stage4Mesh &mesh)
{
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    const Point c = faceCentroid(mesh.tin, f);
    if (strictlyInsideFace(mesh.tin, f, c))
    {
      return PointPick{f, c};
    }
  }
  return PointPick{-1, Point{}};
}

} // namespace

// #122 invariant test 1: after insertProbe, exactly one created vertex, zero moved originals,
// zero depth drift on originals, the inserted z lands in its face's bracket, and the created
// vertex stays inside the requested window.
LL_TEST(point_probe_locality_bracket)
{
  const Scene sc = makeScene();
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const PointPick pick = explicitPick(sc.mesh);
  REQUIRE(pick.face >= 0);

  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  const InsertOutcome out = insertProbe(env, pick, ZRule::P1, 0.0, 100000.0);

  CHECK(out.diff.createdVertices.size() == 1);
  CHECK(out.diff.movedSourceVertices.empty());
  CHECK(out.diff.maxZDelta == 0.0);
  CHECK(out.inBracket);
  CHECK(!out.diff.outsideLocality);
}

// #122 invariant test 3: zByRule reads the SAME fields the rest of the pipeline reads (not a
// lookalike) — P1 == baryDepth, Geo == geomorphDepthAt, Hss matches hormannAtDepth's own
// ok/fallback convention, Explicit passes its value through verbatim.
LL_TEST(point_probe_zrules_match_fields)
{
  const Scene sc = makeScene();
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const PointPick pick = explicitPick(sc.mesh);
  REQUIRE(pick.face >= 0);

  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  CHECK(zByRule(env, ZRule::P1, pick.face, pick.q) == baryDepth(sc.mesh.tin, pick.face, pick.q));
  CHECK(zByRule(env, ZRule::Geo, pick.face, pick.q) == geomorphDepthAt(sc.mesh, wf, pick.face, pick.q));

  const double zNaive = baryDepth(sc.mesh.tin, pick.face, pick.q);
  const HormannSample hs = hormannAtDepth(ll, {static_cast<double>(pick.q.x), static_cast<double>(pick.q.y)}, zNaive);
  const double expectedHss = hs.ok ? hs.c1 : zNaive;
  CHECK(zByRule(env, ZRule::Hss, pick.face, pick.q) == expectedHss);

  CHECK(zByRule(env, ZRule::Explicit, pick.face, pick.q, 7.25) == 7.25);
}

// The production pick is the SAME code path as the real insertion (runUpscaleAudit with
// maxIterations=1) — determinism of that path is exactly what makes the microscope's L1 rung
// reproducible.
LL_TEST(point_probe_pick_next_deterministic)
{
  const Scene sc = makeScene();
  const PointPick a = pickNextProduction(sc.mesh);
  const PointPick b = pickNextProduction(sc.mesh);
  REQUIRE(a.face >= 0);
  CHECK(a.face == b.face);
  CHECK(a.q.x == b.q.x);
  CHECK(a.q.y == b.q.y);
}

// pickAtWorld: outside the hull is rejected; a known-good interior point round-trips to the same
// face/grid-point that located it in the first place.
LL_TEST(point_probe_pick_at_world)
{
  const Scene sc = makeScene();
  // Scene domain is 0..1000 m (201 nodes @ 5 m); 50 km is safely outside the hull but well
  // inside kGridMax (grid.h) so Quantizer::toGrid's range assertion does not fire.
  const PointPick outside = pickAtWorld(sc.mesh, 50000.0, 50000.0);
  CHECK(outside.face < 0);

  const PointPick pick = explicitPick(sc.mesh);
  REQUIRE(pick.face >= 0);
  const double wx = sc.mesh.quant.toWorldX(pick.q.x);
  const double wy = sc.mesh.quant.toWorldY(pick.q.y);
  const PointPick again = pickAtWorld(sc.mesh, wx, wy);
  CHECK(again.face == pick.face);
  CHECK(again.q.x == pick.q.x);
  CHECK(again.q.y == pick.q.y);
}

// #122 invariant test 2: two identical runs of the full pick -> insert -> score sequence give
// bitwise-identical zInserted and before/after RMSE — no wall clock, no hash-order iteration.
LL_TEST(point_probe_deterministic)
{
  const Scene sc = makeScene();
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const PointPick pick = explicitPick(sc.mesh);
  REQUIRE(pick.face >= 0);
  constexpr double kSideGrid = 60000.0;

  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  const auto runOnce = [&]()
  {
    const InsertOutcome out = insertProbe(env, pick, ZRule::P1, 0.0, kSideGrid);
    const WallField afterWf = buildWallField(out.after.dcel, out.after.tin);
    const ProbeEnv afterEnv{out.after, afterWf, ll, sc.truth};
    const LocalScore before = scoreWindow(env, pick.q, kSideGrid, out.zInserted, 4);
    const LocalScore after = scoreWindow(afterEnv, pick.q, kSideGrid, out.zInserted, 4);
    return std::tuple<double, double, double, double, double>{out.zInserted, before.rmseP1, before.rmseGeo,
                                                              after.rmseP1, after.rmseGeo};
  };
  CHECK(runOnce() == runOnce());
}

// #122 invariant test 4: a fully flat mesh (every face has 3 equal corner depths) makes both P1
// and geomorph reads exact (aniso_estimator.cpp's flat-face branch mirrors baryDepth exactly), so
// window RMSE against matching truth is exactly 0, and against truth offset by a constant c is
// exactly |c|.
LL_TEST(point_probe_window_rmse_known_case)
{
  SparseChart chart;
  chart.scale = 1000.0;
  constexpr double kZ0 = 12.0;
  for (std::int64_t gx = 0; gx <= 200000; gx += 100000) // 0, 100, 200 m
  {
    for (std::int64_t gy = 0; gy <= 200000; gy += 100000)
    {
      chart.soundings.push_back(Sounding{Point{gx, gy}, kZ0});
    }
  }
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);

  // Interior sub-window (50..150 m), safely away from the hull boundary.
  const GridSpec spec{3, 3, 50.0, 50.0, 50.0, 50.0};
  TruthField truth(spec);
  for (int j = 0; j < spec.ny; ++j)
  {
    for (int i = 0; i < spec.nx; ++i)
    {
      truth.set(i, j, kZ0);
    }
  }
  const Point centerQ{100000, 100000};
  constexpr double kSideGrid = 100000.0;

  const LevelLines ll = buildLevelLines(mesh.chart);
  const ProbeEnv env{mesh, wf, ll, truth};
  const LocalScore flat = scoreWindow(env, centerQ, kSideGrid, kZ0, 4);
  REQUIRE(flat.n == 9);
  CHECK(flat.rmseP1 == 0.0);
  CHECK(flat.rmseGeo == 0.0);

  constexpr double kC = 3.5;
  for (int j = 0; j < spec.ny; ++j)
  {
    for (int i = 0; i < spec.nx; ++i)
    {
      truth.set(i, j, kZ0 + kC);
    }
  }
  const LocalScore offset = scoreWindow(env, centerQ, kSideGrid, kZ0, 4);
  REQUIRE(offset.n == 9);
  CHECK(offset.rmseP1 == kC);
  CHECK(offset.rmseGeo == kC);
}

// #122 invariant test 5: one straight stitched polyline (3 collinear segments, 100 m @ scale
// 1000) -> components==1, meanTurnDeg==0 (no turning on a straight line), exact length.
LL_TEST(iso_eye_stats_known_case)
{
  const std::vector<Segment> segs = {Segment{Point{0, 0}, Point{40000, 0}}, Segment{Point{40000, 0}, Point{70000, 0}},
                                     Segment{Point{70000, 0}, Point{100000, 0}}};
  const IsoStats st = isoStats(segs, 1000.0);
  CHECK(st.components == 1);
  CHECK(st.meanTurnDeg == 0.0);
  CHECK(std::fabs(st.lengthM - 100.0) < 1e-9);
}
