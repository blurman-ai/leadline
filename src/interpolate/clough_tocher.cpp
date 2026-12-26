#include "interpolate/clough_tocher.h"

#include <algorithm>
#include <array>
#include <cstddef>

#include "interpolate/face_data.h"

namespace leadline
{

namespace
{

// 10 BB-ordinates of cubic triangle + its 2D vertices (a,b,c; c is the split-point Z=centroid).
// Ordinate order: [b300,b030,b003, b210,b201,b120,b021,b102,b012, b111] (i↔a, j↔b, k↔c).
struct Micro
{
  V2 a;
  V2 b;
  V2 c;
  std::array<double, 10> ord;
};

// Ordinate of tangent control-point along edge Ui→Uj: f_i + (1/3) g_i·(Uj − Ui)  [Kosinka (11)].
double tang(double fi, const std::array<double, 2> &gi, const V2 &ui, const V2 &uj)
{
  return fi + (gi[0] * (uj.x - ui.x) + gi[1] * (uj.y - ui.y)) / 3.0;
}

// Ordinates of edge (Ua,Ub) for central point C — Speleers (15).
struct EdgeOrd
{
  double va;
  double vb;
  double tab;
  double tba;
  double ia1;
  double ib1;
};

// λb of orthoprojection of Z onto edge (Ua,Ub) — Speleers (16); λa = 1 − λb.
double projLambda(const V2 &ua, const V2 &ub, const V2 &z)
{
  const V2 e = {ub.x - ua.x, ub.y - ua.y};
  return ((z.x - ua.x) * e.x + (z.y - ua.y) * e.y) / (e.x * e.x + e.y * e.y);
}

// Central ordinate C of micro-triangle on edge, CTo (orthoprojection of Z) — Speleers (15).
double centerC(double lb, const EdgeOrd &o)
{
  const double la = 1.0 - lb;
  return la * o.tab + lb * o.tba + 0.5 * (o.ia1 + o.ib1 - la * (o.va + o.tba) - lb * (o.vb + o.tab));
}

double evalCubic(const std::array<double, 10> &b, double u, double v, double w)
{
  return b[0] * u * u * u + b[1] * v * v * v + b[2] * w * w * w +
         3.0 * (b[3] * u * u * v + b[4] * u * u * w + b[5] * v * v * u + b[6] * v * v * w + b[7] * w * w * u +
                b[8] * w * w * v) +
         6.0 * b[9] * u * v * w;
}

double tangAtSplit(double fi, double tij, double tik, double wj, double wk)
{
  return fi + wj * (tij - fi) + wk * (tik - fi);
}

std::array<double, 3> splitBary(const std::array<V2, 3> &u, const V2 &z)
{
  const double d = det(u[0], u[1], u[2]);
  return {det(z, u[1], u[2]) / d, det(u[0], z, u[2]) / d, det(u[0], u[1], z) / d};
}

// Build 3 micro-patches of reduced CT around an arbitrary split point Z inside the face. Barycentric
// weights w_i of Z generalise the centroid's 1/3 in the first/second ring (Kosinka & Cashman 2015;
// Speleers 2010); the edge central ordinate uses the CTo orthoprojection condition (linear
// cross-boundary normal derivative), which is C1 across every free macro edge.
std::array<Micro, 3> buildMicrosGeneral(const std::array<V2, 3> &u, const std::array<double, 3> &f,
                                        const std::array<std::array<double, 2>, 3> &g, const V2 &z)
{
  const std::array<double, 3> w = splitBary(u, z);
  const double t01 = tang(f[0], g[0], u[0], u[1]);
  const double t10 = tang(f[1], g[1], u[1], u[0]);
  const double t12 = tang(f[1], g[1], u[1], u[2]);
  const double t21 = tang(f[2], g[2], u[2], u[1]);
  const double t20 = tang(f[2], g[2], u[2], u[0]);
  const double t02 = tang(f[0], g[0], u[0], u[2]);
  const double a0 = tangAtSplit(f[0], t01, t02, w[1], w[2]);
  const double a1 = tangAtSplit(f[1], t12, t10, w[2], w[0]);
  const double a2 = tangAtSplit(f[2], t20, t21, w[0], w[1]);
  const double c01 = centerC(projLambda(u[0], u[1], z), EdgeOrd{f[0], f[1], t01, t10, a0, a1});
  const double c12 = centerC(projLambda(u[1], u[2], z), EdgeOrd{f[1], f[2], t12, t21, a1, a2});
  const double c20 = centerC(projLambda(u[2], u[0], z), EdgeOrd{f[2], f[0], t20, t02, a2, a0});
  const double j0 = w[0] * a0 + w[1] * c01 + w[2] * c20;
  const double j1 = w[1] * a1 + w[2] * c12 + w[0] * c01;
  const double j2 = w[2] * a2 + w[0] * c20 + w[1] * c12;
  const double s = w[0] * j0 + w[1] * j1 + w[2] * j2;
  return {{{u[0], u[1], z, {f[0], f[1], s, t01, a0, t10, a1, j0, j1, c01}},
           {u[1], u[2], z, {f[1], f[2], s, t12, a1, t21, a2, j1, j2, c12}},
           {u[2], u[0], z, {f[2], f[0], s, t20, a2, t02, a0, j2, j0, c20}}}};
}

std::array<Micro, 3> buildMicros(const std::array<V2, 3> &u, const std::array<double, 3> &f,
                                 const std::array<std::array<double, 2>, 3> &g)
{
  const V2 z = {(u[0].x + u[1].x + u[2].x) / 3.0, (u[0].y + u[1].y + u[2].y) / 3.0};
  const double t01 = tang(f[0], g[0], u[0], u[1]);
  const double t10 = tang(f[1], g[1], u[1], u[0]);
  const double t12 = tang(f[1], g[1], u[1], u[2]);
  const double t21 = tang(f[2], g[2], u[2], u[1]);
  const double t20 = tang(f[2], g[2], u[2], u[0]);
  const double t02 = tang(f[0], g[0], u[0], u[2]);
  const double i0 = (f[0] + t01 + t02) / 3.0;
  const double i1 = (f[1] + t12 + t10) / 3.0;
  const double i2 = (f[2] + t20 + t21) / 3.0;
  const double c2 = centerC(projLambda(u[0], u[1], z), EdgeOrd{f[0], f[1], t01, t10, i0, i1});
  const double c0 = centerC(projLambda(u[1], u[2], z), EdgeOrd{f[1], f[2], t12, t21, i1, i2});
  const double c1 = centerC(projLambda(u[2], u[0], z), EdgeOrd{f[2], f[0], t20, t02, i2, i0});
  const double j0 = (i0 + c2 + c1) / 3.0;
  const double j1 = (i1 + c0 + c2) / 3.0;
  const double j2 = (i2 + c1 + c0) / 3.0;
  const double s = (j0 + j1 + j2) / 3.0;
  return {{{u[0], u[1], z, {f[0], f[1], s, t01, i0, t10, i1, j0, j1, c2}},
           {u[1], u[2], z, {f[1], f[2], s, t12, i1, t21, i2, j1, j2, c0}},
           {u[2], u[0], z, {f[2], f[0], s, t20, i2, t02, i0, j2, j0, c1}}}};
}

// Incenter split point: orthogonal projections of the incenter onto all three edges lie inside the
// edge segments for every triangle, so the zero-gradient CT baseline is a convex combination of corner
// values and range-restricted gradients can always stay inside [min corner, max corner].
V2 incenter(const std::array<V2, 3> &u)
{
  const double a = std::hypot(u[1].x - u[2].x, u[1].y - u[2].y);
  const double b = std::hypot(u[2].x - u[0].x, u[2].y - u[0].y);
  const double c = std::hypot(u[0].x - u[1].x, u[0].y - u[1].y);
  const double w = a + b + c;
  if (!(w > 0.0))
  {
    return {(u[0].x + u[1].x + u[2].x) / 3.0, (u[0].y + u[1].y + u[2].y) / 3.0};
  }
  return {(a * u[0].x + b * u[1].x + c * u[2].x) / w, (a * u[0].y + b * u[1].y + c * u[2].y) / w};
}

std::array<Micro, 3> buildMicrosIncenter(const std::array<V2, 3> &u, const std::array<double, 3> &f,
                                         const std::array<std::array<double, 2>, 3> &g)
{
  return buildMicrosGeneral(u, f, g, incenter(u));
}

// Analytical gradient of cubic: ∂S/∂u·∇u + ∂S/∂v·∇v + ∂S/∂w·∇w (grid-units). ∇λ — constant.
std::array<double, 2> cubicGrad(const Micro &m, const std::array<double, 3> &uvw)
{
  const std::array<double, 10> &b = m.ord;
  const double u = uvw[0];
  const double v = uvw[1];
  const double w = uvw[2];
  const double su =
      3 * b[0] * u * u + 3 * (2 * b[3] * u * v + 2 * b[4] * u * w + b[5] * v * v + b[7] * w * w) + 6 * b[9] * v * w;
  const double sv =
      3 * b[1] * v * v + 3 * (b[3] * u * u + 2 * b[5] * v * u + 2 * b[6] * v * w + b[8] * w * w) + 6 * b[9] * u * w;
  const double sw =
      3 * b[2] * w * w + 3 * (b[4] * u * u + b[6] * v * v + 2 * b[7] * w * u + 2 * b[8] * w * v) + 6 * b[9] * u * v;
  const double d = det(m.a, m.b, m.c);
  const double ux = (m.b.y - m.c.y) / d;
  const double uy = (m.c.x - m.b.x) / d;
  const double vx = (m.c.y - m.a.y) / d;
  const double vy = (m.a.x - m.c.x) / d;
  return {su * ux + sv * vx + sw * (-ux - vx), su * uy + sv * vy + sw * (-uy - vy)};
}

std::array<Micro, 3> microsForFace(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face)
{
  const FaceData fd = faceData(tin, vgrad, face);
  return buildMicros(fd.u, fd.f, fd.g);
}

std::array<Micro, 3> cornerMicros(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  FaceData fd{};
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(idx[i])];
    fd.u[i] = {static_cast<double>(p.x), static_cast<double>(p.y)};
    fd.f[i] = tin.depth[static_cast<std::size_t>(idx[i])];
    fd.g[i] = cornerGrad[static_cast<std::size_t>(face) * 3 + i];
  }
  return buildMicrosIncenter(fd.u, fd.f, fd.g);
}

} // namespace

double cloughTocherAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q)
{
  const std::array<Micro, 3> micros = microsForFace(tin, vgrad, face);
  std::array<double, 3> uvw = {1.0, 0.0, 0.0};
  const std::size_t k = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, uvw);
  return evalCubic(micros[k].ord, uvw[0], uvw[1], uvw[2]);
}

std::array<double, 2> cloughTocherGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face,
                                         Point q)
{
  const std::array<Micro, 3> micros = microsForFace(tin, vgrad, face);
  std::array<double, 3> uvw = {1.0, 0.0, 0.0};
  const std::size_t k = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, uvw);
  return cubicGrad(micros[k], uvw);
}

std::array<double, 2> cloughTocherControlSpan(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad,
                                              int face)
{
  const std::array<Micro, 3> micros = microsForFace(tin, vgrad, face);
  double mn = micros[0].ord[0];
  double mx = mn;
  for (const Micro &m : micros)
  {
    for (const double o : m.ord)
    {
      mn = std::min(mn, o);
      mx = std::max(mx, o);
    }
  }
  return {mn, mx};
}

std::array<CloughTocherMicro, 3> cloughTocherMicros(const std::array<V2, 3> &u, const std::array<double, 3> &f,
                                                    const std::array<std::array<double, 2>, 3> &g)
{
  const std::array<Micro, 3> micros = buildMicrosIncenter(u, f, g);
  std::array<CloughTocherMicro, 3> out{};
  for (std::size_t k = 0; k < 3; ++k)
  {
    out[k] = CloughTocherMicro{micros[k].a.x, micros[k].a.y, micros[k].b.x, micros[k].b.y,
                               micros[k].c.x, micros[k].c.y, micros[k].ord};
  }
  return out;
}

std::array<CloughTocherMicro, 3> cloughTocherFaceMicros(const TinField &tin,
                                                        const std::vector<std::array<double, 2>> &cornerGrad, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  std::array<V2, 3> u{};
  std::array<double, 3> f{};
  std::array<std::array<double, 2>, 3> g{};
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(idx[i])];
    u[i] = {static_cast<double>(p.x), static_cast<double>(p.y)};
    f[i] = tin.depth[static_cast<std::size_t>(idx[i])];
    g[i] = cornerGrad[static_cast<std::size_t>(face) * 3 + i];
  }
  return cloughTocherMicros(u, f, g);
}

namespace
{

std::array<Micro, 3> asMicros(const std::array<CloughTocherMicro, 3> &patch)
{
  std::array<Micro, 3> out{};
  std::transform(patch.begin(), patch.end(), out.begin(),
                 [](const CloughTocherMicro &m) { return Micro{{m.ax, m.ay}, {m.bx, m.by}, {m.cx, m.cy}, m.ord}; });
  return out;
}

} // namespace

double cloughTocherMicrosAt(const std::array<CloughTocherMicro, 3> &patch, Point q)
{
  const std::array<Micro, 3> micros = asMicros(patch);
  std::array<double, 3> uvw = {1.0, 0.0, 0.0};
  const std::size_t k = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, uvw);
  return evalCubic(micros[k].ord, uvw[0], uvw[1], uvw[2]);
}

std::array<double, 2> cloughTocherMicrosGradAt(const std::array<CloughTocherMicro, 3> &patch, Point q)
{
  const std::array<Micro, 3> micros = asMicros(patch);
  std::array<double, 3> uvw = {1.0, 0.0, 0.0};
  const std::size_t k = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, uvw);
  return cubicGrad(micros[k], uvw);
}

double cloughTocherPatchAt(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad, int face, Point q)
{
  const std::array<Micro, 3> micros = cornerMicros(tin, cornerGrad, face);
  std::array<double, 3> uvw = {1.0, 0.0, 0.0};
  const std::size_t k = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, uvw);
  return evalCubic(micros[k].ord, uvw[0], uvw[1], uvw[2]);
}

std::array<double, 2> cloughTocherPatchGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &cornerGrad,
                                              int face, Point q)
{
  const std::array<Micro, 3> micros = cornerMicros(tin, cornerGrad, face);
  std::array<double, 3> uvw = {1.0, 0.0, 0.0};
  const std::size_t k = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, uvw);
  return cubicGrad(micros[k], uvw);
}

std::array<double, 2> cloughTocherPatchControlSpan(const TinField &tin,
                                                   const std::vector<std::array<double, 2>> &cornerGrad, int face)
{
  const std::array<Micro, 3> micros = cornerMicros(tin, cornerGrad, face);
  double mn = micros[0].ord[0];
  double mx = mn;
  for (const Micro &m : micros)
  {
    for (const double o : m.ord)
    {
      mn = std::min(mn, o);
      mx = std::max(mx, o);
    }
  }
  return {mn, mx};
}

} // namespace leadline
