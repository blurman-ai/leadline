#include <cmath>
#include <cstdio>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Mesh
{
  TinField tin;
  Dcel dcel;
  Quantizer quant;
};

// Dense wall along x=wallX within step y range: yields wall nodes in PURE discontinuity middle
// (buildWall — one long segment, only 2 end nodes at step boundaries, discontinuity blurred there).
Wall denseWall(const SeabedParams &p, const Quantizer &q, int n)
{
  Wall w;
  for (int i = 0; i <= n; ++i)
  {
    const double y = p.wallY0 + (p.wallY1 - p.wallY0) * static_cast<double>(i) / n;
    w.line.push_back(q.toGrid(p.wallX, y));
  }
  return w;
}

// Analytic seabed with (opt.) quay wall: x>=wallX shallower by wallStep -> west deep (water),
// east shallow (land). withWall=false removes wall entirely (check "no walls -> no z-doubling").
Mesh analyticMesh(bool withWall)
{
  const SeabedParams p;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(p, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 6;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  if (withWall)
  {
    chart.walls.push_back(denseWall(p, quant, 12));
  }
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel d = buildDcel(tin.ct);
  return Mesh{std::move(tin), std::move(d), quant};
}

// Coastline-at-shore (107): soundings ONLY west of wall x=wallX; east (land) without nodes. Dry side
// must sit on zero datum, not fallback to naive. Wall along x=wallX, y over range.
Mesh oneSidedWallMesh()
{
  const Quantizer quant(1000.0, 0.0, 0.0);
  SparseChart chart;
  chart.scaleX = 1000.0;
  for (int iy = 1; iy <= 9; ++iy)
  {
    const double y = 100.0 * iy;
    chart.soundings.push_back(Sounding{quant.toGrid(300.0, y), 12.0, SoundingRole::Cartographic});
    chart.soundings.push_back(Sounding{quant.toGrid(450.0, y), 14.0, SoundingRole::Cartographic});
  }
  Wall w;
  for (int i = 0; i <= 20; ++i)
  {
    w.line.push_back(quant.toGrid(500.0, 50.0 * i));
  }
  chart.walls.push_back(w);
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel d = buildDcel(tin.ct);
  return Mesh{std::move(tin), std::move(d), quant};
}

} // namespace

// Wall = vertical fault: its nodes' water (deep) side and back (shallow) side carry DIFFERENT z, and
// detector separates neighbors by side so deeper = water. Jump ~7 m on analytic wall.
LL_TEST(wall_zdouble_sides_split_by_depth)
{
  const Mesh m = analyticMesh(true);
  const std::vector<WallSideDepth> sd = wallSideDepths(m.dcel, m.tin);
  REQUIRE(!sd.empty()); // wall exists -> wall nodes exist
  int resolved = 0;
  int realFault = 0;
  double maxJump = 0.0;
  for (const WallSideDepth &w : sd)
  {
    CHECK(w.water >= w.back); // water — deep side by construction
    if (w.resolved)
    {
      ++resolved;
      const double jump = w.water - w.back;
      maxJump = std::max(maxJump, jump);
      if (jump > 3.0)
      {
        ++realFault;
      }
    }
  }
  std::fprintf(stderr, "  wall z-double: nodes=%zu resolved=%d realFault(>3m)=%d maxJump=%.2f\n", sd.size(), resolved,
               realFault, maxJump);
  CHECK(resolved > 0);
  CHECK(realFault > 0); // real discontinuity ~wallStep visible somewhere on wall
  CHECK(maxJump > 4.0); // ~7 m minus local gradient
}

// Coastline-at-shore (107): data only west of wall -> dry (east) side sits on zero datum,
// node RESOLVED (not naive fallback), discontinuity water(12-14)->0 forms. Before 107 such node was resolved=false.
LL_TEST(wall_zdouble_coastline_drops_to_zero_datum)
{
  const Mesh m = oneSidedWallMesh();
  const std::vector<WallSideDepth> sd = wallSideDepths(m.dcel, m.tin);
  REQUIRE(!sd.empty());
  int resolvedToZero = 0;
  double maxJump = 0.0;
  for (const WallSideDepth &w : sd)
  {
    if (w.resolved && w.back == 0.0)
    {
      ++resolvedToZero;
      maxJump = std::max(maxJump, w.water - w.back);
    }
  }
  std::fprintf(stderr, "  coastline->0: nodes=%zu resolvedToZero=%d maxJump=%.2f\n", sd.size(), resolvedToZero,
               maxJump);
  CHECK(resolvedToZero > 0); // coastline resolved via zero datum, not naive
  CHECK(maxJump > 10.0);     // cliff ~12-14 m (water) to zero (land)
}

// No walls -> no wall nodes -> no z-doubling (surface remains naive). Fallback-invariant.
LL_TEST(wall_zdouble_no_walls_no_doubling)
{
  const Mesh m = analyticMesh(false);
  CHECK(wallSideDepths(m.dcel, m.tin).empty());
}

// Step 2: surface HOLDS depth to wall and breaks across. Side-dependent P1-estimate across
// wall gives jump ~wallStep (water deeper than back), much more than blurred naive (single-z at wall).
LL_TEST(wall_zdouble_holds_depth_to_wall)
{
  const SeabedParams p;
  const Mesh m = analyticMesh(true);
  const WallField wf = buildWallField(m.dcel, m.tin);
  const double y = 0.5 * (p.wallY0 + p.wallY1); // wall middle — pure discontinuity
  const Point qW = m.quant.toGrid(p.wallX - 2.0, y);
  const Point qE = m.quant.toGrid(p.wallX + 2.0, y);
  const int fW = locateFace(m.dcel, qW, 0);
  const int fE = locateFace(m.dcel, qE, 0);
  REQUIRE(fW >= 0 && fE >= 0);
  const double wallJump = wallBaryDepth(m.tin, wf, fW, qW) - wallBaryDepth(m.tin, wf, fE, qE);
  const double naiveJump = baryDepth(m.tin, fW, qW) - baryDepth(m.tin, fE, qE);
  std::fprintf(stderr, "  hold-to-wall: wallJump=%.2f naiveJump=%.2f\n", wallJump, naiveJump);
  CHECK(wallJump > 4.0);             // water holds depth to wall (~wallStep)
  CHECK(wallJump > naiveJump + 1.0); // z-doubling sharper than naive (doesn't flow across wall)
}

// Originals-exact: at NON-wall corners of any face estimate == original node depth (soundings intact).
LL_TEST(wall_zdouble_originals_exact)
{
  const Mesh m = analyticMesh(true);
  const WallField wf = buildWallField(m.dcel, m.tin);
  for (int f = 0; f < static_cast<int>(m.tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = m.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    for (const int corner : {t.a, t.b, t.c})
    {
      if (wf.ref[static_cast<std::size_t>(corner)] >= 0)
      {
        continue; // wall node — substituted, not original
      }
      const double z = wallBaryDepth(m.tin, wf, f, m.tin.ct.mesh.vertices[static_cast<std::size_t>(corner)]);
      CHECK(std::fabs(z - m.tin.depth[static_cast<std::size_t>(corner)]) < 1e-6);
    }
  }
}

// Determinism: one input -> one result (same size, same values).
LL_TEST(wall_zdouble_is_deterministic)
{
  const Mesh m = analyticMesh(true);
  const std::vector<WallSideDepth> a = wallSideDepths(m.dcel, m.tin);
  const std::vector<WallSideDepth> b = wallSideDepths(m.dcel, m.tin);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].node == b[i].node);
    CHECK(a[i].water == b[i].water);
    CHECK(a[i].back == b[i].back);
    CHECK(a[i].resolved == b[i].resolved);
  }
}
