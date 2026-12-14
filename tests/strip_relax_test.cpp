#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "contour_extract.h"
#include "geomorph/flat_correct.h"
#include "interpolate/sample.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_build.h"
#include "validate/geometry_snapshot.h"
#include "validate/strip_bench.h"
#include "validate/surface_diag.h"

using namespace leadline;

namespace
{

StripRefineParams spanningParams(); // defined below (spanning-regime test params)

// [10, 20] strip on a mm grid (scale 1000): two charted rungs as straight chains, one interior
// sounding at z = 12.0, off centre. keepSounding=false builds the fold-out variant (#124 style).
SparseChart stripChart(bool keepSounding, double landSndDepth = 12.0)
{
  SparseChart chart;
  chart.scaleX = 1000.0;
  chart.scaleY = 1000.0;
  for (int level = 10; level <= 20; level += 10)
  {
    Contour c;
    c.level = static_cast<double>(level);
    const std::int64_t y = static_cast<std::int64_t>(level) * 1000;
    for (int x = 0; x <= 20000; x += 5000)
    {
      c.segments.push_back(Segment{Point{x, y}, Point{x + 5000, y}});
    }
    chart.contours.push_back(c);
  }
  if (keepSounding)
  {
    chart.soundings.push_back(Sounding{Point{13000, 15000}, landSndDepth, SoundingRole::Cartographic});
  }
  return chart;
}

// Refine (and optionally relax) a chart; returns the final input + the #146 prior depths.
struct StripResult
{
  CdtInput input;
  std::vector<double> prior;
  int originalCount = 0;
  StripRelaxStats relaxStats;
};

StripResult runStrip(const SparseChart &chart, bool relax, const StripRelaxParams &rp = {})
{
  const Stage4Mesh base = buildMeshFromChart(chart);
  const CdtInput in = cdtInputFromChart(chart);
  const StripRefineResult rr = stripRefine(base.tin, in, chart, spanningParams());
  StripResult out;
  out.originalCount = rr.originalNodeCount;
  out.input = rr.input;
  out.prior = rr.input.depth;
  if (relax)
  {
    StripRelaxParams p = rp;
    p.originalNodeCount = rr.originalNodeCount;
    const StripRelaxResult rl = stripRelax(rr.tin, out.input, chart, p);
    out.input = rl.input;
    out.relaxStats = rl.stats;
  }
  return out;
}

double meanSoundingDeviation(const StripResult &r, const Point &snd, double zSnd)
{
  double acc = 0.0;
  int n = 0;
  for (std::size_t i = static_cast<std::size_t>(r.originalCount); i < r.input.nodes.size(); ++i)
  {
    const Point &p = r.input.nodes[i];
    if (std::llabs(p.x - snd.x) <= 4000 && std::llabs(p.y - snd.y) <= 4000) // faces around the sounding
    {
      acc += std::abs(r.input.depth[i] - zSnd);
      ++n;
    }
  }
  return n > 0 ? acc / static_cast<double>(n) : -1.0;
}

double naiveDihedralMean(const SparseChart &chart, const CdtInput &input)
{
  const Stage4Mesh mesh =
      buildMeshFromCdtInput(input, Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart);
  const SurfaceDiag sd = surfaceDiagnostics(mesh, buildWallField(mesh.dcel, mesh.tin), 5.0, 0.05);
  return sd.naiveFreeDihedralMeanDeg;
}

// The mechanisms under test here (profile-z spanning insertions, bend recovery, sounding pull on
// Steiner tails) live in the SPANNING regime; production defaults are ears-only for real-ENC
// safety (#150, 2026-12-01).
StripRefineParams spanningParams()
{
  StripRefineParams p;
  p.spanning = true;
  p.flatEarsOnly = false;
  // #147 under test: relaxation must SEE near-sounding Steiner points. The production
  // contradiction guard vetoes exactly those (#150), which would leave relax nothing to pull —
  // so the relax fixtures run the pre-guard prior.
  p.soundingGuard = false;
  return p;
}

} // namespace

// originals_pinned_exact: every Original vertex (contours + soundings + walls) is bit-identical after
// relaxation — the elastic degrees of freedom are the Inserted tail only.

LL_TEST(strip_relax_originals_pinned_exact)
{
  const CurvyScene scene = buildCurvyScene();
  const SparseChart chart = holdOutLevel(scene.chart, scene.holdoutLevel).chart;
  const StripResult r = runStrip(chart, /*relax=*/true);
  REQUIRE(r.relaxStats.iterations > 0);
  REQUIRE(r.input.nodes.size() > static_cast<std::size_t>(r.originalCount));

  const Stage4Mesh baseMesh = buildMeshFromChart(chart);
  const CdtInput baseInput = cdtInputFromChart(chart);
  double maxDz = 0.0;
  int moved = 0;
  for (int i = 0; i < r.originalCount; ++i)
  {
    const std::size_t u = static_cast<std::size_t>(i);
    if (r.input.nodes[u].x != baseInput.nodes[u].x || r.input.nodes[u].y != baseInput.nodes[u].y)
    {
      ++moved;
    }
    maxDz = std::max(maxDz, std::abs(r.input.depth[u] - baseMesh.tin.depth[u]));
  }
  CHECK(moved == 0);
  CHECK(maxDz == 0.0);
  CHECK(r.relaxStats.pinned == r.originalCount);
  const std::vector<VertexOrigin> origins = vertexOrigins(r.originalCount, r.input.nodes.size());
  CHECK(origins.front() == VertexOrigin::Original);
  CHECK(origins.back() == VertexOrigin::Inserted);
  std::printf("strip_relax_originals_pinned_exact: originals=%d inserted=%zu max_dz_orig=%.1f\n", r.originalCount,
              r.input.nodes.size() - static_cast<std::size_t>(r.originalCount), maxDz);
}

// bracket_preserved: every relaxed Inserted vertex stays inside the chart bracket its prior sits in.
LL_TEST(strip_relax_bracket_preserved)
{
  const CurvyScene scene = buildCurvyScene();
  SparseChart chart = holdOutLevel(scene.chart, scene.holdoutLevel).chart;
  // curvy's border points are NeatlineSupport (ignored by SoundingGrid, 095); add one interior
  // cartographic sounding inside the [5, 15] strip so relaxation actively pulls neighbouring nodes.
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  chart.soundings.push_back(Sounding{quant.toGrid(250.0, 420.0), 11.5, SoundingRole::Cartographic});
  const StripResult r = runStrip(chart, /*relax=*/true);
  REQUIRE(r.relaxStats.relaxed > 0);
  CHECK(r.relaxStats.bracketViolations == 0);

  const LevelLines ll = buildLevelLines(chart);
  int checked = 0;
  for (std::size_t i = static_cast<std::size_t>(r.originalCount); i < r.input.nodes.size(); ++i)
  {
    const Point &p = r.input.nodes[i];
    const double z = r.input.depth[i];
    const HormannSample hs = hormannAtDepth(ll, {static_cast<double>(p.x), static_cast<double>(p.y)}, r.prior[i]);
    if (!hs.ok)
    {
      continue; // no honest bracket: vertex left at the prior, nothing to violate
    }
    CHECK(z >= hs.l1);
    CHECK(z <= hs.l2);
    ++checked;
  }
  CHECK(checked > 0);
  std::printf("strip_relax_bracket_preserved: checked=%d violations=%d max_shift=%.4f\n", checked,
              r.relaxStats.bracketViolations, r.relaxStats.maxPriorShift);
}

// sounding_influence: near the interior SOUNDG (z=12.0) the pinned charted value pulls the relaxed
// Inserted depths measurably closer to 12.0 than the #146 prior, without a spike pyramid (dihedral
// stays as smooth as the #146 surface).
LL_TEST(strip_relax_sounding_influence)
{
  const SparseChart chart = stripChart(/*keepSounding=*/true);
  const StripResult prior = runStrip(chart, /*relax=*/false);
  const StripResult relaxed = runStrip(chart, /*relax=*/true);
  REQUIRE(prior.relaxStats.iterations == 0);
  REQUIRE(relaxed.relaxStats.relaxed > 0);

  const Point snd{13000, 15000};
  const double devPrior = meanSoundingDeviation(prior, snd, 12.0);
  const double devRelaxed = meanSoundingDeviation(relaxed, snd, 12.0);
  const double dihedralPrior = naiveDihedralMean(chart, prior.input);
  const double dihedralRelaxed = naiveDihedralMean(chart, relaxed.input);
  std::printf("strip_relax_sounding_influence: dev_to_12=%.4f->%.4f dihedral=%.4f->%.4f relaxed=%d\n", devPrior,
              devRelaxed, dihedralPrior, dihedralRelaxed, relaxed.relaxStats.relaxed);
  REQUIRE(devPrior > 0.0);
  CHECK(devRelaxed < devPrior);

  // No single-vertex spike pyramid: relaxation must not make the free-edge faceting worse.
  CHECK(dihedralRelaxed < dihedralPrior + 2.0);

  // Fold-out honesty: with the sounding removed from the chart there is nothing to pull, so the
  // surface at the withheld position keeps the #146 value (alpha -> 1 far from remaining soundings).
  const SparseChart folded = stripChart(/*keepSounding=*/false);
  const StripResult foldRelaxed = runStrip(folded, /*relax=*/true);
  const Stage4Mesh mFold = buildMeshFromCdtInput(
      foldRelaxed.input, Quantizer(folded.scaleX, folded.scaleY, folded.originX, folded.originY), folded);
  const std::optional<double> zAt = sampleDepth(mFold.tin, mFold.dcel, snd);
  REQUIRE(zAt.has_value());
  std::printf("strip_relax_sounding_influence: folded_chart_error_vs_12=%.4f\n", std::abs(*zAt - 12.0));
  CHECK(std::abs(*zAt - 12.0) > 0.0); // a withheld datum is simply absent: no fabricated pull
}

// coastline_barrier_blocks_land: water-side relaxed vertices are completely unaffected by changing
// land elevations across a level-0 coastline (0.0 leakage); without the barrier the same geometry
// demonstrably leaks (so the barrier is doing real work, not passing vacuously).
LL_TEST(strip_relax_coastline_barrier_blocks_land)
{
  // Coast at z = 0 (y = 0), one water rung at 10 (y = 8000): the strip (0, 10) hugs the shore;
  // land soundings just behind the coastline make the land faces big enough that CDT insertion
  // reaches across the coast edge (a leak path a naive stencil would take).
  SparseChart chart;
  chart.scaleX = 1000.0;
  chart.scaleY = 1000.0;
  for (const double level : {0.0, 10.0})
  {
    Contour c;
    c.level = level;
    const std::int64_t y = static_cast<std::int64_t>(level) * 800.0; // coast y=0, rung y=8000
    for (int x = 0; x <= 28000; x += 4000)
    {
      c.segments.push_back(
          Segment{Point{x, static_cast<std::int64_t>(y)}, Point{x + 4000, static_cast<std::int64_t>(y)}});
    }
    chart.contours.push_back(c);
  }
  chart.soundings.push_back(Sounding{Point{10000, -3000}, -7.0, SoundingRole::Cartographic}); // backshore land
  chart.soundings.push_back(Sounding{Point{20000, -2000}, -5.0, SoundingRole::Cartographic});

  const auto waterDepths = [](const StripResult &r)
  {
    std::vector<double> out;
    for (std::size_t i = static_cast<std::size_t>(r.originalCount); i < r.input.depth.size(); ++i)
    {
      out.push_back(r.input.depth[i]);
    }
    return out;
  };

  // With the land barrier: perturbing land depths must not move any water-side vertex.
  SparseChart landDeep = chart;
  landDeep.soundings[0].depth = -70.0;
  landDeep.soundings[1].depth = -50.0;
  const StripResult a = runStrip(chart, /*relax=*/true);
  const StripResult b = runStrip(landDeep, /*relax=*/true);
  REQUIRE(a.relaxStats.iterations > 0);
  const std::vector<double> za = waterDepths(a);
  const std::vector<double> zb = waterDepths(b);
  REQUIRE(za.size() == zb.size());
  double leak = 0.0;
  for (std::size_t i = 0; i < za.size(); ++i)
  {
    leak = std::max(leak, std::abs(za[i] - zb[i]));
  }
  CHECK(leak == 0.0);

  // At the relaxation's 1-ring scale land can never enter a water-side ring (stripRefine skips
  // out-of-bracket land faces and the coast constraint separates the sides), so a barrier-on/off
  // difference here is structurally impossible — print it as information. The barrier does real
  // work at the multi-hop DEPTH-STENCIL site (the measured #130 leak): pin it there directly.
  StripRelaxParams noBarrier;
  noBarrier.barrierLand = false;
  const StripResult c = runStrip(chart, /*relax=*/true, noBarrier);
  const std::vector<double> zc = waterDepths(c);
  REQUIRE(zc.size() == za.size());
  double leakNoBarrier = 0.0;
  for (std::size_t i = 0; i < zc.size(); ++i)
  {
    leakNoBarrier = std::max(leakNoBarrier, std::abs(zc[i] - za[i]));
  }

  // The #130 stencil site: a 2-hop k-ring from the 10 m rung vertex reaches the backshore through
  // the coastline vertices. blockWalls=true (the depth-estimation setting) must exclude land.
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const AnisoField af = buildAnisoField(mesh.tin, mesh.dcel);
  int rungNode = -1; // rung vertex directly above the first land sounding
  std::int64_t bestX = std::numeric_limits<std::int64_t>::max();
  for (std::size_t v = 0; v < mesh.tin.depth.size(); ++v)
  {
    if (mesh.tin.depth[v] == 10.0 && std::llabs(mesh.tin.ct.mesh.vertices[v].x - 10000) < bestX)
    {
      bestX = std::llabs(mesh.tin.ct.mesh.vertices[v].x - 10000);
      rungNode = static_cast<int>(v);
    }
  }
  REQUIRE(rungNode >= 0);
  const std::vector<int> fenced = kRingNodes(af, mesh.dcel, {rungNode, rungNode, rungNode}, 2, /*blockWalls=*/true);
  const std::vector<int> open = kRingNodes(af, mesh.dcel, {rungNode, rungNode, rungNode}, 2, /*blockWalls=*/false);
  int landOpen = 0;
  int landFenced = 0;
  for (const int v : open)
  {
    landOpen += mesh.tin.depth[static_cast<std::size_t>(v)] < 0.0 ? 1 : 0;
  }
  for (const int v : fenced)
  {
    landFenced += mesh.tin.depth[static_cast<std::size_t>(v)] < 0.0 ? 1 : 0;
  }
  REQUIRE(landOpen > 0); // the fixture really does reach land without the fence (non-vacuous)
  CHECK(landFenced == 0);
  std::printf("strip_relax_coastline_barrier_blocks_land: water_pts=%zu leak_barrier=%.1f leak_no_barrier=%.4f "
              "stencil land open=%d fenced=%d\n",
              za.size(), leak, leakNoBarrier, landOpen, landFenced);
}

// order_and_run_determinism: repeated runs converge to byte-identical depths, and reversing the
// Inserted tail's storage order (same geometry, different indices) converges to identical depths
// per position — the synchronous Jacobi has no sequential hysteresis.
SparseChart staggeredStripChart()
{
  // Same [10, 20] strip + interior sounding, but the deep rung is staggered so no four vertices are
  // cocircular: Delaunay is then unique, and a permuted rebuild produces the identical triangulation.
  SparseChart chart = stripChart(/*keepSounding=*/true);
  Contour &deep = chart.contours[1];
  const std::int64_t dy[] = {0, -1200, 1600, -800};
  for (std::size_t i = 1; i < deep.segments.size(); ++i)
  {
    deep.segments[i].a.y += dy[i - 1];
    deep.segments[i - 1].b.y = deep.segments[i].a.y;
  }
  return chart;
}

LL_TEST(strip_relax_order_and_run_determinism)
{
  const SparseChart chart = staggeredStripChart();
  const Stage4Mesh base = buildMeshFromChart(chart);
  const CdtInput in = cdtInputFromChart(chart);
  const StripRefineResult rr = stripRefine(base.tin, in, chart, spanningParams());
  StripRelaxParams rp;
  rp.originalNodeCount = rr.originalNodeCount;
  const StripRelaxResult r1 = stripRelax(rr.tin, rr.input, chart, rp);
  const StripRelaxResult r2 = stripRelax(rr.tin, rr.input, chart, rp);
  REQUIRE(r1.input.depth.size() == r2.input.depth.size());
  for (std::size_t i = 0; i < r1.input.depth.size(); ++i)
  {
    CHECK(r1.input.depth[i] == r2.input.depth[i]);
  }
  CHECK(r1.stats.relaxed == r2.stats.relaxed);
  CHECK(r1.stats.maxPriorShift == r2.stats.maxPriorShift);

  // Permute the Inserted tail (reverse order), rebuild the mesh, relax again.
  CdtInput permuted = rr.input;
  const std::size_t orig = static_cast<std::size_t>(rr.originalNodeCount);
  const std::size_t tail = permuted.nodes.size() - orig;
  for (std::size_t k = 0; k < tail / 2; ++k)
  {
    std::swap(permuted.nodes[orig + k], permuted.nodes[permuted.nodes.size() - 1 - k]);
    std::swap(permuted.depth[orig + k], permuted.depth[permuted.nodes.size() - 1 - k]);
    const bool wallA = permuted.wallNode[orig + k];
    const bool wallB = permuted.wallNode[permuted.nodes.size() - 1 - k];
    permuted.wallNode[orig + k] = wallB;
    permuted.wallNode[permuted.nodes.size() - 1 - k] = wallA;
  }
  const ConstrainedTriangulation ct = delaunayConstrained(permuted.nodes, permuted.constraints);
  const TinField tinPermuted = buildTinField(ct, permuted.depth);
  const StripRelaxResult rp2 = stripRelax(tinPermuted, permuted, chart, rp);
  std::map<std::pair<std::int64_t, std::int64_t>, double> byPos1;
  std::map<std::pair<std::int64_t, std::int64_t>, double> byPos2;
  for (std::size_t i = orig; i < r1.input.nodes.size(); ++i)
  {
    byPos1[{r1.input.nodes[i].x, r1.input.nodes[i].y}] = r1.input.depth[i];
    byPos2[{rp2.input.nodes[i].x, rp2.input.nodes[i].y}] = rp2.input.depth[i];
  }
  REQUIRE(byPos1.size() == byPos2.size());
  auto it1 = byPos1.begin();
  auto it2 = byPos2.begin();
  int mismatched = 0;
  for (; it1 != byPos1.end(); ++it1, ++it2)
  {
    CHECK(it1->first == it2->first);
    if (it1->second != it2->second)
    {
      std::printf("strip_relax_order_and_run_determinism: MISMATCH at (%lld,%lld): %.6f vs %.6f\n",
                  static_cast<long long>(it1->first.first), static_cast<long long>(it1->first.second), it1->second,
                  it2->second);
      ++mismatched;
    }
  }
  CHECK(mismatched == 0);
  std::printf("strip_relax_order_and_run_determinism: inserted=%zu identical_positions=%zu\n", tail, byPos1.size());
}
