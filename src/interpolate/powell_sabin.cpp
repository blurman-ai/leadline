#include "interpolate/powell_sabin.h"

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

// Quadratic micro-triangle: vertices (a,b,c) + 6 Bézier-Bernstein ordinates [b200,b020,b002,b110,b011,b101]
// (b110=edge ab, b011=bc, b101=ca).
struct Micro
{
  V2 a;
  V2 b;
  V2 c;
  std::array<double, 6> ord;
};

double cross(const V2 &a, const V2 &b, const V2 &c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

V2 mid(const V2 &a, const V2 &b) { return {(a.x + b.x) / 2, (a.y + b.y) / 2}; }

// Value of tangent plane at vertex i at point P: f_i + g_i·(P − V_i) (grid units).
double tang(double fi, const std::array<double, 2> &gi, const V2 &vi, const V2 &p)
{
  return fi + gi[0] * (p.x - vi.x) + gi[1] * (p.y - vi.y);
}

std::array<double, 3> microBary(const Micro &m, const V2 &q)
{
  const double d = cross(m.a, m.b, m.c);
  return {cross(q, m.b, m.c) / d, cross(m.a, q, m.c) / d, cross(m.a, m.b, q) / d};
}

double evalQuad(const std::array<double, 6> &b, const std::array<double, 3> &l)
{
  const double u = l[0];
  const double v = l[1];
  const double w = l[2];
  return b[0] * u * u + b[1] * v * v + b[2] * w * w + 2 * (b[3] * u * v + b[4] * v * w + b[5] * w * u);
}

// Ordinates of PS element. m — edge midpoints; mOrd/q/s/zOrd — Bézier-Bernstein ordinates; p[k]={tangent i, tangent j}
// at M_k.
struct Ords
{
  V2 z;
  std::array<V2, 3> m;
  std::array<double, 3> mOrd;
  std::array<double, 3> q;
  std::array<double, 3> s;
  std::array<std::array<double, 2>, 3> p;
  double zOrd;
};

Ords computeOrds(const std::array<V2, 3> &u, const std::array<double, 3> &f,
                 const std::array<std::array<double, 2>, 3> &g)
{
  Ords o;
  o.z = {(u[0].x + u[1].x + u[2].x) / 3, (u[0].y + u[1].y + u[2].y) / 3};
  for (std::size_t k = 0; k < 3; ++k)
  {
    const std::size_t i = k;
    const std::size_t j = (k + 1) % 3;
    o.m[k] = mid(u[i], u[j]);
    const double pij = tang(f[i], g[i], u[i], mid(u[i], o.m[k])); // mid(V_i, M_k)
    const double pji = tang(f[j], g[j], u[j], mid(u[j], o.m[k]));
    o.p[k] = {pij, pji};
    o.mOrd[k] = (pij + pji) / 2; // C1 across edge
    o.s[k] = tang(f[k], g[k], u[k], mid(u[k], o.z));
  }
  o.zOrd = (o.s[0] + o.s[1] + o.s[2]) / 3;
  for (std::size_t k = 0; k < 3; ++k)
  {
    o.q[k] = (o.mOrd[k] + o.zOrd) / 2;
  }
  return o;
}

// Build 6 PS micro-patches. u/f/g — positions/values/gradients of face vertices (grid).
std::array<Micro, 6> buildMicros(const std::array<V2, 3> &u, const std::array<double, 3> &f,
                                 const std::array<std::array<double, 2>, 3> &g)
{
  const Ords o = computeOrds(u, f, g);
  std::array<Micro, 6> out;
  for (std::size_t k = 0; k < 3; ++k)
  {
    const std::size_t j = (k + 1) % 3;
    // (V_k, M_k, Z): [f_k, mOrd, zOrd, p_kj, q, s_k]; (M_k, V_j, Z): [mOrd, f_j, zOrd, p_jk, s_j, q]
    out[2 * k] = {u[k], o.m[k], o.z, {f[k], o.mOrd[k], o.zOrd, o.p[k][0], o.q[k], o.s[k]}};
    out[2 * k + 1] = {o.m[k], u[j], o.z, {o.mOrd[k], f[j], o.zOrd, o.p[k][1], o.s[j], o.q[k]}};
  }
  return out;
}

std::array<Micro, 6> microsForFace(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  std::array<V2, 3> u;
  std::array<double, 3> f;
  std::array<std::array<double, 2>, 3> g;
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &pt = tin.ct.mesh.vertices[static_cast<std::size_t>(idx[i])];
    u[i] = {static_cast<double>(pt.x), static_cast<double>(pt.y)};
    f[i] = tin.depth[static_cast<std::size_t>(idx[i])];
    g[i] = vgrad[static_cast<std::size_t>(idx[i])];
  }
  return buildMicros(u, f, g);
}

std::size_t pickMicro(const std::array<Micro, 6> &micros, const V2 &q, std::array<double, 3> &uvwOut)
{
  std::size_t best = 0;
  double bestMin = -1e300;
  for (std::size_t i = 0; i < 6; ++i)
  {
    const std::array<double, 3> uvw = microBary(micros[i], q);
    const double mn = std::min({uvw[0], uvw[1], uvw[2]});
    if (mn > bestMin)
    {
      bestMin = mn;
      best = i;
      uvwOut = uvw;
    }
  }
  return best;
}

} // namespace

double powellSabinAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q)
{
  const std::array<Micro, 6> micros = microsForFace(tin, vgrad, face);
  std::array<double, 3> uvw = {1, 0, 0};
  const std::size_t k = pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, uvw);
  return evalQuad(micros[k].ord, uvw);
}

std::array<double, 2> powellSabinGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face,
                                        Point q)
{
  const std::array<Micro, 6> micros = microsForFace(tin, vgrad, face);
  std::array<double, 3> l = {1, 0, 0};
  const Micro &m = micros[pickMicro(micros, {static_cast<double>(q.x), static_cast<double>(q.y)}, l)];
  const std::array<double, 6> &b = m.ord;
  const double su = 2 * b[0] * l[0] + 2 * (b[3] * l[1] + b[5] * l[2]);
  const double sv = 2 * b[1] * l[1] + 2 * (b[3] * l[0] + b[4] * l[2]);
  const double sw = 2 * b[2] * l[2] + 2 * (b[4] * l[1] + b[5] * l[0]);
  const double d = cross(m.a, m.b, m.c);
  const double ux = (m.b.y - m.c.y) / d;
  const double uy = (m.c.x - m.b.x) / d;
  const double vx = (m.c.y - m.a.y) / d;
  const double vy = (m.a.x - m.c.x) / d;
  return {su * ux + sv * vx + sw * (-ux - vx), su * uy + sv * vy + sw * (-uy - vy)};
}

} // namespace leadline
