#include <cmath>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "test_harness.h"
#include "tin_field.h"
#include "validate/geometry_check.h"

using namespace leadline;

namespace
{

// Helper: build a minimal TinField with a single triangle.
TinField singleTriangleTin()
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices.push_back(Point{0, 0});
  ct.mesh.vertices.push_back(Point{100, 0});
  ct.mesh.vertices.push_back(Point{50, 100});
  ct.mesh.triangles.push_back(Triangle{0, 1, 2});
  TinField tin;
  tin.ct = std::move(ct);
  tin.depth.push_back(10.0);
  tin.depth.push_back(10.0);
  tin.depth.push_back(10.0);
  return tin;
}

// Helper: build a minimal Dcel for a single triangle (no boundary edges, no walls).
Dcel singleTriangleDcel()
{
  Dcel d;
  d.vertices.push_back(Point{0, 0});
  d.vertices.push_back(Point{100, 0});
  d.vertices.push_back(Point{50, 100});

  // Three half-edges for face 0:
  // he[0]: edge 0->1, face 0, twin -1 (boundary)
  // he[1]: edge 1->2, face 0, twin -1 (boundary)
  // he[2]: edge 2->0, face 0, twin -1 (boundary)
  d.halfEdges.push_back(HalfEdge{0, -1, 1, 0, false, false});
  d.halfEdges.push_back(HalfEdge{1, -1, 2, 0, false, false});
  d.halfEdges.push_back(HalfEdge{2, -1, 0, 0, false, false});

  return d;
}

} // namespace

// Clean mesh (valid triangle, valid depth, valid DCEL) should produce zero violations.
LL_TEST(geometry_check_clean_mesh)
{
  TinField tin = singleTriangleTin();
  Dcel dcel = singleTriangleDcel();

  const auto violations = geometrySmokeCheck(tin, dcel);

  CHECK(violations.empty());
}

// A vertex with NAN depth should produce a NonFiniteDepth violation.
LL_TEST(geometry_check_nonfinite_nan)
{
  TinField tin = singleTriangleTin();
  Dcel dcel = singleTriangleDcel();
  tin.depth[1] = std::nan(""); // vertex 1 gets NAN

  const auto violations = geometrySmokeCheck(tin, dcel);

  CHECK(violations.size() == 1);
  CHECK(violations[0].kind == ViolationKind::NonFiniteDepth);
  CHECK(violations[0].detail.find("vertex 1") != std::string::npos);
}

// A vertex with INF depth should produce a NonFiniteDepth violation.
LL_TEST(geometry_check_nonfinite_inf)
{
  TinField tin = singleTriangleTin();
  Dcel dcel = singleTriangleDcel();
  tin.depth[0] = std::numeric_limits<double>::infinity();

  const auto violations = geometrySmokeCheck(tin, dcel);

  CHECK(violations.size() == 1);
  CHECK(violations[0].kind == ViolationKind::NonFiniteDepth);
}

// A collinear triangle (degenerate, zero area) should produce a DegenerateTriangle violation.
LL_TEST(geometry_check_degenerate_triangle)
{
  ConstrainedTriangulation ct;
  // Three collinear points on a line: (0,0), (50,50), (100,100)
  ct.mesh.vertices.push_back(Point{0, 0});
  ct.mesh.vertices.push_back(Point{50, 50});
  ct.mesh.vertices.push_back(Point{100, 100});
  ct.mesh.triangles.push_back(Triangle{0, 1, 2});

  TinField tin;
  tin.ct = std::move(ct);
  tin.depth.push_back(10.0);
  tin.depth.push_back(10.0);
  tin.depth.push_back(10.0);

  Dcel dcel;
  dcel.vertices.push_back(Point{0, 0});
  dcel.vertices.push_back(Point{50, 50});
  dcel.vertices.push_back(Point{100, 100});
  dcel.halfEdges.push_back(HalfEdge{0, -1, 1, 0, false, false});
  dcel.halfEdges.push_back(HalfEdge{1, -1, 2, 0, false, false});
  dcel.halfEdges.push_back(HalfEdge{2, -1, 0, 0, false, false});

  const auto violations = geometrySmokeCheck(tin, dcel);

  CHECK(violations.size() == 1);
  CHECK(violations[0].kind == ViolationKind::DegenerateTriangle);
  CHECK(violations[0].face == 0);
  CHECK(violations[0].detail.find("collinear") != std::string::npos);
}

// A half-edge with broken twin pairing should produce a NonManifoldEdge violation.
LL_TEST(geometry_check_broken_twin)
{
  TinField tin = singleTriangleTin();
  Dcel dcel = singleTriangleDcel();

  // Deliberately break the twin pairing: set halfEdges[0].twin to 1 (but halfEdges[1].twin != 0).
  dcel.halfEdges[0].twin = 1; // Point to he[1]
  // halfEdges[1].twin is still -1, so the pairing is broken

  const auto violations = geometrySmokeCheck(tin, dcel);

  // Should detect the mismatch: he[0].twin=1 but he[1].twin != 0
  REQUIRE(violations.size() == 1);
  CHECK(violations[0].kind == ViolationKind::NonManifoldEdge);
  CHECK(violations[0].detail.find("twins mismatch") != std::string::npos);
}

// A triangle with an out-of-range vertex index should produce a MissingVertexRef violation.
LL_TEST(geometry_check_missing_vertex_ref)
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices.push_back(Point{0, 0});
  ct.mesh.vertices.push_back(Point{100, 0});
  ct.mesh.vertices.push_back(Point{50, 100});
  ct.mesh.triangles.push_back(Triangle{0, 1, 99}); // vertex 99 does not exist

  TinField tin;
  tin.ct = std::move(ct);
  tin.depth.push_back(10.0);
  tin.depth.push_back(10.0);
  tin.depth.push_back(10.0);

  Dcel dcel;
  dcel.vertices.push_back(Point{0, 0});
  dcel.vertices.push_back(Point{100, 0});
  dcel.vertices.push_back(Point{50, 100});
  dcel.halfEdges.push_back(HalfEdge{0, -1, 1, 0, false, false});
  dcel.halfEdges.push_back(HalfEdge{1, -1, 2, 0, false, false});
  dcel.halfEdges.push_back(HalfEdge{2, -1, 0, 0, false, false});

  const auto violations = geometrySmokeCheck(tin, dcel);

  REQUIRE(violations.size() == 1);
  CHECK(violations[0].kind == ViolationKind::MissingVertexRef);
  CHECK(violations[0].detail.find("out of range") != std::string::npos);
}

// Verify violationKindName returns the correct string for each kind.
LL_TEST(geometry_check_violation_kind_names)
{
  CHECK(std::string(violationKindName(ViolationKind::NonFiniteDepth)) == "NonFiniteDepth");
  CHECK(std::string(violationKindName(ViolationKind::DegenerateTriangle)) == "DegenerateTriangle");
  CHECK(std::string(violationKindName(ViolationKind::NonManifoldEdge)) == "NonManifoldEdge");
  CHECK(std::string(violationKindName(ViolationKind::MissingVertexRef)) == "MissingVertexRef");
}
