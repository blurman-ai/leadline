#include <cmath>
#include <cstddef>
#include <set>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "dcel_ops.h"
#include "geomorph/flow_direction.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

struct Mesh
{
  TinField tin;
  Dcel dcel;
};

// Hand-built tilted planar mesh: grid on [0,1000]², depth = 5 + 0.02·y (grows toward +y). No constraints
// ⇒ pure Delaunay, boundary = convex hull (no contours, no "crossing constraints").
Mesh planeMesh()
{
  CdtInput in;
  for (int j = 0; j <= 10; ++j)
  {
    for (int i = 0; i <= 10; ++i)
    {
      in.nodes.push_back({i * 100, j * 100});
      in.depth.push_back(5.0 + 0.02 * (j * 100));
      in.wallNode.push_back(false);
    }
  }
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return Mesh{buildTinField(ct, in.depth), buildDcel(ct)};
}

} // namespace

// Invariant 1 (consistency): on tilted plane (depth grows toward +y) anti-gradient of each face
// is collinear with true descent — strictly down toward +y, no x-component.
LL_TEST(flow_direction_tilted_plane_points_downslope)
{
  const Mesh mesh = planeMesh();
  int checked = 0;
  for (const FaceFlow &f : faceFlowDirections(mesh.tin))
  {
    if (f.isFlat)
    {
      continue;
    }
    CHECK(std::fabs(f.dirX) < 1e-6); // no cross-component
    CHECK(f.dirY > 0.999);           // downslope = toward greater depth (+y)
    ++checked;
  }
  CHECK(checked > 0);
}

// Invariant 2 (transition coherent): chain downstreamEdge → neighborFace on monotone slope reaches
// boundary in finite steps WITHOUT cycles (on non-pit faces).
LL_TEST(flow_direction_chain_descends_to_boundary)
{
  const Mesh mesh = planeMesh();
  const int nf = static_cast<int>(mesh.tin.ct.mesh.triangles.size());
  for (const int start : {0, nf / 3, nf / 2})
  {
    std::set<int> seen;
    int f = start;
    bool ok = true;
    while (true)
    {
      if (!seen.insert(f).second)
      {
        ok = false; // returned to visited face = cycle
        break;
      }
      const std::optional<int> e = downstreamEdge(mesh.tin, mesh.dcel, f);
      if (!e)
      {
        break; // boundary/barrier/pit
      }
      f = neighborFace(mesh.dcel, *e);
      if (f < 0)
      {
        break;
      }
    }
    CHECK(ok);
    CHECK(static_cast<int>(seen.size()) <= nf);
  }
}

// Invariant 3 (predicate exactness): two THIN triangles (height 5 over base 1000), shared edge (1,3) at
// deep vertex 3. CDT cuts such by aspect — build mesh by hand. Flow of face 0 goes to vertex 3 and
// must exit through INTERIOR edge (1,3) to face 1. Exit side decided by EXACT orient2d, not float.
LL_TEST(flow_direction_exit_edge_exact_on_thin_triangle)
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices = {{0, 0}, {1000, 0}, {2000, 0}, {1000, 5}}; // 3 — nearly on line y=0 (thin faces)
  ct.mesh.triangles = {Triangle{0, 1, 3}, Triangle{1, 2, 3}};   // shared vertical edge (1,3) at x=1000
  const Dcel dcel = buildDcel(ct);
  const TinField tin = buildTinField(ct, {0.0, 10.0, 20.0, 10.0}); // depth grows toward +x ⇒ flow of face 0 → +x
  const std::optional<int> e = downstreamEdge(tin, dcel, 0);
  REQUIRE(e.has_value());             // not barrier: exit to interior edge
  CHECK(neighborFace(dcel, *e) == 1); // flow of face 0 goes to adjacent face 1
  const int o = dcel.halfEdges[static_cast<std::size_t>(*e)].origin;
  const int d = halfEdgeDest(dcel, *e);
  CHECK(o == 3 || d == 3); // exit through edge incident to deep vertex 3
}

// Invariant 4 (determinism): one input → byte-identical set of FaceFlow.
LL_TEST(flow_direction_is_deterministic)
{
  const Mesh mesh = planeMesh();
  const std::vector<FaceFlow> a = faceFlowDirections(mesh.tin);
  const std::vector<FaceFlow> b = faceFlowDirections(mesh.tin);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].dirX == b[i].dirX);
    CHECK(a[i].dirY == b[i].dirY);
    CHECK(a[i].slope == b[i].slope);
    CHECK(a[i].isFlat == b[i].isFlat);
  }
}
