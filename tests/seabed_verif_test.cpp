#include <cmath>
#include <cstdio>
#include <vector>

#include "chart.h"
#include "geomorph/skeleton.h"
#include "quantizer.h"
#include "seabed_verif.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

SparseChart makeVerifChart(const VerifSeabedParams &p)
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleVerifSeabed(p, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {2.0, 5.0, 10.0};
  opts.soundingStep = 10;
  opts.depareZmin = 2.0;
  opts.depareZmax = 10.0;
  return buildVerifChart(truth, p, quant, opts);
}

} // namespace

// The dredged bed is HORIZONTAL: exactly projectDepth across the whole flat width for the dredged
// extent, and the natural (deeper) floor takes over past it — the bed never follows the base slope.
LL_TEST(verif_dredged_bed_horizontal)
{
  const VerifSeabedParams p;
  for (const double y : {50.0, 200.0, 400.0, 650.0})
  {
    const double ax = verifChannelAxisX(p, y);
    for (const double off : {0.0, 20.0, 39.0})
    {
      CHECK(verifSeabedDepth(p, ax + off, y) == p.projectDepth);
      CHECK(verifSeabedDepth(p, ax - off, y) == p.projectDepth);
    }
  }
  const double yDeep = 900.0; // Dean depth exceeds projectDepth here — natural floor, not the cut
  CHECK(verifSeabedDepth(p, verifChannelAxisX(p, yDeep), yDeep) > p.projectDepth);
}

// The nearshore profile is Dean's h = A*y^(2/3): monotone deepening with CONVEX shape (increments
// shrink seaward) — the property the reconstruction must recover from isobath spacing alone.
LL_TEST(verif_dean_profile_convex_monotone)
{
  const VerifSeabedParams p;
  const double x = 900.0; // far from both the channel axis and the bank
  double prev = verifSeabedDepth(p, x, 100.0);
  double prevInc = -1.0;
  for (double y = 200.0; y <= 1000.0; y += 100.0)
  {
    const double d = verifSeabedDepth(p, x, y);
    const double inc = d - prev;
    CHECK(inc > 0.0); // monotone deepening
    if (prevInc > 0.0)
    {
      CHECK(inc < prevInc); // convex: increments shrink
    }
    prevInc = inc;
    prev = d;
  }
}

// Fixture sounding rules: the Dean strip carries NO cartographic soundings (recovery must come from
// isobaths), while the fairway soundings sit on the axis at the project depth (recovery anchor).
LL_TEST(verif_chart_sounding_rules)
{
  const VerifSeabedParams p;
  const SparseChart chart = makeVerifChart(p);
  const double yFlatEnd = std::pow(p.projectDepth / p.deanA, 1.5);
  int fairway = 0;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    CHECK(s.depth >= p.nearshoreNoSoundingDepth); // nearshore strip is empty by design
    fairway += s.depth == p.projectDepth ? 1 : 0;
  }
  // One per axisSoundingStep over the flat bed; the first sits at step/2.
  const int expectFairway = static_cast<int>((yFlatEnd - p.axisSoundingStep / 2.0) / p.axisSoundingStep) + 1;
  CHECK(fairway >= expectFairway);
}

// #120: the scaffold thalweg is built from bounding contours alone, so the chart-realistic fairway
// soundings cannot puncture it — the axis must run along the dredged bed (on the product mesh the
// same soundings cut the CAT into sub-prune fragments, measured 2026-07-10).
LL_TEST(verif_scaffold_thalweg_on_axis)
{
  const VerifSeabedParams p;
  const SparseChart chart = makeVerifChart(p);
  const std::vector<AxisSegment> thalweg = thalwegFromChart(chart);
  const Quantizer quant(1000.0, 0.0, 0.0);
  int onAxis = 0;
  for (const AxisSegment &s : thalweg)
  {
    const double wy = quant.toWorldY((s.a.y + s.b.y) / 2);
    const double wx = quant.toWorldX((s.a.x + s.b.x) / 2);
    onAxis += std::fabs(wx - verifChannelAxisX(p, wy)) <= p.bedHalfWidth ? 1 : 0;
  }
  std::fprintf(stderr, "  scaffold thalweg: segs=%zu onAxis=%d\n", thalweg.size(), onAxis);
  CHECK(onAxis >= 10);                                     // a real axis along the bed, not stray fragments
  CHECK(thalwegFromChart(chart).size() == thalweg.size()); // determinism
}

LL_TEST(verif_chart_deterministic)
{
  const VerifSeabedParams p;
  const SparseChart a = makeVerifChart(p);
  const SparseChart b = makeVerifChart(p);
  REQUIRE(a.soundings.size() == b.soundings.size());
  for (std::size_t i = 0; i < a.soundings.size(); ++i)
  {
    CHECK(a.soundings[i].pos == b.soundings[i].pos);
    CHECK(a.soundings[i].depth == b.soundings[i].depth);
  }
  REQUIRE(a.contours.size() == b.contours.size());
  for (std::size_t i = 0; i < a.contours.size(); ++i)
  {
    CHECK(a.contours[i].segments.size() == b.contours[i].segments.size());
  }
}
