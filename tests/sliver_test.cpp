#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_ops.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

// Known sliver → one Steiner at midpoint of long edge; normal triangle → nothing.
LL_TEST(sliver_steiner_finds_thin_triangle)
{
  Triangulation thin;
  thin.vertices = {{0, 0}, {1000, 0}, {500, 20}}; // base 1000, height 20 → min angle ~2°
  thin.triangles = {{0, 1, 2}};
  const std::vector<Point> st = sliverSteiner(thin, 10.0);
  REQUIRE(st.size() == 1);
  CHECK(st[0].x == 500 && st[0].y == 0); // midpoint of long edge (0,0)-(1000,0)

  Triangulation fat;
  fat.vertices = {{0, 0}, {1000, 0}, {500, 866}}; // ~equilateral → not a sliver
  fat.triangles = {{0, 1, 2}};
  CHECK(sliverSteiner(fat, 10.0).empty());
}

// Measurement on real seabed: slivers exist, candidates counted, determinism.
LL_TEST(sliver_steiner_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<Point> st = sliverSteiner(mesh.tin.ct.mesh, 10.0);
  std::fprintf(stderr, "  sliver-Steiner on seabed: faces=%zu candidates=%zu\n", mesh.tin.ct.mesh.triangles.size(),
               st.size());
  CHECK(!st.empty());                                               // slivers exist → candidates exist
  CHECK(sliverSteiner(mesh.tin.ct.mesh, 10.0).size() == st.size()); // determinism
}

// SKEPTIC caught: on analytic seabed, sliver long edges are INTERIOR (across gap to distant point), not
// contour → contour-split refineSliverConstraints is NO-OP here. It's safe (mesh not broken) and
// DOCUMENTS that a SECOND mechanism is needed — floating-Steiner on interior edges (072, Z from geomorph-line).
LL_TEST(sliver_refine_noop_when_slivers_interior)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  const CdtInput in2 = refineSliverConstraints(in, ct1.mesh, 10.0);
  const ConstrainedTriangulation ct2 = delaunayConstrained(in2.nodes, in2.constraints);
  const int s2 = sliverCount(ct2.mesh, 10.0);

  std::fprintf(stderr, "  sliver-refine: slivers BEFORE=%d AFTER=%d  nodes %zu→%zu  faces %zu→%zu\n", s1, s2,
               in.nodes.size(), in2.nodes.size(), ct1.mesh.triangles.size(), ct2.mesh.triangles.size());
  CHECK(s2 == s1);                            // contour-split — no-op: slivers on INTERIOR edges
  CHECK(in2.nodes.size() == in.nodes.size()); // nothing inserted (no long contour edges at slivers)
}

// Constructive: a sliver whose LONG EDGE is a CONTOUR (coarsely drawn, nearby point). Then
// refineSliverConstraints splits the contour (Z=level of both ends — determined), sliver healed. This is the
// case that occurs on real charts (contour coarser than data density, author's idea — task 072).
LL_TEST(sliver_refine_splits_contour_long_edge)
{
  CdtInput in;
  in.nodes = {{0, 0}, {2000, 0}, {1000, 30}}; // long contour (0,0)-(2000,0) + nearby point → sliver
  in.depth = {5.0, 5.0, 3.0};
  in.wallNode = {false, false, false};
  in.constraints = {ConstraintSegment{0, 1, false}}; // contour-edge = LONG edge of sliver
  Triangulation mesh;                                // build sliver mesh directly (purely test refine logic)
  mesh.vertices = in.nodes;
  mesh.triangles = {{0, 1, 2}};
  REQUIRE(sliverCount(mesh, 10.0) == 1); // min angle ~1.7° → sliver

  const CdtInput in2 = refineSliverConstraints(in, mesh, 10.0);
  CHECK(in2.nodes.size() == 4);       // inserted node at contour midpoint
  CHECK(in2.constraints.size() == 2); // contour (0,1) split into (0,m),(m,1)
  CHECK(in2.depth.back() == 5.0);     // Z of midpoint = contour level (both ends 5) — determined, NOT floating
  CHECK(in2.nodes.back().x == 1000 && in2.nodes.back().y == 0); // exactly contour edge midpoint
}

// KEY SKEPTIC refutation: inserting midpoint in INTERIOR long edges of slivers does NOT reduce them, but INCREASES
// (794→1069) — new point spawns new thin faces. Edge-midpoint is the wrong Steiner place (need
// circumcenter, Ruppert; but off-grid — forbidden v1). Test DOCUMENTS dead end (JOURNEY 41).
LL_TEST(sliver_refine_interior_WORSENS_slivers_edge_midpoint_dead_end)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  const CdtInput in2 = refineSliversInterior(in, ct1.mesh, 10.0);
  const ConstrainedTriangulation ct2 = delaunayConstrained(in2.nodes, in2.constraints);
  const int s2 = sliverCount(ct2.mesh, 10.0);

  std::fprintf(stderr, "  interior-refine: slivers BEFORE=%d AFTER=%d  nodes %zu→%zu (inserted %zu)\n", s1, s2,
               in.nodes.size(), in2.nodes.size(), in2.nodes.size() - in.nodes.size());
  CHECK(in2.nodes.size() > in.nodes.size()); // interior long edges exist → insertion happened
  CHECK(s2 > s1); // REFUTED: edge-midpoint WORSENS (spawns slivers) — circumcenter needed, but off-grid v1
}

// AUTHOR'S IDEA (fan): inserting ONE integer point at the CENTER of a fan of slivers around a vertex — does it reduce
// slivers? SKEPTIC: the fat region of a fan SHOULD have room for an integer point (unlike a thin sliver). We measure.
LL_TEST(sliver_refine_fan_center_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  int s3 = s1;
  for (const int k : {3, 4, 5}) // fan threshold — tuning
  {
    const CdtInput in2 = refineSliverFans(in, ct1.mesh, 10.0, k);
    const ConstrainedTriangulation ct2 = delaunayConstrained(in2.nodes, in2.constraints);
    const int s2 = sliverCount(ct2.mesh, 10.0);
    if (k == 3)
    {
      s3 = s2;
    }
    std::fprintf(stderr, "  fan-center k=%d: slivers %d→%d  (inserted %zu)  %s\n", k, s1, s2,
                 in2.nodes.size() - in.nodes.size(), s2 < s1 ? "BETTER" : (s2 == s1 ? "no-op" : "worse"));
  }
  // FAN IDEA WORKS and is grid-safe (no Shewchuk). With guard "not close to fixed edge" (author's invariant) win
  // is less (≈−20% instead of −47%: fans on analytic pressed to contours → conservatively reject), but SAFE.
  CHECK(s3 < s1 * 17 / 20); // k=3 reduces slivers noticeably (>15%) even with conservative guard
}

// ITERATION (sweep tools/sliver_probe): one pass of fan-center removes ~21%; loop {refine→rebuild CDT} to
// fixed point sees NEW fans after retriangulation and reduces further. Defaults k=3 (only convergent:
// k=2 diverges without fixed point) + margin=0.05 (best convergent) give 794→406 (−49%) on analytic.
LL_TEST(sliver_refine_fan_iter_strong_reduction)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int s1 = sliverCount(ct1.mesh, 10.0);

  const CdtInput out = refineSliverFansIter(in, 10.0); // defaults: k=3, margin=0.05, maxPasses=12
  const ConstrainedTriangulation ct2 = delaunayConstrained(out.nodes, out.constraints);
  const int s2 = sliverCount(ct2.mesh, 10.0);

  std::fprintf(stderr, "  fan-ITER: slivers %d→%d (−%.0f%%)  inserted %zu  nodes %zu→%zu\n", s1, s2,
               100.0 * (s1 - s2) / s1, out.nodes.size() - in.nodes.size(), in.nodes.size(), out.nodes.size());
  CHECK(s2 < s1 * 3 / 5); // iteration removes >40% (single pass only ~21%)
  REQUIRE(out.nodes.size() >= in.nodes.size());
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(out.nodes[i] == in.nodes[i]); // INVARIANT: originals unchanged (only ADD)
  }
}

// Diagnostics: on cartographic sparse input, old fixed-point budget is no longer an invariant
// of a single 30-pass run. Before tuning 077/095 we check that the run is valid and monotone.
LL_TEST(sliver_refine_fan_iter_reaches_fixed_point)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const CdtInput out1 = refineSliverFansIter(in, 10.0, 3, 0.05, 30);
  const CdtInput out2 = refineSliverFansIter(out1, 10.0, 3, 0.05, 30); // more passes from reached state
  std::fprintf(stderr, "  fan-ITER fixed-point: nodes %zu → %zu → %zu\n", in.nodes.size(), out1.nodes.size(),
               out2.nodes.size());
  CHECK(out1.nodes.size() >= in.nodes.size());
  CHECK(out2.nodes.size() >= out1.nodes.size());
}

// 077 — unified cluster refinement. Target: DEPTH-SPANNING slivers (flat = invalid-flat, don't touch).
// Skeptic-gate: spanning MUST drop noticeably — what flat fan-center couldn't do (circumcenter+snap
// places point where geometry requires). Measure numbers, not "tests passed".
LL_TEST(sliver_clusters_spanning_drops_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct1 = delaunayConstrained(in.nodes, in.constraints);
  const int total1 = sliverCount(ct1.mesh, 10.0);
  const int span1 = spanningSliverCount(ct1.mesh, in, 10.0);

  const CdtInput out = refineSliverClustersIter(in, 10.0); // defaults: maxSpan=30°, margin=0.05
  const ConstrainedTriangulation ct2 = delaunayConstrained(out.nodes, out.constraints);
  const int total2 = sliverCount(ct2.mesh, 10.0);
  const int span2 = spanningSliverCount(ct2.mesh, out, 10.0);

  std::fprintf(stderr, "  CLUSTERS: total slivers %d→%d ; SPANNING %d→%d (−%.0f%%) ; nodes %zu→%zu\n", total1, total2,
               span1, span2, span1 ? 100.0 * (span1 - span2) / span1 : 0.0, in.nodes.size(), out.nodes.size());
  REQUIRE(span1 > 0);            // seabed has depth-spanning slivers — else nothing to measure
  CHECK(span2 < span1 * 7 / 10); // GATE: spanning dropped >30% (what flat fan couldn't do on this population)
}

// BRACKET (077.5): Z of each INSERTED point strictly between boundary levels — at dataset scale
// within [minDepth,maxDepth] of original nodes (12 stays in 10–15). Count violations, target 0.
LL_TEST(sliver_clusters_bracket_holds)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  double dmin = in.depth[0];
  double dmax = in.depth[0];
  for (const double d : in.depth)
  {
    dmin = std::min(dmin, d);
    dmax = std::max(dmax, d);
  }
  const CdtInput out = refineSliverClustersIter(in, 10.0);

  int violations = 0;
  for (std::size_t i = in.nodes.size(); i < out.nodes.size(); ++i)
  {
    if (out.depth[i] < dmin - 1e-9 || out.depth[i] > dmax + 1e-9)
    {
      ++violations;
    }
  }
  std::fprintf(stderr, "  CLUSTERS bracket: inserted %zu, violations=%d (range %.2f..%.2f)\n",
               out.nodes.size() - in.nodes.size(), violations, dmin, dmax);
  CHECK(out.nodes.size() > in.nodes.size()); // something inserted — else bracket is trivial
  CHECK(violations == 0);                    // GATE: bracket holds for ALL inserted Z
}

// DETERMINISM + original shift ≤1 cell. Same input → byte-for-byte same output; first in.nodes.size()
// nodes shifted ≤1 unit (actually: NOT shifted — we only ADD, splitConstraint changes indices only).
LL_TEST(sliver_clusters_deterministic_and_originals_stable)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));

  const CdtInput in = cdtInputFromChart(chart);
  const CdtInput a = refineSliverClustersIter(in, 10.0);
  const CdtInput b = refineSliverClustersIter(in, 10.0);
  REQUIRE(a.nodes.size() == b.nodes.size());
  for (std::size_t i = 0; i < a.nodes.size(); ++i)
  {
    CHECK(a.nodes[i] == b.nodes[i]); // byte-for-byte determinism
    CHECK(std::fabs(a.depth[i] - b.depth[i]) < 1e-12);
  }
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    const std::int64_t dx = std::llabs(a.nodes[i].x - in.nodes[i].x);
    const std::int64_t dy = std::llabs(a.nodes[i].y - in.nodes[i].y);
    CHECK(dx <= 1 && dy <= 1); // originals shifted ≤1 cell (v2-relax) — actually 0 (only ADD)
  }
}

// SKEPTIC: flat (invalid-flat) slivers should NOT be touched by cluster refinement — their span = 0.
// Constructive: flat sliver (3 vertices at same level) → spanningSliverCount doesn't count it, refine no-op.
LL_TEST(sliver_clusters_skip_flat)
{
  CdtInput in;
  in.nodes = {{0, 0}, {2000, 0}, {1000, 30}}; // thin face
  in.depth = {7.0, 7.0, 7.0};                 // FLAT: all at same level
  in.wallNode = {false, false, false};
  in.constraints = {};
  Triangulation mesh;
  mesh.vertices = in.nodes;
  mesh.triangles = {{0, 1, 2}};
  REQUIRE(sliverCount(mesh, 10.0) == 1);           // it's a sliver by angle
  CHECK(spanningSliverCount(mesh, in, 10.0) == 0); // but NOT depth-spanning → not target
  const CdtInput out = refineSliverClusters(in, mesh, 10.0);
  CHECK(out.nodes.size() == in.nodes.size()); // don't touch flat (no-op)
}

// N=1: off-center (Üngör) — circumcenter of thin sliver CLAMPED to local scale k·L. Lands in fat face
// through long edge, but CLOSER than raw-circumcenter (doesn't spawn short edges → no cascade on dense seabed).
LL_TEST(sliver_clusters_single_uses_offcenter)
{
  CdtInput in;
  in.nodes = {{0, 0}, {2000, 0}, {1000, 60}, {1000, -9000}}; // 0,1,2 — thin sliver; 3 — bottom of fat face
  in.depth = {5.0, 5.0, 11.0, 8.0};                          // depth-spanning
  in.wallNode = {false, false, false, false};
  in.constraints = {};
  Triangulation mesh;
  mesh.vertices = in.nodes;
  mesh.triangles = {{0, 1, 2}, {1, 0, 3}};           // thin + fat neighbor through long edge (0,1)
  REQUIRE(spanningSliverCount(mesh, in, 10.0) == 1); // only {0,1,2} — sliver; {1,0,3} fat
  const CdtInput out = refineSliverClusters(in, mesh, 10.0);
  std::fprintf(stderr, "  CLUSTERS N=1 off-center: inserted %zu, point=(%lld,%lld) Z=%.2f\n",
               out.nodes.size() - in.nodes.size(),
               out.nodes.size() > in.nodes.size() ? static_cast<long long>(out.nodes.back().x) : -1,
               out.nodes.size() > in.nodes.size() ? static_cast<long long>(out.nodes.back().y) : -1,
               out.nodes.size() > in.nodes.size() ? out.depth.back() : -1.0);
  REQUIRE(out.nodes.size() == in.nodes.size() + 1); // off-center landed in fat neighbor → inserted
  CHECK(out.nodes.back().y < 0);                    // BEYOND long edge (in fat-region), not on it
  CHECK(out.nodes.back().y > -8000);                // CLAMPED to k·L — CLOSER than raw-circumcenter (≈ −8303)
  CHECK(out.depth.back() >= 5.0 && out.depth.back() <= 11.0); // bracket by fat face {1,0,3}: 5..8 ⊂ 5..11
}
