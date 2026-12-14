#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

#include "test_harness.h"
#include "validate/iso_quality.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;

std::vector<WorldSegment2> makeArc()
{
  std::vector<WorldSegment2> v;
  const int n = 72;
  const double r = 200.0;
  for (int i = 0; i < n; ++i)
  {
    const double a0 = (kPi * 0.5) * i / n;
    const double a1 = (kPi * 0.5) * (i + 1) / n;
    v.push_back({r * std::cos(a0), r * std::sin(a0), r * std::cos(a1), r * std::sin(a1)});
  }
  return v;
}

std::vector<WorldSegment2> makeBend(double angleDeg)
{
  const double rad = angleDeg * kPi / 180.0;
  const double len = 300.0;
  return {{0.0, 0.0, len, 0.0}, {len, 0.0, len + len * std::cos(rad), len * std::sin(rad)}};
}

std::vector<WorldSegment2> makeZStep()
{
  return {{0.0, 0.0, 40.0, 0.0}, {40.0, 0.0, 40.0, 8.0}, {40.0, 8.0, 80.0, 8.0}};
}

std::vector<WorldSegment2> makeAsymmetricComplex()
{
  // Open chain with non-multiple-of-10 length, a sharp asymmetric bend, a T-junction, and a closed loop.
  std::vector<WorldSegment2> v;
  v.push_back({0.0, 0.0, 13.7, 0.0});
  v.push_back({13.7, 0.0, 26.2, 4.1});
  v.push_back({26.2, 4.1, 31.4, 19.3});
  v.push_back({31.4, 19.3, 47.9, 14.0});
  v.push_back({47.9, 14.0, 63.3, 14.5});
  // Branch from (26.2, 4.1)
  v.push_back({26.2, 4.1, 28.0, -14.2});
  v.push_back({28.0, -14.2, 41.5, -25.1});
  // Closed loop (perimeter ~ 120 m)
  v.push_back({100.0, 0.0, 130.0, 0.0});
  v.push_back({130.0, 0.0, 135.0, 28.0});
  v.push_back({135.0, 28.0, 102.0, 31.0});
  v.push_back({102.0, 31.0, 100.0, 0.0});
  return v;
}

} // namespace

// #198 defect 1: identical undirected segments in any order and orientation must score identically.
LL_TEST(iso_quality_order_and_orientation_invariance)
{
  const std::vector<WorldSegment2> base = makeAsymmetricComplex();
  const IsoQualityMetrics ref = analyzeIsoQuality(base);
  REQUIRE(ref.segmentCount == base.size());
  REQUIRE(ref.totalLengthM > 0.0);
  REQUIRE(ref.sampleHash != 0);

  for (unsigned int seed = 1; seed <= 50; ++seed)
  {
    std::mt19937 rng(seed);
    std::vector<WorldSegment2> perm = base;
    std::shuffle(perm.begin(), perm.end(), rng);
    for (WorldSegment2 &s : perm)
    {
      if ((rng() & 1U) != 0U)
      {
        std::swap(s.x1, s.x2);
        std::swap(s.y1, s.y2);
      }
    }
    const IsoQualityMetrics got = analyzeIsoQuality(perm);
    CHECK(got.segmentCount == ref.segmentCount);
    CHECK(got.chainCount == ref.chainCount);
    CHECK(got.sampleHash == ref.sampleHash);
    CHECK(got.maxTurn10 == ref.maxTurn10);
    CHECK(got.p99Turn10 == ref.p99Turn10);
    CHECK(got.spikes50 == ref.spikes50);
    CHECK(got.maxTurn25 == ref.maxTurn25);
    CHECK(got.maxTurn3 == ref.maxTurn3);
    CHECK(got.wiggleKm == ref.wiggleKm);
    CHECK(got.bendEnergy == ref.bendEnergy);
    CHECK(got.maxStickTurn == ref.maxStickTurn);
    CHECK(got.totalLengthM == ref.totalLengthM);
  }
}

// #198 defect 2: an empty sample (raw or after bbox filtering) is FAIL with reason, and excluded length is reported.
LL_TEST(iso_quality_empty_sample_and_filtered_empty_are_fail)
{
  const std::vector<WorldSegment2> refSegs = makeArc();
  const IsoQualityMetrics refM = analyzeIsoQuality(refSegs);
  const IsoQualityMetrics emptyM = analyzeIsoQuality({});

  const IsoQualityGate emptyRec = evaluateIsoQualityGate(refM, emptyM);
  CHECK(emptyRec.fail);
  CHECK(emptyRec.reason == "empty_recon");

  const IsoQualityGate emptyRef = evaluateIsoQualityGate(emptyM, refM);
  CHECK(emptyRef.fail);
  CHECK(emptyRef.reason == "empty_ref");

  const std::vector<WorldSegment2> farRecon{{10000.0, 10000.0, 10100.0, 10000.0}};
  const WorldBox2 box = bboxOfSegments(refSegs, 500.0);
  IsoQualityFilterReport report;
  const std::vector<WorldSegment2> kept = filterSegmentsByBox(farRecon, box, report);
  CHECK(kept.empty());
  CHECK(report.inputSegments == 1);
  CHECK(report.keptSegments == 0);
  CHECK(report.excludedSegments == 1);
  CHECK(std::abs(report.excludedLengthM - 100.0) < 1e-9);

  const IsoQualityGate filteredGate = evaluateIsoQualityGate(refM, analyzeIsoQuality(kept), &report);
  CHECK(filteredGate.fail);
  CHECK(filteredGate.reason == "empty_after_filter");
}

// #198 defect 4: initialized-zero META distances on non-coincident lines are void and must FAIL.
LL_TEST(iso_quality_void_zero_meta_distance_is_fail)
{
  const std::vector<WorldSegment2> refSegs{{0.0, 0.0, 100.0, 0.0}, {100.0, 0.0, 200.0, 0.0}};
  const std::vector<WorldSegment2> offsetRecon{{0.0, 50.0, 100.0, 50.0}, {100.0, 50.0, 200.0, 50.0}};

  const std::optional<PlotDistanceStats> d = measureSegmentMidpointDistances(offsetRecon, refSegs);
  REQUIRE(d.has_value());
  CHECK(d->n == 2);
  CHECK(std::abs(d->meanM - 50.0) < 1e-9);
  CHECK(!measureSegmentMidpointDistances({}, refSegs).has_value());

  const PlotMetaDistance zeroMeta{true, true, 0.0, 0.0};
  CHECK(hasVoidZeroMetaDistance(zeroMeta, refSegs, offsetRecon));
  CHECK(!hasVoidZeroMetaDistance(zeroMeta, refSegs, refSegs));

  const IsoQualityMetrics refM = analyzeIsoQuality(refSegs);
  const IsoQualityMetrics recM = analyzeIsoQuality(offsetRecon);
  const IsoQualityGate gate = evaluateIsoQualityGate(refM, recM, nullptr, true);
  CHECK(gate.fail);
  CHECK(gate.reason == "zero_meta_distance");
}

// Geometric sanity checks matching the original iso_quality self-test.
LL_TEST(iso_quality_geometric_sanity)
{
  const IsoQualityMetrics arc = analyzeIsoQuality(makeArc());
  CHECK(!evaluateIsoQualityGate(arc, arc).fail);

  const IsoQualityMetrics spike = analyzeIsoQuality(makeBend(75.0));
  CHECK(spike.spikes50 >= 1);
  CHECK(evaluateIsoQualityGate(arc, spike).fail);

  const IsoQualityMetrics sticks = analyzeIsoQuality(makeBend(60.0));
  CHECK(std::abs(sticks.maxStickTurn - 60.0) < 1e-6);
  CHECK(evaluateIsoQualityGate(arc, sticks).fail);

  std::vector<IsoQualityTurnHit> hits;
  collectIsoQualityWorstTurns(makeBend(60.0), "bend60", hits);
  REQUIRE(hits.size() == 1);
  CHECK(std::abs(hits[0].turnDeg - 60.0) < 1e-6);
  CHECK(std::abs(hits[0].segPrevM - 300.0) < 1e-6);
  CHECK(std::abs(hits[0].segNextM - 300.0) < 1e-6);

  const IsoQualityMetrics zstep = analyzeIsoQuality(makeZStep());
  CHECK(zstep.maxTurn3 > 75.0);
  CHECK(zstep.maxTurn3 > zstep.maxTurn10);
}

namespace
{

// #199 fixture: the chart ladder [10, 30] in world metres. The 10 m rung turns 90 deg at (500, 0);
// the 30 m rung is a straight line at y = 600, so the derived near of that break (its reach across
// the 10/30 strip) is 600 m — a number read off this chart, not chosen.
std::vector<IsoLevelSegments> breakFixture()
{
  std::vector<IsoLevelSegments> contours(2);
  contours[0].level = 10.0;
  contours[0].segments = {{0.0, 0.0, 500.0, 0.0}, {500.0, 0.0, 500.0, 300.0}};
  contours[1].level = 30.0;
  contours[1].segments = {{0.0, 600.0, 1000.0, 600.0}};
  return contours;
}

// A 90 deg measured break: cornerId -> arm lengths 200 m each.
std::vector<WorldSegment2> vee(double cx, double cy) { return {{cx - 200.0, cy, cx, cy}, {cx, cy, cx, cy + 200.0}}; }

} // namespace

// #199: the near radius is the local strip width through the break, derived from the chart's rungs.
LL_TEST(iso_break_field_derives_near_from_local_strip_width)
{
  IsoBreakField field;
  field.build(breakFixture());
  REQUIRE(field.sites().size() == 1);
  const IsoBreakSite &site = field.sites()[0];
  CHECK(std::abs(site.at.x - 500.0) < 1.0);
  CHECK(std::abs(site.at.y) < 1.0);
  CHECK(site.turnDeg > 80.0);
  CHECK(std::abs(site.nearDeepM - 600.0) < 1.0); // gap to the 30 m rung: the corner's reach into the strip
  // No shallower rung: the fallback is the rung's own median link (300/500 m links -> 500 m).
  CHECK(std::abs(site.nearShallowM - 500.0) < 1.0);
  CHECK(std::abs(field.nearRadiusAt(0, {500.0, 0.0}) - 600.0) < 1.0);

  const IsoStrip strip = field.bracketStrip(20.0);
  REQUIRE(strip.valid());
  CHECK(strip.shallow == 0);
  CHECK(strip.deep == 1);
  CHECK(!field.bracketStrip(40.0).valid()); // outside the charted ladder
}

// #199: a break inside the derived near of a source break is excused; one outside is not. The
// classifier is order-invariant like every other measurer output (#198 invariant 1).
LL_TEST(iso_break_excuse_uses_the_derived_near)
{
  IsoBreakField field;
  field.build(breakFixture());
  const IsoStrip strip = field.bracketStrip(20.0);

  const std::vector<WorldSegment2> inside = vee(500.0, 300.0); // 300 m from the source break
  const IsoBreakReport nearReport = field.excuse(inside, strip);
  CHECK(nearReport.breaks == 1);
  CHECK(!nearReport.emptySample);
  CHECK(!nearReport.emptySource);
  CHECK(nearReport.excused == 1);
  CHECK(nearReport.unexcused == 0);
  REQUIRE(nearReport.worstExcused.size() == 1);
  CHECK(std::abs(nearReport.worstExcused[0].distanceM - 300.0) < 1.0);
  CHECK(std::abs(nearReport.worstExcused[0].nearM - 600.0) < 1.0);

  // Same geometry, reversed segment order and orientation: identical verdict.
  std::vector<WorldSegment2> shuffled{inside[1], inside[0]};
  const IsoBreakReport shuffledReport = field.excuse(shuffled, strip);
  CHECK(shuffledReport.excused == nearReport.excused);
  CHECK(shuffledReport.unexcused == nearReport.unexcused);

  const std::vector<WorldSegment2> outside = vee(1100.0, 200.0); // sqrt(600^2 + 200^2) = 632 m > 600 m
  const IsoBreakReport farReport = field.excuse(outside, strip);
  CHECK(farReport.breaks == 1);
  CHECK(farReport.excused == 0);
  CHECK(farReport.unexcused == 1);
  REQUIRE(farReport.worstUnexcused.size() == 1);
  CHECK(std::abs(farReport.worstUnexcused[0].distanceM - std::hypot(600.0, 200.0)) < 1.0);
  CHECK(std::abs(farReport.maxUnexcusedTurnDeg - 90.0) < 1.0);
}

// #199: the measurer rule — an empty sample is FAIL, never a silent pass; a chart with no source
// break on the bracketing rungs leaves every measured break unexcused (and says so).
LL_TEST(iso_break_empty_sample_and_empty_source_are_reported)
{
  IsoBreakField field;
  field.build(breakFixture());
  const IsoStrip strip = field.bracketStrip(20.0);

  const IsoBreakReport empty = field.excuse({}, strip);
  CHECK(empty.breaks == 0);
  CHECK(empty.emptySample);
  CHECK(empty.excused == 0);
  CHECK(empty.unexcused == 0);

  std::vector<IsoLevelSegments> oneRung(1);
  oneRung[0].level = 10.0;
  oneRung[0].segments = {{0.0, 0.0, 500.0, 0.0}, {500.0, 0.0, 500.0, 300.0}};
  IsoBreakField single;
  single.build(oneRung);
  const IsoBreakReport noField = single.excuse(vee(500.0, 300.0), single.bracketStrip(20.0));
  CHECK(noField.breaks == 1);
  CHECK(noField.emptySource);
  CHECK(noField.excused == 0);
  CHECK(noField.unexcused == 1);
}

// #199 in the gate: a break excused by the derived rule is not a spike; the raw count still shows it.
LL_TEST(iso_quality_gate_judges_unexcused_breaks_only)
{
  IsoBreakField field;
  field.build(breakFixture());
  const IsoStrip strip = field.bracketStrip(20.0);

  const IsoQualityMetrics inside = analyzeIsoQuality(vee(500.0, 300.0), field, strip);
  CHECK(inside.hasBreakField);
  CHECK(inside.spikes50 >= 1); // the turn is still on record
  CHECK(inside.unexcusedSpikes50 == 0);
  CHECK(inside.maxUnexcusedTurn10 == 0.0);

  const IsoQualityMetrics outside = analyzeIsoQuality(vee(1100.0, 200.0), field, strip);
  CHECK(outside.unexcusedSpikes50 >= 1);
  CHECK(outside.maxUnexcusedTurn10 > 50.0);

  // Without a field the measurer is unchanged: the same line trips the spike gate.
  const IsoQualityMetrics raw = analyzeIsoQuality(vee(500.0, 300.0));
  CHECK(!raw.hasBreakField);
  CHECK(raw.spikes50 >= 1);
}
