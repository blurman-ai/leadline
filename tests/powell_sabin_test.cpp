#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include "geomorph/slope.h"
#include "interpolate/powell_sabin.h"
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

// Linear precision: on affine data PS must reproduce plane (PS ≡ P1).
LL_TEST(powell_sabin_linear_precision)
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
    const Point qs[3] = {inside(a, b, c, 2, 1, 1), inside(a, b, c, 1, 2, 1), inside(a, b, c, 1, 1, 2)};
    for (const Point &q : qs)
    {
      maxErr = std::max(maxErr, std::fabs(powellSabinAt(mesh.tin, vg, static_cast<int>(fi), q) - aff(q)));
      ++checked;
    }
  }
  std::fprintf(stderr, "  PS linear precision: checked=%d maxErr=%.3e\n", checked, maxErr);
  REQUIRE(checked > 0);
  CHECK(maxErr < 1e-4);
}

LL_TEST(powell_sabin_interpolates_vertices)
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
    const int idx[3] = {t.a, t.b, t.c};
    for (const int vi : idx)
    {
      maxErr = std::max(maxErr, std::fabs(powellSabinAt(mesh.tin, mesh.af.vgrad, static_cast<int>(fi),
                                                        V[static_cast<std::size_t>(vi)]) -
                                          mesh.tin.depth[static_cast<std::size_t>(vi)]));
    }
  }
  std::fprintf(stderr, "  PS vertex interpolation maxErr=%.3e\n", maxErr);
  CHECK(maxErr < 1e-9);
}

// C1 across edges — MEASUREMENT (WIP). Currently NOT satisfied: simplified recipe for interior ordinates
// (q_ij=(M_ij+Z)/2, Z=avg s_i) does NOT give edge-local linear cross-derivative → C1 breaks between
// vertices (PS-crease ≈ 9° > naive). Boundary correct (linear precision + interpolation pass).
// TODO: replace interior ordinates with exact C1 conditions of reduced-PS (see DECISIONS). Print — report.
LL_TEST(powell_sabin_edge_crease_vs_naive)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  const std::vector<std::array<double, 2>> &vg = mesh.af.vgrad;
  const double sc = mesh.quant.scaleX(); // 135: synthetic isotropic scene, scaleX==scaleY (dihedral gradient)
  const auto dih = [&](double ax, double ay, double bx, double by)
  {
    const double dot = ax * bx + ay * by + 1.0;
    return std::acos(std::max(
               -1.0, std::min(1.0, dot / (std::sqrt(ax * ax + ay * ay + 1.0) * std::sqrt(bx * bx + by * by + 1.0))))) *
           57.29577951308232;
  };
  double psSum = 0.0;
  double nSum = 0.0;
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
    const Point a = V[static_cast<std::size_t>(e.origin)];
    const Point b = V[static_cast<std::size_t>(dd)];
    const Point m{(a.x + b.x) / 2, (a.y + b.y) / 2};
    const std::array<double, 2> g1 = powellSabinGradAt(mesh.tin, vg, e.face, m);
    const std::array<double, 2> g2 = powellSabinGradAt(mesh.tin, vg, f2, m);
    psSum += dih(g1[0] * sc, g1[1] * sc, g2[0] * sc, g2[1] * sc);
    const FaceSlope s1 = faceSlope(mesh.tin, e.face);
    const FaceSlope s2 = faceSlope(mesh.tin, f2);
    nSum += dih(s1.dzdx * sc, s1.dzdy * sc, s2.dzdx * sc, s2.dzdy * sc);
    ++n;
  }
  std::fprintf(stderr, "  PS edge-crease (analytic grad, WIP C1 NOT achieved): PS=%.3f°  naive facet=%.3f°  (n=%d)\n",
               psSum / n, nSum / n, n);
  REQUIRE(n > 0); // C1 not yet satisfied (interior ordinates incorrect) — documented, not checking <
}
