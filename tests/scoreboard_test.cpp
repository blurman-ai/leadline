#include <array>
#include <cmath>

#include "contour_tin.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/refine.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "seabed_verif.h"
#include "stage4_sampler.h"
#include "test_harness.h"
#include "tin_field.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"
#include "validate/scoreboard.h"

using namespace leadline;

namespace
{
double v1Axis(const SeabedParams &p, double y) { return p.channelX0 + p.channelAmp * std::sin(p.channelWave * y); }

std::array<bool, kEstColCount> allEst()
{
  std::array<bool, kEstColCount> m;
  m.fill(true);
  return m;
}

std::size_t est(EstCol e) { return static_cast<std::size_t>(e); }

// First strictly-inside face and its centroid (mirrors point_probe_test.cpp's explicitPick).
bool firstInsideFace(const Stage4Mesh &mesh, int &face, Point &q)
{
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    const Point c = faceCentroid(mesh.tin, f);
    if (strictlyInsideFace(mesh.tin, f, c))
    {
      face = f;
      q = c;
      return true;
    }
  }
  return false;
}
} // namespace

// #131 test 1: the analytic categorizer places the known feature centres and offsets correctly. Pure
// function, no mesh — this is what makes the scoreboard's per-category strata trustworthy.
LL_TEST(scoreboard_v2_category_spot_checks)
{
  const VerifSeabedParams p;
  const double axis300 = verifChannelAxisX(p, 300.0);
  CHECK(categorizeV2Node(p, p.bankX, p.bankY) == GeoCat::Bank);
  CHECK(categorizeV2Node(p, p.pitX, p.pitY) == GeoCat::Pit);
  CHECK(categorizeV2Node(p, axis300, 300.0) == GeoCat::ThalwegAxis);
  CHECK(categorizeV2Node(p, axis300 + 30.0, 300.0) == GeoCat::Flat);
  CHECK(categorizeV2Node(p, axis300 + 50.0, 300.0) == GeoCat::Channel);
  CHECK(categorizeV2Node(p, verifChannelAxisX(p, 40.0), 40.0) == GeoCat::Land); // on the axis but shoreward
  CHECK(categorizeV2Node(p, 100.0, 150.0) == GeoCat::Nearshore);
  CHECK(categorizeV2Node(p, 100.0, 500.0) == GeoCat::Slope);
  CHECK(categorizeV2Node(p, 100.0, 900.0) == GeoCat::Escarpment);
}

// #131 test 3: the v1 categorizer places wall apron / thalweg axis / channel flank / bank / slope.
LL_TEST(scoreboard_v1_category_spot_checks)
{
  const SeabedParams p;
  CHECK(categorizeV1Node(p, p.wallX, 0.5 * (p.wallY0 + p.wallY1)) == GeoCat::Wall);
  CHECK(categorizeV1Node(p, v1Axis(p, 300.0), 300.0) == GeoCat::ThalwegAxis);
  CHECK(categorizeV1Node(p, v1Axis(p, 300.0) + 50.0, 300.0) == GeoCat::Channel);
  CHECK(categorizeV1Node(p, p.bankX, p.bankY) == GeoCat::Bank);
  CHECK(categorizeV1Node(p, 100.0, 100.0) == GeoCat::Slope);
}

// #131 test 5a: estimatorValue dispatches each column to the right estimator — Naive is baryDepth,
// and the Mls column is exactly the production-default geomorph read (geomorphDepthAt @ MlsC0).
LL_TEST(scoreboard_estimator_dispatch)
{
  LabScene sc = buildLabScene("v1");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  int face = -1;
  Point q;
  REQUIRE(firstInsideFace(sc.mesh, face, q));
  CHECK(std::fabs(estimatorValue(ctx, EstCol::Naive, face, q) - baryDepth(sc.mesh.tin, face, q)) < 1e-12);
  sc.mesh.af.params.method = SurfaceMethod::MlsC0;
  CHECK(std::fabs(estimatorValue(ctx, EstCol::Mls, face, q) - geomorphDepthAt(sc.mesh, wf, face, q)) < 1e-12);
}

// #131 test 2: every in-hull truth node lands in exactly one category — Σ of per-category n (any one
// enabled column) equals the independent walk count, and only the lambda's two targets are populated.
LL_TEST(scoreboard_partition_counts_sum)
{
  LabScene sc = buildLabScene("v1");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  ScoreboardSpec spec;
  spec.stride = 4;
  spec.methods = allEst();
  spec.categorize = [](double wx, double) { return wx < 500.0 ? GeoCat::Channel : GeoCat::Slope; };
  const ScoreboardGrid grid = scoreboardAudit(ctx, spec);

  int walked = 0;
  forEachInHullTruthNode(sc.mesh, sc.truth, 4, [&](int, Point, int, int) { ++walked; });
  int sumN = 0;
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    sumN += grid[static_cast<std::size_t>(c)][est(EstCol::Naive)].n;
    if (c != static_cast<int>(GeoCat::Channel) && c != static_cast<int>(GeoCat::Slope))
    {
      CHECK(grid[static_cast<std::size_t>(c)][est(EstCol::Naive)].n == 0);
    }
  }
  CHECK(sumN == walked);
}

// #131 test 3: same scene + spec → byte-identical grid twice (deterministic, exact FP compare).
LL_TEST(scoreboard_deterministic)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const VerifSeabedParams p;
  ScoreboardSpec spec;
  spec.stride = 6;
  spec.methods = allEst();
  spec.categorize = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };
  const ScoreboardGrid a = scoreboardAudit(ctx, spec);
  const ScoreboardGrid b = scoreboardAudit(ctx, spec);
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    for (int e = 0; e < kEstColCount; ++e)
    {
      const CatEstStat &x = a[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      const CatEstStat &y = b[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      CHECK(x.n == y.n && x.sumAbs == y.sumAbs && x.worstAbs == y.worstAbs && x.bracketViol == y.bracketViol);
    }
  }
}

// #131 test 4: the naive column never violates the chart bracket (baryDepth ∈ face span ⊆ bracket —
// the BRIEF §7 bracket invariant for the baseline).
LL_TEST(scoreboard_naive_bracket_zero)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const VerifSeabedParams p;
  ScoreboardSpec spec;
  spec.stride = 4;
  spec.methods = allEst();
  spec.categorize = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };
  const ScoreboardGrid grid = scoreboardAudit(ctx, spec);
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    CHECK(grid[static_cast<std::size_t>(c)][est(EstCol::Naive)].bracketViol == 0);
  }
}

// #131 test 5: P1 (naive) is exact on a plane, so on v2's near-linear backshore (Land = yw·landSlope)
// the naive column is the smallest of any category — a genuinely-planar, node-supported region
// (unlike a "slope" that carries Gaussian feature tails, or the flat bed that bridge-triangles span).
// Measured 2026-07-17: v2 Land naive mean|err| = 0.155 m (n=1340); pinned generously at < 0.3 m.
LL_TEST(scoreboard_v2_plane_sanity)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const VerifSeabedParams p;
  ScoreboardSpec spec;
  spec.stride = 3;
  spec.methods = allEst();
  spec.categorize = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };
  const ScoreboardGrid grid = scoreboardAudit(ctx, spec);
  const CatEstStat &land = grid[static_cast<std::size_t>(GeoCat::Land)][est(EstCol::Naive)];
  REQUIRE(land.n > 0);
  CHECK(land.sumAbs / land.n < 0.3);
}

// #131 test 7: a constant-category categorizer passes every segment, so isoStatsInCategory reduces to
// plain isoStats (the category filter is a pure subset selection, nothing else).
LL_TEST(scoreboard_iso_identity_filter)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const TinField naive = familySurface(ctx, FamilySpec{SurfFamily::Naive, 4});
  const std::vector<Segment> segs = toSegments(contourLevel(naive, 10.0));
  REQUIRE(!segs.empty());
  const IsoStats all = isoStats(segs, sc.mesh.chart.scaleX);
  const IsoStats filt =
      isoStatsInCategory(segs, sc.mesh.chart.scaleX, GeoCat::Slope, [](double, double) { return GeoCat::Slope; });
  CHECK(filt.components == all.components);
  CHECK(filt.tiny == all.tiny);
  CHECK(std::fabs(filt.lengthM - all.lengthM) < 1e-9);
  CHECK(std::fabs(filt.meanTurnDeg - all.meanTurnDeg) < 1e-9);
}

// #131 test 8: categoryDihedral is deterministic; an EMPTY category (Wall has no v2 faces) yields
// all-zero with edges==0; and on a POPULATED category the naive P1 surface is C0-faceted so its
// dihedral is > 0 (the measurement is live, mirroring surface_diag_test's own baseline assertion).
LL_TEST(scoreboard_category_dihedral)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const VerifSeabedParams p;
  const std::vector<GeoCat> faceCat =
      faceCategories(sc.mesh, [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); });

  const CatDihedral a = categoryDihedral(ctx, faceCat, GeoCat::Slope);
  const CatDihedral b = categoryDihedral(ctx, faceCat, GeoCat::Slope);
  CHECK(a.edges == b.edges && a.geoMeanDeg == b.geoMeanDeg && a.naiveMeanDeg == b.naiveMeanDeg);

  const CatDihedral wall = categoryDihedral(ctx, faceCat, GeoCat::Wall); // no wall faces on v2
  CHECK(wall.edges == 0 && wall.geoMeanDeg == 0.0 && wall.naiveMeanDeg == 0.0);

  REQUIRE(a.edges > 0);
  CHECK(a.naiveMeanDeg > 0.0); // P1 is faceted (C0, not C1) — a real crease baseline
}

// #132 test 1: sweeping a knob over the SINGLE value equal to its own entry default reproduces the
// baseline exactly, so every delta is 0.0 — the delta math itself (sMean-bMean etc.) is sound.
LL_TEST(sweep_identity_at_default)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const VerifSeabedParams p;
  SweepSpec spec;
  spec.knob = SweepKnob::HScale;
  spec.values = {sc.mesh.af.params.hScale}; // == entry default, by construction
  spec.board.stride = 6;
  spec.board.methods = allEst();
  spec.board.categorize = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };
  const SweepResult r = runSweep(ctx, spec);
  REQUIRE(r.perValue.size() == 1);
  const DeltaGrid d = sweepDelta(r.baseline, r.perValue[0]);
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    for (int e = 0; e < kEstColCount; ++e)
    {
      const CatEstDelta &x = d[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      CHECK(x.dMean == 0.0 && x.dWorst == 0.0 && !x.worstMoved && x.dBracketViol == 0);
    }
  }
}

// #132 test 2: the Naive column reads only baryDepth(tin,...) — never AnisoParams — so across EVERY
// swept value of EVERY knob its delta is exactly 0.0 in every category: the control column proving
// the sweep only reaches the estimators that actually consult af.params.
LL_TEST(sweep_naive_column_invariant)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const VerifSeabedParams p;
  const SweepKnob knobs[5] = {SweepKnob::AMax, SweepKnob::KRing, SweepKnob::HScale, SweepKnob::Decluster,
                              SweepKnob::Tension};
  for (const SweepKnob knob : knobs)
  {
    SweepSpec spec;
    spec.knob = knob;
    spec.values = {0.0, 1.0, 3.0}; // spans both branches of the bool knobs too
    spec.board.stride = 8;
    spec.board.methods = allEst();
    spec.board.categorize = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };
    const SweepResult r = runSweep(ctx, spec);
    for (const ScoreboardGrid &g : r.perValue)
    {
      const DeltaGrid d = sweepDelta(r.baseline, g);
      for (int c = 0; c < kGeoCatCount; ++c)
      {
        const CatEstDelta &naive = d[static_cast<std::size_t>(c)][est(EstCol::Naive)];
        CHECK(naive.dMean == 0.0 && naive.dWorst == 0.0 && !naive.worstMoved && naive.dBracketViol == 0);
      }
    }
  }
}

// #132 test 3: same ctx + spec → byte-identical baseline and per-value grids twice.
LL_TEST(sweep_deterministic)
{
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const VerifSeabedParams p;
  SweepSpec spec;
  spec.knob = SweepKnob::KRing;
  spec.values = {1.0, 2.0, 3.0, 4.0};
  spec.board.stride = 8;
  spec.board.methods = allEst();
  spec.board.categorize = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };
  const SweepResult a = runSweep(ctx, spec);
  const SweepResult b = runSweep(ctx, spec);
  REQUIRE(a.perValue.size() == b.perValue.size());
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    for (int e = 0; e < kEstColCount; ++e)
    {
      const CatEstStat &xa = a.baseline[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      const CatEstStat &xb = b.baseline[static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
      CHECK(xa.n == xb.n && xa.sumAbs == xb.sumAbs && xa.worstAbs == xb.worstAbs);
    }
  }
  for (std::size_t i = 0; i < a.perValue.size(); ++i)
  {
    for (int c = 0; c < kGeoCatCount; ++c)
    {
      for (int e = 0; e < kEstColCount; ++e)
      {
        const CatEstStat &xa = a.perValue[i][static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
        const CatEstStat &xb = b.perValue[i][static_cast<std::size_t>(c)][static_cast<std::size_t>(e)];
        CHECK(xa.n == xb.n && xa.sumAbs == xb.sumAbs && xa.worstAbs == xb.worstAbs && xa.bracketViol == xb.bracketViol);
      }
    }
  }
}

// #132 test 4: after runSweep touches af.params for every swept value (aMax AND method), the field
// is restored to its EXACT entry snapshot — no knob leaks into whatever the caller runs next.
LL_TEST(sweep_restores_params)
{
  LabScene sc = buildLabScene("v1");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  sc.mesh.af.params.aMax = 5.5; // a deliberately non-default entry state
  sc.mesh.af.params.method = SurfaceMethod::CloughTocher;
  const AnisoParams entry = sc.mesh.af.params;
  SweepSpec spec;
  spec.knob = SweepKnob::AMax;
  spec.values = {1.0, 2.0, 8.0};
  spec.board.stride = 8;
  spec.board.methods = allEst();
  spec.board.categorize = [](double wx, double) { return wx < 500.0 ? GeoCat::Channel : GeoCat::Slope; };
  const SweepResult discarded = runSweep(ctx, spec);
  (void)discarded;
  CHECK(sc.mesh.af.params.aMax == entry.aMax);
  CHECK(sc.mesh.af.params.kRing == entry.kRing);
  CHECK(sc.mesh.af.params.hScale == entry.hScale);
  CHECK(sc.mesh.af.params.declusterStencil == entry.declusterStencil);
  CHECK(sc.mesh.af.params.method == entry.method);
  CHECK(sc.mesh.af.params.tension == entry.tension);
}

// #131 test 6: the v2 scene's held-out truth IS sampleVerifSeabed(default params) — guard against a
// silent desync between the mesh's truth and the analytic categorizer that reads the same params.
LL_TEST(scoreboard_v2_params_in_sync)
{
  const LabScene sc = buildLabScene("v2");
  const VerifSeabedParams p;
  const int nodes[3][2] = {{100, 100}, {200, 250}, {300, 180}};
  for (const auto &n : nodes)
  {
    const double wx = sc.truth.worldX(n[0]);
    const double wy = sc.truth.worldY(n[1]);
    CHECK(std::fabs(sc.truth.at(n[0], n[1]) - verifSeabedDepth(p, wx, wy)) < 1e-9);
  }
}
