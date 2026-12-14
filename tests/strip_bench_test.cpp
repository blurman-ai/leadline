#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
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

// Arbitrary constructed lines use the same #145 bracket split as a surface reconstruction. On parallel
// rungs a line 50 m from the reference inside the strip is bracketed; past the deep rung it is unbounded.
LL_TEST(strip_bench_arbitrary_line_bracket_population)
{
  const Quantizer q(1.0, 0.0, 0.0);
  const std::vector<Segment> shallow = {{Point{0, 0}, Point{10, 0}}};
  const std::vector<Segment> deep = {{Point{0, 500}, Point{10, 500}}};
  const std::vector<Segment> reference = {{Point{0, 250}, Point{10, 250}}};
  const std::vector<Segment> insideLine = {{Point{0, 200}, Point{10, 200}}};
  const std::vector<Segment> outsideLine = {{Point{0, 600}, Point{10, 600}}};

  BracketDeviationInput in{&insideLine, &reference, &shallow, &deep, &q, 2.0, -1.0};
  const BracketDeviation inside = directionalBracketedDeviation(in);
  CHECK(inside.bracketed.n == 6);
  CHECK(std::abs(inside.bracketed.mean - 50.0) < 1e-12);
  CHECK(inside.unbounded.n == 0);

  in.from = &outsideLine;
  const BracketDeviation outside = directionalBracketedDeviation(in);
  CHECK(outside.bracketed.n == 0);
  CHECK(outside.unbounded.n == 6);
  CHECK(std::abs(outside.unbounded.mean - 350.0) < 1e-12);
}

// Coverage is arc length, not component count: a 100 m reference half-covered at 1 m resolution reports
// 50 covered metres and fraction 1/2 on its own stitched component row.
LL_TEST(strip_bench_component_coverage_arc_fraction)
{
  const Quantizer q(1.0, 0.0, 0.0);
  const ContourLine line{100.0, {Point{0, 0}, Point{100, 0}}, false};
  const std::vector<ContourLine> refs{line};
  const std::vector<Segment> constructed = {{Point{0, 0}, Point{50, 0}}};
  const CoverageMeasureInput in{&refs, &constructed, &q, 10.0, 1.0};
  const std::vector<ComponentCoverage> rows = coverageByReferenceComponent(in);
  REQUIRE(rows.size() == 1);
  CHECK(rows[0].component == 0);
  CHECK(std::abs(rows[0].lengthM - 100.0) < 1e-12);
  CHECK(std::abs(rows[0].coveredM - 50.0) < 1e-12);
  CHECK(std::abs(rows[0].fraction - 0.5) < 1e-12);
  CHECK(coverageByReferenceComponent(CoverageMeasureInput{&refs, nullptr, &q, 10.0, 1.0}).empty());
}

// #157 probe contract: exploding the bench into rows must not become a second measurement. The
// bracketed rows in each direction reproduce the bench's own populations and means exactly (up to
// floating-point summation order), and their situational features stay physically meaningful.
LL_TEST(strip_bench_probe_rows_reproduce_summary_and_features)
{
  StripBenchOptions opts;
  opts.sampleStepM = 20.0;
  const StripBenchResult bench = runCurvyBenchmark(opts);
  REQUIRE(bench.mesh.has_value());
  REQUIRE(bench.haveStrip);

  const std::vector<StripProbeSample> rows = probeStripSamples(bench, opts.sampleStepM);
  REQUIRE(!rows.empty());
  int n0 = 0, n1 = 0;
  double sum0 = 0.0, sum1 = 0.0;
  bool sawDirection0 = false, sawDirection1 = false;
  for (const StripProbeSample &row : rows)
  {
    CHECK(row.devM >= 0.0);
    CHECK(row.widthM >= 0.0);
    CHECK(row.sndDistM >= 0.0);
    CHECK(row.u >= -1e-12 && row.u <= 1.0 + 1e-12);
    if (row.direction == 0)
    {
      sawDirection0 = true;
      CHECK(row.refComp >= 0);
      if (row.bracketed)
      {
        ++n0;
        sum0 += row.devM;
        CHECK(row.branchShallow >= 1);
        CHECK(row.branchDeep >= 1);
      }
    }
    else
    {
      sawDirection1 = true;
      CHECK(row.direction == 1);
      CHECK(row.refComp >= 0);
      if (row.bracketed)
      {
        ++n1;
        sum1 += row.devM;
      }
    }
  }
  CHECK(sawDirection0);
  CHECK(sawDirection1);
  CHECK(n0 == bench.reconBracketed.n);
  CHECK(n1 == bench.refBracketed.n);
  REQUIRE(n0 > 0);
  REQUIRE(n1 > 0);
  CHECK(std::abs(sum0 / n0 - bench.reconBracketed.mean) < 1e-9);
  CHECK(std::abs(sum1 / n1 - bench.refBracketed.mean) < 1e-9);

  const SparseChart real = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const StripBenchResult unbracketed = runStripBenchmark(real);
  REQUIRE(unbracketed.mesh.has_value());
  CHECK(!unbracketed.haveStrip);
  CHECK(probeStripSamples(unbracketed, 20.0).empty());
}

// The bench measures whichever densification product it is asked to measure. StripRefine and
// StripRelax expose their own stats and appended-node provenance; both still reconstruct the hidden
// rung through the product TIN rather than through a side-channel oracle.
LL_TEST(strip_bench_strip_modes_report_provenance_and_reconstruct)
{
  for (const StripDensify mode : {StripDensify::StripRefine, StripDensify::StripRelax})
  {
    StripBenchOptions opts;
    opts.sampleStepM = 20.0;
    opts.densify = mode;
    const StripBenchResult r = runCurvyBenchmark(opts);
    REQUIRE(r.mesh.has_value());
    REQUIRE(r.stripStats.has_value());
    CHECK(r.steinerNodes.size() == r.steinerDepth.size());
    CHECK(!r.reconstruction.empty());
    CHECK(r.reconBracketed.n > 0);
    if (mode == StripDensify::StripRelax)
    {
      REQUIRE(r.relaxStats.has_value());
      CHECK(r.relaxStats->bracketViolations == 0);
    }
    else
    {
      CHECK(!r.relaxStats.has_value());
    }
  }
}

// Tension mode is a distinct product surface: free vertices are appended after the chart-pure
// originals, originals stay pinned, and the hidden-rung reconstruction still comes from that mesh.
LL_TEST(strip_bench_tension_mode_builds_product_surface)
{
  StripBenchOptions opts;
  opts.sampleStepM = 20.0;
  opts.densify = StripDensify::Tension;
  opts.tensionParams.odtIters = 1;
  opts.tensionParams.harmonicWarmIters = 40;
  opts.tensionParams.pcgIters = 80;
  const StripBenchResult r = runCurvyBenchmark(opts);
  REQUIRE(r.mesh.has_value());
  CHECK(!r.steinerNodes.empty());
  CHECK(r.steinerNodes.size() == r.steinerDepth.size());
  CHECK(!r.reconstruction.empty());
  CHECK(r.reconBracketed.n > 0);
  CHECK(r.reconBracketed.mean >= 0.0);
}

// The exact-edge reconstruction probe follows the same bench pipeline but emits exact exact-level
// mesh edges. On this synthetic scene it must remain deterministic and populated.
LL_TEST(strip_bench_exact_level_edges_reconstruction_is_deterministic)
{
  StripBenchOptions opts;
  opts.sampleStepM = 20.0;
  opts.exactLevelEdges = true;
  const StripBenchResult a = runCurvyBenchmark(opts);
  const StripBenchResult b = runCurvyBenchmark(opts);
  REQUIRE(a.mesh.has_value());
  CHECK(!a.reconstruction.empty());
  CHECK(a.reconBracketed.n > 0);
  CHECK(a.reconstruction.size() == b.reconstruction.size());
  CHECK(sameStats(a.reconBracketed, b.reconBracketed));
}

// #198 defect 3: automatic bracket reach and the scored reference sample must come from the
// reference alone, never from the candidate reconstruction.
LL_TEST(strip_bench_auto_reach_and_ref_sample_are_independent_of_candidate)
{
  StripBenchOptions naiveOpts;
  naiveOpts.sampleStepM = 20.0;
  naiveOpts.densify = StripDensify::Naive;
  const StripBenchResult naive = runCurvyBenchmark(naiveOpts);

  StripBenchOptions schedOpts = naiveOpts;
  schedOpts.densify = StripDensify::Scheduler;
  schedOpts.schedulerParams.budget = 64;
  const StripBenchResult sched = runCurvyBenchmark(schedOpts);

  StripBenchOptions oracleOpts = naiveOpts;
  oracleOpts.oracleBudget = 64;
  const StripBenchResult oracle = runCurvyBenchmark(oracleOpts);

  REQUIRE(naive.haveStrip && sched.haveStrip && oracle.haveStrip);
  CHECK(naive.bracketReachM > 0.0);
  CHECK(naive.bracketReachM == sched.bracketReachM);
  CHECK(naive.bracketReachM == oracle.bracketReachM);
  CHECK(naive.refSampleCount == naive.refBracketed.n);
  CHECK(naive.refSampleCount == sched.refSampleCount);
  CHECK(naive.refSampleCount == oracle.refSampleCount);
  CHECK(naive.refSampleHash != 0);
  CHECK(naive.refSampleHash == sched.refSampleHash);
  CHECK(naive.refSampleHash == oracle.refSampleHash);
}
