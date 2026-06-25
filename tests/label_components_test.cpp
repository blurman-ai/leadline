#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/feature_label.h"
#include "test_harness.h"
#include "tin_field.h"
#include "validate/label_components.h"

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

// Helper: build Dcel with two adjacent triangles sharing an edge.
// Face 0: (0,1,2), Face 1: (1,3,2)
// Shared edge: 1-2 (half-edges 4 and 1 are twins).
struct TwoTriangleMesh
{
  TinField tin;
  Dcel dcel;
};

TwoTriangleMesh twoTriangleMeshShared()
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices.push_back(Point{0, 0});    // v0
  ct.mesh.vertices.push_back(Point{100, 0});  // v1
  ct.mesh.vertices.push_back(Point{50, 100}); // v2
  ct.mesh.vertices.push_back(Point{150, 0});  // v3

  // Face 0: (v0, v1, v2), Face 1: (v1, v3, v2)
  ct.mesh.triangles.push_back(Triangle{0, 1, 2});
  ct.mesh.triangles.push_back(Triangle{1, 3, 2});

  TinField tin;
  tin.ct = std::move(ct);
  tin.depth.resize(4, 10.0);

  Dcel d;
  d.vertices.resize(4);
  d.vertices[0] = Point{0, 0};
  d.vertices[1] = Point{100, 0};
  d.vertices[2] = Point{50, 100};
  d.vertices[3] = Point{150, 0};

  // Face 0 half-edges: 0, 1, 2
  // he[0]: origin=0, twin=-1, next=1, face=0 (edge 0->1, boundary)
  // he[1]: origin=1, twin=4, next=2, face=0 (edge 1->2, shared with face 1)
  // he[2]: origin=2, twin=-1, next=0, face=0 (edge 2->0, boundary)

  // Face 1 half-edges: 3, 4, 5
  // he[3]: origin=1, twin=-1, next=4, face=1 (edge 1->3, boundary)
  // he[4]: origin=3, twin=1, next=5, face=1 (edge 3->2, shared with face 0)
  // he[5]: origin=2, twin=-1, next=3, face=1 (edge 2->1, boundary)

  d.halfEdges.push_back(HalfEdge{0, -1, 1, 0, false, false});
  d.halfEdges.push_back(HalfEdge{1, 4, 2, 0, false, false});
  d.halfEdges.push_back(HalfEdge{2, -1, 0, 0, false, false});

  d.halfEdges.push_back(HalfEdge{1, -1, 4, 1, false, false});
  d.halfEdges.push_back(HalfEdge{3, 1, 5, 1, false, false});
  d.halfEdges.push_back(HalfEdge{2, -1, 3, 1, false, false});

  return TwoTriangleMesh{std::move(tin), std::move(d)};
}

} // namespace

// Single face component: oneFaceWide should be true.
LL_TEST(label_components_single_face)
{
  TinField tin = singleTriangleTin();
  Dcel dcel = singleTriangleDcel();
  std::vector<BathyFeature> labels{BathyFeature::Bank};

  const auto components = computeLabelComponents(tin, dcel, labels);

  CHECK(components.size() == 1);
  CHECK(components[0].id == 0);
  CHECK(components[0].label == BathyFeature::Bank);
  CHECK(components[0].faces == 1);
  CHECK(components[0].oneFaceWide == true);
  CHECK(components[0].touchesDomainFrame == true); // All edges are boundaries
}

// Two faces with the same label should form one component.
LL_TEST(label_components_merged_same_label)
{
  const auto mesh = twoTriangleMeshShared();
  std::vector<BathyFeature> labels{BathyFeature::Channel, BathyFeature::Channel};

  const auto components = computeLabelComponents(mesh.tin, mesh.dcel, labels);

  CHECK(components.size() == 1);
  CHECK(components[0].faces == 2);
  CHECK(components[0].label == BathyFeature::Channel);
  CHECK(components[0].oneFaceWide == false);
  CHECK(components[0].touchesDomainFrame == true); // Has boundary edges
}

// Regression guard: two same-label faces whose shared edge is a chart WALL must NOT merge —
// adjacency stops at break-edges. The shared edge is half-edges 1 and 4 (twin pair).
LL_TEST(label_components_wall_splits_same_label)
{
  auto mesh = twoTriangleMeshShared();
  mesh.dcel.halfEdges[1].wall = true; // wall break-edge severs the shared adjacency
  mesh.dcel.halfEdges[4].wall = true;
  std::vector<BathyFeature> labels{BathyFeature::Channel, BathyFeature::Channel};

  const auto components = computeLabelComponents(mesh.tin, mesh.dcel, labels);

  CHECK(components.size() == 2);
  CHECK(components[0].faces == 1);
  CHECK(components[1].faces == 1);
  CHECK(components[0].touchesWall == true); // both touch the wall edge
  CHECK(components[1].touchesWall == true);
}

// Two faces with different labels should form two components.
LL_TEST(label_components_split_different_labels)
{
  const auto mesh = twoTriangleMeshShared();
  std::vector<BathyFeature> labels{BathyFeature::Channel, BathyFeature::Slope};

  const auto components = computeLabelComponents(mesh.tin, mesh.dcel, labels);

  CHECK(components.size() == 2);
  CHECK(components[0].label == BathyFeature::Channel);
  CHECK(components[0].faces == 1);
  CHECK(components[1].label == BathyFeature::Slope);
  CHECK(components[1].faces == 1);
}

// Verify that components are returned in deterministic id order.
LL_TEST(label_components_deterministic_order)
{
  const auto mesh = twoTriangleMeshShared();
  std::vector<BathyFeature> labels{BathyFeature::Channel, BathyFeature::Slope};

  const auto components = computeLabelComponents(mesh.tin, mesh.dcel, labels);

  REQUIRE(components.size() == 2);
  CHECK(components[0].id == 0);
  CHECK(components[1].id == 1);
  // Component IDs should be sequential and ordered.
  for (int i = 0; i < static_cast<int>(components.size()); ++i)
  {
    CHECK(components[i].id == i);
  }
}

// Verify bbox computation for a single-face component.
LL_TEST(label_components_bbox_single_face)
{
  TinField tin = singleTriangleTin();
  Dcel dcel = singleTriangleDcel();
  std::vector<BathyFeature> labels{BathyFeature::Bank};

  const auto components = computeLabelComponents(tin, dcel, labels);

  REQUIRE(components.size() == 1);
  // Vertices are at (0,0), (100,0), (50,100)
  CHECK(components[0].bboxMinX == 0.0);
  CHECK(components[0].bboxMinY == 0.0);
  CHECK(components[0].bboxMaxX == 100.0);
  CHECK(components[0].bboxMaxY == 100.0);

  // Elongation = max(extX, extY) / min(extX, extY) = 100.0 / 100.0 = 1.0
  CHECK(components[0].elongation == 1.0);
}

// Verify that empty label vector produces empty components.
LL_TEST(label_components_empty_input)
{
  TinField tin;
  tin.ct.mesh.triangles.clear();
  Dcel dcel;
  std::vector<BathyFeature> labels;

  const auto components = computeLabelComponents(tin, dcel, labels);

  CHECK(components.empty());
}

// Verify that mismatched label size returns empty components.
LL_TEST(label_components_mismatched_size)
{
  TinField tin = singleTriangleTin();
  Dcel dcel = singleTriangleDcel();
  std::vector<BathyFeature> labels{BathyFeature::Bank, BathyFeature::Slope}; // Wrong size

  const auto components = computeLabelComponents(tin, dcel, labels);

  CHECK(components.empty());
}

// componentAt returns the single component containing a given face.
LL_TEST(label_components_component_at)
{
  const auto mesh = twoTriangleMeshShared();

  const std::vector<BathyFeature> same{BathyFeature::Channel, BathyFeature::Channel};
  const LabelComponent both = componentAt(mesh.tin, mesh.dcel, same, 0);
  CHECK(both.faces == 2); // same label -> component spans both faces
  CHECK(both.id == 0);    // ad-hoc id == query face

  const std::vector<BathyFeature> diff{BathyFeature::Channel, BathyFeature::Slope};
  const LabelComponent one = componentAt(mesh.tin, mesh.dcel, diff, 1);
  CHECK(one.faces == 1); // different labels -> just that face
  CHECK(one.id == 1);
  CHECK(one.label == BathyFeature::Slope);

  const LabelComponent empty = componentAt(mesh.tin, mesh.dcel, same, 99);
  CHECK(empty.faces == 0); // out of range -> empty
}
