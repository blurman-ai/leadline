// Unit tests for dense ODT TIN + tensioned biharmonic spline (Smith & Wessel 1990 on TIN).

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_ops.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "dcel.h"
#include "densify.h"
#include "export/quay_skin.h"
#include "export/tension_recompute.h"
#include "geomorph/chart_forms.h"
#include "interpolate/chart_object_mesh.h"
#include "interpolate/curved_tin.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "interpolate/tension_surface.h"
#include "land_mask.h"
#include "predicates.h"
#include "routing/passability.h"
#include "routing/route.h"
#include "test_harness.h"
#include "tin_build.h"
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
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.maxFreeNodes = 1500;
  p.odtIters = 2;
  p.harmonicWarmIters = 60;
  p.pcgIters = 100;
  const TensionSurfaceResult a = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  const TensionSurfaceResult b = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);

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

LL_TEST(filter_redundant_depare_does_not_trust_restored_contour)
{
  SparseChart chart;
  Segment restored{Point{0, 0}, Point{100, 0}};
  restored.restored = true;
  chart.contours.push_back(Contour{5.0, {restored}});
  chart.depare.push_back(DeparePolygon{0.0, 5.0, {}});
  chart.depare.push_back(DeparePolygon{5.0, 10.0, {}});

  CHECK(filterRedundantDepare(chart).size() == 2);
}

// #303, rule D4: what an area was dredged to is no evidence of a depth that the charted lines around it deny.
LL_TEST(tension_surface_dredged_area_does_not_pass_the_contour_cap)
{
  const auto makeChart = [](bool exact)
  {
    SparseChart chart;
    chart.scaleX = chart.scaleY = 1.0;
    std::vector<Segment> shore;
    std::vector<Segment> outer;
    for (std::int64_t x = 0; x < 400; x += 100)
    {
      shore.push_back(Segment{Point{x, -100}, Point{x + 100, -100}});
      outer.push_back(Segment{Point{x, 300}, Point{x + 100, 300}});
    }
    chart.contours.push_back(Contour{0.0, shore});
    chart.contours.push_back(Contour{5.0, outer});
    chart.soundings.push_back(Sounding{Point{0, 150}, 2.5});
    chart.soundings.push_back(Sounding{Point{400, 150}, 2.5});
    DeparePolygon area;
    area.zmin = 6.0;
    area.zmax = exact ? 6.0 : 8.0;
    area.boundary = {Segment{Point{100, 20}, Point{300, 20}}, Segment{Point{300, 20}, Point{300, 80}},
                     Segment{Point{300, 80}, Point{100, 80}}, Segment{Point{100, 80}, Point{100, 20}}};
    chart.depare.push_back(area);
    return chart;
  };
  const auto solve = [](const SparseChart &chart)
  {
    CdtInput in = cdtInputFromChart(chart);
    const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
    const TinField baseTin = buildTinField(baseCt, in.depth);
    TensionSurfaceParams p;
    p.cellsPerSpacing = 2.0;
    p.harmonicWarmIters = 40;
    p.pcgIters = 200;
    p.limitExtrema = false; // this test measures the clamp, not the uncharted-extremum limiter
    return buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  };
  const TensionSurfaceResult exact = solve(makeChart(true));
  const TensionSurfaceResult ranged = solve(makeChart(false));
  const auto inside = [](const TensionSurfaceResult &r)
  {
    int count = 0;
    double deepest = 0.0;
    for (std::size_t i = static_cast<std::size_t>(r.stats.fixedNodes); i < r.input.nodes.size(); ++i)
    {
      const Point p = r.input.nodes[i];
      if (p.x > 100 && p.x < 300 && p.y > 20 && p.y < 80)
      {
        ++count;
        deepest = std::max(deepest, r.input.depth[i]);
      }
    }
    return std::pair{count, deepest};
  };
  const auto [exactCount, exactDeepest] = inside(exact);
  const auto [rangedCount, rangedDeepest] = inside(ranged);
  REQUIRE(exactCount > 0);
  CHECK(rangedCount == exactCount);
  CHECK(exactDeepest < 5.0);
  CHECK(rangedDeepest < 5.0);
}

LL_TEST(tension_surface_navier_and_dean_power_preserve_invariants)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  p.navierContours = true;
  p.depthPower = 1.5;
  const TensionSurfaceResult r = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);

  REQUIRE(r.stats.freeNodes > 0);
  CHECK(std::equal(in.nodes.begin(), in.nodes.end(), r.input.nodes.begin()));
  CHECK(std::equal(in.depth.begin(), in.depth.end(), r.input.depth.begin()));
  const CdtLegality legal = cdtLegality(r.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}

// #195: the contour zero-curvature mask follows navierContours alone. It used to be forced on by any FC
// weight, which left --no-tension-navier-contours silently dead at the default fcNormalWeight.
LL_TEST(tension_surface_navier_flag_is_live_under_fc_penalty)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  REQUIRE(p.fcNormalWeight > 0.0);
  const TensionSurfaceResult hinged = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  p.navierContours = false;
  const TensionSurfaceResult free = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  REQUIRE(hinged.stats.freeNodes > 0);
  CHECK(hinged.input.nodes == free.input.nodes);
  CHECK(hinged.input.depth != free.input.depth);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), free.input.depth.begin()));
}

// #195: the original-TIN reference contract is opt-in; turning it on changes the solve, never the originals.
LL_TEST(tension_surface_reference_from_originals_is_opt_in)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  CHECK(!p.referenceFromOriginals);
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  const TensionSurfaceResult proposal = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  p.referenceFromOriginals = true;
  const TensionSurfaceResult originals = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  REQUIRE(originals.stats.freeNodes > 0);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), originals.input.depth.begin()));
  CHECK(originals.stats.coplanarFreeNodes + originals.stats.nonP1FreeNodes <= originals.stats.freeNodes);
  CHECK(proposal.input.nodes == originals.input.nodes);
}

LL_TEST(tension_surface_p1_p2_p3_p8_p10_promoted_defaults)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p; // promoted #159 defaults: P1 + P2/P10 + P3 + P8
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  CHECK(p.navierContours);
  CHECK(p.adaptiveDepthPower);
  CHECK(p.fcNormalWeight > 0.0);
  CHECK(p.planCurvGain < 0.0);
  CHECK(p.anisoGain > 0.0);

  const TensionSurfaceResult a = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  const TensionSurfaceResult b = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  REQUIRE(a.stats.freeNodes > 0);
  CHECK(a.stats.usedDepthPower >= 1.0 && a.stats.usedDepthPower <= 1.7);
  CHECK(a.input.nodes == b.input.nodes);
  CHECK(a.input.depth == b.input.depth);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), a.input.depth.begin()));
}

// #210: AMLE runs after the tension solve, so `--tension-amle` is live at the default PCG cap instead of
// being overwritten by the PCG convergence to the same tensioned-spline solution.
LL_TEST(tension_surface_amle_iters_changes_solution_on_fixture)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  const TensionSurfaceResult plain = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  p.amleIters = 20;
  const TensionSurfaceResult amle = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);

  REQUIRE(plain.stats.freeNodes > 0);
  CHECK(plain.input.nodes == amle.input.nodes); // AMLE moves free heights only
  CHECK(plain.input.depth != amle.input.depth);
  CHECK(std::equal(in.nodes.begin(), in.nodes.end(), amle.input.nodes.begin()));
  CHECK(std::equal(in.depth.begin(), in.depth.end(), amle.input.depth.begin()));
  const CdtLegality legal = cdtLegality(amle.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}

// #288: the patches add no top and no bottom that anybody could see: a charted depth is told to 0.1 m.
LL_TEST(tension_surface_curved_faces_add_no_top_or_bottom_past_a_millimetre)
{
  constexpr double kNewExtremumM = 0.001;
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, SurfaceParams{});
  REQUIRE(!s.tin.slope.empty());
  std::printf("    faces with a new top or bottom: %d, the worst %.6f m\n", s.tensionStats.curvedExtremaLeft,
              s.tensionStats.curvedExtremaWorstM);
  CHECK(s.tensionStats.curvedExtremaWorstM <= kNewExtremumM);
}

LL_TEST(tension_surface_p4_harbour_quay_wall_berth)
{
  // Synthetic harbour berth: quay wall at y=0 separates shallow back (0 m) from dredged berth (12 m) & outer (15 m).
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  chart.walls.push_back(Wall{{{0, 0}, {100, 0}, {200, 0}, {300, 0}, {400, 0}}, WallType::Quay});
  chart.contours.push_back(Contour{
      0.0,
      {{{0, -100}, {100, -100}}, {{100, -100}, {200, -100}}, {{200, -100}, {300, -100}}, {{300, -100}, {400, -100}}}});
  chart.contours.push_back(Contour{
      15.0, {{{0, 300}, {100, 300}}, {{100, 300}, {200, 300}}, {{200, 300}, {300, 300}}, {{300, 300}, {400, 300}}}});
  chart.soundings.push_back(Sounding{{100, 20}, 12.0});
  chart.soundings.push_back(Sounding{{200, 20}, 12.0});
  chart.soundings.push_back(Sounding{{300, 20}, 12.0});
  chart.soundings.push_back(Sounding{{200, -50}, 0.0});
  chart.depare.push_back(DeparePolygon{
      12.0, 12.0, {{{0, 0}, {400, 0}}, {{400, 0}, {400, 80}}, {{400, 80}, {0, 80}}, {{0, 80}, {0, 0}}}, true});

  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.minSpacingM = 25.0;
  p.maxSpacingM = 60.0;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  const TensionSurfaceResult r = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  REQUIRE(r.stats.freeNodes > 0);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), r.input.depth.begin()));
  const CdtLegality legal = cdtLegality(r.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.missingConstraints == 0);
  // Berth free nodes inside [0..400] x [10..70] must hold deep berth depth (>= 10 m) right up to quay wall.
  int berthNodes = 0;
  double minBerthZ = 1e9;
  for (std::size_t i = static_cast<std::size_t>(r.stats.fixedNodes); i < r.input.nodes.size(); ++i)
  {
    const Point pt = r.input.nodes[i];
    if (pt.x > 50 && pt.x < 350 && pt.y > 10 && pt.y < 70)
    {
      ++berthNodes;
      minBerthZ = std::min(minBerthZ, r.input.depth[i]);
    }
  }
  CHECK(berthNodes > 0);
  CHECK(minBerthZ >= 10.0);
  int relaxedFeet = 0;
  for (std::size_t i = 0; i < r.tin.quayFeet.size(); ++i)
    if (inferredQuayFoot(r.tin.quayFeet[i]))
    {
      CHECK(i >= static_cast<std::size_t>(r.stats.fixedNodes));
      ++relaxedFeet;
    }
  CHECK(relaxedFeet > 0);
  const Dcel mesh = buildDcel(r.tin.ct);
  for (const int offset : {2, 6, 10})
  {
    const Point sample{150, offset};
    const int face = locateFace(mesh, sample, 0);
    REQUIRE(face >= 0);
    const double depth = baryDepth(r.tin, face, sample);
    std::printf("    berth at %d m: %.3f m\n", offset, depth);
    CHECK(depth >= 12.0 - 1e-9);
  }
}

namespace
{

SparseChart twoSidedQuay(bool knownSouth)
{
  SparseChart chart;
  chart.walls.push_back({{{0, 0}, {100, 0}, {200, 0}}, WallType::Quay, 4.0});
  chart.contours.push_back({12.0, {{{0, 80}, {200, 80}}}});
  chart.contours.push_back({7.0, {{{0, -80}, {200, -80}}}});
  chart.depare.push_back(
      {12.0, 12.0, {{{0, 0}, {200, 0}}, {{200, 0}, {200, 80}}, {{200, 80}, {0, 80}}, {{0, 80}, {0, 0}}}, true});
  if (knownSouth)
    chart.depare.push_back(
        {7.0, 7.0, {{{0, -80}, {200, -80}}, {{200, -80}, {200, 0}}, {{200, 0}, {0, 0}}, {{0, 0}, {0, -80}}}, true});
  return chart;
}

std::optional<double> atSurface(const TinField &tin, Point p) { return sampleDepth(tin, buildDcel(tin.ct), p, 0); }

} // namespace

LL_TEST(tension_surface_two_sided_quay_is_a_route_barrier)
{
  const SparseChart chart = twoSidedQuay(true);
  routing::PassabilityParams vessel;
  vessel.draftM = 1.0;
  const auto field = routing::appraiseChart(chart, routing::AppraisalMode::Advisory, vessel);
  const auto north = atSurface(field.tin, {50, 2});
  const auto south = atSurface(field.tin, {50, -2});
  REQUIRE(north && south);
  CHECK(std::abs(*north - 12.0) < 1e-6);
  CHECK(std::abs(*south - 7.0) < 1e-6);

  int wetSides = 0;
  for (const QuayPanel &side : field.tin.quayPanels)
  {
    CHECK(side.topDepth == -4.0);
    CHECK(field.faces[side.face].water);
    CHECK(field.faces[side.face].status == routing::PassabilityStatus::Caution);
    ++wetSides;
  }
  CHECK(wetSides == 4);
  const auto path = routing::planRoute(field, {}, {50.0, 2.0, 50.0, -2.0});
  CHECK(!path.found);
}

LL_TEST(tension_surface_quay_keeps_charted_contacts_and_masks_unknown_depth)
{
  SparseChart chart = twoSidedQuay(false);
  chart.soundings.push_back({{100, 0}, 6.0});
  chart.contours.push_back({5.0, {{{0, 0}, {0, 60}}}});
  const SurfaceBuild built = buildSurface(chart, surface::kDefaultSurfaceMethod, SurfaceParams{});
  CHECK(!atSurface(built.tin, {150, -2}));
  CHECK(atSurface(built.tin, {50, 2}).has_value());
  CHECK(originalNodeDrift(built, chart).maxZ == 0.0);
  const auto pinned = [&](Point point, double depth)
  {
    int used = 0;
    for (const QuayPanel &side : built.tin.quayPanels)
      for (int v : {side.a, side.b})
        if (built.tin.ct.mesh.vertices[v] == point)
        {
          CHECK(built.tin.depth[v] == depth);
          CHECK(built.tin.quayFeet[v] == QuayFoot::Charted);
          ++used;
        }
    CHECK(used > 0);
  };
  pinned({100, 0}, 6.0);
  pinned({0, 0}, 5.0);

  TinField skin = drawTin(built.tin, {.undrawn = &built.landMask}).tin;
  addQuaySkin(skin);
  CHECK(std::count(skin.quayFeet.begin(), skin.quayFeet.end(), QuayFoot::Unknown) == 0);
  int vertical = 0;
  for (const Triangle &t : skin.ct.mesh.triangles)
  {
    const auto &vertices = skin.ct.mesh.vertices;
    if (orient2d(vertices[t.a], vertices[t.b], vertices[t.c]) == 0)
    {
      CHECK(vertices[t.a].y == 0 && vertices[t.b].y == 0 && vertices[t.c].y == 0);
      CHECK(std::min({skin.depth[t.a], skin.depth[t.b], skin.depth[t.c]}) == -4.0);
      ++vertical;
    }
  }
  CHECK(vertical > 0);
}

LL_TEST(tension_surface_p5_p6_p7_opt_in_geomorph_guidance)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.maxFreeNodes = 1000;
  p.odtIters = 1;
  p.harmonicWarmIters = 30;
  p.pcgIters = 60;
  p.bankWeight = 1.0;
  p.thalwegWeight = 1.0;
  const TensionSurfaceResult r = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  REQUIRE(r.stats.freeNodes > 0);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), r.input.depth.begin()));
  const CdtLegality legal = cdtLegality(r.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}

LL_TEST(tension_surface_p9_river_bend_opposite_sign_to_p3)
{
  // Synthetic curved river bend: concave shallow bank (10 m) wrapping around deeper channel (30 m), with 0 m outer.
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  // Inner (shallow=0m), middle (10m, curved concave toward deep y>0), deep (30m)
  chart.contours.push_back(Contour{
      0.0,
      {{{0, -120}, {100, -150}}, {{100, -150}, {200, -180}}, {{200, -180}, {300, -150}}, {{300, -150}, {400, -120}}}});
  chart.contours.push_back(Contour{
      10.0, {{{0, 0}, {100, -40}}, {{100, -40}, {200, -60}}, {{200, -60}, {300, -40}}, {{300, -40}, {400, 0}}}});
  chart.contours.push_back(Contour{
      30.0, {{{0, 200}, {100, 200}}, {{100, 200}, {200, 200}}, {{200, 200}, {300, 200}}, {{300, 200}, {400, 200}}}});

  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams pCoast; // P3 open-coast wave refraction: concave bay gentler
  pCoast.minSpacingM = 30.0;
  pCoast.maxSpacingM = 60.0;
  pCoast.odtIters = 1;
  pCoast.harmonicWarmIters = 40;
  pCoast.pcgIters = 80;
  pCoast.adaptiveDepthPower = false;
  pCoast.planCurvGain = -0.5;

  TensionSurfaceParams pRiver = pCoast; // P9 fluvial cut-bank: concave outer bank steeper (deeper near bank)
  pRiver.planCurvGain = +0.5;

  const TensionSurfaceResult rCoast = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), pCoast);
  const TensionSurfaceResult rRiver = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), pRiver);
  REQUIRE(rCoast.input.nodes == rRiver.input.nodes);

  // Near the concave bend apex (x in [140..260], y in [-50..80]), river cut-bank must be deeper than open-coast bay.
  double sumCoast = 0.0, sumRiver = 0.0;
  int nApex = 0;
  for (std::size_t i = static_cast<std::size_t>(rCoast.stats.fixedNodes); i < rCoast.input.nodes.size(); ++i)
  {
    const Point pt = rCoast.input.nodes[i];
    if (pt.x >= 140 && pt.x <= 260 && pt.y >= -50 && pt.y <= 80)
    {
      sumCoast += rCoast.input.depth[i];
      sumRiver += rRiver.input.depth[i];
      ++nApex;
    }
  }
  REQUIRE(nApex > 0);
  CHECK(sumRiver > sumCoast);
}

// #230: a sloping plane is no bend, whatever the angles of the mesh. Weights that lose that see a false bend and dent
// single vertices.
LL_TEST(tension_surface_keeps_a_sloping_plane)
{
  constexpr double kSlope = 0.1;
  SparseChart chart;
  chart.scaleX = chart.scaleY = 100.0;
  for (int k = 0; k <= 4; ++k) // straight isobaths at 10, 20 .. 50 m with uneven vertices
  {
    const int x = 10000 * (k + 1);
    Contour c{kSlope * 100.0 * (k + 1), {}};
    for (int y = 0, i = 0; y < 60000; ++i)
    {
      const int next = std::min(60000, y + 1500 + 1700 * ((i * 7 + k * 3) % 5));
      c.segments.push_back({{x, y}, {x, next}});
      y = next;
    }
    chart.contours.push_back(c);
  }
  for (int i = 0; i < 60; ++i)
  {
    const Point p{11000 + (i * 7919) % 38000, 1000 + (i * 15485) % 58000};
    if (p.x % 10000 > 300)
    {
      chart.soundings.push_back(Sounding{p, kSlope * p.x / 100.0});
    }
  }
  const CdtInput in = cdtInputFromChart(chart);
  const TinField baseTin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  TensionSurfaceParams p;
  REQUIRE(p.anisoGain > 0.0);
  p.fcNormalWeight = 0.0; // the slope springs are another matter
  const TensionSurfaceResult r = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  double worst = 0.0;
  int inside = 0;
  for (std::size_t i = static_cast<std::size_t>(r.stats.fixedNodes); i < r.input.nodes.size(); ++i)
  {
    const Point n = r.input.nodes[i];
    if (n.y > 10000 && n.y < 50000) // away from the edge of the data (#294)
    {
      ++inside;
      worst = std::max(worst, std::abs(r.input.depth[i] - kSlope * n.x / 100.0));
    }
  }
  REQUIRE(inside > 100);
  CHECK(worst < 0.05); // 0.70 m with the old weights; what is left comes from the edge of the data
}

// #230, a guard that held before it too: no moat round an islet. A ring of deeper water would have a deepest vertex of
// its own.
// #298: a steep strip beside a plain. The spring at the 5 m isobath knows the slope there, which is almost flat;
// carried across the strip it pressed the slope between the shore and 5 m down to 5 m.
LL_TEST(tension_surface_slope_at_a_line_does_not_press_down_the_strip_beside_it)
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 100.0;
  const std::vector<std::pair<int, double>> lines = {{0, 0.0}, {3000, 5.0}, {40000, 6.0}};
  for (const auto &[x, depth] : lines)
  {
    Contour c{depth, {}};
    for (int y = 0; y < 60000; y += 3000)
    {
      c.segments.push_back({{x, y}, {x, y + 3000}});
    }
    chart.contours.push_back(c);
  }
  const CdtInput in = cdtInputFromChart(chart);
  const TinField baseTin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const ChartForms forms = classifyChart(baseTin, chart);
  TensionSurfaceParams p;
  REQUIRE(p.fcNormalWeight > 0.0);
  const TensionSurfaceResult sprung = buildTensionSurface(baseTin, in, chart, forms, p);
  p.fcNormalWeight = 0.0;
  const TensionSurfaceResult spline = buildTensionSurface(baseTin, in, chart, forms, p);
  REQUIRE(sprung.input.nodes == spline.input.nodes);
  double pressed = -1e9;
  int inside = 0;
  for (std::size_t i = static_cast<std::size_t>(sprung.stats.fixedNodes); i < sprung.input.nodes.size(); ++i)
  {
    const Point n = sprung.input.nodes[i];
    if (n.x > 0 && n.x < 3000 && n.y > 10000 && n.y < 50000) // away from the edge of the data (#294)
    {
      ++inside;
      pressed = std::max(pressed, sprung.input.depth[i] - spline.input.depth[i]);
    }
  }
  REQUIRE(inside > 10);
  CHECK(pressed < 0.05); // 0.62 m with the slope of the line carried across
}

// #230: no moat round an islet. A ring of deeper water would have a deepest vertex of its own.
LL_TEST(tension_surface_digs_no_moat_round_an_islet)
{
  const auto ring = [](const std::vector<Point> &p)
  {
    std::vector<Segment> out;
    for (std::size_t i = 0; i < p.size(); ++i)
    {
      out.push_back({p[i], p[(i + 1) % p.size()]});
    }
    return out;
  };
  SparseChart chart;
  chart.scaleX = chart.scaleY = 100.0;
  const std::vector<Point> shore = {{-1500, -400}, {-300, -1100}, {1400, -900}, {1700, 300}, {500, 700}, {-900, 1200}};
  chart.land = {LandArea{ring(shore)}};
  chart.contours.push_back(Contour{0.0, ring(shore)});
  chart.contours.push_back(
      Contour{5.0, ring({{-5000, -3500}, {1000, -3800}, {6000, -4200}, {7000, 2500}, {1500, 5200}, {-5500, 4000}})});
  chart.contours.push_back(Contour{10.0, ring({{-15000, -15000}, {15000, -15000}, {15000, 15000}, {-15000, 15000}})});
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, SurfaceParams{});
  std::vector<double> deepestBeside(s.tin.depth.size(), -1.0);
  for (std::size_t f = 0; f < s.tin.ct.mesh.triangles.size(); ++f)
  {
    const Triangle &t = s.tin.ct.mesh.triangles[f];
    for (const auto &[one, other] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      deepestBeside[one] = std::max(deepestBeside[one], s.tin.depth[other]);
      deepestBeside[other] = std::max(deepestBeside[other], s.tin.depth[one]);
    }
  }
  REQUIRE(static_cast<int>(s.tin.depth.size()) > s.originalNodeCount + 50);
  for (std::size_t i = static_cast<std::size_t>(s.originalNodeCount); i < s.tin.depth.size(); ++i)
  {
    CHECK(s.tin.depth[i] <= deepestBeside[i] + 1e-6);
  }
}

// #300: an isobath that runs into the shore does not hold a slope as if it were a line of one depth.
LL_TEST(tension_surface_holds_no_side_with_two_depths)
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  const Point meeting{0, 0};
  chart.contours.push_back(Contour{0.0, {{{-300, 40}, meeting}, {meeting, {150, 0}}, {{150, 0}, {300, 20}}}});
  chart.contours.push_back(Contour{5.0, {{meeting, {120, -40}}, {{120, -40}, {300, -90}}}});
  chart.contours.push_back(Contour{10.0, {{{-300, -200}, {0, -210}}, {{0, -210}, {300, -200}}}});
  const CdtInput in = cdtInputFromChart(chart);
  const auto sloped = [](const CdtInput &x)
  {
    return std::count_if(x.constraints.begin(), x.constraints.end(),
                         [&x](const ConstraintSegment &c) { return x.depth[c.u] != x.depth[c.v]; });
  };
  REQUIRE(sloped(in) == 1);
  const TinField baseTin = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const TensionSurfaceResult r =
      buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), TensionSurfaceParams{});
  CHECK(sloped(r.input) == 0);
  CHECK(std::equal(in.nodes.begin(), in.nodes.end(), r.input.nodes.begin()));
  CHECK(std::equal(in.depth.begin(), in.depth.end(), r.input.depth.begin()));
}

LL_TEST(tension_surface_flat_face_at_contour_level_does_not_spike)
{
  // Regression: a free vertex seeded inside a flat 20 m bay face (zP1 == 20.0) surrounded by deeper water
  // must not be hard-clamped to the shallow [10, 20] strip as a frozen pyramid spike.
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  chart.contours.push_back(
      Contour{10.0, {{{0, -100}, {100, -100}}, {{100, -100}, {200, -100}}, {{200, -100}, {300, -100}}}});
  chart.contours.push_back(
      Contour{20.0, {{{0, 0}, {100, 0}}, {{100, 0}, {150, -40}}, {{150, -40}, {200, 0}}, {{200, 0}, {300, 0}}}});
  chart.contours.push_back(Contour{50.0, {{{0, 200}, {100, 200}}, {{100, 200}, {200, 200}}, {{200, 200}, {300, 200}}}});
  chart.soundings.push_back(Sounding{{150, 40}, 32.0});

  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.minSpacingM = 12.0;
  p.maxSpacingM = 20.0;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  const TensionSurfaceResult r = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  REQUIRE(r.stats.freeNodes > 0);

  // Free vertices inside the flat 20 m bay mouth (x in [110..190], y in [-35..0]) must deepen > 20.5 m.
  int bayNodes = 0;
  double maxBayZ = 0.0;
  for (std::size_t i = static_cast<std::size_t>(r.stats.fixedNodes); i < r.input.nodes.size(); ++i)
  {
    const Point pt = r.input.nodes[i];
    if (pt.x >= 110 && pt.x <= 190 && pt.y >= -35 && pt.y <= 0)
    {
      ++bayNodes;
      maxBayZ = std::max(maxBayZ, r.input.depth[i]);
    }
  }
  REQUIRE(bayNodes > 0);
  CHECK(maxBayZ > 20.5);
}

LL_TEST(tension_recompute_crop_keeps_segment_crossing_box)
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  const Segment crossing{{-10, 5}, {10, 5}};
  const Segment outside{{20, 5}, {30, 5}};
  chart.contours.push_back(Contour{10.0, {crossing, outside}});

  const SparseChart cropped = cropChart(chart, 0.0, 0.0, 5.0, 10.0);
  REQUIRE(cropped.contours.size() == 1);
  REQUIRE(cropped.contours[0].segments.size() == 1);
  CHECK(cropped.contours[0].segments[0].a == crossing.a);
  CHECK(cropped.contours[0].segments[0].b == crossing.b);
}

LL_TEST(tension_recompute_cache_keys_mesh_shape_params)
{
  TensionRecomputeRequest req;
  req.chartPath = std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart";
  req.params.odtIters = 1;
  req.params.cellsPerSpacing = 2.0; // #288: the cells follow the spacing of the soundings, not a density factor

  TensionRecomputeSession session;
  const RecomputeOutput coarse1 = session.recompute(req);
  req.params.cellsPerSpacing = 4.0;
  const RecomputeOutput fine = session.recompute(req);
  req.params.cellsPerSpacing = 2.0;
  const RecomputeOutput coarse2 = session.recompute(req);

  CHECK(coarse1.metrics.freeNodes == coarse2.metrics.freeNodes);
  CHECK(coarse1.metrics.freeNodes != fine.metrics.freeNodes);
}

LL_TEST(tension_surface_odt_cache_matches_full_build)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(ct, in.depth);

  TensionSurfaceParams p1;
  p1.tensionScale = 2.5;
  p1.anisoGain = 1.0;
  TensionSurfaceParams p2 = p1;
  p2.tensionScale = 5.0;
  p2.planCurvGain = 0.5;
  p2.fcNormalWeight = 2.0;

  const TensionOdtCache cache = prepareTensionMesh(baseTin, in, chart, classifyChart(baseTin, chart), p1);
  const TensionSurfaceResult fromCache1 = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p1);
  const TensionSurfaceResult direct1 = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p1);
  REQUIRE(fromCache1.input.nodes == direct1.input.nodes);
  REQUIRE(fromCache1.input.depth == direct1.input.depth);

  const TensionSurfaceResult fromCache2 = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p2);
  const TensionSurfaceResult direct2 = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p2);
  REQUIRE(fromCache2.input.nodes == direct2.input.nodes);
  REQUIRE(fromCache2.input.depth == direct2.input.depth);
}

LL_TEST(tension_recompute_exact_originals_and_deterministic)
{
  const std::string chartPath = std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart";
  const SparseChart full = readChart(chartPath);
  const Quantizer q(full.scaleX, full.scaleY, full.originX, full.originY);
  REQUIRE(!full.contours.empty() && !full.contours[0].segments.empty());
  const Point p0 = full.contours[0].segments[0].a;
  const double wx = q.toWorldX(p0.x);
  const double wy = q.toWorldY(p0.y);
  const SparseChart cropped = cropChart(full, wx - 1e6, wy - 1e6, wx + 1e6, wy + 1e6);
  CHECK(cropped.contours.size() == full.contours.size());
  CHECK(cropped.soundings.size() == full.soundings.size());

  TensionRecomputeSession session;
  TensionRecomputeRequest req;
  req.chartPath = chartPath;
  req.params.tensionScale = 3.0;
  req.params.anisoGain = 1.5;

  const RecomputeOutput r1 = session.recompute(req);
  const RecomputeOutput r2 = session.recompute(req);
  CHECK(r1.maxOriginalDiffM == 0.0);
  CHECK(r2.maxOriginalDiffM == 0.0);
  CHECK(!r1.scene.surfaces.empty());
  CHECK(r1.scene.surfaces[0].name == "tension/live");
  CHECK(r1.metrics.originalNodes > 0);
  CHECK(r1.metrics.freeNodes > 0);

  RecomputeOutput r1Deterministic = r1;
  RecomputeOutput r2Deterministic = r2;
  r1Deterministic.metrics.wallMs = 0.0;
  r2Deterministic.metrics.wallMs = 0.0;
  std::ostringstream s1, s2;
  writeRecomputeJson(r1Deterministic, s1);
  writeRecomputeJson(r2Deterministic, s2);
  CHECK(s1.str() == s2.str());
}

LL_TEST(tension_recompute_crop_preserves_crossing_features_without_clipping)
{
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  chart.contours.push_back(Contour{10.0, {Segment{{-5, 5}, {5, 5}}, Segment{{30, 5}, {40, 5}}}});
  chart.soundings.push_back(Sounding{{2, 2}, 12.0});
  chart.soundings.push_back(Sounding{{30, 30}, 12.0});
  chart.walls.push_back(Wall{{Point{-5, 5}, Point{5, 5}, Point{15, 5}, Point{25, 5}}});
  chart.depare.push_back(DeparePolygon{5.0, 20.0, {Segment{{-2, -2}, {2, 2}}, Segment{{2, 2}, {2, -2}}}});
  chart.land.push_back(LandArea{{Segment{Point{30, 30}, Point{35, 30}}}});

  const SparseChart cropped = cropChart(chart, 0.0, 0.0, 10.0, 10.0);
  REQUIRE(cropped.contours.size() == 1);
  CHECK(cropped.contours[0].segments.size() == 1);
  CHECK(cropped.contours[0].segments[0].a.x == -5);
  CHECK(cropped.contours[0].segments[0].a.y == 5); // selection preserves original endpoints
  CHECK(cropped.soundings.size() == 1);
  CHECK(cropped.soundings[0].pos.x == 2);
  CHECK(cropped.soundings[0].pos.y == 2);
  REQUIRE(cropped.walls.size() == 1);
  CHECK(cropped.walls[0].line == std::vector<Point>({Point{-5, 5}, Point{5, 5}, Point{15, 5}}));
  REQUIRE(cropped.depare.size() == 1);
  CHECK(cropped.depare[0].zmin == 5.0);
  CHECK(cropped.land.empty());
}

LL_TEST(tension_recompute_presets_are_stable_and_unknown_presets_are_rejected)
{
  const std::vector<RecomputePreset> &presets = recomputePresets();
  REQUIRE(!presets.empty());
  CHECK(findRecomputePreset("us5ny1cm").has_value());
  CHECK(findRecomputePreset("us5ny1cm")->label == "US5NY1CM harbour");
  CHECK(!findRecomputePreset("no-such-preset").has_value());

  TensionRecomputeSession session;
  TensionRecomputeRequest req;
  req.preset = "no-such-preset";
  bool rejected = false;
  try
  {
    (void)session.recompute(req);
  }
  catch (const std::runtime_error &)
  {
    rejected = true;
  }
  CHECK(rejected);
}

LL_TEST(tension_recompute_holdout_populates_comparison_metrics)
{
  TensionRecomputeRequest req;
  req.chartPath = std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart";
  req.holdoutLevel = 18.2;
  req.params.densityFactor = 1.0;
  req.params.minSpacingM = 80.0;
  req.params.maxSpacingM = 220.0;
  req.params.maxFreeNodes = 1200;
  req.params.odtIters = 1;
  req.params.harmonicWarmIters = 30;
  req.params.pcgIters = 60;

  TensionRecomputeSession session;
  const RecomputeOutput out = session.recompute(req);
  CHECK(out.metrics.hasHoldout);
  CHECK(out.metrics.holdoutLevel == 18.2);
  CHECK(std::isfinite(out.metrics.reconMeanM));
  CHECK(std::isfinite(out.metrics.refMeanM));
  CHECK(std::isfinite(out.metrics.p95M));
  CHECK(out.metrics.reconMeanM >= 0.0);
  CHECK(out.metrics.refMeanM >= 0.0);
  CHECK(out.maxOriginalDiffM == 0.0);

  bool sawTruth = false, sawNaiveIso = false, sawSynthetic = false;
  for (const auto &prim : out.scene.prims)
  {
    sawTruth = sawTruth || prim.layer == "truth/holdout";
    sawNaiveIso = sawNaiveIso || prim.layer == "naive/isobath";
    sawSynthetic = sawSynthetic || prim.layer == "synthetic/live" || prim.layer == "synthetic/assumed";
  }
  CHECK(sawTruth);
  CHECK(sawNaiveIso);
  CHECK(sawSynthetic);
}

// #204 side finding: the DIAG pcg ratio divided by a clamped ||b||, so a converged rN on a solve with no
// right-hand side (fcNormalWeight = 0) printed 1e+290. The ratio must be declared absent instead.
LL_TEST(tension_pcg_relative_residual_is_undefined_without_a_rhs)
{
  CHECK(!pcgRelativeResidual(3.90958e-09, 0.0).has_value());
  CHECK(!pcgRelativeResidual(3.90958e-09, -1.0).has_value());
  CHECK(!pcgRelativeResidual(1.0, std::numeric_limits<double>::quiet_NaN()).has_value());

  const std::optional<double> converged = pcgRelativeResidual(1e-10, 1.0);
  REQUIRE(converged.has_value());
  CHECK(std::abs(*converged - 1e-10) < 1e-18);

  const std::optional<double> divergent = pcgRelativeResidual(1.0, 1e-4);
  REQUIRE(divergent.has_value());
  CHECK(std::abs(*divergent - 1e4) < 1e-6);
}

namespace
{
// Max |z - level| over the free nodes within radiusM of any of the given world points.
double maxDeviationNear(const TensionSurfaceResult &r, const std::vector<Point> &pins, double level, double radiusM)
{
  double worst = 0.0;
  for (std::size_t i = static_cast<std::size_t>(r.stats.fixedNodes); i < r.input.nodes.size(); ++i)
  {
    for (const Point &pin : pins)
    {
      if (std::hypot(static_cast<double>(r.input.nodes[i].x - pin.x),
                     static_cast<double>(r.input.nodes[i].y - pin.y)) <= radiusM)
      {
        worst = std::max(worst, std::abs(r.input.depth[i] - level));
      }
    }
  }
  return worst;
}
} // namespace

// #204: the flat-sounding tension field is opt-in. Off, the solve is untouched; on, a charted sounding whose
// own data patch is flat gets a stronger harmonic term inside its own data spacing, so the surface there
// cannot swing across the sounding's depth the way the plain biharmonic solve does. A sounding next to a
// rung (its patch is a slope) keeps the unchanged operator.
LL_TEST(tension_surface_flat_sounding_tension_is_opt_in_and_harmonises_a_plateau)
{
  // A sounded plateau: two 12.50 m soundings 800 m apart in the middle of a 6 km wide 5-20 m strip, with
  // the only relief on the strip rungs and one sounding right beside the 20 m rung (a slope patch).
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  chart.contours.push_back(Contour{5.0, {{{-3000, -3000}, {0, -3000}}, {{0, -3000}, {3000, -3000}}}});
  chart.contours.push_back(Contour{20.0, {{{-3000, 3000}, {0, 3000}}, {{0, 3000}, {3000, 3000}}}});
  const Point pinA{400, 0};
  const Point pinB{1200, 0};
  chart.soundings.push_back(Sounding{pinA, 12.5});
  chart.soundings.push_back(Sounding{pinB, 12.5});
  chart.soundings.push_back(Sounding{{0, 2900}, 19.0}); // beside the 20 m rung: a slope patch
  chart.soundings.push_back(Sounding{{2400, -1200}, 12.6});

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  p.minSpacingM = 60.0;
  p.maxSpacingM = 120.0;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 200;
  p.adaptiveDepthPower = false;
  const TensionSurfaceResult off = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  REQUIRE(off.stats.freeNodes > 0);
  CHECK(off.stats.flatSoundingPins == 0);
  CHECK(off.stats.flatSoundingNodes == 0);

  p.flatSoundingTension = 100.0;
  const TensionSurfaceResult on = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  CHECK(on.stats.flatSoundingPins >= 2);      // the plateau soundings
  CHECK(on.stats.flatSoundingSlopePins >= 1); // the 19 m sounding beside the rung keeps the plain operator
  CHECK(on.stats.flatSoundingNodes > 0);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), on.input.depth.begin()));
  CHECK(off.input.nodes == on.input.nodes); // topology unchanged, only the solved heights move
  const CdtLegality legal = cdtLegality(on.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);

  const std::vector<Point> pins{pinA, pinB};
  const double offDev = maxDeviationNear(off, pins, 12.5, 800.0);
  const double onDev = maxDeviationNear(on, pins, 12.5, 800.0);
  CHECK(onDev < offDev);

  // Determinism: the same settings give a byte-identical height vector.
  const TensionSurfaceResult again = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), p);
  CHECK(on.input.depth == again.input.depth);
}

// #213: per-vertex tension length is opt-in (default off), deterministic, and its bracket-strip width is
// read from the original chart TIN P1 depth, never from the solved reconstruction or the proposal heights.
LL_TEST(tension_surface_scale_field_is_opt_in_deterministic_and_answer_free)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  CHECK(!p.tensionScaleField);
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  const TensionOdtCache cache = prepareTensionMesh(baseTin, in, chart, classifyChart(baseTin, chart), p);
  const TensionSurfaceResult off = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p);
  CHECK(off.stats.tensionFieldFallbackNodes == 0); // #288: off, the lengths come from the spacing of the soundings

  p.tensionScaleField = true;
  p.tensionFieldC = 0.07;
  const TensionSurfaceResult on = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p);
  REQUIRE(on.stats.freeNodes > 0);
  CHECK(on.stats.tensionFieldNodes > 0);
  CHECK(on.stats.tensionFieldMedianM != off.stats.tensionFieldMedianM);
  CHECK(on.input.depth != off.input.depth);
  CHECK(on.stats.tensionFieldMinM > 0.0);
  CHECK(on.stats.tensionFieldMinM <= on.stats.tensionFieldMedianM);
  CHECK(on.stats.tensionFieldMedianM <= on.stats.tensionFieldMaxM);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), on.input.depth.begin()));
  const CdtLegality legal = cdtLegality(on.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);

  const TensionSurfaceResult again = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p);
  CHECK(on.input.depth == again.input.depth);
  CHECK(on.stats.tensionFieldMedianM == again.stats.tensionFieldMedianM);

  p.tensionFieldC = 0.09;
  const TensionSurfaceResult wider = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p);
  CHECK(wider.input.nodes == on.input.nodes);
  CHECK(wider.input.depth != on.input.depth);

  // Changing only the free-node proposal heights (a reconstruction-side quantity) must not move the chart
  // field w(x). The field is computed from baseTin P1 at the node, so its min/median/max stay identical.
  p.tensionFieldC = 0.07;
  TensionOdtCache mutated = cache;
  for (std::size_t i = static_cast<std::size_t>(cache.fixedNodes); i < mutated.input.depth.size(); ++i)
  {
    mutated.input.depth[i] += 2.0;
  }
  const TensionSurfaceResult shifted = solveTensionSurface(mutated, baseTin, chart, classifyChart(baseTin, chart), p);
  CHECK(shifted.stats.tensionFieldNodes == on.stats.tensionFieldNodes);
  CHECK(shifted.stats.tensionFieldMinM == on.stats.tensionFieldMinM);
  CHECK(shifted.stats.tensionFieldMedianM == on.stats.tensionFieldMedianM);
  CHECK(shifted.stats.tensionFieldMaxM == on.stats.tensionFieldMaxM);
}

// #212: the bracket-deviation bound is opt-in, leaves originals exact, and keeps every free node with a
// chart bracket inside half its bracketing rung interval of the original-chart TIN P1 height.
LL_TEST(tension_surface_bracket_deviation_is_opt_in_and_bounds_departure)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams p;
  CHECK(!p.bracketDeviation);
  p.maxFreeNodes = 1200;
  p.odtIters = 1;
  p.harmonicWarmIters = 40;
  p.pcgIters = 80;
  const TensionOdtCache cache = prepareTensionMesh(baseTin, in, chart, classifyChart(baseTin, chart), p);
  const TensionSurfaceResult off = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p);
  CHECK(off.stats.bracketDeviationClamped == 0);

  p.bracketDeviation = true;
  const TensionSurfaceResult on = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p);
  REQUIRE(on.stats.freeNodes > 0);
  CHECK(on.stats.bracketDeviationClamped > 0);
  CHECK(off.input.depth != on.input.depth);
  CHECK(std::equal(in.nodes.begin(), in.nodes.end(), on.input.nodes.begin()));
  CHECK(std::equal(in.depth.begin(), in.depth.end(), on.input.depth.begin()));

  const std::vector<double> levels = strip_detail::ladderLevels(chart);
  const Dcel dcel = buildDcel(baseTin.ct);
  int hint = 0;
  int checked = 0;
  for (std::size_t i = static_cast<std::size_t>(on.stats.fixedNodes); i < on.input.depth.size(); ++i)
  {
    const int f = locateFace(dcel, on.input.nodes[i], hint);
    if (f < 0)
      continue;
    hint = f;
    const double zP1 = baryDepth(baseTin, f, on.input.nodes[i]);
    const auto it = std::lower_bound(levels.begin(), levels.end(), zP1);
    double half = 0.0;
    if (it != levels.end() && *it == zP1)
      half = 0.5 * ((it + 1 != levels.end()) ? (*(it + 1) - *it) : (*it - *(it - 1)));
    else if (it != levels.begin() && it != levels.end())
      half = 0.5 * (*it - *(it - 1));
    if (half > 0.0)
    {
      ++checked;
      CHECK(std::abs(on.input.depth[i] - zP1) <= half + 1e-9);
    }
  }
  CHECK(checked > 0);
  const CdtLegality legal = cdtLegality(on.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
  const TensionSurfaceResult again = solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), p);
  CHECK(on.input.depth == again.input.depth);
  CHECK(on.stats.bracketDeviationClamped == again.stats.bracketDeviationClamped);
}

LL_TEST(tension_odt_relocate_free_vertices_deterministic_originals_fixed)
{
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const int origN = static_cast<int>(in.nodes.size());
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);
  const TensionOdtCache seeds =
      prepareTensionMesh(baseTin, in, chart, classifyChart(baseTin, chart), TensionSurfaceParams{});
  CHECK(seeds.freeNodes > 0);
  CdtInput zero = seeds.input;
  odtRelocateFreeVertices(zero, origN, quantizerFromChart(chart), 0);
  CHECK(zero.nodes == seeds.input.nodes);
  CdtInput first = seeds.input;
  CdtInput second = seeds.input;
  const Quantizer q = quantizerFromChart(chart);
  odtRelocateFreeVertices(first, origN, q, 1);
  odtRelocateFreeVertices(second, origN, q, 1);
  CHECK(first.nodes == second.nodes);
  CHECK(first.depth == second.depth);
  bool originalFixed = true;
  for (int i = 0; i < origN; ++i)
  {
    originalFixed = originalFixed && first.nodes[static_cast<std::size_t>(i)] == in.nodes[static_cast<std::size_t>(i)];
  }
  CHECK(originalFixed);
  bool moved = false;
  for (std::size_t i = static_cast<std::size_t>(origN); i < first.nodes.size(); ++i)
  {
    moved = moved || first.nodes[i] != seeds.input.nodes[i];
  }
  CHECK(moved);
  const ConstrainedTriangulation ct = delaunayConstrained(first.nodes, first.constraints);
  const CdtLegality legal = cdtLegality(ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}

LL_TEST(tension_surface_corridor_cap_is_live_and_opt_in)
{
  // #227: a steep isobath package (10 m at y=200, 20 m at y=210, with 30 m soundings 2 m below its
  // base) under a plain strip (5 m at y=150 -> 10 m at y=200, secant 0.1 m/m). The max-over-edge
  // evidence at a 10 m vertex is wall-scale (harmonic ~1.8 m/m), far beyond the plain strip's corridor
  // of 3 x 0.1 m/m; the cap bounds the shallow-side target by that corridor.
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  const auto rung = [](double level, int y)
  {
    Contour c;
    c.level = level;
    for (int x = 0; x <= 400; x += 100)
      c.segments.push_back(Segment{{x, y}, {x + 100, y}});
    return c;
  };
  chart.contours.push_back(rung(5.0, 150));
  chart.contours.push_back(rung(10.0, 200));
  chart.contours.push_back(rung(20.0, 210));
  chart.contours.push_back(rung(30.0, 2100));
  // wall-base soundings just below the 20 m rung: steep deep-side max-edge evidence (10 -> 30 in 2 m)
  chart.soundings.push_back(Sounding{{100, 212}, 30.0});
  chart.soundings.push_back(Sounding{{200, 212}, 30.0});
  chart.soundings.push_back(Sounding{{300, 212}, 30.0});
  // wall-strip soundings keep the wall's own slope readable from the shallow side too
  chart.soundings.push_back(Sounding{{100, 205}, 15.0});
  chart.soundings.push_back(Sounding{{250, 205}, 15.0});
  // the wide plain above (5 m at y=150, 10 m at y=200 -> the strip the wall vertex also feeds)
  chart.soundings.push_back(Sounding{{100, 175}, 7.5});
  chart.soundings.push_back(Sounding{{300, 175}, 7.5});
  // a far plain below keeps the 20..30 strip on its own gentle slope
  chart.soundings.push_back(Sounding{{150, 1200}, 25.0});
  chart.soundings.push_back(Sounding{{250, 1200}, 25.0});

  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams base;
  base.minSpacingM = 20.0;
  base.maxSpacingM = 60.0;
  // Strong FC weight so the (soft) normal prior dominates the band's shape and the cap's effect on
  // the targets is visible end-to-end; the cap value itself is weight-independent.
  base.fcNormalWeight = 200.0;
  base.odtIters = 1;
  base.harmonicWarmIters = 40;
  base.pcgIters = 80;

  TensionSurfaceParams off = base;
  off.normalCorridorCap = false;
  const TensionSurfaceResult roff = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), off);

  TensionSurfaceParams on = base;
  on.normalCorridorCap = true;
  const TensionSurfaceResult ron = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), on);

  // The flag is live and opt-in: with it the cap fires on the wall-against-plain evidence and the
  // solve changes; without it nothing is capped. (The soft FC prior is weak against the pinned rungs
  // in this small fixture, so the cap's effect on the TARGETS is what the test asserts, not the
  // solved band; the product-level effect was measured on real charts, see backlog/glm/227/REPORT.md.)
  CHECK(roff.stats.normalCorridorCapped == 0);
  CHECK(ron.stats.normalCorridorCapped > 0);
  CHECK(ron.input.depth != roff.input.depth);

  // Invariants hold under the opt-in change: originals exact, CDT legal.
  CHECK(std::equal(in.depth.begin(), in.depth.end(), ron.input.depth.begin()));
  const CdtLegality legal = cdtLegality(ron.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}

LL_TEST(tension_surface_empty_pocket_flat_is_opt_in_no_invented_crest)
{
  // #227: a closed 15 m ring inside 10 m water, no sounding and no contour inside it (a charted
  // depression the survey did not floor). The default derivative continuation (project:191) builds a
  // pit floor inside (measured 16.31 m in the fixture, a depth the chart does not show) and the bracket
  // clamp does not stop it because the interior bracket is [15, next rung]; the emptyPocketFlat rule
  // reads the same empty pocket as a plateau at the ring level.
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  const auto rung = [](double level, int y)
  {
    Contour c;
    c.level = level;
    for (int x = 0; x <= 600; x += 100)
      c.segments.push_back(Segment{{x, y}, {x + 100, y}});
    return c;
  };
  // a deep ring in consistently shallower water (a charted depression the soundings do not floor):
  // two 10 m rungs above and below, ambient ~10.5-11
  chart.contours.push_back(rung(10.0, 200));
  chart.contours.push_back(rung(10.0, 600));
  // closed 15 m ring (octagon) centred (300,400), radius ~60; interior empty
  {
    Contour c;
    c.level = 15.0;
    const int dx[8] = {37, 71, 100, 71, -37, -71, -100, -71};
    const int dy[8] = {-71, -100, 0, 100, 71, 100, 0, -71};
    for (int k = 0; k < 8; ++k)
      c.segments.push_back(Segment{{300 + dx[k], 400 + dy[k]}, {300 + dx[(k + 1) % 8], 400 + dy[(k + 1) % 8]}});
    chart.contours.push_back(c);
  }
  // shallower water around the ring, outside it only
  chart.soundings.push_back(Sounding{{100, 300}, 10.5});
  chart.soundings.push_back(Sounding{{500, 300}, 10.5});
  chart.soundings.push_back(Sounding{{100, 500}, 10.5});
  chart.soundings.push_back(Sounding{{500, 500}, 10.5});
  chart.soundings.push_back(Sounding{{200, 480}, 11.0});
  chart.soundings.push_back(Sounding{{420, 320}, 11.0});

  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams base;
  base.minSpacingM = 30.0;
  base.maxSpacingM = 80.0;
  base.odtIters = 1;
  base.harmonicWarmIters = 40;
  base.pcgIters = 600;
  base.closedContourWeight = 1e6; // strong continuation so the dome vs plateau contrast is visible

  TensionSurfaceParams dome = base;
  dome.emptyPocketFlat = false;
  dome.limitExtrema = false; // compare raw dome guidance against emptyPocketFlat (#270 caps the default product)
  const TensionSurfaceResult rdome = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), dome);

  TensionSurfaceParams flat = base;
  flat.emptyPocketFlat = true;
  const TensionSurfaceResult rflat = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), flat);

  // The pocket was detected and guided in both; the flat rule retargeted exactly the guided nodes.
  REQUIRE(rdome.stats.closedContourPockets >= 1);
  REQUIRE(rdome.stats.closedContourNodes > 0);
  CHECK(rflat.stats.emptyPocketFlatNodes == rdome.stats.closedContourNodes);

  // Interior free nodes: on the pit side the default dome invents a floor below the ring level
  // (the bracket clamp does not stop it there); the flat rule holds the plateau at the ring level.
  const auto interior = [&](const TensionSurfaceResult &r)
  {
    double sum = 0.0;
    int cnt = 0;
    for (std::size_t i = static_cast<std::size_t>(r.stats.fixedNodes); i < r.input.nodes.size(); ++i)
    {
      const double dx = static_cast<double>(r.input.nodes[i].x) - 300.0;
      const double dy = static_cast<double>(r.input.nodes[i].y) - 400.0;
      if (dx * dx + dy * dy < 60.0 * 60.0)
      {
        sum += r.input.depth[i];
        ++cnt;
      }
    }
    return std::pair<double, int>{sum, cnt};
  };
  const auto [domeSum, domeCnt] = interior(rdome);
  const auto [flatSum, flatCnt] = interior(rflat);
  REQUIRE(domeCnt > 0);
  REQUIRE(flatCnt > 0);
  const double domeMean = domeSum / domeCnt;
  const double flatMean = flatSum / flatCnt;
  CHECK(flatMean < domeMean);                                   // plateau (15) vs dome (invented deeper floor)
  CHECK(std::abs(flatMean - 15.0) < std::abs(domeMean - 15.0)); // and on the ring level
  CHECK(domeMean > 15.0);                                       // the default dome invents a pit floor below the ring
  CHECK(std::equal(in.depth.begin(), in.depth.end(), rflat.input.depth.begin()));
}

LL_TEST(tension_surface_empty_pocket_flat_accepts_gradient_rings_dome_rejects)
{
  // #227 loose acceptance: a closed 15 m ring ON a 10->20 gradient has mixed exterior slope signs,
  // so the project:191 dome detector rejects it (nothing to continue) -- but the flat rule needs no
  // slope vote: an empty ring reads as a plateau at its level wherever it sits.
  SparseChart chart;
  chart.scaleX = chart.scaleY = 1.0;
  const auto rung = [](double level, int y)
  {
    Contour c;
    c.level = level;
    for (int x = 0; x <= 600; x += 100)
      c.segments.push_back(Segment{{x, y}, {x + 100, y}});
    return c;
  };
  chart.contours.push_back(rung(5.0, 100));
  chart.contours.push_back(rung(10.0, 200));
  chart.contours.push_back(rung(20.0, 400));
  {
    Contour c;
    c.level = 15.0;
    const int dx[8] = {37, 71, 100, 71, -37, -71, -100, -71};
    const int dy[8] = {-71, -100, 0, 100, 71, 100, 0, -71};
    for (int k = 0; k < 8; ++k)
      c.segments.push_back(Segment{{300 + dx[k], 300 + dy[k]}, {300 + dx[(k + 1) % 8], 300 + dy[(k + 1) % 8]}});
    chart.contours.push_back(c);
  }
  chart.soundings.push_back(Sounding{{100, 150}, 7.5});
  chart.soundings.push_back(Sounding{{500, 150}, 7.5});
  chart.soundings.push_back(Sounding{{100, 250}, 12.0});
  chart.soundings.push_back(Sounding{{500, 250}, 12.0});
  chart.soundings.push_back(Sounding{{100, 350}, 17.0});
  chart.soundings.push_back(Sounding{{500, 350}, 17.0});

  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);

  TensionSurfaceParams base;
  base.minSpacingM = 30.0;
  base.maxSpacingM = 80.0;
  base.odtIters = 1;
  base.harmonicWarmIters = 40;
  base.pcgIters = 250;

  TensionSurfaceParams dome = base;
  dome.emptyPocketFlat = false;
  dome.limitExtrema = false; // compare raw dome guidance against emptyPocketFlat (#270 caps the default product)
  const TensionSurfaceResult rdome = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), dome);

  TensionSurfaceParams flat = base;
  flat.emptyPocketFlat = true;
  const TensionSurfaceResult rflat = buildTensionSurface(baseTin, in, chart, classifyChart(baseTin, chart), flat);

  // The dome detector rejects the mixed-sign ring; the flat rule accepts and flattens it.
  CHECK(rdome.stats.closedContourPockets == 0);
  CHECK(rflat.stats.closedContourPockets >= 1);
  CHECK(rflat.stats.emptyPocketFlatNodes > 0);
  CHECK(std::equal(in.depth.begin(), in.depth.end(), rflat.input.depth.begin()));
  const CdtLegality legal = cdtLegality(rflat.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.nonDelaunay == 0 && legal.missingConstraints == 0);
}

// #288: PCG runs to tolerance by default and warns when the cap is hit.
LL_TEST(tension_surface_pcg_runs_to_tolerance_and_warns_at_cap)
{
  const TensionSurfaceParams defaults;
  CHECK(defaults.pcgIters >= 2000);

  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation baseCt = delaunayConstrained(in.nodes, in.constraints);
  const TinField baseTin = buildTinField(baseCt, in.depth);
  const ChartForms forms = classifyChart(baseTin, chart);

  TensionSurfaceParams capped = defaults;
  capped.minSpacingM = 40.0;
  capped.maxSpacingM = 80.0;
  capped.odtIters = 1;
  capped.harmonicWarmIters = 5;
  capped.pcgIters = 1;
  const TensionSurfaceResult rCap = buildTensionSurface(baseTin, in, chart, forms, capped);
  CHECK(rCap.stats.freeNodes > 0);
  CHECK(rCap.stats.pcgHitCap);

  TensionSurfaceParams full = capped;
  full.pcgIters = defaults.pcgIters;
  const TensionSurfaceResult rFull = buildTensionSurface(baseTin, in, chart, forms, full);
  CHECK(!rFull.stats.pcgHitCap);
  CHECK(rFull.stats.pcgItersRun < full.pcgIters);
}

namespace
{

leadline::SparseChart makeLoneSoundingM3Scene()
{
  leadline::SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.originX = 0.0;
  chart.originY = 0.0;
  leadline::Contour c10;
  c10.level = 10.0;
  c10.segments.push_back({{100, 100}, {1900, 100}});
  leadline::Contour c20;
  c20.level = 20.0;
  c20.segments.push_back({{100, 1900}, {1900, 1900}});
  chart.contours = {c10, c20};
  chart.soundings.push_back({{600, 1000}, 18.0});
  chart.soundings.push_back({{1000, 1000}, 12.0});
  chart.soundings.push_back({{1400, 1000}, 18.0});
  return chart;
}

} // namespace

LL_TEST(chart_object_mesh_splits_direct_edges_on_scene)
{
  using namespace leadline;
  const SparseChart chart = makeLoneSoundingM3Scene();
  const CdtInput baseIn = cdtInputFromChart(chart);
  const TinField baseTin = buildTinField(delaunayConstrained(baseIn.nodes, baseIn.constraints), baseIn.depth);
  const std::vector<int> objId = labelChartObjects(baseIn);
  const std::vector<bool> baseLand = landFaceMask(baseTin, chart);
  const DirectObjectEdgeStats before = countDirectObjectEdges(
      DirectEdgeCheckInput{&baseTin, &baseLand, &objId, &baseIn.constraints, static_cast<int>(baseIn.nodes.size())});
  CHECK(before.remainingSplittable > 0);

  const TensionSurfaceResult res = buildTensionSurface(baseTin, baseIn, chart, classifyChart(baseTin, chart));
  const std::vector<bool> afterLand = landFaceMask(res.tin, chart);
  const DirectObjectEdgeStats after = countDirectObjectEdges(
      DirectEdgeCheckInput{&res.tin, &afterLand, &objId, &baseIn.constraints, static_cast<int>(baseIn.nodes.size())});
  CHECK(after.remainingSplittable == 0);
  CHECK(after.remainingConstrained == 0);
  CHECK(std::equal(baseIn.depth.begin(), baseIn.depth.end(), res.input.depth.begin()));
}

LL_TEST(chart_object_mesh_splits_direct_edges_on_real_fixture)
{
  using namespace leadline;
  const SparseChart chart = readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  const CdtInput baseIn = cdtInputFromChart(chart);
  const TinField baseTin = buildTinField(delaunayConstrained(baseIn.nodes, baseIn.constraints), baseIn.depth);
  const std::vector<int> objId = labelChartObjects(baseIn);
  const TensionSurfaceResult res = buildTensionSurface(baseTin, baseIn, chart, classifyChart(baseTin, chart));
  const std::vector<bool> afterLand = landFaceMask(res.tin, chart);
  const DirectObjectEdgeStats after = countDirectObjectEdges(
      DirectEdgeCheckInput{&res.tin, &afterLand, &objId, &baseIn.constraints, static_cast<int>(baseIn.nodes.size())});
  CHECK(after.remainingSplittable == 0);
  CHECK(std::equal(baseIn.depth.begin(), baseIn.depth.end(), res.input.depth.begin()));
}
