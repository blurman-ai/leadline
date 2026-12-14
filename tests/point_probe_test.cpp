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
#include "seabed_sampling.h"
#include "stage4.h"
#include "stage4_sampler.h"
#include "test_harness.h"
#include "tin_face.h"
#include "validate/lab_scene.h"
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
  chart.scaleX = 1000.0;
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

// #137: on an anisotropic grid a polyline length/turn is measured after carrying each displacement
// to world metres by its own axis. Here x is twice as fine as y, so each grid diagonal is
// (20 m, 40 m) in world and the direction reversal is 2*atan2(40,20), not the grid-space 90 deg.
LL_TEST(iso_eye_stats_per_axis_known_case)
{
  const std::vector<Segment> segs = {Segment{Point{0, 0}, Point{40000, 40000}},
                                     Segment{Point{40000, 40000}, Point{80000, 0}}};
  const IsoStats st = isoStatsPerAxis(segs, 2000.0, 1000.0);
  const double leg = std::hypot(20.0, 40.0);
  const double expectTurn = 2.0 * std::atan2(40.0, 20.0) * 180.0 / 3.14159265358979323846;
  CHECK(st.components == 1);
  CHECK(std::fabs(st.lengthM - 2.0 * leg) < 1e-9);
  CHECK(std::fabs(st.meanTurnDeg - expectTurn) < 1e-9);
  CHECK(std::fabs(st.meanTurnDeg - 90.0) > 30.0); // teeth: the grid-space angle is observably different
}

// #123 invariant test 6: the Case1 composite routes by regime on the v2 verification scene.
// Bank flank (300,680): the single crest sounding (250,700) sits in the k-ring shallower than the
// HSS prior -> shoalAnchored, z == naive. Dean strip (800,150): no shoal in reach -> HSS, z == hs.c1.
// Both deterministic. Anchors the mechanism the #123 battery measured (naive on shoals, HSS on
// bounded strips) so a refactor cannot silently swap the branch.
LL_TEST(point_probe_case1_regime_routing)
{
  const LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};

  const PointPick bank = pickAtWorld(sc.mesh, 300.0, 680.0); // bank flank, inside the 10 m ring
  REQUIRE(bank.face >= 0);
  const Case1Route br = case1Route(env, bank.face, bank.q);
  CHECK(br.hssOk);
  CHECK(br.shoalAnchored);
  CHECK(br.shoalNodes >= 1);
  CHECK(br.z == baryDepth(sc.mesh.tin, bank.face, bank.q)); // shoal -> naive, exactly

  // The Dean nearshore strip carries NO soundings by design (recovery from isobaths alone), so it
  // is the pure between-contour HSS home — no shoal anchor, no bridge. (With the #123 realistic
  // scattered soundings, an open mid-slope like (820,350) now has a fishnet sounding in reach and
  // routes to naive — the strip is where HSS genuinely applies.)
  const PointPick slope = pickAtWorld(sc.mesh, 800.0, 150.0);
  REQUIRE(slope.face >= 0);
  const Case1Route sr = case1Route(env, slope.face, slope.q);
  CHECK(sr.hssOk);
  CHECK(!sr.shoalAnchored);
  CHECK(!sr.bridged);
  const HormannSample hs = hormannAtDepth(ll, {static_cast<double>(slope.q.x), static_cast<double>(slope.q.y)},
                                          baryDepth(sc.mesh.tin, slope.face, slope.q));
  REQUIRE(hs.ok);
  CHECK(sr.z == hs.c1); // no shoal -> HSS prior, exactly

  // Pit bottom (770,390): the pit dips to a ~13 m bottom sounding BELOW its closed 10 m ring, so the
  // face escapes its [5,10] strip -> bridged -> naive. (The old CHANNEL bridge is gone: the new 20 m
  // isobath now brackets the 12 m dredged bed, so faceEscapesStrip fires at the pit instead — author
  // 2026-07-12 added the coast + deep isobaths.)
  const PointPick bridge = pickAtWorld(sc.mesh, 770.0, 390.0);
  REQUIRE(bridge.face >= 0);
  const Case1Route xr = case1Route(env, bridge.face, bridge.q);
  CHECK(xr.bridged);
  CHECK(xr.z == baryDepth(sc.mesh.tin, bridge.face, bridge.q)); // escape -> naive, exactly

  const Case1Route br2 = case1Route(env, bank.face, bank.q);
  CHECK(br2.z == br.z); // deterministic
}

namespace
{

// #125 fixture: the SAME flat sounding grid as point_probe_window_rmse_known_case (naive AND geo
// are exact there — the flat-face branch mirrors baryDepth), so every source of error is under the
// test's control: it lives entirely in the truth field the test authors. A 5x5 truth grid over the
// interior, all nodes at kZ0 except one poked to kZ0+kDelta, gives a KNOWN, single argmax.
struct FlatFixture
{
  Stage4Mesh mesh;
  WallField wf;
  LevelLines ll;
  TruthField truth;
};

constexpr double kFlatZ0 = 12.0;
constexpr double kFlatDelta = 7.0;
constexpr int kPeakI = 2; // (100, 100) in world coords, the grid's center node
constexpr int kPeakJ = 3; // (100, 140)

FlatFixture makeFlatFixture(bool withPeak)
{
  SparseChart chart;
  chart.scaleX = 1000.0;
  for (std::int64_t gx = 0; gx <= 200000; gx += 100000) // 0, 100, 200 m
  {
    for (std::int64_t gy = 0; gy <= 200000; gy += 100000)
    {
      chart.soundings.push_back(Sounding{Point{gx, gy}, kFlatZ0});
    }
  }
  Stage4Mesh mesh = buildMeshFromChart(chart);
  WallField wf = buildWallField(mesh.dcel, mesh.tin);
  LevelLines ll = buildLevelLines(mesh.chart);

  const GridSpec spec{5, 5, 20.0, 20.0, 40.0, 40.0}; // 20..180 m, safely inside the 0..200 hull
  TruthField truth(spec);
  for (int j = 0; j < spec.ny; ++j)
  {
    for (int i = 0; i < spec.nx; ++i)
    {
      truth.set(i, j, kFlatZ0);
    }
  }
  if (withPeak)
  {
    truth.set(kPeakI, kPeakJ, kFlatZ0 + kFlatDelta);
  }
  return FlatFixture{std::move(mesh), std::move(wf), std::move(ll), std::move(truth)};
}

} // namespace

// #125 argmax correctness (load-bearing): one truth node poked kDelta above a flat, exact field;
// with a single cell the finder must return exactly that node's coords/value and absNaiveErr ==
// kDelta (naive is exact everywhere else, so no other node can beat it). Flat mesh -> geo/hss/case1
// all read the same exact baryDepth too (window_rmse test's own finding), so those are pinned as well.
LL_TEST(point_probe_worst_cell_argmax_known_peak)
{
  const FlatFixture fx = makeFlatFixture(/*withPeak=*/true);
  const ProbeEnv env{fx.mesh, fx.wf, fx.ll, fx.truth};

  const std::vector<CellWorst> cells = worstVsNaivePerCell(env, 1, 1);
  REQUIRE(cells.size() == 1);
  const CellWorst &c = cells.front();
  CHECK(c.col == 0);
  CHECK(c.row == 0);
  CHECK(c.n == 25);
  CHECK(std::fabs(c.absNaiveErr - kFlatDelta) < 1e-9);
  CHECK(std::fabs(c.x - fx.truth.worldX(kPeakI)) < 1e-9);
  CHECK(std::fabs(c.y - fx.truth.worldY(kPeakJ)) < 1e-9);
  CHECK(std::fabs(c.truth - (kFlatZ0 + kFlatDelta)) < 1e-9);
  CHECK(std::fabs(c.naive - kFlatZ0) < 1e-9);
  CHECK(std::fabs(c.geo - kFlatZ0) < 1e-9);
  CHECK(std::fabs(c.hss - kFlatZ0) < 1e-9);
  CHECK(std::fabs(c.case1 - kFlatZ0) < 1e-9);
}

// #125 partition completeness: cellsX*cellsY cells are ALWAYS returned (empty cells included), and
// every in-hull truth node is assigned to exactly one cell (sum of n == 25, the full grid, since
// the whole 20..180 truth extent sits inside the 0..200 flat hull).
LL_TEST(point_probe_worst_cell_partition_completeness)
{
  const FlatFixture fx = makeFlatFixture(/*withPeak=*/true);
  const ProbeEnv env{fx.mesh, fx.wf, fx.ll, fx.truth};

  const std::vector<CellWorst> cells = worstVsNaivePerCell(env, 3, 3);
  REQUIRE(cells.size() == 9);
  int totalN = 0;
  for (const CellWorst &c : cells)
  {
    totalN += c.n;
  }
  CHECK(totalN == 25);
}

// #125 determinism: same scene, same (cellsX,cellsY) -> byte-identical result twice (no wall
// clock, no hash-order iteration).
LL_TEST(point_probe_worst_cell_deterministic)
{
  const FlatFixture fx = makeFlatFixture(/*withPeak=*/true);
  const ProbeEnv env{fx.mesh, fx.wf, fx.ll, fx.truth};

  const std::vector<CellWorst> a = worstVsNaivePerCell(env, 3, 3);
  const std::vector<CellWorst> b = worstVsNaivePerCell(env, 3, 3);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].col == b[i].col);
    CHECK(a[i].row == b[i].row);
    CHECK(a[i].n == b[i].n);
    CHECK(a[i].x == b[i].x);
    CHECK(a[i].y == b[i].y);
    CHECK(a[i].truth == b[i].truth);
    CHECK(a[i].naive == b[i].naive);
    CHECK(a[i].absNaiveErr == b[i].absNaiveErr);
    CHECK(a[i].geo == b[i].geo);
    CHECK(a[i].hss == b[i].hss);
    CHECK(a[i].case1 == b[i].case1);
  }
}

// #125 flat cell: no poked node -> naive is exact everywhere (flat mesh, flat truth), so the
// single cell's max error is exactly 0 — the finder must not manufacture error where none exists.
LL_TEST(point_probe_worst_cell_flat_is_zero)
{
  const FlatFixture fx = makeFlatFixture(/*withPeak=*/false);
  const ProbeEnv env{fx.mesh, fx.wf, fx.ll, fx.truth};

  const std::vector<CellWorst> cells = worstVsNaivePerCell(env, 1, 1);
  REQUIRE(cells.size() == 1);
  CHECK(cells.front().n == 25);
  CHECK(cells.front().absNaiveErr == 0.0);
}
