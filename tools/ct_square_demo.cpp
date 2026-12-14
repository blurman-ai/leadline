// Compare SMOOTHING methods on minimal square (2 triangles, diagonal crease A-C).
// xy fixed on 10 m square; vary 4 corner heights. Vertex normals ESTIMATED from data
// (average gradients of incident faces) — not vertical, to not degenerate normal methods.
// Methods: P1 (naive), Phong-tessellation, Coons-bilinear, Clough-Tocher. Measure — dihedral angle
// of normals on diagonal (canon §9.9). Cases: symmetric saddle (degenerate) and tilted.
// Plus: find real convex quad between isobaths on naive seabed surface. Logic in C++.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <utility>
#include <vector>

#include "cdt.h"
#include "dcel_ops.h"
#include "geomorph/slope.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/nielson.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "tin_build.h"

using namespace leadline;

namespace
{
constexpr double kDeg = 57.29577951308232;
constexpr int kN = 80;
constexpr double kGridPerM = 100;

struct Heights
{
  double a, b, c, d; // A(0,0) B(10,0) C(10,10) D(0,10)
};
struct G2
{
  double x, y;
};

double dihedralDeg(const G2 &p, const G2 &q) // angle between normals (-gx,-gy,1)
{
  const double dot = p.x * q.x + p.y * q.y + 1.0;
  const double np = std::sqrt(p.x * p.x + p.y * p.y + 1.0);
  const double nq = std::sqrt(q.x * q.x + q.y * q.y + 1.0);
  return std::acos(std::max(-1.0, std::min(1.0, dot / (np * nq)))) * kDeg;
}

// Plane gradient (in m/m) through 3 points (x,y,z).
G2 planeGrad3(const std::array<double, 3> &x, const std::array<double, 3> &y, const std::array<double, 3> &z)
{
  const double a1 = x[1] - x[0];
  const double b1 = y[1] - y[0];
  const double a2 = x[2] - x[0];
  const double b2 = y[2] - y[0];
  const double det = a1 * b2 - b1 * a2;
  const double d1 = z[1] - z[0];
  const double d2 = z[2] - z[0];
  return {(d1 * b2 - d2 * b1) / det, (a1 * d2 - a2 * d1) / det};
}

// Face gradient (m/m): face0=ABC, face1=ACD. Corners: A(0,0) B(10,0) C(10,10) D(0,10).
G2 faceGrad(const Heights &h, int face)
{
  if (face == 0)
  {
    return planeGrad3({0, 10, 10}, {0, 0, 10}, {h.a, h.b, h.c});
  }
  return planeGrad3({0, 10, 0}, {0, 10, 10}, {h.a, h.c, h.d});
}

// Vertex gradient estimate (m/m): average of gradients of incident faces. A,C — in both; B — face0; D — face1.
std::array<G2, 4> vertGrads(const Heights &h)
{
  const G2 g0 = faceGrad(h, 0);
  const G2 g1 = faceGrad(h, 1);
  return {G2{(g0.x + g1.x) / 2, (g0.y + g1.y) / 2}, g0, G2{(g0.x + g1.x) / 2, (g0.y + g1.y) / 2}, g1};
}

double baryFace(const Heights &h, int face, double x, double y) // P1 at (x,y), m
{
  if (face == 0) // ABC: A(0,0) B(10,0) C(10,10); u by A, v by B, w by C; x=10v+10w?, simpler explicit λ
  {
    const double w = y / 10.0;       // along C
    const double v = (x - y) / 10.0; // along B
    return (1 - v - w) * h.a + v * h.b + w * h.c;
  }
  const double v = x / 10.0;       // along C (for ACD: A,C,D)
  const double w = (y - x) / 10.0; // along D
  return (1 - v - w) * h.a + v * h.c + w * h.d;
}

double phongFace(const Heights &h, const std::array<G2, 4> &vg, int face, double x, double y)
{
  const int id[2][3] = {{0, 1, 2}, {0, 2, 3}};
  const double zc[4] = {h.a, h.b, h.c, h.d};
  const double px[4] = {0, 10, 10, 0};
  const double py[4] = {0, 0, 10, 10};
  const double zf = baryFace(h, face, x, y); // flat z
  // barycentric
  const double lam[2][3] = {{1 - (x - y) / 10 - y / 10, (x - y) / 10, y / 10},
                            {1 - x / 10 - (y - x) / 10, x / 10, (y - x) / 10}};
  double z = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    const int vtx = id[face][k];
    const G2 g = vg[static_cast<std::size_t>(vtx)];
    // normal (-gx,-gy,1); project flat point (x,y,zf) onto vertex tangent plane:
    // z_proj = zf - ((flat - P)·n) * n_z, n_z = 1/|n|. Simplified in unnormalized: t=(zf-zc)-g·(P-q)? using
    const double t = (zf - zc[vtx]) + g.x * (px[vtx] - x) + g.y * (py[vtx] - y); // (flat-P)·(-grad,1)
    const double n2 = g.x * g.x + g.y * g.y + 1.0;
    z += lam[face][k] * (zf - t / n2); // z of projection (n_z=1/√n2, t already includes n_z·|n|=...): correct below
  }
  return z;
}

double coonsZ(const Heights &h, double x, double y)
{
  const double u = x / 10.0;
  const double v = y / 10.0;
  return (1 - u) * (1 - v) * h.a + u * (1 - v) * h.b + u * v * h.c + (1 - u) * v * h.d;
}

// Dihedral angle on diagonal (x=y) of float surface z(x,y): one-sided gradients at midpoint
// (5,5), SMALL step (curvature → 0, only crease remains). For CT take gradient analytically (below).
double creaseOf(const std::function<double(double, double)> &z)
{
  const double e = 0.005;
  const auto g = [&](double s0x, double s0y, double s1x, double s1y, double s2x, double s2y)
  { return planeGrad3({s0x, s1x, s2x}, {s0y, s1y, s2y}, {z(s0x, s0y), z(s1x, s1y), z(s2x, s2y)}); };
  const G2 g0 = g(5 + e, 5 - e, 5 + 3 * e, 5 - e, 5 + e, 5 - 3 * e); // face0 (x > y)
  const G2 g1 = g(5 - e, 5 + e, 5 - 3 * e, 5 + e, 5 - e, 5 + 3 * e); // face1 (x < y)
  return dihedralDeg(g0, g1);
}

TinField quadTin(const Heights &h)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}};
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {h.a, h.b, h.c, h.d});
}

void runCase(const char *name, const Heights &h, bool dumpGrid)
{
  const std::array<G2, 4> vg = vertGrads(h);
  const TinField tin = quadTin(h);
  std::vector<std::array<double, 2>> vgGrid(4); // grid units for CT: (m/m)/kGridPerM
  for (int i = 0; i < 4; ++i)
  {
    vgGrid[static_cast<std::size_t>(i)] = {vg[static_cast<std::size_t>(i)].x / kGridPerM,
                                           vg[static_cast<std::size_t>(i)].y / kGridPerM};
  }
  const auto face = [](double x, double y) { return (y <= x) ? 0 : 1; };
  const auto zP1 = [&](double x, double y) { return baryFace(h, face(x, y), x, y); };
  const auto zPh = [&](double x, double y) { return phongFace(h, vg, face(x, y), x, y); };
  const auto zCo = [&](double x, double y) { return coonsZ(h, x, y); };
  const auto zCT = [&](double x, double y)
  {
    return cloughTocherAt(tin, vgGrid, face(x, y),
                          Point{static_cast<std::int64_t>(x * kGridPerM), static_cast<std::int64_t>(y * kGridPerM)});
  };
  // CT — analytical gradient (no finite difference, else we mix curvature with crease).
  const std::array<double, 2> ctg0 = cloughTocherGradAt(tin, vgGrid, 0, Point{500, 500});
  const std::array<double, 2> ctg1 = cloughTocherGradAt(tin, vgGrid, 1, Point{500, 500});
  const double ctCrease =
      dihedralDeg({ctg0[0] * kGridPerM, ctg0[1] * kGridPerM}, {ctg1[0] * kGridPerM, ctg1[1] * kGridPerM});
  const auto zNi = [&](double x, double y)
  {
    return nielsonAt(tin, vgGrid, face(x, y),
                     Point{static_cast<std::int64_t>(x * kGridPerM), static_cast<std::int64_t>(y * kGridPerM)});
  };
  std::fprintf(stderr, "[%s] heights A=%.1f B=%.1f C=%.1f D=%.1f  crease on diagonal (°, smaller=smoother):\n", name,
               h.a, h.b, h.c, h.d);
  std::fprintf(stderr, "    P1=%.2f  Phong=%.2f  Coons=%.2f  Clough-Tocher=%.3f  Nielson=%.3f\n", creaseOf(zP1),
               creaseOf(zPh), creaseOf(zCo), ctCrease, creaseOf(zNi));
  if (dumpGrid)
  {
    std::printf("# x_m y_m zP1 zPhong zCoons zCT\n");
    for (int j = 0; j <= kN; ++j)
    {
      for (int i = 0; i <= kN; ++i)
      {
        const double x = (10.0 * i) / kN;
        const double y = (10.0 * j) / kN;
        std::printf("%.4f %.4f %.6f %.6f %.6f %.6f\n", x, y, zP1(x, y), zPh(x, y), zCo(x, y), zCT(x, y));
      }
    }
  }
}

// Find on naive seabed surface a convex quad (2 adjacent faces, free edge) with notable crease.
void findRealQuad()
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  const double scX = mesh.quant.scaleX(); // 135: world gradient is per-axis (dz/dx by scaleX, dz/dy by
  const double scY = mesh.quant.scaleY(); // scaleY). Demo runs on synthetic isotropic seabed, so scX==scY.
  const auto third = [&](const Triangle &t, int o, int d)
  { return (t.a != o && t.a != d) ? t.a : ((t.b != o && t.b != d) ? t.b : t.c); };
  double best = 0.0;
  for (int hh = 0; hh < static_cast<int>(he.size()); ++hh)
  {
    const HalfEdge &e = he[static_cast<std::size_t>(hh)];
    const int dd = halfEdgeDest(mesh.dcel, hh);
    if (e.twin < 0 || e.origin > dd || e.constrained || e.wall)
    {
      continue;
    }
    const int f2 = he[static_cast<std::size_t>(e.twin)].face;
    const int p0 = third(tris[static_cast<std::size_t>(e.face)], e.origin, dd);
    const int p1 = third(tris[static_cast<std::size_t>(f2)], e.origin, dd);
    // convexity: apex0 and apex1 on opposite sides of edge (always) + diagonal apex0-apex1 intersects edge
    if (orient2d(v[static_cast<std::size_t>(p0)], v[static_cast<std::size_t>(p1)],
                 v[static_cast<std::size_t>(e.origin)]) *
            orient2d(v[static_cast<std::size_t>(p0)], v[static_cast<std::size_t>(p1)],
                     v[static_cast<std::size_t>(dd)]) >=
        0)
    {
      continue; // does not intersect → non-convex quad
    }
    const FaceSlope s1 = faceSlope(mesh.tin, e.face);
    const FaceSlope s2 = faceSlope(mesh.tin, f2);
    const G2 g1{s1.dzdx * scX, s1.dzdy * scY};
    const G2 g2{s2.dzdx * scX, s2.dzdy * scY};
    const double dih = dihedralDeg(g1, g2);
    if (dih > best && dih < 40.0) // notable but not extreme (sliver)
    {
      best = dih;
      const double za = mesh.tin.depth[static_cast<std::size_t>(e.origin)];
      const double zb = mesh.tin.depth[static_cast<std::size_t>(p0)];
      const double zc = mesh.tin.depth[static_cast<std::size_t>(dd)];
      const double zd = mesh.tin.depth[static_cast<std::size_t>(p1)];
      std::fprintf(stderr, "[REAL QUAD on bottom] convex, crease P1=%.2f°  corner depths: %.2f %.2f %.2f %.2f (m)\n",
                   dih, za, zb, zc, zd);
    }
  }
}
} // namespace

int main()
{
  runCase("saddle (degenerate: norms vertical)", {5, 7, 5, 7}, false);
  runCase("tilt+crease (edge BC +3m)", {5, 10, 8, 7}, true);
  findRealQuad();
  return 0;
}
