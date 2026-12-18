#include <algorithm>
#include <cmath>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "point.h"
#include "test_harness.h"
#include "tin_build.h"

using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::contourLevel;
using leadline::contourLevelExactEdges;
using leadline::delaunayConstrained;
using leadline::IsoLevel;
using leadline::Point;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;

namespace
{

// Single triangle with specified corner depths: nodes (0,0),(100,0),(50,80) in input order.
TinField triTin(double d0, double d1, double d2)
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, d0}, Sounding{Point{100, 0}, d1}, Sounding{Point{50, 80}, d2}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

bool finiteSeg(const leadline::IsoSeg &s)
{
  return std::isfinite(s.ax) && std::isfinite(s.ay) && std::isfinite(s.bx) && std::isfinite(s.by);
}

} // namespace

// Specific manual case: depths {10,20,10}, L=15 -> segment along midpoints of straddling edges.
LL_TEST(contour_single_triangle_midpoints)
{
  const TinField tin = triTin(10.0, 20.0, 10.0);
  const IsoLevel lv = contourLevel(tin, 15.0);
  REQUIRE(lv.segs.size() == 1);
  const leadline::IsoSeg &s = lv.segs[0];
  CHECK(s.ax == 50.0 && s.ay == 0.0);  // midpoint of edge (0,0)-(100,0): 10->20
  CHECK(s.bx == 75.0 && s.by == 40.0); // midpoint of edge (100,0)-(50,80): 20->10
  CHECK(finiteSeg(s));
}

// Level outside depth range of face -> empty.
LL_TEST(contour_no_crossing_outside_range)
{
  const TinField tin = triTin(10.0, 20.0, 10.0);
  CHECK(contourLevel(tin, 25.0).segs.empty()); // deeper than all corners
  CHECK(contourLevel(tin, 5.0).segs.empty());  // shallower than all corners
}

// Level exactly at an isolated extreme vertex (every neighbour on one side): its level set is a
// single point, so the walk classifies the vertex with its neighbours and draws nothing. The old
// rule drew a 1e-9 loop here; with a ridge of such vertices that loop became the zero-width
// there-and-back spike of #223. No segment means no degree-1 end either (#151).
LL_TEST(contour_isolated_level_peak_draws_no_sliver)
{
  const TinField tin = triTin(15.0, 10.0, 10.0); // vertex 0 == L, rest below
  CHECK(contourLevel(tin, 15.0).segs.empty());
}

// Level at a vertex whose other corners straddle the level: the tie is symbolically perturbed (#151),
// so the crossing near the level vertex moves just inside its edge and the segment is non-degenerate.
LL_TEST(contour_vertex_on_level_emits_non_degenerate_tie_segment)
{
  const TinField tin = triTin(15.0, 10.0, 20.0); // vertex 0 == L, one neighbour below, one above
  const IsoLevel lv = contourLevel(tin, 15.0);
  REQUIRE(lv.segs.size() == 1);
  const leadline::IsoSeg &s = lv.segs[0];
  CHECK(finiteSeg(s));
  CHECK(s.ax != s.bx || s.ay != s.by);
  const double nearV0 = std::min(std::hypot(s.ax, s.ay), std::hypot(s.bx, s.by));
  CHECK(nearV0 < 1e-6); // one end pinned to the level vertex
}

// Level at vertex, but isolevel is real (vertex at segment endpoint) -> one valid segment.
LL_TEST(contour_vertex_on_level_valid_segment)
{
  const TinField tin = triTin(10.0, 20.0, 15.0); // vertex 2 == L, between shallower and deeper
  const IsoLevel lv = contourLevel(tin, 15.0);
  REQUIRE(lv.segs.size() == 1);
  CHECK(finiteSeg(lv.segs[0]));
}

// #156 phase-0 probe: depths (L,L,deeper) mathematically intersect the horizontal plane in the
// exact-level edge. Strict extraction sees no straddle; exact-edge topology emits that edge once.
LL_TEST(contour_exact_edge_is_the_level_intersection)
{
  const TinField tin = triTin(10.0, 10.0, 11.0);
  CHECK(contourLevel(tin, 10.0).segs.empty());
  const IsoLevel lv = contourLevelExactEdges(tin, 10.0);
  REQUIRE(lv.segs.size() == 1);
  CHECK(lv.segs[0].ax == 0.0 && lv.segs[0].ay == 0.0);
  CHECK(lv.segs[0].bx == 100.0 && lv.segs[0].by == 0.0);
}

// A wholly level face is a plateau area, not a line: the probe does not invent interior edges.
LL_TEST(contour_exact_edges_skip_wholly_level_faces)
{
  const TinField tin = triTin(10.0, 10.0, 10.0);
  CHECK(contourLevelExactEdges(tin, 10.0).segs.empty());
}

// #223: a chain of exact-level vertices whose off-level neighbours all lie below (a sounding ridge
// touching the level) is a zero-area level set. It must not produce the there-and-back sliver along
// the chain; a chain with a neighbour above still contours as before.
namespace
{

TinField ridgeTin(double side1, double side2)
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, 10.0}, Sounding{Point{100, 0}, 10.0}, Sounding{Point{200, 0}, 10.0},
                 Sounding{Point{100, 80}, side1}, Sounding{Point{100, -80}, side2}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

} // namespace

LL_TEST(contour_level_ridge_with_neighbours_below_draws_nothing)
{
  CHECK(contourLevel(ridgeTin(5.0, 6.0), 10.0).segs.empty());
}

// The JP44 shape: the chain A(0,0)-B(100,0)-C(200,0) touches deeper water only at its end C (E at
// (300,0) is deeper). The old tie drew a tongue along A-B-C and back; now only C keeps the tie, so
// the contour closes around C-E and nothing is drawn along A-B.
LL_TEST(contour_level_tongue_is_cut_back_to_the_deeper_end)
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, 10.0},   Sounding{Point{100, 0}, 10.0}, Sounding{Point{200, 0}, 10.0},
                 Sounding{Point{300, 0}, 15.0}, Sounding{Point{100, 80}, 5.0}, Sounding{Point{100, -80}, 6.0}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const TinField tin = buildTinField(ct, in.depth);
  const IsoLevel lv = contourLevel(tin, 10.0);
  REQUIRE(!lv.segs.empty());
  for (const leadline::IsoSeg &s : lv.segs)
  {
    CHECK(finiteSeg(s));
    CHECK(s.ax > 150.0 && s.bx > 150.0); // nothing along A-B
  }
}

LL_TEST(contour_level_ridge_with_neighbour_above_still_contours)
{
  const IsoLevel lv = contourLevel(ridgeTin(5.0, 15.0), 10.0);
  CHECK(!lv.segs.empty());
  for (const leadline::IsoSeg &s : lv.segs)
  {
    CHECK(finiteSeg(s));
    CHECK(s.ax != s.bx || s.ay != s.by);
  }
}
