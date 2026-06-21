#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

#include "geomorph/slope.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/nielson.h"
#include "interpolate/powell_sabin.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

namespace
{
constexpr double kDeg = 57.29577951308232;

double dih(double ax, double ay, double bx, double by)
{
  const double dot = ax * bx + ay * by + 1.0;
  return std::acos(std::max(
             -1.0, std::min(1.0, dot / (std::sqrt(ax * ax + ay * ay + 1.0) * std::sqrt(bx * bx + by * by + 1.0))))) *
         kDeg;
}

using GradFn = std::function<std::array<double, 2>(int, Point)>;
using ZFn = std::function<double(int, Point)>;

// Средний излом на СВОБОДНЫХ рёбрах (constrained/wall ПРОПУСКАЕМ — через констрейнты не мерим).
double freeEdgeCrease(const Stage4Mesh &mesh, const GradFn &grad)
{
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  const double sc = mesh.quant.scale();
  double sum = 0.0;
  int n = 0;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    const int dd = halfEdgeDest(mesh.dcel, h);
    if (e.twin < 0 || e.origin > dd || e.constrained || e.wall)
    {
      continue;
    }
    const int f2 = he[static_cast<std::size_t>(e.twin)].face;
    const Point m{(V[static_cast<std::size_t>(e.origin)].x + V[static_cast<std::size_t>(dd)].x) / 2,
                  (V[static_cast<std::size_t>(e.origin)].y + V[static_cast<std::size_t>(dd)].y) / 2};
    const std::array<double, 2> g1 = grad(e.face, m);
    const std::array<double, 2> g2 = grad(f2, m);
    sum += dih(g1[0] * sc, g1[1] * sc, g2[0] * sc, g2[1] * sc);
    ++n;
  }
  return n > 0 ? sum / n : 0.0;
}

// Overshoot за [min,max] угловых глубин грани (м): worst и доля граней со звоном >1см.
std::array<double, 2> overshoot(const Stage4Mesh &mesh, const ZFn &z)
{
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<double> &d = mesh.tin.depth;
  const int kD = 6;
  double worst = 0.0;
  int ring = 0;
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    const Triangle &t = tris[f];
    const Point a = V[static_cast<std::size_t>(t.a)];
    const Point b = V[static_cast<std::size_t>(t.b)];
    const Point c = V[static_cast<std::size_t>(t.c)];
    const double lo = std::min(
        {d[static_cast<std::size_t>(t.a)], d[static_cast<std::size_t>(t.b)], d[static_cast<std::size_t>(t.c)]});
    const double hi = std::max(
        {d[static_cast<std::size_t>(t.a)], d[static_cast<std::size_t>(t.b)], d[static_cast<std::size_t>(t.c)]});
    double over = 0.0;
    for (int j = 1; j < kD; ++j)
    {
      for (int k = 1; j + k < kD; ++k)
      {
        const Point q{((kD - j - k) * a.x + j * b.x + k * c.x) / kD, ((kD - j - k) * a.y + j * b.y + k * c.y) / kD};
        const double zz = z(static_cast<int>(f), q);
        over = std::max(over, std::max(0.0, std::max(zz - hi, lo - zz)));
      }
    }
    worst = std::max(worst, over);
    if (over > 0.01)
    {
      ++ring;
    }
  }
  return {worst, 100.0 * ring / static_cast<double>(tris.size())};
}
} // namespace

// ПОЛНОЕ сравнение методов сглаживания на РЕАЛЬНОМ дне (через констрейнты не меряем). Печать — отчёт.
// Излом: аналитический градиент (P1/CT/PS). Overshoot: per-face за [min,max] углов. Coons — по
// построению (билинейный = выпуклая комбинация → излом 0, overshoot 0; только на хорошем кваде).
LL_TEST(surface_methods_full_comparison)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<std::array<double, 2>> &vg = mesh.af.vgrad;

  const GradFn gP1 = [&](int f, Point)
  {
    const FaceSlope s = faceSlope(mesh.tin, f);
    return std::array<double, 2>{s.dzdx, s.dzdy};
  };
  const GradFn gCT = [&](int f, Point q) { return cloughTocherGradAt(mesh.tin, vg, f, q); };
  const GradFn gPS = [&](int f, Point q) { return powellSabinGradAt(mesh.tin, vg, f, q); };
  const ZFn zP1 = [&](int f, Point q) { return baryDepth(mesh.tin, f, q); };
  const ZFn zCT = [&](int f, Point q) { return cloughTocherAt(mesh.tin, vg, f, q); };
  const ZFn zPS = [&](int f, Point q) { return powellSabinAt(mesh.tin, vg, f, q); };

  std::fprintf(stderr, "  === Сравнение методов на РЕАЛЬНОМ дне (свободные рёбра; constrained НЕ меряем) ===\n");
  std::fprintf(stderr, "  метод          излом(°)  overshoot worst(м)  звон(%%граней)  непрерывность\n");
  const std::array<double, 2> oP1 = overshoot(mesh, zP1);
  std::fprintf(stderr, "  P1 наив         %6.3f       %6.3f        %5.1f       C0 (фасеты)\n",
               freeEdgeCrease(mesh, gP1), oP1[0], oP1[1]);
  const std::array<double, 2> oCT = overshoot(mesh, zCT);
  std::fprintf(stderr, "  Clough-Tocher   %6.3f       %6.3f        %5.1f       C1\n", freeEdgeCrease(mesh, gCT), oCT[0],
               oCT[1]);
  const std::array<double, 2> oPS = overshoot(mesh, zPS);
  std::fprintf(stderr, "  Powell-Sabin    %6.3f       %6.3f        %5.1f       C1-WIP (излом не 0)\n",
               freeEdgeCrease(mesh, gPS), oPS[0], oPS[1]);
  const ZFn zNi = [&](int f, Point q) { return nielsonAt(mesh.tin, vg, f, q); };
  const std::array<double, 2> oNi = overshoot(mesh, zNi);
  std::fprintf(stderr, "  Nielson side-v   (~23° демо)  %6.3f        %5.1f       C1-WIP (излом не 0, нужен рецепт)\n",
               oNi[0], oNi[1]);
  std::fprintf(stderr,
               "  Coons (квад)     0.000        0.000          0.0       C1 (по построению, только на кваде)\n");

  AnisoParams pct;
  pct.method = SurfaceMethod::CloughTocher;
  mesh.af = buildAnisoField(mesh.tin, mesh.dcel, pct);
  const ZFn zCTc = [&](int f, Point q) { return anisoEstimateAt(mesh.tin, mesh.dcel, mesh.af, f, q); };
  const std::array<double, 2> oCTc = overshoot(mesh, zCTc);
  std::fprintf(stderr, "  CT+bracket-кламп  (≈CT)       %6.3f        %5.1f       C1 кроме звенящих граней\n", oCTc[0],
               oCTc[1]);

  for (const SurfaceMethod mth : {SurfaceMethod::MlsC0, SurfaceMethod::TangentBlend})
  {
    AnisoParams p;
    p.method = mth;
    mesh.af = buildAnisoField(mesh.tin, mesh.dcel, p);
    const ZFn z = [&](int f, Point q) { return anisoEstimateAt(mesh.tin, mesh.dcel, mesh.af, f, q); };
    const std::array<double, 2> o = overshoot(mesh, z);
    std::fprintf(stderr, "  %-13s   (C0)        %6.3f        %5.1f       C0\n",
                 mth == SurfaceMethod::MlsC0 ? "MlsC0" : "TangentBlend", o[0], o[1]);
  }
  REQUIRE(mesh.tin.ct.mesh.triangles.size() > 0);
}
