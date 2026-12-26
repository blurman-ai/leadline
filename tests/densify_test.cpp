#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "contour_extract.h"
#include "densify.h"
#include "geomorph/chart_forms.h"
#include "interpolate/sample.h"
#include "interpolate/tension_surface.h"
#include "point.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_build.h"

using leadline::buildDcel;
using leadline::buildStage4Mesh;
using leadline::buildSurface;
using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::Contour;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::densifiedLevels;
using leadline::densifyAdaptive;
using leadline::DensifyParams;
using leadline::faceStride;
using leadline::GridSpec;
using leadline::IsoLevel;
using leadline::Point;
using leadline::Quantizer;
using leadline::sampleSeabed;
using leadline::seabedDepth;
using leadline::SeabedParams;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::Stage4Mesh;
using leadline::SurfaceBuild;
using leadline::SurfaceParams;
using leadline::TensionOdtCache;
using leadline::TensionSurfaceResult;
using leadline::TinField;
using leadline::TruthField;

namespace
{

// Chart with source-levels (only level matters for densifiedLevels — depth-cap/grid).
SparseChart chartWithLevels(const std::vector<double> &levels)
{
  SparseChart c;
  for (double lv : levels)
  {
    c.contours.push_back(Contour{lv, {}});
  }
  return c;
}

// Single triangle with corner depths; face scale set by side (grid-units).
TinField triTin(double side, double d0, double d1, double d2)
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, d0}, Sounding{Point{static_cast<std::int64_t>(side), 0}, d1},
                 Sounding{Point{static_cast<std::int64_t>(side / 2), static_cast<std::int64_t>(side)}, d2}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

std::size_t totalSegs(const std::vector<IsoLevel> &isos)
{
  std::size_t n = 0;
  for (const IsoLevel &lv : isos)
  {
    n += lv.segs.size();
  }
  return n;
}

double maxLevel(const std::vector<double> &v) { return v.empty() ? -1.0 : *std::max_element(v.begin(), v.end()); }

// Exact structural equality of extracted isobaths: the .iso writer is deterministic, so equal levels
// and equal double coordinates here are byte-identical output there.
bool sameIso(const std::vector<IsoLevel> &a, const std::vector<IsoLevel> &b)
{
  if (a.size() != b.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    if (a[i].level != b[i].level || a[i].segs.size() != b[i].segs.size())
    {
      return false;
    }
    for (std::size_t k = 0; k < a[i].segs.size(); ++k)
    {
      const auto &sa = a[i].segs[k];
      const auto &sb = b[i].segs[k];
      if (sa.ax != sb.ax || sa.ay != sb.ay || sa.bx != sb.bx || sa.by != sb.by)
      {
        return false;
      }
    }
  }
  return true;
}

} // namespace

// v1 regression промер for the natural curved channel: the downstream bed is deeper than the last
// charted contour, but cartographic soundings carry the evidence. Canonical must insert free nodes into
// the oversized flat floor and let the tension solve pull them toward that evidence instead of freezing
// the bed at the 20 m rung.
//
// Post-burn calibration (2026-12-11, DECISIONS): the radial sounding broadcast this test was written
// for was an uncited mechanism and has been removed entirely. What remains is the honest capability of
// allocation + cited solve machinery, measured as: y325 truth 17.90 naive 15.51 canon 16.05;
// y425 19.10/18.17/17.89; y925 25.13/22.10/22.36; y950 25.43/20.00/20.03. The product does NOT yet
// restore a natural channel bed deeper than the last charted rung — that gap is owned by #191-B
// (depth flowing along the channel axis / crater-like from the enclosing isobath, cited doctrine).
// The assertions below pin the current capability as a no-regression guard, not the target.
LL_TEST(canonical_v1_deep_channel_receives_sounding_evidence)
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth, 3125.0);
  const SurfaceBuild naive = buildSurface(mesh.chart, leadline::surface::SurfaceMethod::Naive, SurfaceParams{});
  const SurfaceBuild canonical = buildSurface(mesh.chart, leadline::surface::SurfaceMethod::Canonical, SurfaceParams{});
  const Quantizer &q = mesh.quant;
  const Dcel naiveDcel = buildDcel(naive.tin.ct);
  const Dcel canonicalDcel = buildDcel(canonical.tin.ct);
  const auto depthAt = [](const SurfaceBuild &surface, const Dcel &dcel, const Quantizer &quant, double x, double y)
  {
    const std::optional<double> z = sampleDepth(surface.tin, dcel, quant.toGrid(x, y));
    return z.has_value() ? *z : -1.0;
  };

  const auto axisX = [](double y) { return 520.0 + 120.0 * std::sin(0.0055 * y); };
  const auto axisDepths = [&](double y)
  {
    const double x = axisX(y);
    return std::array<double, 3>{depthAt(naive, naiveDcel, q, x, y), depthAt(canonical, canonicalDcel, q, x, y),
                                 seabedDepth(SeabedParams{}, x, y)};
  };
  const auto requirePin = [&](double y, double minGain, double maxTruthError)
  {
    const auto [zn, zc, zt] = axisDepths(y);
    CHECK(zc > zn + minGain);
    CHECK(std::fabs(zc - zt) < maxTruthError);
  };
  requirePin(325.0, 0.2, 2.2);  // measured gain +0.54, err −1.85
  requirePin(425.0, -0.5, 1.6); // slight degradation tolerated: measured gain −0.28, err −1.21
  requirePin(925.0, 0.0, 3.2);  // measured gain +0.26, err −2.77
  requirePin(950.0, -0.3, 5.8); // downstream bed below the last charted rung: the honest gap, err −5.40

  const double x950 = axisX(950.0);
  const double zCanonical = depthAt(canonical, canonicalDcel, q, x950, 950.0);
  const double zWest = depthAt(canonical, canonicalDcel, q, x950 - 80.0, 950.0);
  const double zEast = depthAt(canonical, canonicalDcel, q, x950 + 80.0, 950.0);
  CHECK(zCanonical > zWest + 0.5); // still a channel section, not a flat shelf (measured +1.42/+0.62)
  CHECK(zCanonical > zEast + 0.3);
}

// (a) depth-cap: no synthetic level deeper than maxDepth; source-levels are not re-emitted.
LL_TEST(densify_depth_cap_drops_deep_levels)
{
  const SparseChart c = chartWithLevels({0.0, 20.0, 60.0});
  DensifyParams p;
  p.interval = 1.0;
  p.maxDepth = 50.0;
  const std::vector<double> levels = densifiedLevels(c, p);
  REQUIRE(!levels.empty());
  CHECK(maxLevel(levels) <= 50.0);
  // without cap levels reach ~59; with cap=50 truncated
  for (double lv : levels)
  {
    CHECK(lv <= p.maxDepth);
    CHECK(lv != 0.0 && lv != 20.0 && lv != 60.0); // source-levels not re-emitted
  }
}

// (a) cap — config: larger cap => more levels (band 50..60 opens between 20 and 60).
LL_TEST(densify_depth_cap_is_configurable)
{
  const SparseChart c = chartWithLevels({0.0, 20.0, 60.0});
  DensifyParams lo;
  lo.maxDepth = 50.0;
  DensifyParams hi;
  hi.maxDepth = 1000.0;
  CHECK(densifiedLevels(c, lo).size() < densifiedLevels(c, hi).size());
  CHECK(maxLevel(densifiedLevels(c, hi)) > 50.0);
}

// #266: the deepest contour of a chart is not the end of its water. Below it come whole metres, down to the deepest
// sounding or the cap, and the first keeps half an interval from the contour.
LL_TEST(densify_goes_on_below_the_deepest_contour)
{
  SparseChart c = chartWithLevels({0.0, 1.8, 3.6});
  CHECK(densifiedLevels(c, DensifyParams{}).size() == 2); // no sounding below 3.6 m: nothing to go down to
  c.soundings = {Sounding{Point{0, 0}, 7.4}, Sounding{Point{9, 0}, 2.0}};
  CHECK(densifiedLevels(c, DensifyParams{}) == (std::vector<double>{1.0, 2.8, 5.0, 6.0, 7.0}));
  DensifyParams capped;
  capped.maxDepth = 6.0;
  CHECK(maxLevel(densifiedLevels(c, capped)) == 6.0);
  c.contours.push_back(Contour{10.9, {}});
  c.soundings.push_back(Sounding{Point{18, 0}, 13.0});
  CHECK(maxLevel(densifiedLevels(c, DensifyParams{})) == 12.0); // 11 lies on the contour, 13 is the sounding itself
}

// A square 5 m contour with soundings inside it.
SparseChart basin(const std::vector<Sounding> &inside)
{
  SparseChart c;
  const std::vector<Point> ring = {{0, 0}, {900, 0}, {900, 900}, {0, 900}};
  Contour wall{5.0, {}};
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    wall.segments.push_back({ring[i], ring[(i + 1) % ring.size()]});
  }
  c.contours.push_back(wall);
  c.soundings = inside;
  return c;
}

std::size_t segmentsAt(const SparseChart &chart, double level)
{
  const std::vector<IsoLevel> isos =
      leadline::sliceChartSurface(leadline::buildMeshFromChart(chart).tin, chart, DensifyParams{}, false);
  const auto at = std::find_if(isos.begin(), isos.end(), [level](const IsoLevel &l) { return l.level == level; });
  return at == isos.end() ? 0 : at->segs.size();
}

// Segments below the 5 m contour of a surface as the product builds it.
std::size_t deepSegments(const SparseChart &chart, leadline::surface::SurfaceMethod method)
{
  std::size_t out = 0;
  for (const IsoLevel &level : leadline::buildSurface(chart, method, leadline::SurfaceParams{}).isobaths)
  {
    out += level.level > 5.0 ? level.segs.size() : 0;
  }
  return out;
}

// #266: rings round one deep sounding are the outline of its triangles, or of the spline between them. Two soundings
// make a hollow. On every surface of the product, however fine its mesh.
LL_TEST(densify_draws_no_cone_round_a_lone_deep_sounding)
{
  const SparseChart lone = basin({{Point{450, 450}, 9.5}});
  const SparseChart two = basin({{Point{300, 450}, 9.5}, {Point{600, 450}, 9.5}});
  for (const leadline::SurfaceMethodInfo &method : leadline::surfaceMethodRegistry())
  {
    CHECK(deepSegments(lone, method.method) == 0);
    CHECK(deepSegments(two, method.method) > 0);
  }
}

LL_TEST(densify_keeps_the_ring_of_a_shoal_in_deep_water)
{
  const SparseChart shoal = basin({{Point{450, 450}, 6.0},
                                   {Point{250, 250}, 12.0},
                                   {Point{650, 250}, 12.0},
                                   {Point{650, 650}, 12.0},
                                   {Point{250, 650}, 12.0}});
  CHECK(segmentsAt(shoal, 8.0) >= 8); // the ring of the shoal and the outer one
}

// #266: a sounding speaks for a hollow only if it is deeper than the level, and scaffolding never does.
LL_TEST(densify_takes_only_deeper_soundings_of_the_chart_for_a_hollow)
{
  const std::vector<Sounding> deep = {{Point{300, 450}, 9.5}, {Point{600, 450}, 9.5}};
  const TinField tin = leadline::buildMeshFromChart(basin(deep)).tin;
  const auto drawn = [&](const std::vector<Sounding> &known)
  {
    std::vector<IsoLevel> isos = {leadline::contourLevel(tin, 7.0)};
    leadline::dropUnchartedHollows(tin, basin(known), {}, isos);
    return !isos[0].segs.empty();
  };
  CHECK(drawn(deep));
  CHECK(!drawn({{Point{300, 450}, 7.0}, {Point{600, 450}, 9.5}}));
  std::vector<Sounding> support = deep;
  support[0].role = support[1].role = leadline::SoundingRole::NeatlineSupport;
  CHECK(!drawn(support));
  CHECK(densifiedLevels(basin(support), DensifyParams{}).empty());
}

// #266: one sounding in a channel has the walls to give it a shape.
LL_TEST(densify_takes_a_bed_for_the_shape_of_a_hollow)
{
  const SparseChart chart = basin({{Point{300, 450}, 9.5}});
  const TinField tin = leadline::buildMeshFromChart(basin({{Point{300, 450}, 9.5}, {Point{600, 450}, 9.0}})).tin;
  std::vector<char> bed;
  for (const Point &p : tin.ct.mesh.vertices)
  {
    bed.push_back(p == Point{600, 450} ? 1 : 0);
  }
  std::vector<IsoLevel> with = {leadline::contourLevel(tin, 7.0)};
  std::vector<IsoLevel> without = with;
  leadline::dropUnchartedHollows(tin, chart, bed, with);
  leadline::dropUnchartedHollows(tin, chart, {}, without);
  CHECK(!with[0].segs.empty());
  CHECK(without[0].segs.empty());
}

// #266: a vertex exactly at the level is on the side the isobath gave it, or the line is cut open there.
LL_TEST(densify_cuts_no_isobath_at_a_sounding_of_its_own_depth)
{
  const SparseChart chart = basin({{Point{200, 450}, 7.0},
                                   {Point{350, 300}, 9.5},
                                   {Point{350, 600}, 7.0},
                                   {Point{600, 450}, 7.0},
                                   {Point{700, 700}, 9.5}});
  const TinField tin = leadline::buildMeshFromChart(chart).tin;
  std::vector<IsoLevel> isos = {leadline::contourLevel(tin, 7.0)};
  leadline::dropUnchartedHollows(tin, chart, {}, isos);
  REQUIRE(!isos[0].segs.empty());
  std::map<std::pair<double, double>, int> ends;
  for (const leadline::IsoSeg &s : isos[0].segs)
  {
    ++ends[{s.ax, s.ay}];
    ++ends[{s.bx, s.by}];
  }
  CHECK(std::all_of(ends.begin(), ends.end(), [](const auto &e) { return e.second == 2; }));
}

// #266: the spline may dive between soundings where no contour stops it. The chart does not know that hollow.
LL_TEST(densify_draws_no_hollow_that_no_sounding_reaches)
{
  const SparseChart chart = basin({{Point{300, 450}, 9.5}, {Point{600, 450}, 9.5}});
  const TinField tin = leadline::buildMeshFromChart(chart).tin;
  std::vector<IsoLevel> known = {leadline::contourLevel(tin, 9.0)};
  leadline::dropUnchartedHollows(tin, chart, {}, known);
  CHECK(!known[0].segs.empty());
  SparseChart unsounded = chart; // the same mesh, the two depths now computed and not charted
  unsounded.soundings.clear();
  std::vector<IsoLevel> isos = {leadline::contourLevel(tin, 9.0)};
  REQUIRE(!isos[0].segs.empty());
  leadline::dropUnchartedHollows(tin, unsounded, {}, isos);
  CHECK(isos[0].segs.empty());
}

// (b) density-adaptive: sparse face (large edges) => larger stride => less synthetic.
LL_TEST(densify_stride_grows_with_sparsity)
{
  DensifyParams p; // dense<=50m, sparse>=500m, scale=10 => grid/scale = meters
  const double scale = 10.0;
  const TinField dense = triTin(300.0, 0.0, 5.0, 10.0);   // edge ~30 m -> dense
  const TinField sparse = triTin(8000.0, 0.0, 5.0, 10.0); // edge ~800 m -> sparse
  const int sDense = faceStride(dense, 0, scale, p);
  const int sSparse = faceStride(sparse, 0, scale, p);
  CHECK(sDense == 1);
  CHECK(sSparse > sDense);
}

// (b) on sparse TIN synthetic segments are STRICTLY FEWER than on dense (same range/step).
LL_TEST(densify_adaptive_fewer_segments_when_sparse)
{
  DensifyParams p;
  p.interval = 1.0;
  p.maxDepth = 50.0;
  const double scale = 10.0;
  const std::vector<double> levels = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  const TinField dense = triTin(300.0, 0.0, 5.0, 10.0);
  const TinField sparse = triTin(8000.0, 0.0, 5.0, 10.0);
  const std::size_t nDense = totalSegs(densifyAdaptive(dense, scale, p, levels));
  const std::size_t nSparse = totalSegs(densifyAdaptive(sparse, scale, p, levels));
  CHECK(nDense > nSparse);
  CHECK(nSparse >= 1); // thinned but not empty
}

// (c) bracket: each synthetic isobath strictly between corner depths of its face.
LL_TEST(densify_bracket_invariant_holds)
{
  DensifyParams p;
  p.interval = 1.0;
  const double scale = 10.0;
  const TinField tin = triTin(300.0, 2.0, 8.0, 14.0); // corners 2..14
  const std::vector<double> levels = {3, 5, 7, 9, 11, 13};
  const std::vector<IsoLevel> isos = densifyAdaptive(tin, scale, p, levels);
  for (const IsoLevel &lv : isos)
  {
    for (const auto &s : lv.segs)
    {
      (void)s;
      CHECK(lv.level > 2.0 && lv.level < 14.0); // strictly between min/max corner of face
    }
  }
}

// (d) determinism: two runs — byte-identical segment geometry.
LL_TEST(densify_deterministic)
{
  DensifyParams p;
  const double scale = 10.0;
  const TinField tin = triTin(2000.0, 0.0, 5.0, 10.0);
  const std::vector<double> levels = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  const std::vector<IsoLevel> a = densifyAdaptive(tin, scale, p, levels);
  const std::vector<IsoLevel> b = densifyAdaptive(tin, scale, p, levels);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    REQUIRE(a[i].segs.size() == b[i].segs.size());
    for (std::size_t k = 0; k < a[i].segs.size(); ++k)
    {
      CHECK(a[i].segs[k].ax == b[i].segs[k].ax && a[i].segs[k].ay == b[i].segs[k].ay);
      CHECK(a[i].segs[k].bx == b[i].segs[k].bx && a[i].segs[k].by == b[i].segs[k].by);
    }
  }
}

// #161: the registry owns exactly the four product surfaces, and the product default is whatever the
// last hold-out gate report plus DECISIONS entry promoted. #170 promoted `tension` (#159 defaults) on
// 2026-12-14, so it is the default (#172); `canonical` stays reachable by name.
LL_TEST(surface_registry_is_complete_and_promoted_default)
{
  using leadline::surface::SurfaceMethod;
  CHECK(leadline::surface::kDefaultSurfaceMethod == SurfaceMethod::Tension);
  // The default must be a resolvable registry entry, not a name the CLI cannot parse back.
  CHECK(leadline::findSurfaceMethod(leadline::surfaceMethodInfo(leadline::surface::kDefaultSurfaceMethod).name) !=
        nullptr);
  const std::array<leadline::SurfaceMethodInfo, 5> &reg = leadline::surfaceMethodRegistry();
  CHECK(reg[0].method == SurfaceMethod::Naive && std::string(reg[0].name) == "naive");
  CHECK(reg[1].method == SurfaceMethod::Canonical && std::string(reg[1].name) == "canonical");
  CHECK(reg[2].method == SurfaceMethod::Strip && std::string(reg[2].name) == "strip");
  CHECK(reg[3].method == SurfaceMethod::Tension && std::string(reg[3].name) == "tension");
  CHECK(reg[4].method == SurfaceMethod::CloughTocher && std::string(reg[4].name) == "clough-tocher");
  CHECK(leadline::findSurfaceMethod("naive") == &reg[0]);
  CHECK(leadline::findSurfaceMethod("canonical") == &reg[1]);
  CHECK(leadline::findSurfaceMethod("strip") == &reg[2]);
  CHECK(leadline::findSurfaceMethod("tension") == &reg[3]);
  CHECK(leadline::findSurfaceMethod("bogus") == nullptr);
  CHECK(leadline::surfaceMethodInfo(SurfaceMethod::Tension).summaryPrefix == std::string("tension-"));
  // Explicit opt-in to the previous default is unaffected by the promotion.
  CHECK(leadline::surfaceMethodInfo(SurfaceMethod::Canonical).summaryPrefix == std::string("canonical-"));
}

// #161 DoD: the CLI tension surface is the viewer worker's surface for the same chart/params. The
// worker path is prepareTensionMesh -> solveTensionSurface; equality is exact, not tolerance-based,
// so the deterministic .iso writer emits byte-identical bytes.
LL_TEST(densify_surface_tension_matches_viewer_worker_pipeline)
{
  using leadline::surface::SurfaceMethod;
  const SparseChart chart = leadline::readChart(std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart");
  leadline::SurfaceParams params;
  params.tension.maxFreeNodes = 300;
  params.tension.odtIters = 1;
  params.tension.harmonicWarmIters = 20;
  params.tension.pcgIters = 40;
  const leadline::SurfaceBuild product = leadline::buildSurface(chart, SurfaceMethod::Tension, params);

  CdtInput meshInput = cdtInputFromChart(chart);
  ConstrainedTriangulation baseCt = delaunayConstrained(meshInput.nodes, meshInput.constraints);
  const TinField baseTin = buildTinField(std::move(baseCt), meshInput.depth);
  const TensionOdtCache cache = leadline::prepareTensionMesh(baseTin, cdtInputFromChart(chart), chart,
                                                             classifyChart(baseTin, chart), params.tension);
  const TensionSurfaceResult viewer =
      leadline::solveTensionSurface(cache, baseTin, chart, classifyChart(baseTin, chart), params.tension);

  REQUIRE(product.input.nodes == viewer.input.nodes);
  REQUIRE(product.input.depth == viewer.input.depth);
  std::vector<bool> viewerMask;
  const std::vector<IsoLevel> expected =
      leadline::sliceChartSurface(viewer.tin, chart, params.densify, params.densify.adaptive, &viewerMask);
  CHECK(product.landMask == viewerMask);
  CHECK(sameIso(product.isobaths, expected));
  std::ostringstream productBytes;
  std::ostringstream viewerBytes;
  leadline::writeIso(productBytes, product.isobaths, chart);
  leadline::writeIso(viewerBytes, expected, chart);
  CHECK(productBytes.str() == viewerBytes.str());
}

// #191/#192 boundary: the registry tension entry keeps untyped walls at coastline datum 0 even in
// a two-sided-water fixture. Geometry must not infer wall type from neighbouring depths.
LL_TEST(densify_surface_tension_keeps_untyped_wall_at_zero)
{
  SparseChart chart;
  for (int j = 0; j < 5; ++j)
  {
    for (int i = 0; i < 5; ++i)
    {
      chart.soundings.push_back(Sounding{Point{i * 100, j * 100}, 10.0 + i});
    }
  }
  chart.walls = {leadline::Wall{{Point{250, 50}, Point{250, 350}}}};

  leadline::SurfaceParams params;
  params.tension.minSpacingM = 80.0;
  params.tension.maxSpacingM = 160.0;
  params.tension.maxFreeNodes = 100;
  params.tension.odtIters = 0;
  params.tension.harmonicWarmIters = 10;
  params.tension.pcgIters = 20;
  const leadline::SurfaceBuild surface =
      leadline::buildSurface(chart, leadline::surface::SurfaceMethod::Tension, params);

  int wallNodes = 0;
  for (std::size_t i = 0; i < static_cast<std::size_t>(surface.originalNodeCount); ++i)
  {
    if (!surface.input.wallNode[i])
    {
      continue;
    }
    ++wallNodes;
    CHECK(surface.input.depth[i] == 0.0);
  }
  CHECK(wallNodes > 0);
  CHECK(surface.tensionStats.wallNodes == wallNodes);
}

// #191 author correction: on real ENC most WALL polylines are COALNE. With chart evidence only on the
// wet side, the empty dry side is the zero datum and the tension solve must not copy water depth onto it.
LL_TEST(densify_surface_tension_keeps_empty_dry_wall_side_at_zero)
{
  SparseChart chart;
  for (int y = 100; y <= 900; y += 100)
  {
    chart.soundings.push_back(Sounding{Point{300, y}, 12.0});
    chart.soundings.push_back(Sounding{Point{450, y}, 14.0});
  }
  leadline::Wall wall;
  for (int y = 0; y <= 1000; y += 50)
  {
    wall.line.push_back(Point{500, y});
  }
  chart.walls = {wall};

  leadline::SurfaceParams params;
  params.tension.minSpacingM = 80.0;
  params.tension.maxSpacingM = 160.0;
  params.tension.maxFreeNodes = 100;
  params.tension.odtIters = 0;
  params.tension.harmonicWarmIters = 10;
  params.tension.pcgIters = 20;
  const leadline::SurfaceBuild surface =
      leadline::buildSurface(chart, leadline::surface::SurfaceMethod::Tension, params);

  int wallNodes = 0;
  for (std::size_t i = 0; i < static_cast<std::size_t>(surface.originalNodeCount); ++i)
  {
    if (!surface.input.wallNode[i])
    {
      continue;
    }
    ++wallNodes;
    CHECK(surface.input.depth[i] == 0.0);
  }
  CHECK(wallNodes > 0);
}

// #171: ISO2 carries per-segment mean/min confidence and refuses unlabelled geometry rather than
// silently inventing high confidence.
LL_TEST(iso_v2_confidence_columns_and_missing_rejected)
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  chart.originX = 0.0;
  chart.originY = 0.0;
  leadline::IsoSeg seg{0.0, 0.0, 10.0, 0.0, 0};
  seg.meanConfidence = 0.75;
  seg.minConfidence = 0.5;
  seg.evidence = leadline::EvidenceClass::Bounded;
  seg.hasConfidence = true;
  const std::vector<IsoLevel> levels{IsoLevel{10.0, {seg}}};
  std::ostringstream out;
  leadline::writeIsoV2(out, levels, chart);
  const std::string text = out.str();
  CHECK(text.find("ISO2 ") == 0);
  CHECK(text.find("0 0 10 0 0.75 0.5 1\n") != std::string::npos);

  leadline::IsoSeg missing = seg;
  missing.hasConfidence = false;
  bool rejected = false;
  try
  {
    std::ostringstream bad;
    leadline::writeIsoV2(bad, {IsoLevel{10.0, {missing}}}, chart);
  }
  catch (const std::logic_error &)
  {
    rejected = true;
  }
  CHECK(rejected);
}
