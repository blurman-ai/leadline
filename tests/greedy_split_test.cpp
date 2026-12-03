#include <cstdio>
#include <vector>

#include "cdt_input.h"
#include "contour_tin.h"
#include "dcel.h"
#include "interpolate/greedy_split.h"
#include "stage4.h"
#include "test_harness.h"
#include "validate/geometry_check.h"
#include "validate/lab_scene.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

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

GreedySplitParams testParams()
{
  GreedySplitParams p;
  p.insertionBudget = 64;
  return p;
}

bool sameTriangle(const Triangle &a, const Triangle &b) { return a.a == b.a && a.b == b.b && a.c == b.c; }

bool sameConstraint(const ConstraintSegment &a, const ConstraintSegment &b)
{
  return a.u == b.u && a.v == b.v && a.wall == b.wall;
}

} // namespace

LL_TEST(greedy_split_invariants_and_energy)
{
  const CurvyBase b = buildCurvyBase();
  const double before = greedySplitEnergy(b.mesh.tin, b.mesh.quant);
  const GreedySplitResult res = greedySplitDensify(b.mesh.tin, b.input, b.mesh.quant, testParams());
  std::printf("greedy_split_invariants_and_energy: kept=%d rejected=%d invalid=%d z=%d flips=%d EU=%.6g->%.6g\n",
              res.stats.kept, res.stats.rejected, res.stats.invalid, res.stats.zMoves, res.stats.flips,
              res.stats.energyBefore, res.stats.energyAfter);
  REQUIRE(res.stats.kept > 0);
  CHECK(res.stats.energyAfter < res.stats.energyBefore);
  CHECK(res.stats.bracketViolations == 0);
  CHECK(res.stats.originalsMoved == 0);
  CHECK(res.stats.invertedTriangles == 0);
  CHECK(res.stats.topologyViolations == 0);
  const Dcel dcel = buildDcel(res.tin.ct);
  const std::vector<Violation> violations = geometrySmokeCheck(res.tin, dcel);
  if (!violations.empty())
  {
    std::printf("first greedy topology violation: %s face=%d %s\n", violationKindName(violations[0].kind),
                violations[0].face, violations[0].detail.c_str());
  }
  CHECK(violations.empty());
  CHECK(res.stats.energyBefore == before);
  CHECK(res.input.nodes.size() == b.input.nodes.size() + static_cast<std::size_t>(res.stats.kept));
  for (std::size_t i = 0; i < b.input.nodes.size(); ++i)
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
  }
}

LL_TEST(greedy_split_deterministic)
{
  const CurvyBase b = buildCurvyBase();
  const GreedySplitResult r1 = greedySplitDensify(b.mesh.tin, b.input, b.mesh.quant, testParams());
  const GreedySplitResult r2 = greedySplitDensify(b.mesh.tin, b.input, b.mesh.quant, testParams());
  REQUIRE(r1.input.nodes.size() == r2.input.nodes.size());
  REQUIRE(r1.tin.ct.mesh.triangles.size() == r2.tin.ct.mesh.triangles.size());
  for (std::size_t i = 0; i < r1.input.nodes.size(); ++i)
  {
    CHECK(r1.input.nodes[i].x == r2.input.nodes[i].x);
    CHECK(r1.input.nodes[i].y == r2.input.nodes[i].y);
    CHECK(r1.input.depth[i] == r2.input.depth[i]);
  }
  for (std::size_t i = 0; i < r1.tin.ct.mesh.triangles.size(); ++i)
  {
    CHECK(sameTriangle(r1.tin.ct.mesh.triangles[i], r2.tin.ct.mesh.triangles[i]));
  }
  CHECK(r1.stats.kept == r2.stats.kept);
  CHECK(r1.stats.energyAfter == r2.stats.energyAfter);
}

LL_TEST(greedy_split_zero_budget_is_noop)
{
  const CurvyBase b = buildCurvyBase();
  GreedySplitParams p = testParams();
  p.insertionBudget = 0;
  const GreedySplitResult res = greedySplitDensify(b.mesh.tin, b.input, b.mesh.quant, p);
  CHECK(res.stats.kept == 0);
  CHECK(res.stats.attempts == 0);
  CHECK(res.stats.energyAfter == res.stats.energyBefore);
  CHECK(res.input.nodes.size() == b.input.nodes.size());
  CHECK(res.tin.ct.mesh.triangles.size() == b.mesh.tin.ct.mesh.triangles.size());
}
