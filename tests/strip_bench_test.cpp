#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "quantizer.h"
#include "test_harness.h"
#include "validate/strip_bench.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using namespace leadline;

namespace
{

bool sameStats(const StripDevStats &a, const StripDevStats &b)
{
  return a.n == b.n && a.mean == b.mean && a.p95 == b.p95 && a.max == b.max && a.worstX == b.worstX &&
         a.worstY == b.worstY;
}

std::size_t countLevel(const SparseChart &chart, double level)
{
  std::size_t n = 0;
  for (const Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= 1e-9)
    {
      n += c.segments.size();
    }
  }
  return n;
}

std::map<std::pair<std::int64_t, std::int64_t>, double> meshDepthByPosition(const StripBenchResult &r)
{
  std::map<std::pair<std::int64_t, std::int64_t>, double> out;
  const std::vector<Point> &vertices = r.mesh->tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < vertices.size(); ++i)
  {
    out[{vertices[i].x, vertices[i].y}] = r.mesh->tin.depth[i];
  }
  return out;
}

} // namespace

// #145 metric primitive: a line against itself is zero deviation; a parallel line 3 m away is
// exactly 3 m everywhere; stepping every 2 m gives 6 samples on a 10 m segment (both ends included).
LL_TEST(strip_bench_deviation_stats_known_geometry)
{
  const Quantizer q(1.0, 0.0, 0.0);
  const std::vector<Segment> line = {{Point{0, 0}, Point{10, 0}}};
  const std::vector<Segment> offset = {{Point{0, 3}, Point{10, 3}}};

  const StripDevStats self = deviationStats(line, line, q, 2.0);
  CHECK(self.n == 6);
  CHECK(self.mean == 0.0);
  CHECK(self.p95 == 0.0);
  CHECK(self.max == 0.0);

  const StripDevStats away = deviationStats(line, offset, q, 2.0);
  CHECK(away.n == 6);
  CHECK(std::abs(away.mean - 3.0) < 1e-12);
  CHECK(std::abs(away.p95 - 3.0) < 1e-12);
  CHECK(std::abs(away.max - 3.0) < 1e-12);
  CHECK(std::abs(away.worstX - 0.0) < 1e-12); // equal distances keep the first sample in walk order

  CHECK(deviationStats(line, {}, q, 2.0).n == 0);
}

// Per-axis Quantizer (#133/#135): grid steps are not metres. A 12-grid-unit vertical offset at
// scaleY = 4 is 3 m, not 12 m; sampling follows the 10 m world length, not the 20 grid length.
LL_TEST(strip_bench_deviation_stats_per_axis_quantizer)
{
  const Quantizer q(2.0, 4.0, 100.0, 50.0);
  const std::vector<Segment> line = {{Point{0, 0}, Point{20, 0}}};
  const std::vector<Segment> offset = {{Point{0, 12}, Point{20, 12}}};

  const StripDevStats away = deviationStats(line, offset, q, 5.0);
  CHECK(away.n == 3);
  CHECK(std::abs(away.mean - 3.0) < 1e-12);
  CHECK(std::abs(away.p95 - 3.0) < 1e-12);
  CHECK(std::abs(away.max - 3.0) < 1e-12);
}

// Holdout is a pure chart edit: only the held-out rung's Contours leave; soundings, other rungs and
// DEPARE stay; the hidden rung survives as stitched referenceLines + raw referenceSegments.
LL_TEST(strip_bench_holdout_removes_only_the_hidden_rung)
{
  const CurvyScene scene = buildCurvyScene();
  REQUIRE(scene.truth.nx() == 401);
  CHECK(autoHoldoutLevel(scene.chart) == 10.0);
  CHECK(countLevel(scene.chart, 10.0) > 0);

  const HoldoutChart held = holdOutLevel(scene.chart, 10.0);
  CHECK(held.level == 10.0);
  CHECK(countLevel(held.chart, 10.0) == 0);
  CHECK(countLevel(scene.chart, 5.0) == countLevel(held.chart, 5.0));
  CHECK(countLevel(scene.chart, 15.0) == countLevel(held.chart, 15.0));
  CHECK(held.chart.soundings.size() == scene.chart.soundings.size());
  CHECK(held.chart.depare.size() == scene.chart.depare.size());
  CHECK(held.chart.walls.size() == scene.chart.walls.size());
  CHECK(held.chart.land.size() == scene.chart.land.size());
  if (!scene.chart.depare.empty())
  {
    CHECK(held.chart.depare.front().boundary.size() == scene.chart.depare.front().boundary.size());
  }
  CHECK(!held.referenceLines.empty());
  CHECK(!held.referenceSegments.empty());
}

// #155 oracle sampler: the budget is global arc length over the stitched rung. On a closed 40 m square
// four samples land at arc positions 5/15/25/35 m, including the closing segment, in vertex order.
LL_TEST(strip_bench_oracle_sampling_is_even_and_deterministic)
{
  const Quantizer q(1.0, 0.0, 0.0);
  const ContourLine line{10.0, {Point{0, 0}, Point{10, 0}, Point{10, 10}, Point{0, 10}}, true};
  const OracleSample a = sampleOraclePoints({line}, q, 4);
  REQUIRE(a.points.size() == 4);
  CHECK(a.lengthM == 40.0);
  CHECK(a.spacingM == 10.0);
  const std::vector<Point> expected{Point{5, 0}, Point{10, 5}, Point{5, 10}, Point{0, 5}};
  for (std::size_t i = 0; i < expected.size(); ++i)
  {
    CHECK(a.points[i] == expected[i]);
  }

  const OracleSample b = sampleOraclePoints({line}, q, 4);
  CHECK(b.points == a.points);
  CHECK(b.lengthM == a.lengthM);
  CHECK(b.spacingM == a.spacingM);
}

// #155 instrument soundness: perfect positional+depth information must collapse the measured hidden-rung
// deviation on the curvy scene. The oracle soundings are real pinned TIN nodes at exactly the holdout depth.
LL_TEST(strip_bench_oracle_pins_depth_and_collapses_curvy_deviation)
{
  StripBenchOptions oracleOpts;
  oracleOpts.sampleStepM = 20.0;
  oracleOpts.oracleBudget = 256;
  const StripBenchResult oracle = runCurvyBenchmark(oracleOpts);
  StripBenchOptions naiveOpts;
  naiveOpts.sampleStepM = 20.0;
  const StripBenchResult naive = runCurvyBenchmark(naiveOpts);
  REQUIRE(oracle.mesh.has_value());
  REQUIRE(naive.mesh.has_value());
  CHECK(oracle.oracleRequested == 256);
  CHECK(oracle.oracleCount == 256);
  CHECK(oracle.oracleSkipped == 0);
  CHECK(oracle.oracleSpacingM > 0.0);
  CHECK(oracle.oracleDepth == oracle.holdoutLevel + 0.0001 * (oracle.l2 - oracle.l1));

  const std::map<std::pair<std::int64_t, std::int64_t>, double> depthAt = meshDepthByPosition(oracle);
  for (const Sounding &s : oracle.oracleSoundings)
  {
    const auto it = depthAt.find({s.pos.x, s.pos.y});
    REQUIRE(it != depthAt.end());
    CHECK(it->second == oracle.oracleDepth);
  }
  CHECK(naive.reconBracketed.mean > 0.0);
  CHECK(oracle.reconBracketed.mean < 0.30 * naive.reconBracketed.mean);
}

// The full synthetic bench: middle rung hidden, two neighbours bracket it, reconstruction exists and
// the bracketed strip is populated. The hidden rung lives between its neighbours by construction, so
// the unbounded remainder is legitimately empty on this closed ladder (the real-chart test below
// covers the unbracketed population). Repeating the run is byte-identical (determinism is part of
// the bench contract, not an accident).
LL_TEST(strip_bench_curvy_reconstructs_and_is_deterministic)
{
  StripBenchOptions opts;
  opts.sampleStepM = 20.0;
  const StripBenchResult a = runCurvyBenchmark(opts);
  REQUIRE(a.mesh.has_value());
  CHECK(a.holdoutLevel == 10.0);
  CHECK(a.l1 == 5.0);
  CHECK(a.l2 == 15.0);
  CHECK(a.haveStrip);
  CHECK(a.bracketReachM > 0.0);
  CHECK(!a.reconstruction.empty());
  CHECK(a.reconBracketed.n > 0);
  CHECK(a.refBracketed.n > 0);
  CHECK(a.reconUnbounded.n == 0); // every sample of the hidden rung is inside the charted ladder
  CHECK(a.refUnbounded.n == 0);
  CHECK(a.reconBracketed.mean >= 0.0);
  CHECK(a.reconBracketed.max >= a.reconBracketed.p95);
  CHECK(std::isfinite(a.reconUnbounded.max));
  CHECK(a.worstAt[0] >= 0.0 && a.worstAt[0] <= 1000.0);
  CHECK(a.worstAt[1] >= 0.0 && a.worstAt[1] <= 1000.0);

  const StripBenchResult b = runCurvyBenchmark(opts);
  REQUIRE(b.mesh.has_value());
  CHECK(b.holdoutLevel == a.holdoutLevel);
  CHECK(b.bracketReachM == a.bracketReachM);
  CHECK(sameStats(a.reconBracketed, b.reconBracketed));
  CHECK(sameStats(a.reconUnbounded, b.reconUnbounded));
  CHECK(sameStats(a.refBracketed, b.refBracketed));
  CHECK(sameStats(a.refUnbounded, b.refUnbounded));
  CHECK(a.reconstruction.size() == b.reconstruction.size());
}

// Real chart baseline: two rungs mean the middle one is the deeper rung, so there is no lower
// neighbour and the unbounded population is the honest one. The bench still builds the thinned mesh
// and reports finite numbers instead of inventing a strip.
LL_TEST(strip_bench_real_chart_runs_unbracketed)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const StripBenchResult r = runStripBenchmark(chart);
  REQUIRE(r.mesh.has_value());
  CHECK(r.holdoutLevel == 18.2);
  CHECK(!r.haveStrip);
  CHECK(r.l1 == 0.0);
  CHECK(r.l2 == 0.0);
  CHECK(r.reconBracketed.n == 0);
  CHECK(r.refBracketed.n == 0);
  CHECK(std::isfinite(r.reconUnbounded.mean));
  CHECK(std::isfinite(r.reconUnbounded.p95));
  CHECK(std::isfinite(r.reconUnbounded.max));
}

// #156 phase-2 harness primitive: arbitrary constructed lines use the same bracketed population as
// the surface bench, and reverse coverage is explicit at the reporting radii. On parallel rungs the
// answer is exact: the width cap is twice the local strip width and a 13 m offset is 13 m everywhere.
LL_TEST(strip_bench_bracketed_line_eval_known_geometry)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour shallow;
  shallow.level = 50.0;
  shallow.segments.push_back(Segment{Point{0, 0}, Point{100, 0}});
  Contour deep;
  deep.level = 200.0;
  deep.segments.push_back(Segment{Point{0, 500}, Point{100, 500}});
  chart.contours = {shallow, deep};
  const Quantizer q(1.0, 0.0, 0.0);
  const std::vector<Segment> reference{{Point{0, 167}, Point{100, 167}}};
  const std::vector<Segment> line{{Point{0, 180}, Point{100, 180}}};

  const BracketedLineQuery query{chart, line, reference, q, 50.0, 200.0, 10.0, 0.0};
  const BracketedLineEval eval = bracketedLineDeviation(query);
  CHECK(eval.bracketReachM == 1000.0);
  CHECK(eval.lineBracketed.n == 11);
  CHECK(eval.refBracketed.n == 11);
  CHECK(std::abs(eval.lineBracketed.mean - 13.0) < 1e-12);
  CHECK(std::abs(eval.refBracketed.mean - 13.0) < 1e-12);
  CHECK(eval.refCover100 == 1.0);
  CHECK(eval.refCover250 == 1.0);
  CHECK(eval.refCover500 == 1.0);
  CHECK(eval.lineUnbounded.n == 0);
  CHECK(eval.refUnbounded.n == 0);
}

// The public line evaluator is not a parallel metric: with the bench reach fixed, it reproduces the
// bench's own reconstruction statistics exactly on the same input segments.
LL_TEST(strip_bench_bracketed_line_eval_reproduces_bench_filter)
{
  StripBenchOptions opts;
  opts.sampleStepM = 20.0;
  const StripBenchResult bench = runCurvyBenchmark(opts);
  REQUIRE(bench.mesh.has_value());
  const CurvyScene scene = buildCurvyScene();
  const BracketedLineQuery query{
      scene.chart, bench.reconstruction, bench.referenceSegments, bench.mesh->quant, bench.l1,
      bench.l2,    opts.sampleStepM,     bench.bracketReachM};
  const BracketedLineEval eval = bracketedLineDeviation(query);
  CHECK(sameStats(eval.lineBracketed, bench.reconBracketed));
  CHECK(sameStats(eval.lineUnbounded, bench.reconUnbounded));
  CHECK(sameStats(eval.refBracketed, bench.refBracketed));
  CHECK(sameStats(eval.refUnbounded, bench.refUnbounded));
  CHECK(eval.bracketReachM == bench.bracketReachM);
}

// #154 shape axis: the hold-out bench must measure the surface a variant actually builds. The
// scheduler mode runs the canonical scheduler on the THINNED chart, reconstructs the hidden rung
// through the scheduler's own TIN, and reports the appended tail as provenance. Deterministic.
LL_TEST(strip_bench_scheduler_holdout_measures_the_canonical_surface)
{
  StripBenchOptions opts;
  opts.sampleStepM = 20.0;
  opts.densify = StripDensify::Scheduler;
  opts.schedulerParams.budget = 64;
  const StripBenchResult a = runCurvyBenchmark(opts);
  REQUIRE(a.mesh.has_value());
  REQUIRE(a.schedulerStats.has_value());
  CHECK(a.schedulerStats->inserted > 0);
  CHECK(a.steinerNodes.size() == static_cast<std::size_t>(a.schedulerStats->inserted));
  CHECK(a.steinerDepth.size() == a.steinerNodes.size());
  CHECK(!a.reconstruction.empty());
  CHECK(a.reconBracketed.n > 0);

  const StripBenchResult b = runCurvyBenchmark(opts);
  REQUIRE(b.mesh.has_value());
  CHECK(b.steinerNodes.size() == a.steinerNodes.size());
  CHECK(sameStats(a.reconBracketed, b.reconBracketed));
  CHECK(a.reconstruction.size() == b.reconstruction.size());
}

// #154: the hold-out rung is chosen where the chart actually draws an isobath. On a deep fjord ladder
// the middle rung can be a 550 m line drawn once; reconstructing it measures spurious deep loops, not
// shape. The widest interior rung is the informative one; the ladder ends are never eligible.
LL_TEST(strip_bench_widest_holdout_level_picks_the_drawn_rung)
{
  const Quantizer q(1.0, 0.0, 0.0);
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.originX = 0.0;
  chart.originY = 0.0;
  // rungs 1, 5, 50, 100: 5 is the middle-by-index nowhere, 50 is drawn longest (30 m), 1 and 100 are
  // the ladder ends and must never be picked even if they were longer.
  const std::vector<std::pair<double, std::int64_t>> ladder = {{1.0, 40}, {5.0, 10}, {50.0, 30}, {100.0, 90}};
  for (const auto &rung : ladder)
  {
    Contour c;
    c.level = rung.first;
    c.segments.push_back(Segment{Point{0, 0}, Point{rung.second, 0}});
    chart.contours.push_back(c);
  }
  CHECK(widestHoldoutLevel(chart) == 50.0);
  CHECK(autoHoldoutLevel(chart) == 50.0); // 4 rungs: middle-by-index lands on the same rung here
  SparseChart two = chart;
  two.contours.pop_back();
  two.contours.pop_back(); // rungs 1 and 5 only: no interior rung
  CHECK(widestHoldoutLevel(two) == 0.0);

  const CurvyScene scene = buildCurvyScene();
  CHECK(widestHoldoutLevel(scene.chart) == 10.0);
}
