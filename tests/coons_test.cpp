#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include "interpolate/coons.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Точка внутри грани с целыми весами (wa,wb,wc) суммой 4 (как в clough_tocher_test).
Point inside(const Point &a, const Point &b, const Point &c, int wa, int wb, int wc)
{
  return Point{(wa * a.x + wb * b.x + wc * c.x) / 4, (wa * a.y + wb * b.y + wc * c.y) / 4};
}

} // namespace

// Линейная точность (гейт корректности): на АФФИННЫХ depth+vgrad bilinear-Coons обязан воспроизводить
// ту же плоскость (Coons ≡ P1), иначе булева сумма / бленд построены неверно.
LL_TEST(coons_linear_precision)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const double kA = 0.0013;
  const double kB = -0.0009;
  const double kC = 4.0;
  const auto aff = [&](const Point &p) { return kA * static_cast<double>(p.x) + kB * static_cast<double>(p.y) + kC; };
  for (std::size_t v = 0; v < V.size(); ++v)
  {
    mesh.tin.depth[v] = aff(V[v]);
  }
  const std::vector<std::array<double, 2>> vg(V.size(), {kA, kB});
  int checked = 0;
  double maxErr = 0.0;
  for (std::size_t fi = 0; fi < tris.size() && checked < 300; fi += 5)
  {
    const Triangle &t = tris[fi];
    const Point a = V[static_cast<std::size_t>(t.a)];
    const Point b = V[static_cast<std::size_t>(t.b)];
    const Point c = V[static_cast<std::size_t>(t.c)];
    const Point qs[3] = {inside(a, b, c, 2, 1, 1), inside(a, b, c, 1, 2, 1), inside(a, b, c, 1, 1, 2)};
    for (const Point &q : qs)
    {
      maxErr = std::max(maxErr, std::fabs(coonsAt(mesh.tin, vg, static_cast<int>(fi), q) - aff(q)));
      ++checked;
    }
  }
  std::fprintf(stderr, "  Coons linear precision: checked=%d maxErr=%.3e\n", checked, maxErr);
  REQUIRE(checked > 0);
  CHECK(maxErr < 1e-4);
}

// Интерполяция вершин (originals-exact): в самой вершине грани Coons обязан вернуть её глубину точно.
LL_TEST(coons_interpolates_vertices)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<std::array<double, 2>> &vg = mesh.af.vgrad;
  int checked = 0;
  double maxErr = 0.0;
  for (std::size_t fi = 0; fi < tris.size() && checked < 600; fi += 3)
  {
    const Triangle &t = tris[fi];
    for (const int vi : {t.a, t.b, t.c})
    {
      const Point p = V[static_cast<std::size_t>(vi)];
      const double e =
          std::fabs(coonsAt(mesh.tin, vg, static_cast<int>(fi), p) - mesh.tin.depth[static_cast<std::size_t>(vi)]);
      maxErr = std::max(maxErr, e);
      ++checked;
    }
  }
  std::fprintf(stderr, "  Coons vertex interpolation: checked=%d maxErr=%.3e\n", checked, maxErr);
  REQUIRE(checked > 0);
  CHECK(maxErr < 1e-9);
}

// Bracket: внутри грани Coons не выходит за [min,max] угловых глубин дальше малого допуска (Эрмит может
// чуть звенеть на крутом наклоне, грубого overshoot быть не должно — ЗАМЕР величины).
LL_TEST(coons_bracket_sane)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<std::array<double, 2>> &vg = mesh.af.vgrad;
  double maxOver = 0.0;
  int checked = 0;
  for (std::size_t fi = 0; fi < tris.size() && checked < 600; fi += 5)
  {
    const Triangle &t = tris[fi];
    const Point a = V[static_cast<std::size_t>(t.a)];
    const Point b = V[static_cast<std::size_t>(t.b)];
    const Point c = V[static_cast<std::size_t>(t.c)];
    const double zmin =
        std::min({mesh.tin.depth[static_cast<std::size_t>(t.a)], mesh.tin.depth[static_cast<std::size_t>(t.b)],
                  mesh.tin.depth[static_cast<std::size_t>(t.c)]});
    const double zmax =
        std::max({mesh.tin.depth[static_cast<std::size_t>(t.a)], mesh.tin.depth[static_cast<std::size_t>(t.b)],
                  mesh.tin.depth[static_cast<std::size_t>(t.c)]});
    const Point qs[3] = {inside(a, b, c, 2, 1, 1), inside(a, b, c, 1, 2, 1), inside(a, b, c, 1, 1, 2)};
    for (const Point &q : qs)
    {
      const double z = coonsAt(mesh.tin, vg, static_cast<int>(fi), q);
      maxOver = std::max(maxOver, std::max(zmin - z, z - zmax));
      ++checked;
    }
  }
  std::fprintf(stderr, "  Coons bracket overshoot: checked=%d maxOver=%.4f m\n", checked, maxOver);
  REQUIRE(checked > 0);
  CHECK(maxOver < 0.5); // не грубый звон (sane); точный кламп — задача интегратора, не спайка
}

// Детерминизм: два независимых прогона по тем же входам байт-в-байт совпадают.
LL_TEST(coons_deterministic)
{
  const GridSpec spec{61, 61, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh m1 = buildStage4Mesh(truth);
  const Stage4Mesh m2 = buildStage4Mesh(truth);
  const std::vector<Triangle> &tris = m1.tin.ct.mesh.triangles;
  const std::vector<Point> &V = m1.tin.ct.mesh.vertices;
  bool allEq = true;
  for (std::size_t fi = 0; fi < tris.size(); fi += 7)
  {
    const Triangle &t = tris[fi];
    const Point q = inside(V[static_cast<std::size_t>(t.a)], V[static_cast<std::size_t>(t.b)],
                           V[static_cast<std::size_t>(t.c)], 2, 1, 1);
    const double z1 = coonsAt(m1.tin, m1.af.vgrad, static_cast<int>(fi), q);
    const double z2 = coonsAt(m2.tin, m2.af.vgrad, static_cast<int>(fi), q);
    allEq = allEq && (z1 == z2);
  }
  CHECK(allEq);
}
