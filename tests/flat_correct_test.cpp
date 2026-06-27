#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/flat_correct.h"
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

// Minimal scene: "one flat triangle + non-flat neighbor across free edge".
// Four vertices: A,B,C at depth 10 (flat face A,B,C), D at depth 20. Delaunay splits rhombus
// by diagonal A-B into (A,B,C)=flat and (A,B,D)=non-flat. Ware-flip A-B→C-D removes flat.
struct OneFlatScene
{
  TinField tin;
};

OneFlatScene makeOneFlat()
{
  std::vector<Point> pts = {{0, 0}, {2000, 0}, {1000, 2000}, {1000, -1000}};
  std::vector<double> depth = {10.0, 10.0, 10.0, 20.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  return OneFlatScene{buildTinField(ct, depth)};
}

// Scene: "flat pocket" — flat face where ALL neighbors are also flat/boundary — flip
// impossible (no depth change). Large flat square of 4 vertices at same level.
TinField makeFlatPocket()
{
  std::vector<Point> pts = {{0, 0}, {2000, 0}, {2000, 2000}, {0, 2000}};
  std::vector<double> depth = {10.0, 10.0, 10.0, 10.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  return buildTinField(ct, depth);
}

// Analytic scene (like gate / probe): real pipeline from analytic seabed.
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
  resolveWallNodeDepth(buildDcel(ct), in);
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

// Detection: exactly one flat face in scene with one flat face; and it is corrected.
LL_TEST(flat_detect_and_correct_one)
{
  const OneFlatScene sc = makeOneFlat();
  REQUIRE(flatFaceCount(sc.tin) == 1); // exactly (A,B,C)

  const FlatCorrectResult r = correctFlatFaces(sc.tin);
  CHECK(r.flatBefore == 1);
  CHECK(r.flips == 1);
  CHECK(r.flatAfter == 0); // no terraces remain
}

// Skeptic (manual case): after flip BOTH new faces contain depth 20 (vertex D) — none
// are flat; all faces CCW (exact orient2d > 0). Depth change > 0 on each face.
LL_TEST(flat_correct_new_faces_nondegenerate)
{
  const OneFlatScene sc = makeOneFlat();
  const FlatCorrectResult r = correctFlatFaces(sc.tin);
  const std::vector<Point> &v = r.tin.ct.mesh.vertices;
  for (int f = 0; f < static_cast<int>(r.tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = r.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    CHECK(orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                   v[static_cast<std::size_t>(t.c)]) > 0); // non-degenerate, CCW
    CHECK(!isFlatFace(r.tin, f));                          // depth change
  }
}

// Skeptic: closed pocket — flip doesn't help, face remains, method does NOT fabricate result.
LL_TEST(flat_pocket_left_alone)
{
  const TinField tin = makeFlatPocket();
  const int before = flatFaceCount(tin);
  REQUIRE(before == 2); // two flat triangles of square
  const FlatCorrectResult r = correctFlatFaces(tin);
  CHECK(r.flips == 0);
  CHECK(r.flatAfter == before); // honest remainder (no depth change — §040)
}

// Legality: constrained edges (contours/walls) are not flipped; set of constrained edges unchanged.
LL_TEST(flat_constrained_edges_immutable)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);
  // List of constrained segments of CDT is not touched by correction (we only change triangles).
  REQUIRE(r.tin.ct.constrained.size() == tin.ct.constrained.size());
  for (std::size_t i = 0; i < tin.ct.constrained.size(); ++i)
  {
    CHECK(r.tin.ct.constrained[i].u == tin.ct.constrained[i].u);
    CHECK(r.tin.ct.constrained[i].v == tin.ct.constrained[i].v);
    CHECK(r.tin.ct.constrained[i].wall == tin.ct.constrained[i].wall);
  }
}

// Skeptic: no constrained/wall edge disappeared from TIN as EDGE of face (immutable topologically).
// Collect set of constrained edges and verify each is present among face edges
// before and after — flip did not break them.
LL_TEST(flat_constrained_edges_still_present)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);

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
    bool found = false;
    for (const auto &e : after)
    {
      if (e == key)
      {
        found = true;
        break;
      }
    }
    missing += found ? 0 : 1;
  }
  CHECK(missing == 0); // each constrained edge is still an edge of some face
}

// Originals immutable: vertices (xy) and depth unchanged — zero deviation.
LL_TEST(flat_originals_zero_deviation)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);
  REQUIRE(r.tin.ct.mesh.vertices.size() == tin.ct.mesh.vertices.size());
  for (std::size_t i = 0; i < tin.ct.mesh.vertices.size(); ++i)
  {
    CHECK(r.tin.ct.mesh.vertices[i].x == tin.ct.mesh.vertices[i].x);
    CHECK(r.tin.ct.mesh.vertices[i].y == tin.ct.mesh.vertices[i].y);
  }
  REQUIRE(r.tin.depth.size() == tin.depth.size());
  for (std::size_t i = 0; i < tin.depth.size(); ++i)
  {
    CHECK(r.tin.depth[i] == tin.depth[i]); // depth by index unchanged
  }
}

// Correction actually reduces number of flat faces on analytic (effect visible).
LL_TEST(flat_reduces_on_analytic)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);
  CHECK(r.flips > 0);
  CHECK(r.flatAfter < r.flatBefore);
}

// Determinism: two runs → byte-identical TIN.
LL_TEST(flat_deterministic)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult a = correctFlatFaces(tin);
  const FlatCorrectResult b = correctFlatFaces(tin);
  CHECK(a.flips == b.flips);
  CHECK(sameMesh(a.tin.ct.mesh, b.tin.ct.mesh));
}
