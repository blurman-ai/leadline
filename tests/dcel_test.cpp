#include <vector>

#include "cdt.h"
#include "dcel_ops.h"
#include "point.h"
#include "test_harness.h"

using leadline::buildDcel;
using leadline::ConstrainedTriangulation;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::HalfEdge;
using leadline::halfEdgeDest;
using leadline::neighborFace;
using leadline::Point;

namespace
{

// Square with center (4): spokes center-to-corner are interior edges. Spoke (0,4) marked as wall;
// other spokes are ordinary interior edges (to check that wall blocks but they don't).
ConstrainedTriangulation wallCdt()
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {100, 100}, {0, 100}, {50, 50}};
  return delaunayConstrained(pts, {{0, 4, true}});
}

int firstHalfEdge(const Dcel &d, bool wantWall, bool wantTwin)
{
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &h = d.halfEdges[static_cast<std::size_t>(he)];
    if (h.wall == wantWall && (h.twin >= 0) == wantTwin)
    {
      return he;
    }
  }
  return -1;
}

} // namespace

// twin(twin)==he; next-cycle of face has length 3; end of he coincides with start of twin.
LL_TEST(dcel_topology_consistent)
{
  const Dcel d = buildDcel(wallCdt());
  REQUIRE(!d.halfEdges.empty());
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &h = d.halfEdges[static_cast<std::size_t>(he)];
    const int n3 = d.halfEdges[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(h.next)].next)].next;
    CHECK(n3 == he); // three next steps return to start
    if (h.twin >= 0)
    {
      CHECK(d.halfEdges[static_cast<std::size_t>(h.twin)].twin == he);
      CHECK(halfEdgeDest(d, he) == d.halfEdges[static_cast<std::size_t>(h.twin)].origin);
    }
  }
}

// V - E + F == 2 (F = triangles + outer face).
LL_TEST(dcel_euler_characteristic)
{
  const Dcel d = buildDcel(wallCdt());
  const int v = static_cast<int>(d.vertices.size());
  const int f = static_cast<int>(d.halfEdges.size()) / 3 + 1;
  int boundary = 0;
  int twinned = 0;
  for (const HalfEdge &h : d.halfEdges)
  {
    (h.twin < 0 ? boundary : twinned)++;
  }
  const int e = boundary + twinned / 2;
  CHECK(v - e + f == 2);
}

// Through wall adjacency is severed, through ordinary interior edge it is not.
LL_TEST(dcel_wall_blocks_adjacency)
{
  const Dcel d = buildDcel(wallCdt());
  const int wallHe = firstHalfEdge(d, true, true);
  REQUIRE(wallHe >= 0);
  CHECK(d.halfEdges[static_cast<std::size_t>(wallHe)].twin >= 0); // geometric neighbor exists
  CHECK(neighborFace(d, wallHe) == -1);                           // but traversal through wall is forbidden

  const int openHe = firstHalfEdge(d, false, true);
  REQUIRE(openHe >= 0);
  CHECK(neighborFace(d, openHe) >= 0); // ordinary edge is traversable
}
