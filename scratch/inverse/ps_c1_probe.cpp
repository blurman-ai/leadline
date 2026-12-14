// Clean-room Powell-Sabin 6-split C1 quadratic macroelement contour extractor over a leadline TIN.
// Public references:
//   - M. J. D. Powell & M. A. Sabin (1977), "Piecewise quadratic approximations on triangles",
//     ACM Trans. Math. Software 3(4):316-325.
//   - P. Dierckx (1997), "On calculating normalized Powell-Sabin B-splines", CAGD 12(3):225-243.
//   - G. Farin (1986), "Triangular Bernstein-Bezier patches", CAGD 3(2):83-127.
//   - F. N. Fritsch & R. E. Carlson (1980), "Monotone piecewise cubic interpolation", SIAM J. Numer. Anal. 17(2)
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "chart.h"
#include "densify.h"
#include "land_mask.h"
#include "quantizer.h"
#include "validate/strip_bench.h"

namespace
{

struct Vec2
{
  double x = 0.0;
  double y = 0.0;
};

Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
Vec2 operator*(double s, Vec2 a) { return {s * a.x, s * a.y}; }
double dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
double cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
double norm(Vec2 a) { return std::hypot(a.x, a.y); }

// Quadratic Bernstein-Bezier patch on a micro-triangle (v0, v1, v2).
// 6 control ordinates indexed by (i, j, k) with i+j+k = 2:
//   0:200, 1:020, 2:002, 3:110, 4:011, 5:101.
struct QuadPatch
{
  Vec2 v[3];
  double b[6] = {};

  double eval(double u, double v1, double w) const
  {
    return b[0] * u * u + b[1] * v1 * v1 + b[2] * w * w +
           2.0 * (b[3] * u * v1 + b[4] * v1 * w + b[5] * w * u);
  }

  // Exact world-space gradient at barycentric (u, v1, w).
  Vec2 grad(double u, double v1, double w) const
  {
    const double du = 2.0 * (b[0] * u + b[3] * v1 + b[5] * w);
    const double dv = 2.0 * (b[1] * v1 + b[3] * u + b[4] * w);
    const double dw = 2.0 * (b[2] * w + b[4] * v1 + b[5] * u);
    // Solve [v0-v2, v1-v2]^T * grad = [du - dw, dv - dw]^T
    const Vec2 e0 = v[0] - v[2];
    const Vec2 e1 = v[1] - v[2];
    const double det = cross(e0, e1);
    if (std::abs(det) < 1e-18)
      return {0.0, 0.0};
    const double r0 = du - dw;
    const double r1 = dv - dw;
    return {(e1.y * r0 - e0.y * r1) / det, (-e1.x * r0 + e0.x * r1) / det};
  }
};

// Per-triangle geometry for the Powell-Sabin 6-split: vertices, incenter, and one edge split
// point per edge (index k is the edge opposite vertex k, joining p[(k+1)%3] and p[(k+2)%3]).
// lam[k] is the fraction of the split point along that edge.
struct TriGeom
{
  Vec2 p[3];
  Vec2 cen;
  Vec2 r[3];
  double lam[3] = {0.5, 0.5, 0.5};
};

struct PowellSabinTri
{
  QuadPatch micro[6];
};

Vec2 incenterOf(const Vec2 p[3])
{
  const double a = norm(p[1] - p[2]);
  const double b = norm(p[0] - p[2]);
  const double c = norm(p[0] - p[1]);
  const double s = a + b + c;
  if (s < 1e-15)
    return {(p[0].x + p[1].x + p[2].x) / 3.0, (p[0].y + p[1].y + p[2].y) / 3.0};
  return {(a * p[0].x + b * p[1].x + c * p[2].x) / s, (a * p[0].y + b * p[1].y + c * p[2].y) / s};
}

// Intersection of segment (a,b) with segment (c,d). Returns false when parallel/degenerate.
// t is the parameter along (a,b), u along (c,d).
bool segmentIntersect(Vec2 a, Vec2 b, Vec2 c, Vec2 d, double &t, double &u)
{
  const Vec2 d1 = b - a;
  const Vec2 d2 = d - c;
  const double den = cross(d1, d2);
  if (std::abs(den) < 1e-14)
    return false;
  const Vec2 ac = c - a;
  t = cross(ac, d2) / den;
  u = cross(ac, d1) / den;
  return true;
}

// Fill a TriGeom. neighbor[k] (may be null) is the incenter of the triangle across edge k; the split
// point is the intersection of (cen, neighbor) with that edge, falling back to the edge midpoint when
// the edge is on the boundary or the split lands outside (0.1, 0.9) in the edge parameter.
TriGeom makeGeom(const Vec2 p[3], const Vec2 *neighbor[3])
{
  TriGeom g;
  for (int i = 0; i < 3; ++i)
    g.p[i] = p[i];
  g.cen = incenterOf(p);
  for (int k = 0; k < 3; ++k)
  {
    const int i = (k + 1) % 3;
    const int j = (k + 2) % 3;
    const Vec2 e0 = p[i];
    const Vec2 e1 = p[j];
    bool ok = false;
    if (neighbor[k] != nullptr)
    {
      double t = 0.0, u = 0.0;
      if (segmentIntersect(g.cen, *neighbor[k], e0, e1, t, u) && u > 1e-6 && u < 1.0 - 1e-6 && t > 1e-6 &&
          t < 1.0 - 1e-6)
      {
        g.r[k] = e0 + u * (e1 - e0);
        g.lam[k] = u;
        ok = true;
      }
    }
    if (!ok)
    {
      g.r[k] = 0.5 * (e0 + e1);
      g.lam[k] = 0.5;
    }
  }
  return g;
}

// Build the exact C1 Powell-Sabin 6-split quadratic macroelement on triangle (p0,p1,p2) with values
// z[3] and Nielson MNN gradients g[3]. The Bézier ordinates follow the Dierckx geometric construction:
//   w_i  = z_i + 1/2 g_i . (W - p_i)                  (midpoints of the spoke edges p_i-W)
//   q_k  = (1-lam) u_i + lam u_j                      (edge split value, shared across the edge)
//   s_k  = (1-lam) w_i + lam w_j                       (midpoints of the split-point-W edges)
//   omega = sum_i beta_i w_i                          (W ordinate, beta = barycentric of W)
PowellSabinTri buildPowellSabin(const TriGeom &tg, const double z[3], const Vec2 g[3]);

// Weighted Hessian vector (18 values: sqrt(Area) * [s_xx, sqrt(2)*s_xy, s_yy] for 6 micro-triangles)
// of a Powell-Sabin quadratic macroelement. Strictly linear in (z, g).
std::array<double, 18> psWeightedHessian(const PowellSabinTri &ps)
{
  std::array<double, 18> out{};
  constexpr double kSqrt2 = 1.4142135623730950488;
  for (int k = 0; k < 6; ++k)
  {
    const QuadPatch &m = ps.micro[k];
    const Vec2 e0 = m.v[0] - m.v[2];
    const Vec2 e1 = m.v[1] - m.v[2];
    const double det = cross(e0, e1);
    const double area = 0.5 * std::abs(det);
    if (area < 1e-12)
      continue;
    const double sA = std::sqrt(area);
    const double ux = e1.y / det, uy = -e1.x / det;
    const double vx = -e0.y / det, vy = e0.x / det;
    const double suu = 2.0 * (m.b[0] - 2.0 * m.b[5] + m.b[2]);
    const double svv = 2.0 * (m.b[1] - 2.0 * m.b[4] + m.b[2]);
    const double suv = 2.0 * (m.b[3] - m.b[4] - m.b[5] + m.b[2]);
    const double sxx = suu * ux * ux + 2.0 * suv * ux * vx + svv * vx * vx;
    const double syy = suu * uy * uy + 2.0 * suv * uy * vy + svv * vy * vy;
    const double sxy = suu * ux * uy + suv * (ux * vy + uy * vx) + svv * vx * vy;
    out[static_cast<std::size_t>(3 * k + 0)] = sA * sxx;
    out[static_cast<std::size_t>(3 * k + 1)] = sA * kSqrt2 * sxy;
    out[static_cast<std::size_t>(3 * k + 2)] = sA * syy;
  }
  return out;
}

// Sajo-Castelli et al. (2014) / Dierckx (1992): solve for global vertex gradients g minimizing
// the exact 2D thin-plate bending energy E_TPS(g) = int (s_xx^2 + 2 s_xy^2 + s_yy^2) dA over the
// Powell-Sabin C1 space, using 2x2 block-Jacobi preconditioned CG.
void solveTpsGradients(const std::vector<TriGeom> &geoms, const std::vector<leadline::Triangle> &tris,
                       const std::vector<bool> &land, const std::vector<double> &z,
                       const std::vector<bool> &isShoalCrest, std::vector<Vec2> &grad)
{
  const std::size_t nV = z.size();
  const std::size_t nF = tris.size();
  struct Elem
  {
    int v[3];
    double K[6][6];
  };
  std::vector<Elem> elems;
  elems.reserve(nF);
  std::vector<double> rhs(2 * nV, 0.0);
  std::vector<double> diag00(nV, 1e-8), diag01(nV, 0.0), diag11(nV, 1e-8);
  const double zeroZ[3] = {0.0, 0.0, 0.0};
  const Vec2 zeroG[3] = {{0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}};

  for (std::size_t f = 0; f < nF; ++f)
  {
    if (land[f])
      continue;
    const auto &t = tris[f];
    const double tz[3] = {z[t.a], z[t.b], z[t.c]};
    const auto h0 = psWeightedHessian(buildPowellSabin(geoms[f], tz, zeroG));
    std::array<double, 18> B[6];
    for (int d = 0; d < 6; ++d)
    {
      Vec2 eg[3] = {{0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}};
      if (d % 2 == 0)
        eg[d / 2].x = 1.0;
      else
        eg[d / 2].y = 1.0;
      B[d] = psWeightedHessian(buildPowellSabin(geoms[f], zeroZ, eg));
    }
    Elem el;
    el.v[0] = t.a;
    el.v[1] = t.b;
    el.v[2] = t.c;
    for (int a = 0; a < 6; ++a)
    {
      double rVal = 0.0;
      for (int q = 0; q < 18; ++q)
        rVal -= B[a][q] * h0[q];
      const int va = el.v[a / 2];
      if (!isShoalCrest[static_cast<std::size_t>(va)])
        rhs[static_cast<std::size_t>(2 * va + (a % 2))] += rVal;
      for (int b = a; b < 6; ++b)
      {
        double kVal = 0.0;
        for (int q = 0; q < 18; ++q)
          kVal += B[a][q] * B[b][q];
        el.K[a][b] = el.K[b][a] = kVal;
      }
    }
    for (int i = 0; i < 3; ++i)
    {
      const auto vi = static_cast<std::size_t>(el.v[i]);
      diag00[vi] += el.K[2 * i][2 * i];
      diag01[vi] += el.K[2 * i][2 * i + 1];
      diag11[vi] += el.K[2 * i + 1][2 * i + 1];
    }
    elems.push_back(el);
  }

  auto applyA = [&](const std::vector<double> &x, std::vector<double> &ax) {
    ax.assign(2 * nV, 0.0);
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (!isShoalCrest[i])
      {
        ax[2 * i] += 1e-8 * x[2 * i];
        ax[2 * i + 1] += 1e-8 * x[2 * i + 1];
      }
    }
    for (const Elem &el : elems)
    {
      double lx[6];
      for (int i = 0; i < 3; ++i)
      {
        const auto vi = static_cast<std::size_t>(el.v[i]);
        lx[2 * i] = isShoalCrest[vi] ? 0.0 : x[2 * vi];
        lx[2 * i + 1] = isShoalCrest[vi] ? 0.0 : x[2 * vi + 1];
      }
      for (int a = 0; a < 6; ++a)
      {
        const auto va = static_cast<std::size_t>(el.v[a / 2]);
        if (isShoalCrest[va])
          continue;
        double sum = 0.0;
        for (int b = 0; b < 6; ++b)
          sum += el.K[a][b] * lx[b];
        ax[2 * va + static_cast<std::size_t>(a % 2)] += sum;
      }
    }
  };

  auto precond = [&](const std::vector<double> &r, std::vector<double> &zOut) {
    zOut.assign(2 * nV, 0.0);
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (isShoalCrest[i])
        continue;
      const double det = diag00[i] * diag11[i] - diag01[i] * diag01[i];
      if (det > 1e-18)
      {
        zOut[2 * i] = (diag11[i] * r[2 * i] - diag01[i] * r[2 * i + 1]) / det;
        zOut[2 * i + 1] = (-diag01[i] * r[2 * i] + diag00[i] * r[2 * i + 1]) / det;
      }
    }
  };

  std::vector<double> x(2 * nV, 0.0), r(2 * nV, 0.0), zPre(2 * nV, 0.0), p(2 * nV, 0.0), ap(2 * nV, 0.0);
  for (std::size_t i = 0; i < nV; ++i)
  {
    x[2 * i] = isShoalCrest[i] ? 0.0 : grad[i].x;
    x[2 * i + 1] = isShoalCrest[i] ? 0.0 : grad[i].y;
  }
  applyA(x, ap);
  double bNorm2 = 0.0;
  for (std::size_t i = 0; i < 2 * nV; ++i)
  {
    r[i] = rhs[i] - ap[i];
    bNorm2 += rhs[i] * rhs[i];
  }
  precond(r, zPre);
  p = zPre;
  double rz = 0.0;
  for (std::size_t i = 0; i < 2 * nV; ++i)
    rz += r[i] * zPre[i];
  const double tol = 1e-8 * std::sqrt(std::max(1e-30, bNorm2));
  int it = 0;
  double rNorm2 = 0.0;
  for (; it < 200; ++it)
  {
    rNorm2 = 0.0;
    for (std::size_t i = 0; i < 2 * nV; ++i)
      rNorm2 += r[i] * r[i];
    if (std::sqrt(rNorm2) <= tol)
      break;
    applyA(p, ap);
    double pAp = 0.0;
    for (std::size_t i = 0; i < 2 * nV; ++i)
      pAp += p[i] * ap[i];
    if (pAp <= 1e-30)
      break;
    const double alpha = rz / pAp;
    for (std::size_t i = 0; i < 2 * nV; ++i)
    {
      x[i] += alpha * p[i];
      r[i] -= alpha * ap[i];
    }
    precond(r, zPre);
    double rzNew = 0.0;
    for (std::size_t i = 0; i < 2 * nV; ++i)
      rzNew += r[i] * zPre[i];
    const double beta = rz > 1e-30 ? rzNew / rz : 0.0;
    for (std::size_t i = 0; i < 2 * nV; ++i)
      p[i] = zPre[i] + beta * p[i];
    rz = rzNew;
  }
  for (std::size_t i = 0; i < nV; ++i)
    grad[i] = {x[2 * i], x[2 * i + 1]};
  std::printf("TPS_GRAD iters=%d rN/b=%.3e\n", it, std::sqrt(rNorm2) / std::sqrt(std::max(1e-30, bNorm2)));
}

PowellSabinTri buildPowellSabin(const TriGeom &tg, const double z[3], const Vec2 g[3])
{
  const Vec2 W = tg.cen;
  double w[3];
  for (int i = 0; i < 3; ++i)
    w[i] = z[i] + 0.5 * dot(g[i], W - tg.p[i]);

  // Barycentric coordinates of W with respect to (p0, p1, p2).
  const Vec2 e0 = tg.p[0] - tg.p[2];
  const Vec2 e1 = tg.p[1] - tg.p[2];
  const double det = cross(e0, e1);
  double beta0 = 1.0 / 3.0, beta1 = 1.0 / 3.0;
  if (std::abs(det) > 1e-18)
  {
    const Vec2 d = W - tg.p[2];
    beta0 = cross(d, e1) / det;
    beta1 = cross(e0, d) / det;
  }
  const double omega = beta0 * w[0] + beta1 * w[1] + (1.0 - beta0 - beta1) * w[2];

  auto cornerMid = [&](int a, Vec2 R) { return z[a] + 0.5 * dot(g[a], R - tg.p[a]); };

  double q[3], s[3];
  for (int k = 0; k < 3; ++k)
  {
    const int i = (k + 1) % 3;
    const int j = (k + 2) % 3;
    const double lam = tg.lam[k];
    q[k] = (1.0 - lam) * cornerMid(i, tg.r[k]) + lam * cornerMid(j, tg.r[k]);
    s[k] = (1.0 - lam) * w[i] + lam * w[j];
  }

  // Q[0] on edge BC (opposite p0), Q[1] on CA, Q[2] on AB.
  const Vec2 Q0 = tg.r[0], Q1 = tg.r[1], Q2 = tg.r[2];
  const Vec2 p0 = tg.p[0], p1 = tg.p[1], p2 = tg.p[2];

  PowellSabinTri out;
  // micro0 = (p0, Q2, W)
  out.micro[0].v[0] = p0;
  out.micro[0].v[1] = Q2;
  out.micro[0].v[2] = W;
  out.micro[0].b[0] = z[0];
  out.micro[0].b[1] = q[2];
  out.micro[0].b[2] = omega;
  out.micro[0].b[3] = cornerMid(0, Q2);
  out.micro[0].b[4] = s[2];
  out.micro[0].b[5] = w[0];
  // micro1 = (Q2, p1, W)
  out.micro[1].v[0] = Q2;
  out.micro[1].v[1] = p1;
  out.micro[1].v[2] = W;
  out.micro[1].b[0] = q[2];
  out.micro[1].b[1] = z[1];
  out.micro[1].b[2] = omega;
  out.micro[1].b[3] = cornerMid(1, Q2);
  out.micro[1].b[4] = w[1];
  out.micro[1].b[5] = s[2];
  // micro2 = (p1, Q0, W)
  out.micro[2].v[0] = p1;
  out.micro[2].v[1] = Q0;
  out.micro[2].v[2] = W;
  out.micro[2].b[0] = z[1];
  out.micro[2].b[1] = q[0];
  out.micro[2].b[2] = omega;
  out.micro[2].b[3] = cornerMid(1, Q0);
  out.micro[2].b[4] = s[0];
  out.micro[2].b[5] = w[1];
  // micro3 = (Q0, p2, W)
  out.micro[3].v[0] = Q0;
  out.micro[3].v[1] = p2;
  out.micro[3].v[2] = W;
  out.micro[3].b[0] = q[0];
  out.micro[3].b[1] = z[2];
  out.micro[3].b[2] = omega;
  out.micro[3].b[3] = cornerMid(2, Q0);
  out.micro[3].b[4] = w[2];
  out.micro[3].b[5] = s[0];
  // micro4 = (p2, Q1, W)
  out.micro[4].v[0] = p2;
  out.micro[4].v[1] = Q1;
  out.micro[4].v[2] = W;
  out.micro[4].b[0] = z[2];
  out.micro[4].b[1] = q[1];
  out.micro[4].b[2] = omega;
  out.micro[4].b[3] = cornerMid(2, Q1);
  out.micro[4].b[4] = s[1];
  out.micro[4].b[5] = w[2];
  // micro5 = (Q1, p0, W)
  out.micro[5].v[0] = Q1;
  out.micro[5].v[1] = p0;
  out.micro[5].v[2] = W;
  out.micro[5].b[0] = q[1];
  out.micro[5].b[1] = z[0];
  out.micro[5].b[2] = omega;
  out.micro[5].b[3] = cornerMid(0, Q1);
  out.micro[5].b[4] = w[0];
  out.micro[5].b[5] = s[1];
  return out;
}

bool runSelfTest()
{
  // Two asymmetric triangles sharing the edge A-B. Their incenters fix the split point on that edge.
  const Vec2 A = {0.0, 0.0};
  const Vec2 B = {10.0, 1.0};
  const Vec2 Cp = {3.0, 8.0};
  const Vec2 Dp = {6.0, -7.0};
  const Vec2 pA[3] = {A, B, Cp};
  const Vec2 pB[3] = {B, A, Dp};
  const double zA[3] = {10.3, 25.0, 18.2};
  const double zB[3] = {25.0, 10.3, 30.0};
  const Vec2 gA[3] = {{0.0, 0.0}, {1.2, -0.4}, {-0.5, 0.9}};
  const Vec2 gB[3] = {{1.2, -0.4}, {0.0, 0.0}, {0.8, -1.5}};

  const Vec2 cA = incenterOf(pA);
  const Vec2 cB = incenterOf(pB);
  // Shared edge is (p0,p1) in both triangles = opposite index 2.
  const Vec2 *nbA[3] = {nullptr, nullptr, &cB};
  const Vec2 *nbB[3] = {nullptr, nullptr, &cA};
  const TriGeom tgA = makeGeom(pA, nbA);
  const TriGeom tgB = makeGeom(pB, nbB);
  const PowellSabinTri psA = buildPowellSabin(tgA, zA, gA);
  const PowellSabinTri psB = buildPowellSabin(tgB, zB, gB);

  const double lamA = tgA.lam[2];
  const double lamB = tgB.lam[2];

  double maxValDiff = 0.0;
  double maxGradDiff = 0.0;
  for (int s = 1; s < 20; ++s)
  {
    const double f = s / 20.0; // fraction from A to B
    // Triangle A: micro0 on A-Q2, micro1 on Q2-B.
    double vv = 0.0;
    const QuadPatch *ma = nullptr;
    if (f <= lamA)
    {
      ma = &psA.micro[0];
      vv = f / lamA;
    }
    else
    {
      ma = &psA.micro[1];
      vv = (f - lamA) / (1.0 - lamA);
    }
    // Triangle B: parameter from B is 1-f; micro0 on B-Q2, micro1 on Q2-A.
    const double tB = 1.0 - f;
    const QuadPatch *mb = nullptr;
    double vb = 0.0;
    if (tB <= lamB)
    {
      mb = &psB.micro[0];
      vb = tB / lamB;
    }
    else
    {
      mb = &psB.micro[1];
      vb = (tB - lamB) / (1.0 - lamB);
    }
    const double va = ma->eval(1.0 - vv, vv, 0.0);
    const double vb2 = mb->eval(1.0 - vb, vb, 0.0);
    const Vec2 ga = ma->grad(1.0 - vv, vv, 0.0);
    const Vec2 gb = mb->grad(1.0 - vb, vb, 0.0);
    maxValDiff = std::max(maxValDiff, std::abs(va - vb2));
    maxGradDiff = std::max(maxGradDiff, norm(ga - gb));
  }

  // Exact reproduction of a quadratic and an affine plane on a single triangle (midpoint splits).
  auto checkRepro = [&](auto fFn, auto gFn) {
    double zq[3];
    Vec2 gq[3];
    for (int i = 0; i < 3; ++i)
    {
      zq[i] = fFn(pA[i]);
      gq[i] = gFn(pA[i]);
    }
    const Vec2 *nb[3] = {nullptr, nullptr, nullptr};
    const TriGeom tg = makeGeom(pA, nb);
    const PowellSabinTri ps = buildPowellSabin(tg, zq, gq);
    double err = 0.0;
    const double bary[4][3] = {{0.25, 0.35, 0.40}, {0.1, 0.7, 0.2}, {0.6, 0.2, 0.2}, {1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0}};
    for (int k = 0; k < 6; ++k)
    {
      const QuadPatch &m = ps.micro[k];
      for (const auto &bb : bary)
      {
        const Vec2 pt = bb[0] * m.v[0] + bb[1] * m.v[1] + bb[2] * m.v[2];
        err = std::max(err, std::abs(m.eval(bb[0], bb[1], bb[2]) - fFn(pt)));
      }
    }
    return err;
  };
  const double quadErr = checkRepro(
      [](Vec2 p) { return 1.5 + 0.3 * p.x - 0.7 * p.y + 0.05 * p.x * p.x - 0.02 * p.x * p.y + 0.04 * p.y * p.y; },
      [](Vec2 p) -> Vec2 { return {0.3 + 0.1 * p.x - 0.02 * p.y, -0.7 - 0.02 * p.x + 0.08 * p.y}; });
  const double linErr = checkRepro([](Vec2 p) { return 2.0 - 0.4 * p.x + 0.9 * p.y; },
                                   [](Vec2) -> Vec2 { return {-0.4, 0.9}; });

  std::printf("SELFTEST C0_diff=%.3e C1_grad_diff=%.3e quad_err=%.3e lin_err=%.3e\n", maxValDiff, maxGradDiff,
              quadErr, linErr);
  return maxValDiff < 1e-11 && maxGradDiff < 1e-10 && quadErr < 1e-11 && linErr < 1e-11;
}

// Polish a point on a quadratic patch onto the exact isoline p(u,v,w) = level via 2 Newton steps along grad.
Vec2 polishPoint(const QuadPatch &m, double u, double v1, double w, double level)
{
  Vec2 pt = u * m.v[0] + v1 * m.v[1] + w * m.v[2];
  const Vec2 e0 = m.v[0] - m.v[2];
  const Vec2 e1 = m.v[1] - m.v[2];
  const double det = cross(e0, e1);
  if (std::abs(det) < 1e-18)
    return pt;
  for (int it = 0; it < 2; ++it)
  {
    const Vec2 dp = pt - m.v[2];
    const double bu = cross(dp, e1) / det;
    const double bv = cross(e0, dp) / det;
    const double bw = 1.0 - bu - bv;
    if (bu < -0.05 || bv < -0.05 || bw < -0.05)
      break;
    const double val = m.eval(bu, bv, bw) - level;
    const Vec2 gr = m.grad(bu, bv, bw);
    const double g2 = dot(gr, gr);
    if (g2 < 1e-18)
      break;
    const Vec2 step = (-val / g2) * gr;
    if (norm(step) > 0.25 * std::max(norm(e0), norm(e1)))
      break;
    pt = pt + step;
  }
  return pt;
}

// Exact 1D quadratic root of m(u(t), v(t), w(t)) == level along the sub-triangle edge from A to B.
// Strictly symmetric in (A, B), so adjacent micro-triangles produce byte-identical shared endpoints!
Vec2 edgeQuadRoot(const QuadPatch &m, double ua, double va, double ub, double vb, double level)
{
  const double wa = 1.0 - ua - va;
  const double wb = 1.0 - ub - vb;
  const double f0 = m.eval(ua, va, wa) - level;
  const double f1 = m.eval(ub, vb, wb) - level;
  const double fm = m.eval(0.5 * (ua + ub), 0.5 * (va + vb), 0.5 * (wa + wb)) - level;
  // Quadratic f(t) = a t^2 + b t + c with f(0)=f0, f(0.5)=fm, f(1)=f1.
  const double a = 2.0 * (f0 + f1 - 2.0 * fm);
  const double b = -3.0 * f0 - f1 + 4.0 * fm;
  const double c = f0;
  double t = (std::abs(f0 - f1) > 1e-18) ? (f0 / (f0 - f1)) : 0.5;
  if (std::abs(a) > 1e-14)
  {
    const double disc = std::max(0.0, b * b - 4.0 * a * c);
    const double s = std::sqrt(disc);
    const double r1 = (-b - s) / (2.0 * a);
    const double r2 = (-b + s) / (2.0 * a);
    const bool ok1 = (r1 >= -1e-9 && r1 <= 1.0 + 1e-9);
    const bool ok2 = (r2 >= -1e-9 && r2 <= 1.0 + 1e-9);
    if (ok1 && ok2)
      t = (std::abs(r1 - t) < std::abs(r2 - t)) ? r1 : r2;
    else if (ok1)
      t = r1;
    else if (ok2)
      t = r2;
  }
  t = std::clamp(t, 0.0, 1.0);
  const double u = ua + t * (ub - ua);
  const double v1 = va + t * (vb - va);
  const double w = 1.0 - u - v1;
  return u * m.v[0] + v1 * m.v[1] + w * m.v[2];
}

void slicePatch(const QuadPatch &m, double level, int subdiv, std::vector<std::pair<Vec2, Vec2>> &segs)
{
  // Quick Bernstein convex-hull reject!
  double mn = m.b[0], mx = m.b[0];
  for (int i = 1; i < 6; ++i)
  {
    mn = std::min(mn, m.b[i]);
    mx = std::max(mx, m.b[i]);
  }
  if (level < mn - 1e-9 || level > mx + 1e-9)
    return;

  const int stride = subdiv + 1;
  std::vector<double> val(static_cast<std::size_t>(stride * stride), 0.0);
  auto idx = [stride](int i, int j) { return static_cast<std::size_t>(i * stride + j); };
  const double invN = 1.0 / static_cast<double>(subdiv);
  for (int i = 0; i <= subdiv; ++i)
  {
    for (int j = 0; j <= subdiv - i; ++j)
    {
      const double u = i * invN;
      const double v1 = j * invN;
      val[idx(i, j)] = m.eval(u, v1, 1.0 - u - v1) - level;
    }
  }

  auto emitSubTri = [&](int i0, int j0, int i1, int j1, int i2, int j2) {
    const double d[3] = {val[idx(i0, j0)], val[idx(i1, j1)], val[idx(i2, j2)]};
    const double us[3] = {i0 * invN, i1 * invN, i2 * invN};
    const double vs[3] = {j0 * invN, j1 * invN, j2 * invN};
    Vec2 hits[2];
    int nHit = 0;
    for (int e = 0; e < 3; ++e)
    {
      const int a = e;
      const int b = (e + 1) % 3;
      const bool sa = d[a] >= 0.0;
      const bool sb = d[b] >= 0.0;
      if (sa != sb)
      {
        if (nHit < 2)
          hits[nHit++] = edgeQuadRoot(m, us[a], vs[a], us[b], vs[b], level);
      }
    }
    if (nHit == 2 && norm(hits[1] - hits[0]) > 1e-6)
      segs.push_back({hits[0], hits[1]});
  };

  for (int i = 0; i < subdiv; ++i)
  {
    for (int j = 0; j < subdiv - i; ++j)
    {
      emitSubTri(i, j, i + 1, j, i, j + 1);
      if (i + j + 1 < subdiv)
        emitSubTri(i + 1, j, i + 1, j + 1, i, j + 1);
    }
  }
}

double ptSegDist(Vec2 p, Vec2 a, Vec2 b)
{
  const Vec2 ab = b - a;
  const double l2 = dot(ab, ab);
  if (l2 < 1e-18)
    return norm(p - a);
  const double t = std::clamp(dot(p - a, ab) / l2, 0.0, 1.0);
  return norm(p - (a + t * ab));
}

} // namespace

int main(int argc, char **argv)
{
  std::string chartPath = "data-local/inverse/GR4APP12.chart";
  std::string plotOut = "data-local/inverse/shallow197/gr4_h20_ps_c1.plot";
  double holdout = 20.0;
  double cx = 34000.0, cy = 50000.0, halfBox = 800.0;
  int subdiv = 10;
  int gradSmooth = 3;
  double slopeLimit = 2.0; // Fritsch-Carlson edge slope cap (in multiples of secant)
  double crestSpan = 0.0;  // 0..1: pull deep neighbor gradients to flatten shoal crests further
  double ctWeight = 4.0;   // underlying TIN crestTangent weight
  int fairIters = 0;       // H12: bending-stress-weighted biharmonic fairing passes on free vertices
  double fairGain = 4.0;   // H12: stress-weighting multiplier lambda in W_i = 1 + lambda*(kappa_i/kappa_med)^2
  double ddtGain = 0.0;    // W2.2: DDT edge-flip min gain
  double kinkSplit = 0.0;  // W2.2: two-pass kink-adaptive split fraction
  bool cleanW2 = false;    // W2: use clean Wave-2 TIN params (ts=2.5, aniso=1.0, sf=0, warp=false)
  bool plotFull = false;   // W2: emit full-chart contours
  bool tpsGrad = false;    // W2.4 (Sajo-Castelli et al. 2014): exact 2D thin-plate energy Powell-Sabin gradients
  bool selfTestOnly = false;

  for (int i = 1; i < argc; ++i)
  {
    const std::string a = argv[i];
    if (a == "--selftest")
      selfTestOnly = true;
    else if (a == "--clean")
      cleanW2 = true;
    else if (a == "--plot-full")
      plotFull = true;
    else if (a == "--tps-grad")
      tpsGrad = true;
    else if (a == "--ddt-gain" && i + 1 < argc)
      ddtGain = std::stod(argv[++i]);
    else if (a == "--kink-split" && i + 1 < argc)
      kinkSplit = std::stod(argv[++i]);
    else if (a == "--chart" && i + 1 < argc)
      chartPath = argv[++i];
    else if (a == "--holdout" && i + 1 < argc)
      holdout = std::stod(argv[++i]);
    else if (a == "--out" && i + 1 < argc)
      plotOut = argv[++i];
    else if (a == "--subdiv" && i + 1 < argc)
      subdiv = std::stoi(argv[++i]);
    else if (a == "--grad-smooth" && i + 1 < argc)
      gradSmooth = std::stoi(argv[++i]);
    else if (a == "--slope-limit" && i + 1 < argc)
      slopeLimit = std::stod(argv[++i]);
    else if (a == "--crest-span" && i + 1 < argc)
      crestSpan = std::stod(argv[++i]);
    else if (a == "--crest-tangent" && i + 1 < argc)
      ctWeight = std::stod(argv[++i]);
    else if (a == "--fair-iters" && i + 1 < argc)
      fairIters = std::stoi(argv[++i]);
    else if (a == "--fair-gain" && i + 1 < argc)
      fairGain = std::stod(argv[++i]);
    else if (a == "--center" && i + 2 < argc)
    {
      cx = std::stod(argv[++i]);
      cy = std::stod(argv[++i]);
    }
  }

  if (!runSelfTest())
  {
    std::fprintf(stderr, "SELFTEST FAILED\n");
    return 1;
  }
  if (selfTestOnly)
    return 0;

  const leadline::SparseChart full = leadline::readChart(chartPath);
  const leadline::HoldoutChart ho = leadline::holdOutLevel(full, holdout);
  const leadline::Quantizer q(ho.chart.scaleX, ho.chart.scaleY, ho.chart.originX, ho.chart.originY);

  // Build economical canonical TIN
  leadline::SurfaceParams params;
  params.scheduler.budget = 4096;
  params.scheduler.maxDepth = 50.0;
  params.scheduler.maxDensityRatio = 5.0;
  params.tension.slopeAdaptiveFc = true;
  params.tension.shoalContourLiftM = 0.1;
  params.tension.ddtMinGain = ddtGain;
  params.tension.kinkSplitFrac = kinkSplit;
  if (!cleanW2)
  {
    params.tension.crestTangent = ctWeight;
    params.scheduler.profileWarp = true;
    params.tension.profileWarpWeight = 1.0;
    params.tension.tensionScale = 6.0;
    params.tension.anisoGain = 3.0;
    params.tension.stressFairWeight = fairGain;
  }
  if (plotFull)
    halfBox = 1e9;

  const leadline::SurfaceBuild surf = leadline::buildSurface(ho.chart, leadline::surface::SurfaceMethod::Canonical, params);
  const std::size_t nV = surf.input.nodes.size();
  const int origN = surf.originalNodeCount;
  const std::vector<bool> land = leadline::landFaceMask(surf.tin, ho.chart);
  const std::size_t nFaces = surf.tin.ct.mesh.triangles.size();

  auto toW = [&](const leadline::Point &pt) -> Vec2 { return {q.toWorldX(pt.x), q.toWorldY(pt.y)}; };
  std::vector<Vec2> pos(nV);
  for (std::size_t i = 0; i < nV; ++i)
    pos[i] = toW(surf.input.nodes[i]);
  std::vector<double> z = surf.input.depth;

  // Build water adjacency list
  std::vector<std::vector<int>> adj(nV);
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    if (land[f])
      continue;
    const auto &t = surf.tin.ct.mesh.triangles[f];
    const int vs[3] = {t.a, t.b, t.c};
    for (int e = 0; e < 3; ++e)
    {
      adj[static_cast<std::size_t>(vs[e])].push_back(vs[(e + 1) % 3]);
      adj[static_cast<std::size_t>(vs[e])].push_back(vs[(e + 2) % 3]);
    }
  }
  for (auto &nbrs : adj)
  {
    std::sort(nbrs.begin(), nbrs.end());
    nbrs.erase(std::unique(nbrs.begin(), nbrs.end()), nbrs.end());
  }

  // Powell-Sabin geometry: one incenter per triangle, and per-edge split points shared with the
  // neighbour's incenter (falling back to the edge midpoint on the hull).
  std::vector<Vec2> faceCen(nFaces);
  std::vector<TriGeom> geoms(nFaces);
  std::map<std::pair<int, int>, std::vector<std::pair<int, int>>> edgeFaces; // edge -> (face, k)
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    const auto &t = surf.tin.ct.mesh.triangles[f];
    const Vec2 p[3] = {pos[static_cast<std::size_t>(t.a)], pos[static_cast<std::size_t>(t.b)],
                       pos[static_cast<std::size_t>(t.c)]};
    faceCen[f] = incenterOf(p);
    const int vs[3] = {t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      const int i = (k + 1) % 3;
      const int j = (k + 2) % 3;
      const std::pair<int, int> key = std::minmax(vs[i], vs[j]);
      edgeFaces[key].push_back({static_cast<int>(f), k});
    }
  }
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    const auto &t = surf.tin.ct.mesh.triangles[f];
    const Vec2 p[3] = {pos[static_cast<std::size_t>(t.a)], pos[static_cast<std::size_t>(t.b)],
                       pos[static_cast<std::size_t>(t.c)]};
    const int vs[3] = {t.a, t.b, t.c};
    const Vec2 *nb[3] = {nullptr, nullptr, nullptr};
    for (int k = 0; k < 3; ++k)
    {
      const int i = (k + 1) % 3;
      const int j = (k + 2) % 3;
      const std::pair<int, int> key = std::minmax(vs[i], vs[j]);
      const auto &lst = edgeFaces[key];
      for (const auto &rec : lst)
      {
        if (rec.first != static_cast<int>(f))
        {
          nb[k] = &faceCen[static_cast<std::size_t>(rec.first)];
          break;
        }
      }
    }
    geoms[f] = makeGeom(p, nb);
  }

  // H12 (Desbrun et al. 1999; Bobenko & Schroder 2005): bending-stress-weighted fairing on free TIN vertices.
  // Measures discrete umbrella/cotan bending stress kappa_i = avg(z_nb) - z_i, weights high-stress vertices
  // by W_i = 1 + fairGain * (kappa_i / kappa_med)^2, and applies damped biharmonic straightening (Taubin-style
  // curvature flow on free vertices only, originals strictly pinned, staying inside [z_nb_min, z_nb_max]).
  if (fairIters > 0)
  {
    std::vector<double> zMinB(nV, -1e18), zMaxB(nV, 1e18);
    std::vector<double> levels;
    for (const auto &c : ho.chart.contours)
      levels.push_back(c.level);
    std::sort(levels.begin(), levels.end());
    levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
    for (std::size_t i = static_cast<std::size_t>(origN); i < nV; ++i)
    {
      for (std::size_t k = 0; k + 1 < levels.size(); ++k)
      {
        if (z[i] >= levels[k] && z[i] <= levels[k + 1])
        {
          zMinB[i] = levels[k] + 1e-4;
          zMaxB[i] = levels[k + 1] - 1e-4;
          break;
        }
      }
    }
    std::vector<double> kappa(nV, 0.0), lkappa(nV, 0.0), absK;
    for (int it = 0; it < fairIters; ++it)
    {
      absK.clear();
      for (std::size_t i = 0; i < nV; ++i)
      {
        if (adj[i].empty())
          continue;
        double sum = 0.0, wSum = 0.0;
        for (int nbi : adj[i])
        {
          const double w = 1.0 / std::max(1.0, norm(pos[static_cast<std::size_t>(nbi)] - pos[i]));
          sum += w * z[static_cast<std::size_t>(nbi)];
          wSum += w;
        }
        kappa[i] = sum / wSum - z[i];
        if (i >= static_cast<std::size_t>(origN))
          absK.push_back(std::abs(kappa[i]));
      }
      double kMed = 0.05;
      if (!absK.empty())
      {
        std::nth_element(absK.begin(), absK.begin() + absK.size() / 2, absK.end());
        kMed = std::max(1e-3, absK[absK.size() / 2]);
      }
      for (std::size_t i = static_cast<std::size_t>(origN); i < nV; ++i)
      {
        if (adj[i].empty())
          continue;
        double sum = 0.0, wSum = 0.0;
        for (int nbi : adj[i])
        {
          const double w = 1.0 / std::max(1.0, norm(pos[static_cast<std::size_t>(nbi)] - pos[i]));
          sum += w * kappa[static_cast<std::size_t>(nbi)];
          wSum += w;
        }
        lkappa[i] = sum / wSum - kappa[i];
      }
      for (std::size_t i = static_cast<std::size_t>(origN); i < nV; ++i)
      {
        const double ratio = std::min(5.0, std::abs(kappa[i]) / kMed);
        const double stressW = 1.0 + fairGain * ratio * ratio;
        const double step = std::clamp(0.15 * stressW / (1.0 + 0.5 * stressW), 0.0, 0.25);
        z[i] = std::clamp(z[i] - step * lkappa[i], zMinB[i], zMaxB[i]);
      }
    }
  }

  // Mark constrained original vertices (contours/walls) vs interior soundings
  std::vector<bool> onConstraint(nV, false);
  for (const auto &ce : surf.input.constraints)
  {
    if (ce.u >= 0 && ce.u < origN)
      onConstraint[static_cast<std::size_t>(ce.u)] = true;
    if (ce.v >= 0 && ce.v < origN)
      onConstraint[static_cast<std::size_t>(ce.v)] = true;
  }

  // Identify shoal crests/noses: original interior soundings strictly shallower than the mean of
  // their 1-ring water neighbors (convex shoal feature, positive discrete Laplacian, Wood 1996).
  std::vector<bool> isShoalCrest(nV, false);
  int shoalCrestCount = 0;
  for (int i = 0; i < origN; ++i)
  {
    const auto idx = static_cast<std::size_t>(i);
    if (onConstraint[idx] || surf.input.wallNode[idx] || adj[idx].empty())
      continue;
    double meanNb = 0.0;
    int deeperCnt = 0;
    for (int nbi : adj[idx])
    {
      meanNb += z[static_cast<std::size_t>(nbi)];
      if (z[static_cast<std::size_t>(nbi)] > z[idx] + 0.1)
        ++deeperCnt;
    }
    meanNb /= static_cast<double>(adj[idx].size());
    double minNb = 1e18, maxNb = -1e18;
    for (int nbi : adj[idx])
    {
      minNb = std::min(minNb, z[static_cast<std::size_t>(nbi)]);
      maxNb = std::max(maxNb, z[static_cast<std::size_t>(nbi)]);
    }
    if ((z[idx] < meanNb - 0.1 || z[idx] < 0.5 * (minNb + maxNb) - 0.1) && deeperCnt >= 2)
    {
      isShoalCrest[idx] = true;
      ++shoalCrestCount;
    }
  }

  // 1-2. Nielson (1983) Minimum-Norm Network (MNN) global C1 gradients (when gradSmooth > 0),
  //      or simple distance-weighted least-squares plane-fit gradients (when gradSmooth == 0).
  std::vector<Vec2> grad(nV, {0.0, 0.0});
  if (gradSmooth == 0)
  {
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (isShoalCrest[i] || adj[i].size() < 2)
        continue;
      double a00 = 0.0, a01 = 0.0, a11 = 0.0, b0 = 0.0, b1 = 0.0;
      for (int nbi : adj[i])
      {
        const Vec2 d = pos[static_cast<std::size_t>(nbi)] - pos[i];
        const double l2 = dot(d, d);
        if (l2 < 1e-12)
          continue;
        const double w = 1.0 / l2;
        const double dz = z[static_cast<std::size_t>(nbi)] - z[i];
        a00 += w * d.x * d.x;
        a01 += w * d.x * d.y;
        a11 += w * d.y * d.y;
        b0 += w * d.x * dz;
        b1 += w * d.y * dz;
      }
      const double det = a00 * a11 - a01 * a01;
      if (det > 1e-12)
        grad[i] = {(a11 * b0 - a01 * b1) / det, (-a01 * b0 + a00 * b1) / det};
    }
  }
  if (tpsGrad)
  {
    solveTpsGradients(geoms, surf.tin.ct.mesh.triangles, land, z, isShoalCrest, grad);
  }
  const int mnnIters = (!tpsGrad && gradSmooth > 0) ? std::max(20, gradSmooth * 4) : 0;
  for (int it = 0; it < mnnIters; ++it)
  {
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (isShoalCrest[i] || adj[i].size() < 2)
        continue;
      double a00 = 0.0, a01 = 0.0, a11 = 0.0, b0 = 0.0, b1 = 0.0;
      for (int nbi : adj[i])
      {
        const Vec2 d = pos[static_cast<std::size_t>(nbi)] - pos[i];
        const double len = norm(d);
        if (len < 1e-6)
          continue;
        const Vec2 u = (1.0 / len) * d;
        const double w = 1.0 / len;
        const double sec = (z[static_cast<std::size_t>(nbi)] - z[i]) / len;
        const double rhs = 3.0 * sec - dot(grad[static_cast<std::size_t>(nbi)], u);
        a00 += 2.0 * w * u.x * u.x;
        a01 += 2.0 * w * u.x * u.y;
        a11 += 2.0 * w * u.y * u.y;
        b0 += w * rhs * u.x;
        b1 += w * rhs * u.y;
      }
      const double det = a00 * a11 - a01 * a01;
      if (det > 1e-12)
      {
        const Vec2 gNew = {(a11 * b0 - a01 * b1) / det, (-a01 * b0 + a00 * b1) / det};
        grad[i] = 0.5 * grad[i] + 0.5 * gNew;
      }
    }
  }

  // 3. Fritsch-Carlson monotone slope limiter per vertex so edges stay inside [z_min, z_max]
  if (slopeLimit > 0.0)
  {
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (isShoalCrest[i])
        continue;
      double scale = 1.0;
      for (int nbi : adj[i])
      {
        const Vec2 d = pos[static_cast<std::size_t>(nbi)] - pos[i];
        const double dz = z[static_cast<std::size_t>(nbi)] - z[i];
        const double proj = dot(grad[i], d);
        if (std::abs(dz) < 1e-6)
        {
          if (std::abs(proj) > 0.05)
            scale = std::min(scale, 0.05 / std::abs(proj));
        }
        else if (proj * dz < 0.0)
        {
          scale = 0.0;
        }
        else if (std::abs(proj) > slopeLimit * std::abs(dz))
        {
          scale = std::min(scale, slopeLimit * std::abs(dz) / std::abs(proj));
        }
      }
      grad[i] = scale * grad[i];
    }
  }

  // 4. Crest-span extension (horizontal tangent length on the Hermite cubic):
  //    For direct downslope neighbors j of a shoal crest i (where g[i] = 0), blend the radial
  //    outward gradient at j toward 3.0 * secant (exact monotone upper bound for g_0 = 0).
  if (crestSpan > 0.0)
  {
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (!isShoalCrest[i])
        continue;
      for (int nbi : adj[i])
      {
        const auto j = static_cast<std::size_t>(nbi);
        if (isShoalCrest[j] || z[j] <= z[i] + 0.1)
          continue;
        const Vec2 d = pos[j] - pos[i];
        const double len = norm(d);
        if (len < 1e-6)
          continue;
        const Vec2 u = (1.0 / len) * d;
        const double secant = (z[j] - z[i]) / len;
        const double curRad = dot(grad[j], u);
        const double maxMono = 2.95 * secant;
        const double targetRad = curRad + crestSpan * (maxMono - curRad);
        if (targetRad > curRad)
          grad[j] = grad[j] + (targetRad - curRad) * u;
      }
    }
  }

  for (int i = 0; i < origN; ++i)
  {
    if (std::abs(pos[i].x - 33750.0) < 30.0 && std::abs(pos[i].y - 49400.0) < 30.0)
    {
      std::printf("DIAG 19m v=%d pos=(%.1f,%.1f) z=%.2f onC=%d crest=%d grad=(%.4f,%.4f) deg=%zu\n",
                  i, pos[i].x, pos[i].y, z[i], (int)onConstraint[i], (int)isShoalCrest[i], grad[i].x, grad[i].y, adj[i].size());
      for (int nbi : adj[i])
        std::printf("  nb=%d orig=%d pos=(%.1f,%.1f) z=%.2f grad=(%.4f,%.4f)\n",
                    nbi, nbi < origN ? 1 : 0, pos[nbi].x, pos[nbi].y, z[nbi], grad[nbi].x, grad[nbi].y);
    }
  }

  // 5. Iterative vertex-gradient damping so Powell-Sabin control ordinates never overshoot
  //    [zmin(T), zmax(T)] on skinny/obtuse triangles while preserving EXACT C1.
  for (int pass = 0; pass < 6; ++pass)
  {
    std::vector<double> damp(nV, 1.0);
    int badTris = 0;
    for (std::size_t f = 0; f < nFaces; ++f)
    {
      if (land[f])
        continue;
      const auto &t = surf.tin.ct.mesh.triangles[f];
      const double tz[3] = {z[t.a], z[t.b], z[t.c]};
      const Vec2 tg[3] = {grad[t.a], grad[t.b], grad[t.c]};
      const PowellSabinTri ps = buildPowellSabin(geoms[f], tz, tg);
      const double zmin = std::min({tz[0], tz[1], tz[2]});
      const double zmax = std::max({tz[0], tz[1], tz[2]});
      double bmin = zmin, bmax = zmax;
      for (int k = 0; k < 6; ++k)
      {
        for (int bi = 0; bi < 6; ++bi)
        {
          bmin = std::min(bmin, ps.micro[k].b[bi]);
          bmax = std::max(bmax, ps.micro[k].b[bi]);
        }
      }
      const double over = std::max(zmin - bmin, bmax - zmax);
      if (over > 0.05)
      {
        ++badTris;
        const double span = std::max(0.5, zmax - zmin);
        const double factor = std::clamp(span / (span + 2.0 * over), 0.1, 0.85);
        damp[static_cast<std::size_t>(t.a)] = std::min(damp[static_cast<std::size_t>(t.a)], factor);
        damp[static_cast<std::size_t>(t.b)] = std::min(damp[static_cast<std::size_t>(t.b)], factor);
        damp[static_cast<std::size_t>(t.c)] = std::min(damp[static_cast<std::size_t>(t.c)], factor);
      }
    }
    if (badTris == 0)
      break;
    for (std::size_t i = 0; i < nV; ++i)
      grad[i] = damp[i] * grad[i];
  }

  // Extract C1 Powell-Sabin isobath segments inside the plot window (+margin)
  const double x0 = cx - halfBox, y0 = cy - halfBox, x1 = cx + halfBox, y1 = cy + halfBox;
  std::vector<std::pair<Vec2, Vec2>> reconSegs;
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    if (land[f])
      continue;
    const auto &t = surf.tin.ct.mesh.triangles[f];
    const Vec2 tp[3] = {pos[static_cast<std::size_t>(t.a)], pos[static_cast<std::size_t>(t.b)],
                        pos[static_cast<std::size_t>(t.c)]};
    const double tminX = std::min({tp[0].x, tp[1].x, tp[2].x});
    const double tmaxX = std::max({tp[0].x, tp[1].x, tp[2].x});
    const double tminY = std::min({tp[0].y, tp[1].y, tp[2].y});
    const double tmaxY = std::max({tp[0].y, tp[1].y, tp[2].y});
    if (tmaxX < x0 - 200.0 || tminX > x1 + 200.0 || tmaxY < y0 - 200.0 || tminY > y1 + 200.0)
      continue;
    const double tz[3] = {z[t.a], z[t.b], z[t.c]};
    const Vec2 tg[3] = {grad[t.a], grad[t.b], grad[t.c]};
    const PowellSabinTri ps = buildPowellSabin(geoms[f], tz, tg);
    if (tminX <= 33505.0 && tmaxX >= 33500.0 && tminY <= 50010.0 && tmaxY >= 50000.0)
    {
      double bmin = 1e18, bmax = -1e18;
      for (int k = 0; k < 6; ++k)
        for (int bi = 0; bi < 6; ++bi)
        {
          bmin = std::min(bmin, ps.micro[k].b[bi]);
          bmax = std::max(bmax, ps.micro[k].b[bi]);
        }
      const double zmin = std::min({tz[0], tz[1], tz[2]}), zmax = std::max({tz[0], tz[1], tz[2]});
      std::printf("TRI f=%zu z=[%.2f,%.2f,%.2f] bRange=[%.2f,%.2f] overshoot=%.2f p=(%.0f,%.0f)(%.0f,%.0f)(%.0f,%.0f)\n",
                  f, tz[0], tz[1], tz[2], bmin, bmax, std::max(zmin - bmin, bmax - zmax),
                  tp[0].x, tp[0].y, tp[1].x, tp[1].y, tp[2].x, tp[2].y);
    }
    for (int k = 0; k < 6; ++k)
      slicePatch(ps.micro[k], holdout, subdiv, reconSegs);
  }

  // Collect REF segments in window + compute mean/p95 error of RECON midpoints to REF
  std::vector<std::pair<Vec2, Vec2>> refSegs;
  for (const auto &s : ho.referenceSegments)
  {
    const Vec2 a = toW(s.a);
    const Vec2 b = toW(s.b);
    if (std::max(a.x, b.x) < x0 || std::min(a.x, b.x) > x1 || std::max(a.y, b.y) < y0 || std::min(a.y, b.y) > y1)
      continue;
    refSegs.push_back({a, b});
  }

  std::vector<double> dists;
  if (!plotFull)
  {
    for (const auto &rs : reconSegs)
    {
      const Vec2 mid = 0.5 * (rs.first + rs.second);
      if (mid.x < x0 || mid.x > x1 || mid.y < y0 || mid.y > y1)
        continue;
      double best = std::numeric_limits<double>::infinity();
      for (const auto &rf : refSegs)
        best = std::min(best, ptSegDist(mid, rf.first, rf.second));
      if (std::isfinite(best))
        dists.push_back(best);
    }
  }
  double meanD = 0.0, p95D = 0.0;
  if (!dists.empty())
  {
    for (double d : dists)
      meanD += d;
    meanD /= static_cast<double>(dists.size());
    std::sort(dists.begin(), dists.end());
    p95D = dists[static_cast<std::size_t>(0.95 * (dists.size() - 1))];
  }

  // Write .plot file compatible with iso_quality
  std::ofstream out(plotOut);
  out << std::fixed << std::setprecision(4);
  out << "META variant=ps_c1 holdout=" << holdout << " recon_mean=" << meanD << " recon_p95=" << p95D
      << " x0=" << x0 << " y0=" << y0 << " x1=" << x1 << " y1=" << y1 << "\n";
  for (const auto &s : refSegs)
    out << "PLAN REF " << s.first.x << " " << s.first.y << " " << s.second.x << " " << s.second.y << "\n";
  double l1 = -1e18, l2 = 1e18;
  for (const auto &c : ho.chart.contours)
  {
    if (c.level < holdout - 1e-6)
      l1 = std::max(l1, c.level);
    if (c.level > holdout + 1e-6)
      l2 = std::min(l2, c.level);
  }
  for (const auto &c : ho.chart.contours)
  {
    const char *tag = (std::abs(c.level - l1) < 1e-6) ? "L1" : ((std::abs(c.level - l2) < 1e-6) ? "L2" : nullptr);
    if (!tag)
      continue;
    for (const auto &s : c.segments)
    {
      const Vec2 a = toW(s.a);
      const Vec2 b = toW(s.b);
      if (std::max(a.x, b.x) < x0 || std::min(a.x, b.x) > x1 || std::max(a.y, b.y) < y0 || std::min(a.y, b.y) > y1)
        continue;
      out << "PLAN " << tag << " " << a.x << " " << a.y << " " << b.x << " " << b.y << "\n";
    }
  }
  for (const auto &s : reconSegs)
  {
    if (std::max(s.first.x, s.second.x) < x0 || std::min(s.first.x, s.second.x) > x1 ||
        std::max(s.first.y, s.second.y) < y0 || std::min(s.first.y, s.second.y) > y1)
      continue;
    out << "PLAN RECON " << s.first.x << " " << s.first.y << " " << s.second.x << " " << s.second.y << "\n";
  }
  for (const auto &snd : ho.chart.soundings)
  {
    const Vec2 w = toW(snd.pos);
    if (w.x >= x0 && w.x <= x1 && w.y >= y0 && w.y <= y1)
      out << "PLAN SND " << w.x << " " << w.y << " " << snd.depth << " 0\n";
  }
  std::printf("PS_C1 shoal_crests=%d recon_segs=%zu box_mean=%.2f box_p95=%.2f out=%s\n", shoalCrestCount,
              reconSegs.size(), meanD, p95D, plotOut.c_str());
  return 0;
}
