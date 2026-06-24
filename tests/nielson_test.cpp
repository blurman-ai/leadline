#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include "interpolate/nielson.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

namespace
{
Point inside(const Point &a, const Point &b, const Point &c, int wa, int wb, int wc)
{
  return Point{(wa * a.x + wb * b.x + wc * c.x) / 4, (wa * a.y + wb * b.y + wc * c.y) / 4};
}
} // namespace

// (B) edge-Hermite: на линейных данных (касательные = хорда) воспроизводит прямую; иначе гнётся.
LL_TEST(edge_hermite_basic)
{
  const double zi = 5.0;
  const double zj = 9.0;
  // линейный случай: касательная = хорда (zj−zi) → должно дать прямую
  double maxLin = 0.0;
  for (int s = 0; s <= 10; ++s)
  {
    const double t = s / 10.0;
    maxLin = std::max(maxLin, std::fabs(edgeHermiteZ(zi, zj - zi, zj, zj - zi, t) - (zi + t * (zj - zi))));
  }
  std::fprintf(stderr, "  edge-Hermite linear maxErr=%.3e\n", maxLin);
  CHECK(maxLin < 1e-12);
  // концы воспроизводятся точно при любых касательных
  CHECK(std::fabs(edgeHermiteZ(zi, 3.0, zj, -2.0, 0.0) - zi) < 1e-12);
  CHECK(std::fabs(edgeHermiteZ(zi, 3.0, zj, -2.0, 1.0) - zj) < 1e-12);
  // нулевые касательки → провисание (не прямая) в середине
  CHECK(std::fabs(edgeHermiteZ(zi, 0.0, zj, 0.0, 0.5) - (zi + zj) / 2) < 1e-12); // симметрия: середина = среднее
  CHECK(std::fabs(edgeHermiteZ(zi, 0.0, zj, 0.0, 0.25) - (zi + 0.25 * (zj - zi))) > 1e-6); // но не прямая
}

// (A) Nielson линейная точность: на аффинных данных воспроизводит плоскость.
LL_TEST(nielson_linear_precision)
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
  double maxErr = 0.0;
  int checked = 0;
  for (std::size_t fi = 0; fi < tris.size() && checked < 300; fi += 5)
  {
    const Triangle &t = tris[fi];
    const Point a = V[static_cast<std::size_t>(t.a)];
    const Point b = V[static_cast<std::size_t>(t.b)];
    const Point c = V[static_cast<std::size_t>(t.c)];
    for (const Point &q : {inside(a, b, c, 2, 1, 1), inside(a, b, c, 1, 2, 1), inside(a, b, c, 1, 1, 2)})
    {
      maxErr = std::max(maxErr, std::fabs(nielsonAt(mesh.tin, vg, static_cast<int>(fi), q) - aff(q)));
      ++checked;
    }
  }
  std::fprintf(stderr, "  Nielson linear precision: checked=%d maxErr=%.3e\n", checked, maxErr);
  REQUIRE(checked > 0);
  CHECK(maxErr < 1e-4);
}

LL_TEST(nielson_interpolates_vertices)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  double maxErr = 0.0;
  for (std::size_t fi = 0; fi < tris.size() && fi < 200; ++fi)
  {
    const Triangle &t = tris[fi];
    for (const int vi : {t.a, t.b, t.c})
    {
      maxErr = std::max(
          maxErr, std::fabs(nielsonAt(mesh.tin, mesh.af.vgrad, static_cast<int>(fi), V[static_cast<std::size_t>(vi)]) -
                            mesh.tin.depth[static_cast<std::size_t>(vi)]));
    }
  }
  std::fprintf(stderr, "  Nielson vertex interpolation maxErr=%.3e\n", maxErr);
  CHECK(maxErr < 1e-6);
}
