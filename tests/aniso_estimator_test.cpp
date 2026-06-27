#include <algorithm>
#include <cmath>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "point.h"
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
  AnisoField af;
};

Mesh analyticMesh()
{
  const SeabedParams params;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(params, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 8;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(params, quant));
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel d = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, d, AnisoParams{});
  return Mesh{std::move(tin), std::move(d), std::move(af)};
}

Point centroid(const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const auto &v = tin.ct.mesh.vertices;
  return Point{(v[t.a].x + v[t.b].x + v[t.c].x) / 3, (v[t.a].y + v[t.b].y + v[t.c].y) / 3};
}

} // namespace

// Consistency: steered estimate at original vertex == its depth (hard-pin).
LL_TEST(aniso_originals_exact)
{
  const Mesh m = analyticMesh();
  const Triangle &t = m.tin.ct.mesh.triangles[0];
  for (const int v : {t.a, t.b, t.c})
  {
    CHECK(anisoEstimateAt(m.tin, m.dcel, m.af, 0, m.tin.ct.mesh.vertices[static_cast<std::size_t>(v)]) ==
          m.tin.depth[static_cast<std::size_t>(v)]);
  }
}

// Estimate stays within chart depth range (kRing-clamp allows channel to deepen beyond
// face corners, but not extrapolate beyond data) and operator is NOT no-op (differs from naive P1 somewhere).
LL_TEST(aniso_in_chart_range_and_changes_surface)
{
  const Mesh m = analyticMesh();
  double lo = m.tin.depth[0];
  double hi = m.tin.depth[0];
  for (const double d : m.tin.depth)
  {
    lo = std::min(lo, d);
    hi = std::max(hi, d);
  }
  const auto &tris = m.tin.ct.mesh.triangles;
  int violations = 0;
  int diffs = 0;
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    const Point q = centroid(m.tin, f);
    const int loc = locateFace(m.dcel, q, f);
    if (loc < 0)
    {
      continue;
    }
    const double a = anisoEstimateAt(m.tin, m.dcel, m.af, loc, q);
    if (a < lo - 1e-9 || a > hi + 1e-9)
    {
      ++violations;
    }
    if (std::fabs(a - baryDepth(m.tin, loc, q)) > 1e-9)
    {
      ++diffs;
    }
  }
  CHECK(violations == 0); // within chart depth range
  CHECK(diffs > 0);       // steered surface actually differs from naive
}

// Determinism.
LL_TEST(aniso_is_deterministic)
{
  const Mesh m = analyticMesh();
  const Point q = centroid(m.tin, 5);
  const int loc = locateFace(m.dcel, q, 5);
  REQUIRE(loc >= 0);
  CHECK(anisoEstimateAt(m.tin, m.dcel, m.af, loc, q) == anisoEstimateAt(m.tin, m.dcel, m.af, loc, q));
}

namespace
{
// Same mesh but with given aMax — isolates directional contribution (aMax=1 ⇒ isotropic
// MLS, aMax>1 ⇒ kernel stretched along isobath). MlsC0 method is the only one where steered weights
// actually enter the estimate (TangentBlend/CT don't use anisotropy).
Mesh meshWithAMax(double aMax)
{
  Mesh m = analyticMesh();
  AnisoParams p;
  p.method = SurfaceMethod::MlsC0;
  p.aMax = aMax;
  m.af = buildAnisoField(m.tin, m.dcel, p);
  return m;
}
} // namespace

// Directionality IS engaged: on sloped seabed steered kernel (aMax=4) gives
// different surface than isotropic (aMax=1), at least in high-coherence faces.
// (This is the invariant "operator is directional", NOT "directionality is more accurate": on this analytic
// seabed P1 is already nearly optimal and there's no RMSE gain from directionality — see tools/aniso_gate.)
LL_TEST(aniso_direction_is_engaged)
{
  const Mesh iso = meshWithAMax(1.0);
  const Mesh ani = meshWithAMax(4.0);
  const auto &tris = iso.tin.ct.mesh.triangles;
  int diffs = 0;
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    const Point q = centroid(iso.tin, f);
    const int loc = locateFace(iso.dcel, q, f);
    if (loc < 0)
    {
      continue;
    }
    const double a = anisoEstimateAt(iso.tin, iso.dcel, iso.af, loc, q);
    const double b = anisoEstimateAt(ani.tin, ani.dcel, ani.af, loc, q);
    diffs += (std::fabs(a - b) > 1e-9) ? 1 : 0;
  }
  CHECK(diffs > 0); // kernel stretching along structure changes estimate -> directionality active
}

// Bracket holds with directionality ON (aMax=4): no steered estimate leaves
// chart depth range — kernel stretching along isobath doesn't punch values out of the corridor.
LL_TEST(aniso_bracket_holds_with_direction_on)
{
  const Mesh m = meshWithAMax(4.0);
  double lo = m.tin.depth[0];
  double hi = m.tin.depth[0];
  for (const double d : m.tin.depth)
  {
    lo = std::min(lo, d);
    hi = std::max(hi, d);
  }
  const auto &tris = m.tin.ct.mesh.triangles;
  int violations = 0;
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    const Point q = centroid(m.tin, f);
    const int loc = locateFace(m.dcel, q, f);
    if (loc < 0)
    {
      continue;
    }
    const double a = anisoEstimateAt(m.tin, m.dcel, m.af, loc, q);
    violations += (a < lo - 1e-9 || a > hi + 1e-9) ? 1 : 0;
  }
  CHECK(violations == 0);
}
