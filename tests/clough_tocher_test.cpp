#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include "dcel_ops.h"
#include "geomorph/slope.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// Point inside face with integer weights (wa,wb,wc) summing to 4.
Point inside(const Point &a, const Point &b, const Point &c, int wa, int wb, int wc)
{
  return Point{(wa * a.x + wb * b.x + wc * c.x) / 4, (wa * a.y + wb * b.y + wc * c.y) / 4};
}

} // namespace

// Linear precision (construction correctness gate): on AFFINE data reduced-CT must
// reproduce same plane (CT ≡ P1) — else control point construction wrong.
LL_TEST(clough_tocher_linear_precision)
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
      maxErr = std::max(maxErr, std::fabs(cloughTocherAt(mesh.tin, vg, static_cast<int>(fi), q) - aff(q)));
      ++checked;
    }
  }
  std::fprintf(stderr, "  CT linear precision: checked=%d maxErr=%.3e\n", checked, maxErr);
  REQUIRE(checked > 0);
  CHECK(maxErr < 1e-4); // reproduces affine function (construction bug would give O(curvature))
}

// Slope crease across edge: z(q1)+z(q2)−2z(M) to apexes (inside faces). MEASUREMENT (print): at
// final step magnitude set by REAL seabed curvature, same for methods, so CT (true C1)
// and naive (C0) close here — C1 gain higher-order effect, lost in curvature. Sanity: CT doesn't diverge
// (no crude C1/extrapolation bug). CT correctness proven by linear precision +
// vertex interpolation; true C1 — by construction (cited formulas), not by this final step.
LL_TEST(clough_tocher_c1_across_edges)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  const std::vector<std::array<double, 2>> &vg = mesh.af.vgrad;
  const auto third = [&](const Triangle &t, int o, int d)
  { return (t.a != o && t.a != d) ? t.a : ((t.b != o && t.b != d) ? t.b : t.c); };
  const auto lerp2 = [&](const Point &p, const Point &r)
  {
    return Point{p.x + (r.x - p.x) / 10, p.y + (r.y - p.y) / 10}; // 10% to apex — strictly inside face
  };
  double ctSum = 0.0;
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
    const int f1 = e.face;
    const int f2 = he[static_cast<std::size_t>(e.twin)].face;
    const Point a = V[static_cast<std::size_t>(e.origin)];
    const Point b = V[static_cast<std::size_t>(dd)];
    const Point m{(a.x + b.x) / 2, (a.y + b.y) / 2};
    const Point q1 = lerp2(m, V[static_cast<std::size_t>(third(tris[static_cast<std::size_t>(f1)], e.origin, dd))]);
    const Point q2 = lerp2(m, V[static_cast<std::size_t>(third(tris[static_cast<std::size_t>(f2)], e.origin, dd))]);
    ctSum += std::fabs(cloughTocherAt(mesh.tin, vg, f1, q1) + cloughTocherAt(mesh.tin, vg, f2, q2) -
                       2.0 * cloughTocherAt(mesh.tin, vg, f1, m));
    nSum += std::fabs(baryDepth(mesh.tin, f1, q1) + baryDepth(mesh.tin, f2, q2) - 2.0 * baryDepth(mesh.tin, f1, m));
    ++n;
  }
  std::fprintf(stderr, "  CT C1 across edges: n=%d  mean|2nd-diff|: CT=%.3e  naive(P1)=%.3e\n", n, ctSum / n, nSum / n);
  REQUIRE(n > 0);
  CHECK(ctSum < 5.0 * nSum); // sanity: CT doesn't diverge (crude C1/extrapolation bug would give orders worse)
}

// HONEST C1 measurement: true slope crease at edge — angle between ANALYTIC CT gradient from two
// faces at edge midpoint (not finite difference, which conflates curvature with crease). For C1 it should be
// much less than faceted (naive P1, slope jump on each edge). Proves: upscale SMOOTHS.
LL_TEST(clough_tocher_edge_crease_vs_naive)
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
    const double na = std::sqrt(ax * ax + ay * ay + 1.0);
    const double nb = std::sqrt(bx * bx + by * by + 1.0);
    return std::acos(std::max(-1.0, std::min(1.0, dot / (na * nb)))) * 57.29577951308232;
  };
  double ctSum = 0.0;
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
    const std::array<double, 2> g1 = cloughTocherGradAt(mesh.tin, vg, e.face, m);
    const std::array<double, 2> g2 = cloughTocherGradAt(mesh.tin, vg, f2, m);
    ctSum += dih(g1[0] * sc, g1[1] * sc, g2[0] * sc, g2[1] * sc);
    const FaceSlope s1 = faceSlope(mesh.tin, e.face);
    const FaceSlope s2 = faceSlope(mesh.tin, f2);
    nSum += dih(s1.dzdx * sc, s1.dzdy * sc, s2.dzdx * sc, s2.dzdy * sc);
    ++n;
  }
  std::fprintf(stderr, "  CT edge-crease (analytic grad): CT=%.3f°  naive facet=%.3f°  (n=%d)\n", ctSum / n, nSum / n,
               n);
  REQUIRE(n > 0);
  CHECK(ctSum < nSum); // true slope crease at edge for CT LESS than faceted → C1 removes crease
}

// Overshoot (ringing): does CT cubic go outside [min,max] corner depths of face? If yes —
// bracket violation (synthetic isobath leaves corridor). Measure worst (m) and fraction of faces. Decides
// if Powell-Sabin needed at all (058): if CT barely rings — PS not required.
LL_TEST(clough_tocher_overshoot)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(spec).mesh;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<double> &dep = mesh.tin.depth;
  const std::vector<std::array<double, 2>> &vg = mesh.af.vgrad;
  const int kD = 6;
  double worst = 0.0;
  double worstSteep = 0.0;
  int faces = 0;
  int ring = 0;
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    const Triangle &t = tris[f];
    const Point a = V[static_cast<std::size_t>(t.a)];
    const Point b = V[static_cast<std::size_t>(t.b)];
    const Point c = V[static_cast<std::size_t>(t.c)];
    const double lo = std::min(
        {dep[static_cast<std::size_t>(t.a)], dep[static_cast<std::size_t>(t.b)], dep[static_cast<std::size_t>(t.c)]});
    const double hi = std::max(
        {dep[static_cast<std::size_t>(t.a)], dep[static_cast<std::size_t>(t.b)], dep[static_cast<std::size_t>(t.c)]});
    ++faces;
    double faceOver = 0.0;
    for (int j = 1; j < kD; ++j)
    {
      for (int k = 1; j + k < kD; ++k)
      {
        const int i = kD - j - k;
        const Point q{(i * a.x + j * b.x + k * c.x) / kD, (i * a.y + j * b.y + k * c.y) / kD};
        const double z = cloughTocherAt(mesh.tin, vg, static_cast<int>(f), q);
        faceOver = std::max(faceOver, std::max(0.0, std::max(z - hi, lo - z)));
      }
    }
    worst = std::max(worst, faceOver);
    if (hi - lo >= 0.5)
    {
      worstSteep = std::max(worstSteep, faceOver); // NON-flat: isobath passes here, bracket matters
    }
    if (faceOver > 0.01)
    {
      ++ring;
    }
  }
  std::fprintf(stderr, "  CT overshoot: worst=%.3f m (all, incl. flat)  worst=%.3f m (NON-flat)  ringing=%d/%d\n",
               worst, worstSteep, ring, faces);
  REQUIRE(faces > 0);
  // On flat faces ringing normal (isobath doesn't pass). On NON-flat (where it does) — small → bracket holds.
  CHECK(worstSteep < 0.1);
}

// Vertex interpolation: CT at original vertex returns its value exactly (originals-exact).
LL_TEST(clough_tocher_interpolates_vertices)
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
      const double got = cloughTocherAt(mesh.tin, mesh.af.vgrad, static_cast<int>(fi), V[static_cast<std::size_t>(vi)]);
      maxErr = std::max(maxErr, std::fabs(got - mesh.tin.depth[static_cast<std::size_t>(vi)]));
    }
  }
  std::fprintf(stderr, "  CT vertex interpolation maxErr=%.3e\n", maxErr);
  CHECK(maxErr < 1e-9);
}
