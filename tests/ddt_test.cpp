#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_ops.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "interpolate/ddt.h"
#include "point.h"
#include "predicates.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

constexpr double kScale = 1000.0; // units/meter of analytic Quantizer (zScale for ABN)

// Analytic scene (like gate / 041-test): real pipeline from analytic seabed (channel+bank+
// slope+wall). Rich enough in oblique faces for DDT to unfold.
TinField makeAnalytic()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

bool sameMesh(const Triangulation &a, const Triangulation &b)
{
  if (a.triangles.size() != b.triangles.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.triangles.size(); ++i)
  {
    if (a.triangles[i].a != b.triangles[i].a || a.triangles[i].b != b.triangles[i].b ||
        a.triangles[i].c != b.triangles[i].c)
    {
      return false;
    }
  }
  return true;
}

} // namespace

// Effect exists: on analytic data pass actually flips and reduces total ABN-cost.
LL_TEST(ddt_lowers_abn_on_analytic)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  CHECK(r.flips > 0);
  CHECK(r.abnAfter < r.abnBefore);
}

// Method invariant: total ABN-cost is MONOTONICALLY NON-INCREASING (flip criterion — full local Δ along
// diagonal+4 outer edges, not just diagonal → functional strictly decreases on flip).
LL_TEST(ddt_abn_monotone_nonincreasing)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale, 0.01, 0.0); // pure ABN (alignWeight=0): ABN is the functional itself
  CHECK(r.abnAfter <= r.abnBefore);
  // abnAfter, recomputed on final TIN, matches independent measurement (no drift).
  CHECK(abnCost(r.tin, kScale) == r.abnAfter);
}

// All final faces CCW and non-degenerate (flip only on strictly convex quads, exact orient2d).
LL_TEST(ddt_all_faces_ccw)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  const std::vector<Point> &v = r.tin.ct.mesh.vertices;
  for (const Triangle &t : r.tin.ct.mesh.triangles)
  {
    CHECK(orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                   v[static_cast<std::size_t>(t.c)]) > 0);
  }
}

// Originals immutable: vertices (xy) and depth unchanged — zero deviation.
LL_TEST(ddt_originals_zero_deviation)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  REQUIRE(r.tin.ct.mesh.vertices.size() == tin.ct.mesh.vertices.size());
  for (std::size_t i = 0; i < tin.ct.mesh.vertices.size(); ++i)
  {
    CHECK(r.tin.ct.mesh.vertices[i].x == tin.ct.mesh.vertices[i].x);
    CHECK(r.tin.ct.mesh.vertices[i].y == tin.ct.mesh.vertices[i].y);
  }
  REQUIRE(r.tin.depth.size() == tin.depth.size());
  for (std::size_t i = 0; i < tin.depth.size(); ++i)
  {
    CHECK(r.tin.depth[i] == tin.depth[i]);
  }
}

// Legality: CDT's constrained-segment list is untouched (we flip only triangles).
LL_TEST(ddt_constrained_list_immutable)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  REQUIRE(r.tin.ct.constrained.size() == tin.ct.constrained.size());
  for (std::size_t i = 0; i < tin.ct.constrained.size(); ++i)
  {
    CHECK(r.tin.ct.constrained[i].u == tin.ct.constrained[i].u);
    CHECK(r.tin.ct.constrained[i].v == tin.ct.constrained[i].v);
    CHECK(r.tin.ct.constrained[i].wall == tin.ct.constrained[i].wall);
  }
}

// Skeptic: no constrained/wall-edge vanished as a FACE EDGE (flip did not break them).
LL_TEST(ddt_constrained_edges_still_present)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);

  auto edgeSet = [](const Triangulation &m)
  {
    std::vector<std::array<int, 2>> es;
    for (const Triangle &t : m.triangles)
    {
      const std::array<std::array<int, 2>, 3> e = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
      for (auto pr : e)
      {
        es.push_back({std::min(pr[0], pr[1]), std::max(pr[0], pr[1])});
      }
    }
    return es;
  };
  const std::vector<std::array<int, 2>> after = edgeSet(r.tin.ct.mesh);

  int missing = 0;
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    const std::array<int, 2> key = {std::min(c.u, c.v), std::max(c.u, c.v)};
    missing += (std::find(after.begin(), after.end(), key) == after.end()) ? 1 : 0;
  }
  CHECK(missing == 0);
}

// Determinism: two runs → byte-identical TIN and equal number of flips.
LL_TEST(ddt_deterministic)
{
  const TinField tin = makeAnalytic();
  const DdtResult a = ddtSwap(tin, kScale);
  const DdtResult b = ddtSwap(tin, kScale);
  CHECK(a.flips == b.flips);
  CHECK(sameMesh(a.tin.ct.mesh, b.tin.ct.mesh));
}

// DoD-guard: pass does NOT create new slivers (min-angle < threshold) — direction-aware guard blocks
// oblique sub-floor sliver, allowing only thin faces ALONG feature. Sliver count does not grow.
LL_TEST(ddt_guard_no_new_slivers)
{
  const TinField tin = makeAnalytic();
  const DdtResult r = ddtSwap(tin, kScale);
  for (double a : {10.0, 20.0, 30.0})
  {
    CHECK(sliverCount(r.tin.ct.mesh, a) <= sliverCount(tin.ct.mesh, a));
  }
}

// Fixed-point: second pass on already-DDT mesh flips nothing (convergence).
LL_TEST(ddt_idempotent_second_pass)
{
  const TinField tin = makeAnalytic();
  const DdtResult once = ddtSwap(tin, kScale);
  const DdtResult twice = ddtSwap(once.tin, kScale);
  CHECK(twice.flips == 0);
  CHECK(sameMesh(twice.tin.ct.mesh, once.tin.ct.mesh));
}

// #232 restricted criterion: the stricter new-face angle floor blocks sub-floor swaps, an impossible
// floor blocks every swap (negative control), the high-stress gain exception restores the legacy pass
// when its threshold is below the pass significance floor (positive control), and the restricted pass
// stays deterministic, CCW, originals/constraints exact and monotone in ABN.
LL_TEST(ddt_restricted_guard_negative_and_stress_positive_controls)
{
  const TinField tin = makeAnalytic();
  const DdtResult legacy = ddtSwap(tin, kScale, 0.01, 0.0);
  DdtLimits floor24;
  floor24.restrictedMinAngleDeg = 24.0;
  const DdtResult restrictedA = ddtSwap(tin, kScale, 0.01, 0.0, floor24);
  const DdtResult restrictedB = ddtSwap(tin, kScale, 0.01, 0.0, floor24);
  CHECK(legacy.flips > 0);
  CHECK(restrictedA.flips == legacy.flips);
  CHECK(restrictedA.flips == restrictedB.flips);
  CHECK(sameMesh(restrictedA.tin.ct.mesh, restrictedB.tin.ct.mesh));
  CHECK(restrictedA.abnAfter <= restrictedA.abnBefore);

  DdtLimits floor35;
  floor35.restrictedMinAngleDeg = 35.0;
  const DdtResult blocked = ddtSwap(tin, kScale, 0.01, 0.0, floor35);
  CHECK(blocked.flips == 0);
  CHECK(sameMesh(blocked.tin.ct.mesh, tin.ct.mesh));

  DdtLimits stress = floor35;
  stress.restrictedStressGain = 0.009; // below the 0.01 pass significance floor: exception admits all
  const DdtResult allowed = ddtSwap(tin, kScale, 0.01, 0.0, stress);
  CHECK(allowed.flips == legacy.flips);
  CHECK(sameMesh(allowed.tin.ct.mesh, legacy.tin.ct.mesh));

  const std::vector<Point> &v = restrictedA.tin.ct.mesh.vertices;
  for (const Triangle &t : restrictedA.tin.ct.mesh.triangles)
  {
    CHECK(orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                   v[static_cast<std::size_t>(t.c)]) > 0);
  }
  REQUIRE(restrictedA.tin.ct.mesh.vertices.size() == tin.ct.mesh.vertices.size());
  REQUIRE(restrictedA.tin.depth.size() == tin.depth.size());
  for (std::size_t i = 0; i < tin.ct.mesh.vertices.size(); ++i)
  {
    CHECK(restrictedA.tin.ct.mesh.vertices[i] == tin.ct.mesh.vertices[i]);
    CHECK(restrictedA.tin.depth[i] == tin.depth[i]);
  }
  CHECK(restrictedA.tin.ct.constrained.size() == tin.ct.constrained.size());
  for (std::size_t i = 0; i < tin.ct.constrained.size(); ++i)
  {
    CHECK(restrictedA.tin.ct.constrained[i].u == tin.ct.constrained[i].u);
    CHECK(restrictedA.tin.ct.constrained[i].v == tin.ct.constrained[i].v);
    CHECK(restrictedA.tin.ct.constrained[i].wall == tin.ct.constrained[i].wall);
  }
}
