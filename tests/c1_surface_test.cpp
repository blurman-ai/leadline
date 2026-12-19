#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "dcel_ops.h"
#include "densify.h"
#include "interpolate/c1_surface.h"
#include "interpolate/clough_tocher.h"
#include "land_mask.h"
#include "point.h"
#include "sounding.h"
#include "test_harness.h"
#include "tin_build.h"
#include "tin_face.h"
#include "validate/isobath_invariants.h"

using namespace leadline;

namespace
{

SparseChart c1TestChart()
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  Contour c5;
  c5.level = 5.0;
  c5.segments = {Segment{Point{0, 0}, Point{120, 0}}, Segment{Point{120, 0}, Point{240, 0}},
                 Segment{Point{240, 0}, Point{360, 0}}};
  Contour c10;
  c10.level = 10.0;
  c10.segments = {Segment{Point{0, 100}, Point{120, 100}}, Segment{Point{120, 100}, Point{240, 150}},
                  Segment{Point{240, 150}, Point{360, 100}}};
  Contour c20;
  c20.level = 20.0;
  c20.segments = {Segment{Point{0, 230}, Point{120, 230}}, Segment{Point{120, 230}, Point{240, 230}},
                  Segment{Point{240, 230}, Point{360, 230}}};
  chart.contours = {c5, c10, c20};
  for (int x = 40; x <= 320; x += 80)
  {
    for (const double y : {50.0, 125.0, 190.0, 260.0})
    {
      chart.soundings.push_back(
          Sounding{Point{x, static_cast<std::int64_t>(y)}, y < 150.0 ? 7.0 + 0.03 * x : 15.0 + 0.02 * x});
    }
  }
  return chart;
}

TinField tinFrom(const SparseChart &chart, ConstrainedTriangulation &ctOut)
{
  const CdtInput in = cdtInputFromChart(chart);
  ctOut = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ctOut, in.depth);
}

double maxFreeEdgeValueJump(const TinField &tin, const C1Surface &c1, int &count)
{
  const Dcel dcel = buildDcel(tin.ct);
  double worst = 0.0;
  count = 0;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
    if (e.twin < 0 || h > e.twin || e.constrained || e.wall)
    {
      continue;
    }
    const int f2 = dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
    const Point &a = dcel.vertices[static_cast<std::size_t>(e.origin)];
    const Point &b = dcel.vertices[static_cast<std::size_t>(halfEdgeDest(dcel, h))];
    Point mid{(a.x + b.x) / 2, (a.y + b.y) / 2};
    if ((a.x + b.x) % 2 != 0 || (a.y + b.y) % 2 != 0)
    {
      continue;
    }
    const double z1 = cloughTocherSurfaceAt(tin, c1, e.face, mid);
    const double z2 = cloughTocherSurfaceAt(tin, c1, f2, mid);
    worst = std::max(worst, std::fabs(z1 - z2));
    ++count;
  }
  return worst;
}

std::size_t gcdSize(std::int64_t a, std::int64_t b)
{
  a = std::abs(a);
  b = std::abs(b);
  while (b != 0)
  {
    const std::int64_t t = a % b;
    a = b;
    b = t;
  }
  return static_cast<std::size_t>(std::max<std::int64_t>(a, 1));
}

double maxSourceContourError(const TinField &tin, const SparseChart &chart, const C1Surface &c1)
{
  const Dcel dcel = buildDcel(tin.ct);
  double worst = 0.0;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const Point delta{s.b.x - s.a.x, s.b.y - s.a.y};
      const std::size_t n = gcdSize(delta.x, delta.y);
      for (std::size_t k = 0; k <= n; ++k)
      {
        const Point p{s.a.x + (delta.x * static_cast<std::int64_t>(k)) / static_cast<std::int64_t>(n),
                      s.a.y + (delta.y * static_cast<std::int64_t>(k)) / static_cast<std::int64_t>(n)};
        for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
        {
          const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
          if (!e.constrained || e.wall)
          {
            continue;
          }
          const Point &a = dcel.vertices[static_cast<std::size_t>(e.origin)];
          const Point &b = dcel.vertices[static_cast<std::size_t>(halfEdgeDest(dcel, h))];
          if (a != s.a || b != s.b)
          {
            continue;
          }
          if (p != a && p != b && !((p.x - a.x) * (b.y - a.y) == (p.y - a.y) * (b.x - a.x)))
          {
            continue;
          }
          const double z = cloughTocherSurfaceAt(tin, c1, e.face, p);
          worst = std::max(worst, std::fabs(z - c.level));
        }
      }
    }
  }
  return worst;
}

bool sameLevel(const IsoLevel &a, const IsoLevel &b)
{
  if (a.segs.size() != b.segs.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.segs.size(); ++i)
  {
    const IsoSeg &x = a.segs[i];
    const IsoSeg &y = b.segs[i];
    if (x.ax != y.ax || x.ay != y.ay || x.bx != y.bx || x.by != y.by)
    {
      return false;
    }
  }
  return true;
}

} // namespace

LL_TEST(c1_surface_exact_contours_crease_range_and_vertices)
{
  const SparseChart chart = c1TestChart();
  ConstrainedTriangulation ct;
  const TinField tin = tinFrom(chart, ct);
  const C1Surface c1 = buildC1Surface(tin);
  REQUIRE(!tin.ct.mesh.triangles.empty());
  CHECK(c1.contourEdges >= 8);
  CHECK(c1.finalWorstOvershootM <= 1e-9);

  double vertexErr = 0.0;
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    for (const int v : {t.a, t.b, t.c})
    {
      const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
      vertexErr =
          std::max(vertexErr, std::fabs(cloughTocherSurfaceAt(tin, c1, f, p) - tin.depth[static_cast<std::size_t>(v)]));
    }
    const std::array<double, 3> z = faceDepths(tin, f);
    const double lo = std::min({z[0], z[1], z[2]});
    const double hi = std::max({z[0], z[1], z[2]});
    const std::array<double, 2> span = cloughTocherPatchControlSpan(tin, c1.cornerGrad, f);
    CHECK(span[0] >= lo - 1e-9);
    CHECK(span[1] <= hi + 1e-9);
  }
  CHECK(vertexErr < 1e-9);
  CHECK(maxSourceContourError(tin, chart, c1) < 1e-9);

  int freeEdges = 0;
  const double freeJump = maxFreeEdgeValueJump(tin, c1, freeEdges);
  CHECK(freeEdges > 0);
  CHECK(freeJump < 1e-8);
}

LL_TEST(c1_surface_crease_across_source_isobath_c1_inside_strip)
{
  const SparseChart chart = c1TestChart();
  ConstrainedTriangulation ct;
  const TinField tin = tinFrom(chart, ct);
  const C1Surface c1 = buildC1Surface(tin);
  const Dcel dcel = buildDcel(tin.ct);
  double creaseMax = 0.0;
  double freeGradMax = 0.0;
  int freeCount = 0;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
    if (e.twin < 0 || h > e.twin)
    {
      continue;
    }
    const int f2 = dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
    const Point &a = dcel.vertices[static_cast<std::size_t>(e.origin)];
    const Point &b = dcel.vertices[static_cast<std::size_t>(halfEdgeDest(dcel, h))];
    if ((a.x + b.x) % 2 != 0 || (a.y + b.y) % 2 != 0)
    {
      continue;
    }
    const Point m{(a.x + b.x) / 2, (a.y + b.y) / 2};
    const std::array<double, 2> g1 = cloughTocherSurfaceGradAt(tin, c1, e.face, m);
    const std::array<double, 2> g2 = cloughTocherSurfaceGradAt(tin, c1, f2, m);
    const double diff = std::hypot(g1[0] - g2[0], g1[1] - g2[1]);
    if (e.constrained && !e.wall &&
        tin.depth[static_cast<std::size_t>(e.origin)] == tin.depth[static_cast<std::size_t>(halfEdgeDest(dcel, h))])
    {
      const double dx = static_cast<double>(b.x - a.x);
      const double dy = static_cast<double>(b.y - a.y);
      const double len = std::hypot(dx, dy);
      if (len > 0.0)
      {
        CHECK(std::fabs((g1[0] * dx + g1[1] * dy) / len) < 1e-7);
        CHECK(std::fabs((g2[0] * dx + g2[1] * dy) / len) < 1e-7);
      }
      creaseMax = std::max(creaseMax, diff);
    }
    else if (!e.constrained && !e.wall)
    {
      freeGradMax = std::max(freeGradMax, diff);
      ++freeCount;
    }
  }
  CHECK(creaseMax > 1e-6);
  CHECK(freeCount > 0);
  CHECK(freeGradMax < 1e-8);
}

LL_TEST(c1_surface_contours_are_deterministic_and_keep_151_invariants)
{
  const SparseChart chart = c1TestChart();
  ConstrainedTriangulation ct;
  const TinField tin = tinFrom(chart, ct);
  const C1Surface a = buildC1Surface(tin);
  const C1Surface b = buildC1Surface(tin);
  CHECK(a.cornerGrad == b.cornerGrad);
  CHECK(a.finalWorstOvershootM == b.finalWorstOvershootM);
  const IsoLevel la = contourLevelC1(tin, a, 7.5);
  const IsoLevel lb = contourLevelC1(tin, b, 7.5);
  CHECK(sameLevel(la, lb));
  CHECK(!la.segs.empty());
  DensifyParams p;
  const std::vector<double> levels = densifiedLevels(chart, p);
  std::vector<IsoLevel> isos;
  for (const double level : levels)
  {
    isos.push_back(contourLevelC1(tin, a, level, {}));
  }
  const IsobathInvariantStats inv = checkIsobathInvariants(tin, chart, isos);
  CHECK(inv.danglingInteriorEnds == 0);
  CHECK(inv.isobathOnLand == 0);

  const C1Surface haloA = buildC1Surface(tin, C1SurfaceOptions{0, false, false, false, 1});
  const C1Surface haloB = buildC1Surface(tin, C1SurfaceOptions{0, false, false, false, 1});
  CHECK(haloA.cornerGrad == haloB.cornerGrad);
  CHECK(haloA.cornerGrad == a.cornerGrad);
  const IsoLevel hla = contourLevelC1(tin, haloA, 7.5);
  const IsoLevel hlb = contourLevelC1(tin, haloB, 7.5);
  CHECK(sameLevel(hla, hlb));
  std::vector<IsoLevel> haloIsos;
  for (const double level : levels)
  {
    haloIsos.push_back(contourLevelC1(tin, haloA, level, {}));
  }
  const IsobathInvariantStats haloInv = checkIsobathInvariants(tin, chart, haloIsos);
  CHECK(haloInv.danglingInteriorEnds == 0);
  CHECK(haloInv.isobathOnLand == 0);
}

namespace
{

// #229 plateau fix fixture: exact-level vertex E=(0,1000,10); near-level free P=(333,333,9.99);
// above Q=(0,0,12) and R=(1000,0,11). Delaunay gives exact faces P-E-Q and P-R-E around the
// non-exact face P-Q-R, whose P-Q and P-R edges are P1-tied by the two exact neighbours.
TinField nearLevelPocketTin(bool withExact)
{
  const std::vector<Point> points = {Point{0, 1000}, Point{0, 0}, Point{1000, 0}, Point{333, 333}};
  const std::vector<double> depth = {withExact ? 10.0 : 10.5, 12.0, 11.0, 9.99};
  const ConstrainedTriangulation ct = delaunayConstrained(points, {});
  return buildTinField(ct, depth);
}

} // namespace

LL_TEST(c1_exact_halo_matches_p1_on_near_level_forced_pocket)
{
  const TinField tin = nearLevelPocketTin(true);
  const C1Surface base = buildC1Surface(tin, 0);
  const C1Surface halo = buildC1Surface(tin, C1SurfaceOptions{0, false, false, false, 1});
  CHECK(base.cornerGrad == halo.cornerGrad); // contour policy only: gradients untouched
  const IsoLevel p1 = contourLevel(tin, 10.0);
  const IsoLevel cubic = contourLevelC1(tin, base, 10.0);
  const IsoLevel fixed = contourLevelC1(tin, halo, 10.0);
  REQUIRE(p1.segs.size() == 3);
  // Default C1: the non-exact neighbour mixes P1 macro-edge roots near P with a distant cubic spoke
  // root, splitting the P-Q-R segment into two segments with an interior apex.
  REQUIRE(cubic.segs.size() == 4);
  int nonExactCorners = 0;
  for (const IsoSeg &s : cubic.segs)
  {
    const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(s.face)];
    const bool exact = tin.depth[static_cast<std::size_t>(t.a)] == 10.0 ||
                       tin.depth[static_cast<std::size_t>(t.b)] == 10.0 ||
                       tin.depth[static_cast<std::size_t>(t.c)] == 10.0;
    nonExactCorners += exact ? 0 : 1;
  }
  CHECK(nonExactCorners == 2);
  // Opt-in one-ring halo: the same face uses the P1 symbolic contour and matches contourLevel exactly.
  CHECK(fixed.segs.size() == p1.segs.size());
  for (std::size_t i = 0; i < p1.segs.size(); ++i)
  {
    const IsoSeg &a = p1.segs[i];
    const IsoSeg &b = fixed.segs[i];
    CHECK(a.ax == b.ax && a.ay == b.ay && a.bx == b.bx && a.by == b.by && a.face == b.face);
  }
  CHECK(sameLevel(contourLevelC1(tin, halo, 10.0), fixed));
}

LL_TEST(c1_exact_halo_negative_control_without_exact_faces_is_inert)
{
  const TinField tin = nearLevelPocketTin(false);
  const IsoLevel base = contourLevelC1(tin, buildC1Surface(tin, 0), 10.0);
  const IsoLevel halo = contourLevelC1(tin, buildC1Surface(tin, C1SurfaceOptions{0, false, false, false, 1}), 10.0);
  REQUIRE(!base.segs.empty());
  CHECK(sameLevel(base, halo)); // no exact-level face: the one-ring halo marks nothing
}

LL_TEST(c1_surface_opt_in_variants_preserve_proofs_and_change_contours_selectively)
{
  const SparseChart chart = c1TestChart();
  ConstrainedTriangulation ct;
  const TinField tin = tinFrom(chart, ct);
  struct Variant
  {
    const char *name;
    int mode;
    bool exactOppositeCubic;
    bool microPairFix;
    bool bridgeConstrained;
    bool expectChange;
  };
  const std::vector<Variant> variants = {
      {"default", 0, false, false, false, false},      {"mode1", 1, false, false, false, true},
      {"exact-opposite", 0, true, false, false, true}, {"micro-pair", 0, false, true, false, true},
      {"bridge", 0, false, false, true, false},        {"combined", 0, true, true, true, true},
  };
  const C1Surface baseline = buildC1Surface(tin);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  for (const Variant &v : variants)
  {
    const C1Surface c1 = buildC1Surface(tin, v.mode, v.exactOppositeCubic, v.microPairFix, v.bridgeConstrained);
    const C1Surface repeat = buildC1Surface(tin, v.mode, v.exactOppositeCubic, v.microPairFix, v.bridgeConstrained);
    CHECK(c1.cornerGrad == repeat.cornerGrad);
    CHECK(c1.finalWorstOvershootM == repeat.finalWorstOvershootM);
    CHECK(c1.finalWorstOvershootM <= 1e-9);
    double vertexErr = 0.0;
    for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
    {
      const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
      const std::array<double, 3> z = faceDepths(tin, f);
      const double lo = std::min({z[0], z[1], z[2]});
      const double hi = std::max({z[0], z[1], z[2]});
      const std::array<double, 2> span = cloughTocherPatchControlSpan(tin, c1.cornerGrad, f);
      CHECK(span[0] >= lo - 1e-9);
      CHECK(span[1] <= hi + 1e-9);
      for (const int vertex : {t.a, t.b, t.c})
      {
        const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(vertex)];
        vertexErr = std::max(
            vertexErr, std::fabs(cloughTocherSurfaceAt(tin, c1, f, p) - tin.depth[static_cast<std::size_t>(vertex)]));
      }
    }
    CHECK(vertexErr < 1e-9);
    CHECK(maxSourceContourError(tin, chart, c1) < 1e-9);
    int freeEdges = 0;
    CHECK(maxFreeEdgeValueJump(tin, c1, freeEdges) < 1e-8);
    CHECK(freeEdges > 0);
    const Dcel dcel = buildDcel(tin.ct);
    double creaseMax = 0.0;
    double freeGradMax = 0.0;
    for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
    {
      const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
      if (e.twin < 0 || h > e.twin)
      {
        continue;
      }
      const Point &a = dcel.vertices[static_cast<std::size_t>(e.origin)];
      const Point &b = dcel.vertices[static_cast<std::size_t>(halfEdgeDest(dcel, h))];
      if ((a.x + b.x) % 2 != 0 || (a.y + b.y) % 2 != 0)
      {
        continue;
      }
      const Point m{(a.x + b.x) / 2, (a.y + b.y) / 2};
      const int f2 = dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
      const auto g1 = cloughTocherSurfaceGradAt(tin, c1, e.face, m);
      const auto g2 = cloughTocherSurfaceGradAt(tin, c1, f2, m);
      const double diff = std::hypot(g1[0] - g2[0], g1[1] - g2[1]);
      const bool contourEdge =
          e.constrained && !e.wall &&
          tin.depth[static_cast<std::size_t>(e.origin)] == tin.depth[static_cast<std::size_t>(halfEdgeDest(dcel, h))];
      if (contourEdge)
      {
        const double dx = static_cast<double>(b.x - a.x);
        const double dy = static_cast<double>(b.y - a.y);
        const double len = std::hypot(dx, dy);
        if (len > 0.0)
        {
          CHECK(std::fabs((g1[0] * dx + g1[1] * dy) / len) < 1e-7);
          CHECK(std::fabs((g2[0] * dx + g2[1] * dy) / len) < 1e-7);
        }
        creaseMax = std::max(creaseMax, diff);
      }
      else if (!e.constrained && !e.wall)
      {
        freeGradMax = std::max(freeGradMax, diff);
      }
    }
    CHECK(creaseMax > 1e-6);
    CHECK(freeGradMax < 1e-8);
    int changedLevels = 0;
    for (const double level : levels)
    {
      const IsoLevel a = contourLevelC1(tin, baseline, level);
      const IsoLevel b = contourLevelC1(tin, c1, level);
      changedLevels += sameLevel(a, b) ? 0 : 1;
    }
    if (v.expectChange)
    {
      CHECK(changedLevels > 0);
    }
    else
    {
      CHECK(changedLevels == 0);
    }
    std::vector<IsoLevel> isos;
    for (const double level : levels)
    {
      isos.push_back(contourLevelC1(tin, c1, level));
    }
    const IsobathInvariantStats inv = checkIsobathInvariants(tin, chart, isos);
    CHECK(inv.danglingInteriorEnds == 0);
    CHECK(inv.isobathOnLand == 0);
  }
  CHECK(buildC1Surface(tin, 1).rangeIterations < baseline.rangeIterations);
}
