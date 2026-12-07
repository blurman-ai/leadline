// Unit tests for dense ODT TIN + tensioned biharmonic spline (Smith & Wessel 1990 on TIN).

#include <algorithm>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "densify.h"
#include "interpolate/tension_surface.h"
#include "land_mask.h"
#include "test_harness.h"
#include "tin_field.h"
#include "validate/geometry_check.h"
#include "validate/isobath_invariants.h"
#include "validate/strip_bench.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using namespace leadline;

LL_TEST(tension_surface_originals_exact_invariants_and_determinism)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(baseCt), in);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.maxFreeNodes = 1500;
  p.odtIters = 2;
  p.harmonicWarmIters = 60;
  p.pcgIters = 100;
  const TensionSurfaceResult a = buildTensionSurface(baseTin, in, chart, p);
  const TensionSurfaceResult b = buildTensionSurface(baseTin, in, chart, p);

  REQUIRE(a.stats.freeNodes > 0);
  CHECK(a.stats.originalNodes == static_cast<int>(in.nodes.size()));
  CHECK(a.input.nodes.size() == in.nodes.size() + static_cast<std::size_t>(a.stats.freeNodes));
  CHECK(std::equal(in.nodes.begin(), in.nodes.end(), a.input.nodes.begin()));
  CHECK(std::equal(in.depth.begin(), in.depth.end(), a.input.depth.begin()));
  CHECK(a.input.nodes == b.input.nodes);
  CHECK(a.input.depth == b.input.depth);

  const CdtLegality legal = cdtLegality(a.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);

  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(a.tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(a.tin, chart));
  const IsobathInvariantStats iso = checkIsobathInvariants(a.tin, chart, isos);
  CHECK(iso.danglingInteriorEnds == 0);
  CHECK(iso.isobathOnLand == 0);
}

LL_TEST(holdout_widens_depares_no_hidden_rung_leak)
{
  SparseChart chart;
  chart.contours.push_back(Contour{5.0, {{{0, 0}, {100, 0}}}});
  chart.contours.push_back(Contour{10.0, {{{0, 50}, {100, 50}}}});
  chart.contours.push_back(Contour{20.0, {{{0, 100}, {100, 100}}}});
  chart.depare.push_back(DeparePolygon{5.0, 10.0, {}});
  chart.depare.push_back(DeparePolygon{10.0, 20.0, {}});

  const HoldoutChart ho = holdOutLevel(chart, 10.0);
  REQUIRE(ho.chart.depare.size() == 2);
  for (const DeparePolygon &dp : ho.chart.depare)
  {
    CHECK(dp.zmin == 5.0);
    CHECK(dp.zmax == 20.0);
  }
}

LL_TEST(filter_redundant_depare_removes_contour_duplicates_keeps_unique)
{
  SparseChart chart;
  chart.contours.push_back(Contour{5.0, {{{0, 0}, {100, 0}}}});
  chart.contours.push_back(Contour{10.0, {{{0, 50}, {100, 50}}}});
  chart.contours.push_back(Contour{20.0, {{{0, 100}, {100, 100}}}});
  chart.land.push_back(LandArea{{{{0, -10}, {100, -10}}}});
  chart.depare.push_back(DeparePolygon{0.0, 5.0, {}});   // duplicates shore..5
  chart.depare.push_back(DeparePolygon{5.0, 10.0, {}});  // duplicates 5..10
  chart.depare.push_back(DeparePolygon{10.0, 20.0, {}}); // duplicates 10..20
  chart.depare.push_back(DeparePolygon{12.5, 12.5, {}}); // DRGARE exact depth -> keep
  chart.depare.push_back(DeparePolygon{14.4, 20.0, {}}); // non-contour zmin -> keep

  const std::vector<DeparePolygon> filtered = filterRedundantDepare(chart);
  REQUIRE(filtered.size() == 2);
  CHECK(filtered[0].zmin == 12.5 && filtered[0].zmax == 12.5);
  CHECK(filtered[1].zmin == 14.4 && filtered[1].zmax == 20.0);

  // DEPARE-only chart (no contours) keeps all DEPARE polygons intact.
  SparseChart depareOnly;
  depareOnly.depare = chart.depare;
  CHECK(filterRedundantDepare(depareOnly).size() == chart.depare.size());
}

LL_TEST(tension_surface_navier_and_dean_power_preserve_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(baseCt), in);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  p.navierContours = true;
  p.depthPower = 1.5;
  const TensionSurfaceResult r = buildTensionSurface(baseTin, in, chart, p);

  REQUIRE(r.stats.freeNodes > 0);
  CHECK(std::equal(in.nodes.begin(), in.nodes.end(), r.input.nodes.begin()));
  CHECK(std::equal(in.depth.begin(), in.depth.end(), r.input.depth.begin()));
  const CdtLegality legal = cdtLegality(r.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}
