#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/flat_correct.h"
#include "interpolate/refine.h"
#include "interpolate/sample.h"
#include "point.h"
#include "predicates.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// CdtInput aligned with TinField by indices (nodes = vertices, no constraints). For synthetic
// scenes built by delaunayConstrained(pts, {}).
CdtInput inputFor(const TinField &tin)
{
  CdtInput in;
  in.nodes = tin.ct.mesh.vertices;
  in.depth = tin.depth;
  in.wallNode.assign(in.nodes.size(), false);
  return in;
}

// Closed flat "pocket": a square of 4 vertices at the same level. Swap is powerless (no level change) —
// insertion is needed (flat_correct.h §040). Delaunay splits into 2 flat faces.
TinField makeFlatPocket()
{
  std::vector<Point> pts = {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}};
  std::vector<double> depth = {10.0, 10.0, 10.0, 10.0};
  return buildTinField(delaunayConstrained(pts, {}), depth);
}

// Scene with NON-flat large faces: a square with different depths at the corners.
TinField makeSlope()
{
  std::vector<Point> pts = {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}};
  std::vector<double> depth = {10.0, 12.0, 16.0, 14.0};
  return buildTinField(delaunayConstrained(pts, {}), depth);
}

// Real pipeline from an analytic seabed (like gate / probe). Returns TIN and CdtInput aligned
// by indices (in.nodes == ct.mesh.vertices; resolveWallNodeDepth changes depth only).
struct Analytic
{
  TinField tin;
  CdtInput in;
};

Analytic makeAnalytic()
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
  resolveWallNodeDepth(buildDcel(ct), in);
  return Analytic{buildTinField(ct, in.depth), std::move(in)};
}

// Each Steiner vertex (index >= origCount) lies strictly INSIDE some face of the result: the sign
// of orient2d for all 3 edges is the same and nonzero. (The vertex itself is a grid node, but by construction a
// centroid.)
int strictlyInsideOriginalFace(const TinField &before, const Dcel &dcel, const Point &p)
{
  const int f = locateFace(dcel, p, 0);
  if (f < 0)
  {
    return -1;
  }
  const Triangle &t = before.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const Point &a = before.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = before.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = before.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const bool inside = orient2d(a, b, p) > 0 && orient2d(b, c, p) > 0 && orient2d(c, a, p) > 0;
  return inside ? f : -1;
}

} // namespace

// Finding 040: a purely flat pocket cannot be split by centroid — the centroid of a flat face inherits the same
// depth, new faces remain flat (count does not decrease). Geometry is powerless without gradient; the pocket
// is handled by Stage 4 depth interpolation. Test explicitly captures this limitation.
LL_TEST(refine_flat_pocket_not_reduced_by_centroid)
{
  const TinField tin = makeFlatPocket();
  REQUIRE(flatFaceCount(tin) == 2);
  RefineParams p;
  p.refineFlat = true; // diagnostic mode
  p.maxMeanEdge = 0.0;
  const RefineResult r = refine(tin, inputFor(tin), p);
  CHECK(r.stats.inserted >= 1);
  CHECK(r.stats.bracketViolations == 0);          // centroid depth = same level → in bracket [d,d]
  CHECK(r.stats.flatAfter >= r.stats.flatBefore); // did NOT decrease (honest finding)
}

// Large NON-flat face (different levels): splitting by centroid removes flat faces around it —
// flat count decreases. Steiner insertion actually works here.
LL_TEST(refine_large_nonflat_reduces_flat)
{
  const TinField tin = makeSlope();
  RefineParams p;
  p.refineFlat = false;
  p.maxMeanEdge = 1000.0;
  const RefineResult r = refine(tin, inputFor(tin), p);
  CHECK(r.stats.inserted >= 1);
  CHECK(r.stats.flatAfter <= r.stats.flatBefore);
}

// Originals immutable: each original vertex appears in the result with ZERO coordinate and depth deviation
// (the first origCount nodes are not moved, not reordered).
LL_TEST(refine_originals_exact_synth)
{
  const TinField tin = makeSlope();
  const CdtInput in = inputFor(tin);
  RefineParams p;
  p.refineFlat = false;
  p.maxMeanEdge = 1000.0; // large faces — all square faces are big
  const RefineResult r = refine(tin, in, p);
  REQUIRE(r.stats.inserted >= 1);
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == in.nodes[i]);
    CHECK(r.input.depth[i] == in.depth[i]);
  }
}

// Each Steiner vertex strictly inside the original face (exact orient2d) and its depth is within the bracket
// of that face (convex barycentric). Zero constructed intersections (centroid is an integer point inside).
LL_TEST(refine_inside_and_bracket)
{
  const TinField tin = makeSlope();
  const CdtInput in = inputFor(tin);
  const Dcel dcel = buildDcel(tin.ct);
  RefineParams p;
  p.refineFlat = false;
  p.maxMeanEdge = 1000.0;
  const RefineResult r = refine(tin, in, p);
  REQUIRE(r.stats.inserted >= 1);
  CHECK(r.stats.bracketViolations == 0);
  for (std::size_t i = in.nodes.size(); i < r.input.nodes.size(); ++i)
  {
    const Point &s = r.input.nodes[i];
    const int f = strictlyInsideOriginalFace(tin, dcel, s);
    CHECK(f >= 0);
    if (f >= 0)
    {
      const std::array<double, 3> d = faceDepths(tin, f);
      const double lo = std::min({d[0], d[1], d[2]});
      const double hi = std::max({d[0], d[1], d[2]});
      CHECK(r.input.depth[i] >= lo && r.input.depth[i] <= hi);
    }
  }
}

// Real seabed: originals exact, bracket=0, flat faces not increased, insertions made.
LL_TEST(refine_real_chart_invariants)
{
  const Analytic a = makeAnalytic();
  const Dcel dcel = buildDcel(a.tin.ct);
  RefineParams p;
  p.refineFlat = false; // large faces of real chart (sparse data)
  p.maxMeanEdge = 40000.0;
  const RefineResult r = refine(a.tin, a.in, p);
  CHECK(r.stats.inserted >= 1);
  CHECK(r.stats.bracketViolations == 0);
  CHECK(r.stats.flatAfter < r.stats.flatBefore); // splitting large faces removes false terraces
  for (std::size_t i = 0; i < a.in.nodes.size(); ++i)
  {
    CHECK(r.input.nodes[i] == a.in.nodes[i]);
    CHECK(r.input.depth[i] == a.in.depth[i]);
  }
  for (std::size_t i = a.in.nodes.size(); i < r.input.nodes.size(); ++i)
  {
    const int f = strictlyInsideOriginalFace(a.tin, dcel, r.input.nodes[i]);
    CHECK(f >= 0);
  }
}

// Determinism: two runs on the same scene produce identical TIN (nodes, depths, triangles).
LL_TEST(refine_deterministic)
{
  const TinField tin = makeSlope();
  const CdtInput in = inputFor(tin);
  RefineParams p;
  p.maxMeanEdge = 1000.0;
  const RefineResult a = refine(tin, in, p);
  const RefineResult b = refine(tin, in, p);
  REQUIRE(a.input.nodes.size() == b.input.nodes.size());
  for (std::size_t i = 0; i < a.input.nodes.size(); ++i)
  {
    CHECK(a.input.nodes[i] == b.input.nodes[i]);
    CHECK(a.input.depth[i] == b.input.depth[i]);
  }
  REQUIRE(a.tin.ct.mesh.triangles.size() == b.tin.ct.mesh.triangles.size());
  for (std::size_t i = 0; i < a.tin.ct.mesh.triangles.size(); ++i)
  {
    CHECK(a.tin.ct.mesh.triangles[i].a == b.tin.ct.mesh.triangles[i].a);
    CHECK(a.tin.ct.mesh.triangles[i].b == b.tin.ct.mesh.triangles[i].b);
    CHECK(a.tin.ct.mesh.triangles[i].c == b.tin.ct.mesh.triangles[i].c);
  }
}
