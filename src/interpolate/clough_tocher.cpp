#include "interpolate/clough_tocher.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace leadline
{

namespace
{

struct V2
{
  double x;
  double y;
};

// 10 BB-ординат кубического треугольника + его 2D-вершины (a,b,z). Порядок ординат:
// [b300,b030,b003, b210,b201,b120,b021,b102,b012, b111] (i↔a, j↔b, k↔z).
struct Micro
{
  V2 a;
  V2 b;
  V2 z;
  std::array<double, 10> ord;
};

double cross(const V2 &a, const V2 &b, const V2 &c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

// Ордината касательного контрол-пойнта вдоль ребра Ui→Uj: f_i + (1/3) g_i·(Uj − Ui)  [Косинка (11)].
double tang(double fi, const std::array<double, 2> &gi, const V2 &ui, const V2 &uj)
{
  return fi + (gi[0] * (uj.x - ui.x) + gi[1] * (uj.y - ui.y)) / 3.0;
}

// Ординаты ребра (Ua,Ub) для центральной точки C — Speleers (15).
struct EdgeOrd
{
  double va;
  double vb;
  double tab;
  double tba;
  double ia1;
  double ib1;
};

// λb ортопроекции Z на ребро (Ua,Ub) — Speleers (16); λa = 1 − λb.
double projLambda(const V2 &ua, const V2 &ub, const V2 &z)
{
  const V2 e = {ub.x - ua.x, ub.y - ua.y};
  return ((z.x - ua.x) * e.x + (z.y - ua.y) * e.y) / (e.x * e.x + e.y * e.y);
}

// Центральная ордината C микро-треугольника на ребре, CTo (ортопроекция Z) — Speleers (15).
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

std::array<double, 3> microBary(const Micro &m, const V2 &q)
{
  const double d = cross(m.a, m.b, m.z);
  return {cross(q, m.b, m.z) / d, cross(m.a, q, m.z) / d, cross(m.a, m.b, q) / d};
}

// Построить 3 микро-патча CT по входным данным грани (позиции U, значения f, градиенты g).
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
  const double i0 = (f[0] + t01 + t02) / 3.0; // первое кольцо (split-point = центроид, τ=1/3)
  const double i1 = (f[1] + t12 + t10) / 3.0;
  const double i2 = (f[2] + t20 + t21) / 3.0;
  const double c2 = centerC(projLambda(u[0], u[1], z), EdgeOrd{f[0], f[1], t01, t10, i0, i1}); // ребро U0U1
  const double c0 = centerC(projLambda(u[1], u[2], z), EdgeOrd{f[1], f[2], t12, t21, i1, i2});
  const double c1 = centerC(projLambda(u[2], u[0], z), EdgeOrd{f[2], f[0], t20, t02, i2, i0});
  const double j0 = (i0 + c2 + c1) / 3.0; // второе кольцо (I02/I12/I22), τ=1/3
  const double j1 = (i1 + c0 + c2) / 3.0;
  const double j2 = (i2 + c1 + c0) / 3.0;
  const double s = (j0 + j1 + j2) / 3.0; // ордината split-point (центр)
  return {{{u[0], u[1], z, {f[0], f[1], s, t01, i0, t10, i1, j0, j1, c2}},
           {u[1], u[2], z, {f[1], f[2], s, t12, i1, t21, i2, j1, j2, c0}},
           {u[2], u[0], z, {f[2], f[0], s, t20, i2, t02, i0, j2, j0, c1}}}};
}

struct Pick
{
  std::size_t idx;
  std::array<double, 3> uvw;
};

// Выбрать микро-патч, содержащий q (макс. минимальная барицентрика → «самый внутри»).
Pick pickMicro(const std::array<Micro, 3> &micros, const V2 &q)
{
  std::size_t best = 0;
  double bestMin = -1e300;
  std::array<double, 3> bestUvw = {1.0, 0.0, 0.0};
  for (std::size_t i = 0; i < 3; ++i)
  {
    const std::array<double, 3> uvw = microBary(micros[i], q);
    const double mn = std::min({uvw[0], uvw[1], uvw[2]});
    if (mn > bestMin)
    {
      bestMin = mn;
      best = i;
      bestUvw = uvw;
    }
  }
  return {best, bestUvw};
}

// Аналитический градиент кубики: ∂S/∂u·∇u + ∂S/∂v·∇v + ∂S/∂w·∇w (grid-единицы). ∇λ — постоянные.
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
  const double d = cross(m.a, m.b, m.z);
  const double ux = (m.b.y - m.z.y) / d;
  const double uy = (m.z.x - m.b.x) / d;
  const double vx = (m.z.y - m.a.y) / d;
  const double vy = (m.a.x - m.z.x) / d;
  return {su * ux + sv * vx + sw * (-ux - vx), su * uy + sv * vy + sw * (-uy - vy)};
}

std::array<Micro, 3> microsForFace(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  std::array<V2, 3> u;
  std::array<double, 3> f;
  std::array<std::array<double, 2>, 3> g;
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(idx[i])];
    u[i] = {static_cast<double>(p.x), static_cast<double>(p.y)};
    f[i] = tin.depth[static_cast<std::size_t>(idx[i])];
    g[i] = vgrad[static_cast<std::size_t>(idx[i])];
  }
  return buildMicros(u, f, g);
}

} // namespace

double cloughTocherAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q)
{
  const std::array<Micro, 3> micros = microsForFace(tin, vgrad, face);
  const Pick p = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)});
  return evalCubic(micros[p.idx].ord, p.uvw[0], p.uvw[1], p.uvw[2]);
}

std::array<double, 2> cloughTocherGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face,
                                         Point q)
{
  const std::array<Micro, 3> micros = microsForFace(tin, vgrad, face);
  const Pick p = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)});
  return cubicGrad(micros[p.idx], p.uvw);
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

} // namespace leadline
