#include <cmath>
#include <cstddef>
#include <string>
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
