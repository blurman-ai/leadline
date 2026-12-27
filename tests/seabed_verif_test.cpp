#include <cmath>
#include <cstdio>
#include <vector>

#include "chart_ops.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/contour_graph.h"
#include "geomorph/skeleton.h"
#include "interpolate/sample.h"
#include "interpolate/tension_surface.h"
#include "quantizer.h"
#include "seabed_verif.h"
#include "test_harness.h"
#include "tin_face.h"
#include "truth_field.h"
#include "validate/lab_scene.h"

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

std::vector<Segment> closedRingBoundary(const ContourLine &line)
{
  std::vector<Segment> out;
  for (std::size_t i = 0; i < line.pts.size(); ++i)
  {
    out.push_back(Segment{line.pts[i], line.pts[(i + 1) % line.pts.size()]});
  }
  return out;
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

// #191 slope-continuation gate: without a bottom sounding the blind pit must not become a flat
// resolution-only shelf. The test measures mesh faces whose hidden truth is deeper than the closed
// 10 m rung; exact truth recovery is impossible and is not demanded — continuation must be qualitative.
LL_TEST(verif_blind_pit_tension_continues_slope_downward)
{
  const VerifSeabedParams p;
  const SparseChart chart = makeBlindPitChart(p);
  SurfaceParams params;
  params.densify.maxDepth = 0.0;
  params.tension.minSpacingM = 10.0;
  params.tension.maxSpacingM = 40.0;
  params.tension.maxFreeNodes = 12000;
  params.tension.odtIters = 1;
  params.tension.harmonicWarmIters = 100;
  params.tension.pcgIters = 250;
  params.tension.limitExtrema = false; // test raw tension continuation before #267/#270 limiter
  const SurfaceBuild surface = buildSurface(chart, surface::SurfaceMethod::Tension, params);
  REQUIRE(surface.originalNodeCount > 0);
  REQUIRE(surface.input.nodes.size() > static_cast<std::size_t>(surface.originalNodeCount));

  const ContourGraph graph = buildContourGraph(chart);
  const ContourLine *pitRing = nullptr;
  for (const ContourLine &line : graph.lines)
  {
    if (line.level == 10.0 && line.closed)
    {
      bool nearPit = false;
      const Quantizer quant(1000.0, 0.0, 0.0);
      for (const Point &pt : line.pts)
      {
        nearPit = nearPit || verifPitFootprintContains(p, quant.toWorldX(pt.x), quant.toWorldY(pt.y));
      }
      if (nearPit)
      {
        pitRing = &line;
      }
    }
  }
  REQUIRE(pitRing != nullptr);
  const std::vector<Segment> ring = closedRingBoundary(*pitRing);

  const Quantizer quant(1000.0, 0.0, 0.0);
  const Dcel dcel = buildDcel(surface.tin.ct);
  int truthDeepFaces = 0;
  int continuedFaces = 0;
  for (std::size_t f = 0; f < surface.tin.ct.mesh.triangles.size(); ++f)
  {
    const Point c = faceCentroid(surface.tin, static_cast<int>(f));
    const double wx = quant.toWorldX(c.x);
    const double wy = quant.toWorldY(c.y);
    if (!boundaryContainsPoint(ring, static_cast<double>(c.x), static_cast<double>(c.y)) ||
        verifSeabedDepth(p, wx, wy) <= 10.0)
    {
      continue;
    }
    const std::optional<double> z = sampleDepth(surface.tin, dcel, c);
    REQUIRE(z.has_value());
    ++truthDeepFaces;
    continuedFaces += *z > 10.01 ? 1 : 0;
  }
  REQUIRE(truthDeepFaces > 0);
  const double continuedFraction = static_cast<double>(continuedFaces) / static_cast<double>(truthDeepFaces);
  CHECK(continuedFraction > 1.0 / 3.0);

  const Point center = quant.toGrid(p.pitX, p.pitY);
  const Point westRim = quant.toGrid(p.pitX - 45.0, p.pitY);
  const Point eastRim = quant.toGrid(p.pitX + 45.0, p.pitY);
  const std::optional<double> zCenter = sampleDepth(surface.tin, dcel, center);
  const std::optional<double> zWest = sampleDepth(surface.tin, dcel, westRim);
  const std::optional<double> zEast = sampleDepth(surface.tin, dcel, eastRim);
  REQUIRE(zCenter.has_value() && zWest.has_value() && zEast.has_value());
  CHECK(*zCenter > *zWest + 0.05);
  CHECK(*zCenter > *zEast + 0.05);

  CHECK(surface.tensionStats.closedContourPockets >= 1);
  CHECK(surface.tensionStats.closedContourNodes > 0);
  CHECK(surface.tensionStats.nonP1FreeNodes > 0);
  REQUIRE(surface.heightEvidence.size() == surface.input.nodes.size());
  int derivativeEvidence = 0;
  for (std::size_t i = static_cast<std::size_t>(surface.tensionStats.fixedNodes); i < surface.heightEvidence.size();
       ++i)
  {
    CHECK((surface.heightEvidence[i] & height_evidence::kTensionSpline) != 0);
    derivativeEvidence += (surface.heightEvidence[i] & height_evidence::kClosedContourDerivative) != 0 ? 1 : 0;
  }
  CHECK(derivativeEvidence == surface.tensionStats.closedContourNodes);
}

// #191 product wiring: the registered canonical method may use the scheduler only for topology; every
// inserted height is then solved and audited by the derivative-aware tension spline on that same mesh.
LL_TEST(verif_blind_pit_canonical_heights_use_tension_evidence)
{
  const VerifSeabedParams p;
  const SparseChart chart = makeBlindPitChart(p);
  SurfaceParams params;
  params.densify.maxDepth = 0.0;
  params.tension.minSpacingM = 10.0;
  params.tension.maxSpacingM = 40.0;
  params.tension.maxFreeNodes = 12000;
  params.tension.odtIters = 1;
  params.tension.harmonicWarmIters = 40;
  params.tension.pcgIters = 80;
  const SurfaceBuild surface = buildSurface(chart, surface::SurfaceMethod::Canonical, params);
  REQUIRE(surface.tensionStats.freeNodes > 0);
  CHECK(surface.tensionStats.nonP1FreeNodes > 0);
  CHECK(surface.tensionStats.nonP1FreeNodes + surface.tensionStats.coplanarFreeNodes == surface.tensionStats.freeNodes);
  REQUIRE(surface.heightEvidence.size() == surface.input.nodes.size());
  int tensionEvidence = 0;
  for (std::size_t i = static_cast<std::size_t>(surface.originalNodeCount); i < surface.heightEvidence.size(); ++i)
  {
    tensionEvidence += (surface.heightEvidence[i] & height_evidence::kTensionSpline) != 0 ? 1 : 0;
  }
  CHECK(tensionEvidence == surface.tensionStats.freeNodes);

  const CanonicalSurface topology = buildCanonicalSurface(chart, params.scheduler);
  CHECK(topology.stats.insertedPockets > 0);
  CHECK(surface.tensionStats.closedContourPockets >= 1);
  CHECK(surface.tensionStats.closedContourNodes >= topology.stats.insertedPockets);
  const Quantizer quant(1000.0, 0.0, 0.0);
  const Dcel dcel = buildDcel(surface.tin.ct);
  const std::optional<double> center = sampleDepth(surface.tin, dcel, quant.toGrid(p.pitX, p.pitY));
  const std::optional<double> west = sampleDepth(surface.tin, dcel, quant.toGrid(p.pitX - 45.0, p.pitY));
  const std::optional<double> east = sampleDepth(surface.tin, dcel, quant.toGrid(p.pitX + 45.0, p.pitY));
  REQUIRE(center.has_value() && west.has_value() && east.has_value());
  CHECK(*center > *west + 0.05);
  CHECK(*center > *east + 0.05);
}

// v2 dredged-channel allocation regression: fairway soundings sit inside an OPEN [10,20] rung
// bracket, so contour width alone is a regional scale and must not starve insertion inside the flat bed.
// The product surface has to put free nodes close enough to the axis for the tension solve to recover
// the maintained 12 m depth along the whole curved channel.
//
// Post-burn calibration (2026-12-11, see DECISIONS — the scattered-sounding broadcast and the clamp
// bracket widening were removed as an uncited mechanism): the axis is carried by the allocation
// spacing cap alone — dense insertion inside the bed lets P1 interpolate between the pinned
// project-depth soundings. Measured axis: 11.99/11.61/11.51/11.10/11.41/11.89 at y 150..650
// (naive 11.60/10.00/10.37/10.81/11.64/11.90, truth 12.0 everywhere). The residual gap at mid-reach
// (y450 −0.9 m) and the slight inversion at y550 are owned by #191-B: depth must flow along the
// channel axis, not radially. The assertions below pin the honest current capability, not the target.
LL_TEST(verif_v2_dredged_channel_axis_recovers_maintained_depth)
{
  const LabScene scene = buildLabScene("v2");
  const SurfaceBuild naive = buildSurface(scene.mesh.chart, surface::SurfaceMethod::Naive, SurfaceParams{});
  const SurfaceBuild canonical = buildSurface(scene.mesh.chart, surface::SurfaceMethod::Canonical, SurfaceParams{});
  const Dcel naiveDcel = buildDcel(naive.tin.ct);
  const Dcel canonicalDcel = buildDcel(canonical.tin.ct);
  const VerifSeabedParams vp;
  for (const double y : {150.0, 250.0, 350.0, 450.0, 550.0, 650.0})
  {
    const double x = verifChannelAxisX(vp, y);
    const Point p = scene.mesh.quant.toGrid(x, y);
    const std::optional<double> zn = sampleDepth(naive.tin, naiveDcel, p);
    const std::optional<double> zc = sampleDepth(canonical.tin, canonicalDcel, p);
    REQUIRE(zn.has_value() && zc.has_value());
    CHECK(*zc > 11.0); // within 1 m of the maintained depth on allocation alone (measured min 11.10)
    CHECK(*zc < 12.5);
    // Where naive undershoots the bed by more than a metre the densified bed must recover most of it;
    // everywhere else the product only must not degrade — forcing a fixed margin there would require
    // overshooting the 12.0 truth. The full along-axis recovery is #191-B, not this pin.
    if (*zn < 10.5)
    {
      CHECK(*zc > *zn + 0.8); // measured gains +1.61 (y250) / +1.14 (y350)
    }
    else
    {
      CHECK(*zc > *zn - 0.3); // no degradation vs naive (measured worst −0.23 at y550)
    }
  }
}

// Open-slope broadcast regression (the GR4APP12 defect, 2026-12-10): the fixture carries a column of
// ACCURATE mid-slope soundings at exact truth depth on the feature-free Dean shelf (concave profile,
// so they sit deeper than the chord between bracketing contours). On a monotone slope there are no
// pits or banks — sounding evidence must not broadcast sideways/off its pinned vertices, or the surface
// manufactures a spurious depression. The wide-bracket version of this defect is carried by the real
// GR4APP12 corpus case (mean worst-cluster depth 163 -> 136 m with the enclosure gate); at the v2
// fixture scale this test guards slope fidelity directly. The channel-axis test above is the positive
// control proving legitimate depression guidance still fires.
LL_TEST(verif_v2_open_slope_has_no_depth_broadcast)
{
  const LabScene scene = buildLabScene("v2");
  const SurfaceBuild naive = buildSurface(scene.mesh.chart, surface::SurfaceMethod::Naive, SurfaceParams{});
  const SurfaceBuild canonical = buildSurface(scene.mesh.chart, surface::SurfaceMethod::Canonical, SurfaceParams{});
  const Dcel naiveDcel = buildDcel(naive.tin.ct);
  const Dcel canonicalDcel = buildDcel(canonical.tin.ct);
  const VerifSeabedParams vp;
  REQUIRE(vp.slopeSoundingX > 0.0); // fixture must carry the accurate slope column
  // Probe BETWEEN the accurate soundings and slightly off-column: the canonical surface must read the
  // monotone slope, not a sounding-broadcast depression. Measured with the enclosure gate: |err| <= 0.12 m.
  for (const double x : {vp.slopeSoundingX, vp.slopeSoundingX + 40.0})
  {
    for (const double y : {290.0, 370.0, 450.0, 530.0})
    {
      const Point p = scene.mesh.quant.toGrid(x, y);
      const std::optional<double> zn = sampleDepth(naive.tin, naiveDcel, p);
      const std::optional<double> zc = sampleDepth(canonical.tin, canonicalDcel, p);
      REQUIRE(zn.has_value() && zc.has_value());
      const double truth = verifSeabedDepth(vp, x, y);
      CHECK(*zc < truth + 0.5); // no spurious deepening beyond half a metre
      CHECK(*zc < *zn + 0.5);   // canonical must not dive below the naive slope read
      CHECK(*zc > truth - 0.6); // and the slope itself stays reconstructed
    }
  }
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
