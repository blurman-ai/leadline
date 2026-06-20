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

// Consistency: в исходной вершине steered-оценка == её глубина (hard-pin).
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

// Bracket: оценка в любой точке грани зажата в [min,max] угловых глубин; и оператор НЕ no-op
// (где-то отличается от наивной P1 — иначе геоморфология ничего не даёт).
LL_TEST(aniso_bracket_and_changes_surface)
{
  const Mesh m = analyticMesh();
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
    const Triangle &t = tris[static_cast<std::size_t>(loc)];
    const double lo = std::min({m.tin.depth[static_cast<std::size_t>(t.a)], m.tin.depth[static_cast<std::size_t>(t.b)],
                                m.tin.depth[static_cast<std::size_t>(t.c)]});
    const double hi = std::max({m.tin.depth[static_cast<std::size_t>(t.a)], m.tin.depth[static_cast<std::size_t>(t.b)],
                                m.tin.depth[static_cast<std::size_t>(t.c)]});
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
  CHECK(violations == 0); // bracket держится по построению (кламп)
  CHECK(diffs > 0);       // steered-поверхность реально отличается от наивной
}

// Детерминизм.
LL_TEST(aniso_is_deterministic)
{
  const Mesh m = analyticMesh();
  const Point q = centroid(m.tin, 5);
  const int loc = locateFace(m.dcel, q, 5);
  REQUIRE(loc >= 0);
  CHECK(anisoEstimateAt(m.tin, m.dcel, m.af, loc, q) == anisoEstimateAt(m.tin, m.dcel, m.af, loc, q));
}
