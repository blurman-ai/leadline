#include <cstdio>
#include <cstdlib>
#include <vector>

#include "cdt_input.h"
#include "contour_tin.h"
#include "geomorph/flat_correct.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/strip_refine.h"
#include "stage4.h"
#include "test_harness.h"
#include "validate/geometry_snapshot.h"
#include "validate/iso_eye.h"
#include "validate/lab_scene.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

// The #146 working set on the curvy scene: thinned chart (10 m held out), its naive P1 mesh, and the
// index-aligned CdtInput.
struct CurvyBase
{
  SparseChart chart;
  Stage4Mesh mesh;
  CdtInput input;
};

CurvyBase buildCurvyBase()
{
  const CurvyScene scene = buildCurvyScene();
  const SparseChart thinned = holdOutLevel(scene.chart, scene.holdoutLevel).chart;
  return CurvyBase{thinned, buildMeshFromChart(thinned), cdtInputFromChart(thinned)};
}

bool sameConstraint(const ConstraintSegment &a, const ConstraintSegment &b)
{
  return a.u == b.u && a.v == b.v && a.wall == b.wall;
}

} // namespace

// originals-exact: every original node keeps its exact coordinate and depth through the refinement;
// constraints are untouched (no synthetic constrained edges) and the appended nodes are free.

// The mechanisms under test here (profile-z spanning insertions, bend recovery, sounding pull on
// Steiner tails) live in the SPANNING regime; production defaults are ears-only for real-ENC
// safety (#150, 2026-12-01).
StripRefineParams spanningParams()
{
  StripRefineParams p;
  p.spanning = true;
  p.flatEarsOnly = false;
  return p;
}

LL_TEST(strip_refine_originals_exact)
{
  const CurvyBase b = buildCurvyBase();
  REQUIRE(b.mesh.tin.ct.mesh.vertices.size() == b.input.nodes.size());
  const MeshSnapshot before = captureSnapshot(b.mesh.tin);
  const StripRefineResult res = stripRefine(b.mesh.tin, b.input, b.chart, spanningParams());
  const MeshDiff diff = diffSnapshots(before, captureSnapshot(res.tin));
  CHECK(diff.movedSourceVertices.empty());
  CHECK(diff.maxZDelta == 0.0);

  const std::size_t orig = b.input.nodes.size();
  REQUIRE(res.input.nodes.size() > orig);
  for (std::size_t i = 0; i < orig; ++i)
  {
    CHECK(res.input.nodes[i].x == b.input.nodes[i].x);
    CHECK(res.input.nodes[i].y == b.input.nodes[i].y);
    CHECK(res.input.depth[i] == b.input.depth[i]);
    CHECK(res.input.wallNode[i] == b.input.wallNode[i]);
  }
  REQUIRE(res.input.constraints.size() == b.input.constraints.size());
  for (std::size_t i = 0; i < res.input.constraints.size(); ++i)
  {
    CHECK(sameConstraint(res.input.constraints[i], b.input.constraints[i]));
    CHECK(res.input.constraints[i].u < static_cast<int>(orig)); // constraints reference originals only
    CHECK(res.input.constraints[i].v < static_cast<int>(orig));
  }
  std::printf("strip_refine_originals_exact: originals=%zu inserted=%d max_z_delta=%.1f\n", orig, res.stats.inserted,
              diff.maxZDelta);
}

// bracket: every inserted vertex is a free integer-grid Steiner point whose depth lies strictly
// inside the charted bracket its position maps to; no raw profile sample left the bracket.
LL_TEST(strip_refine_bracket)
{
  const CurvyBase b = buildCurvyBase();
  const StripRefineResult res = stripRefine(b.mesh.tin, b.input, b.chart, spanningParams());
  REQUIRE(res.stats.inserted > 0);
  CHECK(res.stats.bracketViolations == 0);

  const std::size_t orig = b.input.nodes.size();
  const LevelLines ll = buildLevelLines(b.chart);
  REQUIRE(ll.levels.size() == 2); // thinned curvy ladder: {5, 15}
  CHECK(ll.levels[0] == 5.0);
  CHECK(ll.levels[1] == 15.0);
  for (std::size_t i = orig; i < res.input.nodes.size(); ++i)
  {
    const Point &p = res.input.nodes[static_cast<std::size_t>(i)];
    const double z = res.input.depth[i];
    CHECK(z > 5.0);
    CHECK(z < 15.0);
    // The position itself must map back into the same bracket (stitched lines, grid doubles).
    const HormannSample hs = hormannAtDepth(ll, {static_cast<double>(p.x), static_cast<double>(p.y)}, z);
    CHECK(hs.ok);
    CHECK(hs.l1 == 5.0);
    CHECK(hs.l2 == 15.0);
    // Free vertex: it exists as a grid vertex of the rebuilt TIN.
    bool found = false;
    for (const Point &v : res.tin.ct.mesh.vertices)
    {
      if (v.x == p.x && v.y == p.y)
      {
        found = true;
      }
    }
    CHECK(found);
  }
  std::printf("strip_refine_bracket: inserted=%d violations=%d rejected=%d passes=%d\n", res.stats.inserted,
              res.stats.bracketViolations, res.stats.rejected, res.stats.passes);
}

// curved_bend_recovery: with the strip densification the reconstruction of the hidden 10 m rung
// moves measurably closer to the truth in the bracketed strip (mean and max down, isobath smoother),
// and on the v2 verification scene — whose mesh actually carries flat bend-ear pockets (the curvy
// mesh has none: its soundings split every same-rung face) — the flat-face count decreases.
LL_TEST(strip_refine_curved_bend_recovery)
{
  const StripBenchResult base = runCurvyBenchmark();
  StripBenchOptions strip;
  strip.densify = StripDensify::StripRefine;
  strip.stripParams = spanningParams(); // bend recovery is a spanning-regime property (#150)
  const StripBenchResult refined = runCurvyBenchmark(strip);
  REQUIRE(base.mesh.has_value());
  REQUIRE(refined.mesh.has_value());

  const IsoStats isoBase = isoStats(base.reconstruction, base.mesh->quant.scaleX());
  const IsoStats isoRefined = isoStats(refined.reconstruction, refined.mesh->quant.scaleX());
  std::printf("strip_refine_curved_bend_recovery: recon bracketed n=%d->%d mean=%.4f->%.4f p95=%.4f->%.4f "
              "max=%.4f->%.4f inserted=%d iso comp=%zu->%zu tiny=%d->%d turn=%.4f->%.4f\n",
              base.reconBracketed.n, refined.reconBracketed.n, base.reconBracketed.mean, refined.reconBracketed.mean,
              base.reconBracketed.p95, refined.reconBracketed.p95, base.reconBracketed.max, refined.reconBracketed.max,
              refined.stripStats.has_value() ? refined.stripStats->inserted : -1, isoBase.components,
              isoRefined.components, isoBase.tiny, isoRefined.tiny, isoBase.meanTurnDeg, isoRefined.meanTurnDeg);

  REQUIRE(refined.reconBracketed.n > 0);
  CHECK(refined.reconBracketed.mean < base.reconBracketed.mean);
  CHECK(refined.reconBracketed.max < base.reconBracketed.max);
  CHECK(refined.reconBracketed.p95 < base.reconBracketed.p95);
  // Invariant integrity end-to-end on the refined bench surface.
  REQUIRE(refined.stripStats.has_value());
  CHECK(refined.stripStats->bracketViolations == 0);

  // Flat bend ears: the v2 scene's naive mesh carries flat same-rung pockets; profile-z Steiner
  // points inside them (polarity from the free-edge neighbours) must reduce their count.
  const LabScene v2 = buildLabScene("v2");
  const SparseChart &chart = v2.mesh.chart;
  const CdtInput in = cdtInputFromChart(chart);
  const StripRefineResult rr = stripRefine(v2.mesh.tin, in, chart, spanningParams());
  std::printf("strip_refine_curved_bend_recovery: v2 inserted=%d flat=%d->%d violations=%d\n", rr.stats.inserted,
              rr.stats.flatBefore, rr.stats.flatAfter, rr.stats.bracketViolations);
  CHECK(rr.stats.flatBefore > 0);
  CHECK(rr.stats.flatAfter < rr.stats.flatBefore);
  CHECK(rr.stats.bracketViolations == 0);
}

// determinism: same input + flags produce byte-identical node sets, depths, and reconstruction.
LL_TEST(strip_refine_determinism)
{
  const CurvyBase b = buildCurvyBase();
  const StripRefineParams params = spanningParams();
  const StripRefineResult r1 = stripRefine(b.mesh.tin, b.input, b.chart, params);
  const StripRefineResult r2 = stripRefine(b.mesh.tin, b.input, b.chart, params);
  REQUIRE(r1.input.nodes.size() == r2.input.nodes.size());
  for (std::size_t i = 0; i < r1.input.nodes.size(); ++i)
  {
    CHECK(r1.input.nodes[i].x == r2.input.nodes[i].x);
    CHECK(r1.input.nodes[i].y == r2.input.nodes[i].y);
    CHECK(r1.input.depth[i] == r2.input.depth[i]);
  }
  CHECK(r1.stats.inserted == r2.stats.inserted);
  CHECK(r1.stats.rejected == r2.stats.rejected);
  CHECK(r1.stats.passes == r2.stats.passes);
  CHECK(r1.stats.flatAfter == r2.stats.flatAfter);
  CHECK(r1.tin.ct.mesh.triangles.size() == r2.tin.ct.mesh.triangles.size());

  StripBenchOptions strip;
  strip.densify = StripDensify::StripRefine;
  const StripBenchResult b1 = runCurvyBenchmark(strip);
  const StripBenchResult b2 = runCurvyBenchmark(strip);
  REQUIRE(b1.reconstruction.size() == b2.reconstruction.size());
  for (std::size_t i = 0; i < b1.reconstruction.size(); ++i)
  {
    const Segment &s1 = b1.reconstruction[i];
    const Segment &s2 = b2.reconstruction[i];
    CHECK(s1.a.x == s2.a.x && s1.a.y == s2.a.y && s1.b.x == s2.b.x && s1.b.y == s2.b.y);
  }
  std::printf("strip_refine_determinism: nodes=%zu recon_segs=%zu\n", r1.input.nodes.size(), b1.reconstruction.size());
}
