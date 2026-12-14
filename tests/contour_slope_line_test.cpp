#include <cstddef>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "dcel.h"
#include "geomorph/contour_slope_line.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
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

// Tilted planar mesh: grid on [0,1000]², depth = 5 + 0.02·y (grows toward +y → descent is +y).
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

int shallowestFace(const Mesh &m)
{
  const int nf = static_cast<int>(m.tin.ct.mesh.triangles.size());
  int best = -1;
  double bd = 1e18;
  for (int f = 0; f < nf; ++f)
  {
    double s = 0.0;
    for (int k = 0; k < 3; ++k)
    {
      s += m.tin.depth[static_cast<std::size_t>(m.dcel.halfEdges[static_cast<std::size_t>(3 * f + k)].origin)];
    }
    if (s / 3.0 < bd)
    {
      bd = s / 3.0;
      best = f;
    }
  }
  return best;
}

} // namespace

// On a tilted plane the slope-line descends monotonically toward +y and arrives at stopLevel — the
// known answer for a planar ramp (SSSC follows the single downslope direction).
LL_TEST(slope_line_descends_on_tilted_plane)
{
  const Mesh m = planeMesh();
  const int f = shallowestFace(m);
  const SlopeLine sl = traceSlopeLine(
      m.tin, m.dcel, f,
      m.dcel.vertices[static_cast<std::size_t>(m.dcel.halfEdges[static_cast<std::size_t>(3 * f)].origin)], 15.0);
  CHECK(sl.end == SlopeLineEnd::Arrived);
  REQUIRE(sl.pts.size() > 2);
  for (std::size_t i = 1; i < sl.pts.size(); ++i)
  {
    CHECK(sl.pts[i].y >= sl.pts[i - 1].y); // never climbs back uphill
  }
  CHECK(sl.pts.back().y > sl.pts.front().y); // net descent
}

// An unreachable stopLevel (deeper than the whole mesh) ends at a BARRIER (the hull), not fabricated
// past it — "mark, do not fabricate".
LL_TEST(slope_line_stops_at_barrier_not_fabricated)
{
  const Mesh m = planeMesh();
  const int f = shallowestFace(m);
  const SlopeLine sl = traceSlopeLine(m.tin, m.dcel, f, Point{0, 0}, 100.0);
  CHECK(sl.end == SlopeLineEnd::Barrier);
  CHECK(sl.pts.back().y > 800); // descended to the deep hull edge before stopping (max y = 1000)
}

// Determinism: same inputs → byte-identical polyline.
LL_TEST(slope_line_deterministic)
{
  const Mesh m = planeMesh();
  const int f = shallowestFace(m);
  const SlopeLine a = traceSlopeLine(m.tin, m.dcel, f, Point{0, 0}, 15.0);
  const SlopeLine b = traceSlopeLine(m.tin, m.dcel, f, Point{0, 0}, 15.0);
  REQUIRE(a.pts.size() == b.pts.size());
  CHECK(a.end == b.end);
  for (std::size_t i = 0; i < a.pts.size(); ++i)
  {
    CHECK(a.pts[i] == b.pts[i]);
  }
}

// Real synthetic seabed (промер): trace from the shallowest face toward a deeper level; report how far
// steepest descent gets before a flat/barrier — the honest signal of a sparse TIN. Deterministic.
LL_TEST(slope_line_on_seabed_probe)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const Mesh m{mesh.tin, buildDcel(mesh.tin.ct)};
  const int f = shallowestFace(m);
  const SlopeLine sl = traceSlopeLine(m.tin, m.dcel, f, m.dcel.vertices[0], 20.0);
  const char *why = sl.end == SlopeLineEnd::Arrived ? "arrived" : "barrier";
  std::fprintf(stderr, "  slope-line on seabed: startFace=%d steps=%zu end=%s\n", f, sl.pts.size() - 1, why);
  CHECK(sl.pts.size() >= 1);
  const SlopeLine again = traceSlopeLine(m.tin, m.dcel, f, m.dcel.vertices[0], 20.0);
  CHECK(again.pts.size() == sl.pts.size());
}
