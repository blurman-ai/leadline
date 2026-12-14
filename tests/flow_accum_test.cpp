#include <cmath>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "dcel_ops.h"
#include "geomorph/flow_accum.h"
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

// Grid 11×11 on [0,1000]² with arbitrary depth(i,j). No constraints ⇒ pure Delaunay.
Mesh gridMesh(double (*depth)(int, int))
{
  CdtInput in;
  for (int j = 0; j <= 10; ++j)
  {
    for (int i = 0; i <= 10; ++i)
    {
      in.nodes.push_back({i * 100, j * 100});
      in.depth.push_back(depth(i, j));
      in.wallNode.push_back(false);
    }
  }
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return Mesh{buildTinField(ct, in.depth), buildDcel(ct)};
}

double planeDepth(int, int j) { return 5.0 + 0.02 * (j * 100); } // grows toward +y

double bowlDepth(int i, int j) // bowl: center (500,500) deepest ⇒ closed depression (breach-pit)
{
  const double dx = i * 100 - 500;
  const double dy = j * 100 - 500;
  return 100.0 - 0.0001 * (dx * dx + dy * dy);
}

double totalArea(const TinField &tin)
{
  double s = 0.0;
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const Point &a = v[static_cast<std::size_t>(t.a)];
    const Point &b = v[static_cast<std::size_t>(t.b)];
    const Point &c = v[static_cast<std::size_t>(t.c)];
    s += 0.5 * std::fabs(static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) -
                         static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x));
  }
  return s;
}

// Outlet face for priority-flood = has boundary edge of domain (wall/hull edge): flow exits there.
bool isOutlet(const Dcel &dcel, int f)
{
  for (int k = 0; k < 3; ++k)
  {
    if (neighborFace(dcel, 3 * f + k) < 0)
    {
      return true;
    }
  }
  return false;
}

} // namespace

// Conservation: priority-flood ensures each face drains to boundary ⇒ sum of A over outlet faces
// = total area of all faces (mass neither lost nor duplicated).
LL_TEST(flow_accum_conserves_area_to_boundary)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  double outletSum = 0.0;
  for (int f = 0; f < static_cast<int>(fa.area.size()); ++f)
  {
    if (isOutlet(mesh.dcel, f))
    {
      outletSum += fa.area[static_cast<std::size_t>(f)];
    }
  }
  const double total = totalArea(mesh.tin);
  std::fprintf(stderr, "  conservation: outlet_sum=%.1f total_area=%.1f\n", outletSum, total);
  CHECK(std::fabs(outletSum - total) < 1e-6 * total);
}

// Acyclicity/completeness: priority-flood drains EVERY face — on monotone slope no breach-pit
// (sink=0). Accumulation is finite (no NaN), does not exceed total area.
LL_TEST(flow_accum_no_pits_on_slope)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  const double total = totalArea(mesh.tin);
  int sinks = 0;
  for (int f = 0; f < static_cast<int>(fa.area.size()); ++f)
  {
    sinks += fa.sink[static_cast<std::size_t>(f)] ? 1 : 0;
    CHECK(std::isfinite(fa.area[static_cast<std::size_t>(f)]));
    CHECK(fa.area[static_cast<std::size_t>(f)] <= total * (1.0 + 1e-9));
  }
  CHECK(sinks == 0); // pure slope has no closed depressions
}

// Depression: bowl (center deeper) — priority-flood BREACHES it to boundary (everything drains, reached everywhere),
// bowl bottom marked sink (breach-pit interior), flow CONCENTRATES (max A >> average).
LL_TEST(flow_accum_breaches_depression)
{
  const Mesh mesh = gridMesh(bowlDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  double mx = 0.0;
  double sum = 0.0;
  int sinks = 0;
  for (std::size_t i = 0; i < fa.area.size(); ++i)
  {
    CHECK(std::isfinite(fa.area[i]));
    mx = fa.area[i] > mx ? fa.area[i] : mx;
    sum += fa.area[i];
    sinks += fa.sink[i] ? 1 : 0;
  }
  const double mean = sum / static_cast<double>(fa.area.size());
  std::fprintf(stderr, "  bowl: max_A=%.0f mean=%.0f sinks(breach-pit)=%d\n", mx, mean, sinks);
  CHECK(mx > 5.0 * mean); // flow concentrated along breach channel of bowl
  CHECK(sinks >= 1);      // bowl bottom marked as closed depression
}

// Determinism: two runs → byte-identical A/sca/sink (ready-set and PQ-ties by face-index).
LL_TEST(flow_accum_is_deterministic)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum a = flowAccumulate(mesh.tin, mesh.dcel);
  const FlowAccum b = flowAccumulate(mesh.tin, mesh.dcel);
  REQUIRE(a.area.size() == b.area.size());
  for (std::size_t i = 0; i < a.area.size(); ++i)
  {
    CHECK(a.area[i] == b.area[i]);
    CHECK(a.sca[i] == b.sca[i]);
    CHECK(a.sink[i] == b.sink[i]);
  }
}
