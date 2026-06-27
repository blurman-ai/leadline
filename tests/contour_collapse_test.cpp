#include <cstdint>
#include <vector>

#include "cdt_input.h"
#include "preprocess/contour_collapse.h"
#include "test_harness.h"

using leadline::CdtInput;
using leadline::collapseContourNeedles;
using leadline::CollapseResult;
using leadline::ConstraintSegment;
using leadline::Point;

namespace
{

// Node: coordinate + depth (+ wall-flag default false).
void addNode(CdtInput &in, std::int64_t x, std::int64_t y, double d, bool wall = false)
{
  in.nodes.push_back(Point{x, y});
  in.depth.push_back(d);
  in.wallNode.push_back(wall);
}

bool hasDegenerateConstraint(const CdtInput &in)
{
  for (const ConstraintSegment &c : in.constraints)
  {
    if (c.u == c.v)
    {
      return true;
    }
  }
  return false;
}

} // namespace

// Subpixel needle (pair of contour vertices at Chebyshev distance 1) merges to single node,
// degenerate edge disappears, rest of polyline intact.
LL_TEST(collapse_merges_subpixel_needle)
{
  CdtInput in;
  addNode(in, 0, 0, 10.0);   // 0
  addNode(in, 100, 1, 10.0); // 1  (needle with 2: delta (1,0))
  addNode(in, 101, 1, 10.0); // 2
  addNode(in, 200, 0, 10.0); // 3
  in.constraints = {ConstraintSegment{0, 1, false}, ConstraintSegment{1, 2, false}, ConstraintSegment{2, 3, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 1);
  CHECK(r.stats.maxDisplacement == 1);
  CHECK(r.input.nodes.size() == 3); // 1 and 2 merged → 3 nodes
  CHECK(!hasDegenerateConstraint(r.input));
  CHECK(r.input.constraints.size() == 2); // degenerate (1-2) dropped
}

// Any original displacement ≤ 1 cell (Chebyshev).
LL_TEST(collapse_displacement_within_one_cell)
{
  CdtInput in;
  addNode(in, 0, 0, 5.0);
  addNode(in, 1, 1, 5.0); // Chebyshev 1 from node 0
  in.constraints = {ConstraintSegment{0, 1, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 1);
  CHECK(r.stats.maxDisplacement <= 1);
  CHECK(r.input.nodes.size() == 1);
}

// Pair farther than 1 cell does NOT merge (Chebyshev 2).
LL_TEST(collapse_leaves_far_pair)
{
  CdtInput in;
  addNode(in, 0, 0, 5.0);
  addNode(in, 2, 0, 5.0); // Chebyshev 2
  in.constraints = {ConstraintSegment{0, 1, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 0);
  CHECK(r.input.nodes.size() == 2);
}

// Wall edge doesn't merge even if ends nearly coincide.
LL_TEST(collapse_ignores_wall_edges)
{
  CdtInput in;
  addNode(in, 0, 0, 0.0, true);
  addNode(in, 1, 0, 0.0, true);
  in.constraints = {ConstraintSegment{0, 1, true}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 0);
  CHECK(r.input.nodes.size() == 2);
}

// Different depth levels don't merge (not same isobath).
LL_TEST(collapse_ignores_unequal_depth)
{
  CdtInput in;
  addNode(in, 0, 0, 10.0);
  addNode(in, 1, 0, 15.0);
  in.constraints = {ConstraintSegment{0, 1, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 0);
}

// Chain of three close vertices: only one pair merges per pass → contour doesn't
// collapse to point (≥2 nodes remain), displacement ≤ 1.
LL_TEST(collapse_does_not_collapse_chain_to_point)
{
  CdtInput in;
  addNode(in, 0, 0, 7.0);
  addNode(in, 1, 0, 7.0);
  addNode(in, 2, 0, 7.0);
  in.constraints = {ConstraintSegment{0, 1, false}, ConstraintSegment{1, 2, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.input.nodes.size() >= 2);
  CHECK(r.stats.maxDisplacement <= 1);
}

// Determinism: repeated run on same input gives identical result.
LL_TEST(collapse_is_deterministic)
{
  CdtInput in;
  addNode(in, 0, 0, 3.0);
  addNode(in, 1, 0, 3.0);
  addNode(in, 50, 50, 3.0);
  addNode(in, 51, 50, 3.0);
  in.constraints = {ConstraintSegment{0, 1, false}, ConstraintSegment{2, 3, false}};

  const CollapseResult a = collapseContourNeedles(in);
  const CollapseResult b = collapseContourNeedles(in);
  CHECK(a.stats.mergedPairs == b.stats.mergedPairs);
  CHECK(a.input.nodes.size() == b.input.nodes.size());
  for (std::size_t i = 0; i < a.input.nodes.size(); ++i)
  {
    CHECK(a.input.nodes[i].x == b.input.nodes[i].x);
    CHECK(a.input.nodes[i].y == b.input.nodes[i].y);
  }
}
