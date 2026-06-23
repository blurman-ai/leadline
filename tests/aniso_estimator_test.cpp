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

// Оценка остаётся в диапазоне глубин чарта (kRing-кламп позволяет каналу углубляться сверх
// углов грани, но не экстраполировать за данные) и оператор НЕ no-op (где-то ≠ наивной P1).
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
  CHECK(violations == 0); // в пределах диапазона глубин чарта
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

namespace
{
// Та же сетка, но с заданным aMax — изолирует вклад направленности (aMax=1 ⇒ изотропный
// MLS, aMax>1 ⇒ ядро вытянуто вдоль изобаты). Метод MlsC0 — единственный, где steered-веса
// реально входят в оценку (TangentBlend/CT анизотропию не используют).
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

// Направленность ДЕЙСТВИТЕЛЬНО задействована: на наклонном дне steered-ядро (aMax=4) даёт
// иную поверхность, чем изотропное (aMax=1), хотя бы в одной грани высокой когерентности.
// (Это инвариант «оператор направленный», а НЕ «направленность точнее»: на этом аналитическом
// дне P1 уже почти оптимален и RMSE-выигрыша от направленности нет — см. tools/aniso_gate.)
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
  CHECK(diffs > 0); // вытяжение ядра вдоль структуры меняет оценку -> направленность активна
}

// Bracket держится при ВКЛЮЧЁННОЙ направленности (aMax=4): ни одна steered-оценка не выходит
// за диапазон глубин чарта — растягивание ядра вдоль изобаты не выбивает значение за коридор.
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
