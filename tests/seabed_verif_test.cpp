#include <cmath>
#include <cstdio>
#include <vector>

#include "chart.h"
#include "geomorph/contour_graph.h"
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

SparseChart makeBlindPitChart(const VerifSeabedParams &p)
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleVerifSeabed(p, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {2.0, 5.0, 10.0};
  opts.soundingStep = 10;
  opts.depareZmin = 2.0;
  opts.depareZmax = 10.0;
  return buildBlindPitVerifChart(truth, p, quant, opts);
}

} // namespace

// The dredged bed is HORIZONTAL: exactly projectDepth across the whole flat width for the dredged
// extent, and the natural (deeper) floor takes over past it — the bed never follows the base slope.
LL_TEST(verif_dredged_bed_horizontal)
{
  const VerifSeabedParams p;
  for (const double y : {100.0, 200.0, 400.0, 650.0}) // all seaward of the shoreline (coastY)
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

// The nearshore SHELF profile is Dean's h = A*y^(2/3): monotone deepening with CONVEX shape
// (increments shrink seaward) shoreward of the shelf break — the property recovery needs from
// isobath spacing. Offshore of escarpY the break deliberately STEEPENS (increments grow) and the
// floor passes 30 m, giving the representative deep slope with bunched isobaths (author 2026-07-12).
LL_TEST(verif_dean_profile_convex_monotone)
{
  const VerifSeabedParams p;
  const double x = 900.0; // far from both the channel axis and the bank
  double prev = verifSeabedDepth(p, x, 100.0);
  double prevInc = -1.0;
  for (double y = 200.0; y <= 600.0; y += 100.0) // shelf only, shoreward of the break
  {
    const double d = verifSeabedDepth(p, x, y);
    const double inc = d - prev;
    CHECK(inc > 0.0); // monotone deepening
    if (prevInc > 0.0)
    {
      CHECK(inc < prevInc); // convex on the shelf: increments shrink
    }
    prevInc = inc;
    prev = d;
  }
  CHECK(verifSeabedDepth(p, x, 950.0) > 30.0); // representative deep slope past the break
  const double breakInc = verifSeabedDepth(p, x, 875.0) - verifSeabedDepth(p, x, 825.0);
  const double shelfInc = verifSeabedDepth(p, x, 375.0) - verifSeabedDepth(p, x, 325.0);
  CHECK(breakInc > shelfInc); // the break is steeper than the shelf -> isobaths bunch
}

// Fixture sounding rules: the Dean strip carries NO cartographic soundings (recovery must come from
// isobaths), while the fairway soundings sit on the axis at the project depth (recovery anchor).
LL_TEST(verif_chart_sounding_rules)
{
  const VerifSeabedParams p;
  const SparseChart chart = makeVerifChart(p);
  const double yFlatEnd = p.coastY + std::pow(p.projectDepth / p.deanA, 1.5); // Dean origin at coastY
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
  // One per axisSoundingStep over the flat bed; the first sits at coastY + step/2.
  const double fairwayStart = p.coastY + p.axisSoundingStep / 2.0;
  const int expectFairway = static_cast<int>((yFlatEnd - fairwayStart) / p.axisSoundingStep) + 1;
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

// The pit (author steer 2026-07-12): a Gaussian hole that dips BELOW the 10 m rung from ~8 m Dean
// water, so it is recoverable from a closed 10 m ring PLUS a bottom sounding deeper than any
// contour — the concave analog of the bank, and the real-pit case that punishes a contour-only
// (HSS) reconstruction.
LL_TEST(verif_pit_present_and_recoverable)
{
  const VerifSeabedParams p;
  const double center = verifSeabedDepth(p, p.pitX, p.pitY);
  CHECK(center > verifSeabedDepth(p, p.pitX - 2.0 * p.pitSigma, p.pitY) + 2.0); // deeper than surroundings
  CHECK(center > verifSeabedDepth(p, p.pitX + 2.0 * p.pitSigma, p.pitY) + 2.0);
  CHECK(center > 10.0); // dips below the deepest contour rung → a closed 10 m ring encloses it

  const SparseChart chart = makeVerifChart(p);
  const Quantizer quant(1000.0, 0.0, 0.0);
  bool bottomSounding = false;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic || s.depth <= 10.0)
    {
      continue;
    }
    const double dx = quant.toWorldX(s.pos.x) - p.pitX;
    const double dy = quant.toWorldY(s.pos.y) - p.pitY;
    bottomSounding = bottomSounding || (dx * dx + dy * dy <= p.pitSigma * p.pitSigma);
  }
  CHECK(bottomSounding); // a >10 m anchor inside the pit the contours cannot express
}

// #191 blind-pit variant: same truth and same closed 10 m ring, but no cartographic sounding inside
// the pit footprint. This is the controlled shelf artifact case; the recoverable fixture above keeps
// its bottom sounding and is deliberately not weakened.
LL_TEST(verif_blind_pit_truth_clean)
{
  const VerifSeabedParams p;
  const SparseChart normal = makeVerifChart(p);
  const SparseChart blind = makeBlindPitChart(p);
  const Quantizer quant(1000.0, 0.0, 0.0);

  int inside = 0;
  for (const Sounding &s : blind.soundings)
  {
    if (s.role == SoundingRole::Cartographic &&
        verifPitFootprintContains(p, quant.toWorldX(s.pos.x), quant.toWorldY(s.pos.y)))
    {
      ++inside;
    }
  }
  CHECK(inside == 0);
  CHECK(blind.soundings.size() + 1 == normal.soundings.size()); // only the bottom sounding is withheld

  const ContourGraph graph = buildContourGraph(blind);
  bool closedPitRing = false;
  for (const ContourLine &line : graph.lines)
  {
    if (line.level != 10.0 || !line.closed)
    {
      continue;
    }
    for (const Point &pt : line.pts)
    {
      if (verifPitFootprintContains(p, quant.toWorldX(pt.x), quant.toWorldY(pt.y)))
      {
        closedPitRing = true;
      }
    }
  }
  CHECK(closedPitRing);
  CHECK(verifSeabedDepth(p, p.pitX, p.pitY) > 10.0); // hidden truth still dips below the ring
}

// The bank (author steer 2026-07-12: "в банке одна глубина, а не несколько"): a Gaussian shoal that
// RAISES the floor, carrying exactly ONE crowning least-depth sounding at its crest — the fishnet
// fill is suppressed inside the footprint, mirroring the pit's single bottom sounding.
LL_TEST(verif_bank_single_crest_sounding)
{
  const VerifSeabedParams p;
  const double crest = verifSeabedDepth(p, p.bankX, p.bankY);
  CHECK(crest + 2.0 < verifSeabedDepth(p, p.bankX + 2.0 * p.bankSigma, p.bankY)); // shoaler than around

  const SparseChart chart = makeVerifChart(p);
  const Quantizer quant(1000.0, 0.0, 0.0);
  int inFootprint = 0;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const double dx = quant.toWorldX(s.pos.x) - p.bankX;
    const double dy = quant.toWorldY(s.pos.y) - p.bankY;
    inFootprint += (dx * dx + dy * dy < (1.6 * p.bankSigma) * (1.6 * p.bankSigma)) ? 1 : 0;
  }
  CHECK(inFootprint == 1); // exactly one crowning sounding, not a cluster
}

// The coast (author steer 2026-07-12: "берег обязательно нужен"): shoreward of the shoreline the
// terrain rises ABOVE datum (land, negative depth); the chart carries an LNDARE land area and a
// COALNE coastline at level 0 — like almost every real chart.
LL_TEST(verif_coast_present)
{
  const VerifSeabedParams p;
  CHECK(verifSeabedDepth(p, 300.0, 0.0) < 0.0);                 // land above datum at the shore edge
  CHECK(verifSeabedDepth(p, 300.0, p.coastY - 1.0) < 0.0);      // still land just shoreward of shoreline
  CHECK(verifSeabedDepth(p, 300.0, p.coastY + 5.0) >= 0.0);     // water just seaward of the shoreline
  CHECK(std::fabs(verifSeabedDepth(p, 300.0, p.coastY)) < 0.2); // ~0 at the shoreline (away from channel)

  const SparseChart chart = makeVerifChart(p);
  CHECK(!chart.land.empty()); // LNDARE land area present
  bool coastline = false;
  for (const Contour &c : chart.contours)
  {
    coastline = coastline || (c.level == 0.0 && !c.segments.empty());
  }
  CHECK(coastline); // COALNE coastline at level 0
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
