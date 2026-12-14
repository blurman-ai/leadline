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
