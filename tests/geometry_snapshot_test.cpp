#include <vector>

#include "cdt.h"
#include "test_harness.h"
#include "tin_field.h"
#include "validate/geometry_snapshot.h"

using namespace leadline;

// captureSnapshot copies vertices + depths from the TinField.
LL_TEST(geometry_snapshot_capture_copies)
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices.push_back(Point{0, 0});
  ct.mesh.vertices.push_back(Point{100, 0});
  TinField tin;
  tin.ct = std::move(ct);
  tin.depth.push_back(5.0);
  tin.depth.push_back(7.0);

  const MeshSnapshot s = captureSnapshot(tin);

  REQUIRE(s.vertices.size() == 2);
  REQUIRE(s.depths.size() == 2);
  CHECK(s.vertices[1].x == 100);
  CHECK(s.vertices[1].y == 0);
  CHECK(s.depths[1] == 7.0);
}

// Identical before/after -> empty diff (no false positives).
LL_TEST(geometry_snapshot_self_diff_empty)
{
  MeshSnapshot s;
  s.vertices = {Point{0, 0}, Point{10, 0}, Point{0, 10}};
  s.depths = {1.0, 2.0, 3.0};

  const MeshDiff d = diffSnapshots(s, s);

  CHECK(d.movedSourceVertices.empty());
  CHECK(d.createdVertices.empty());
  CHECK(d.maxZDelta == 0.0);
  CHECK(d.outsideLocality == false);
}

// An appended vertex shows up in createdVertices, not movedSourceVertices.
LL_TEST(geometry_snapshot_created_vertex)
{
  MeshSnapshot before;
  before.vertices = {Point{0, 0}, Point{10, 0}};
  before.depths = {1.0, 2.0};
  MeshSnapshot after = before;
  after.vertices.push_back(Point{5, 5});
  after.depths.push_back(3.0);

  const MeshDiff d = diffSnapshots(before, after);

  CHECK(d.movedSourceVertices.empty());
  REQUIRE(d.createdVertices.size() == 1);
  CHECK(d.createdVertices[0] == 2);
}

// Moving an ORIGINAL vertex is a clean-room CONSTRAINT #2 violation.
LL_TEST(geometry_snapshot_moved_source_vertex)
{
  MeshSnapshot before;
  before.vertices = {Point{0, 0}, Point{10, 0}, Point{0, 10}};
  before.depths = {1.0, 2.0, 3.0};
  MeshSnapshot after = before;
  after.vertices[1] = Point{11, 0}; // original vertex moved — forbidden

  const MeshDiff d = diffSnapshots(before, after);

  REQUIRE(d.movedSourceVertices.size() == 1);
  CHECK(d.movedSourceVertices[0] == 1);
}

// A depth change on a shared vertex is reported as maxZDelta.
LL_TEST(geometry_snapshot_max_z_delta)
{
  MeshSnapshot before;
  before.vertices = {Point{0, 0}, Point{10, 0}};
  before.depths = {1.0, 2.0};
  MeshSnapshot after = before;
  after.depths[1] = 5.5; // delta 3.5

  const MeshDiff d = diffSnapshots(before, after);

  CHECK(d.maxZDelta == 3.5);
}

// outsideLocality flags created/moved vertices outside the expected box.
LL_TEST(geometry_snapshot_outside_locality)
{
  MeshSnapshot before;
  before.vertices = {Point{0, 0}, Point{10, 0}};
  before.depths = {1.0, 2.0};
  const LocalityBox box{0.0, 0.0, 100.0, 100.0};

  MeshSnapshot farAfter = before;
  farAfter.vertices.push_back(Point{500, 500});
  farAfter.depths.push_back(3.0);
  CHECK(diffSnapshots(before, farAfter, &box).outsideLocality == true);

  MeshSnapshot nearAfter = before;
  nearAfter.vertices.push_back(Point{50, 50});
  nearAfter.depths.push_back(3.0);
  CHECK(diffSnapshots(before, nearAfter, &box).outsideLocality == false);
}
