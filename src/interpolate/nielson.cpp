#include "interpolate/nielson.h"

#include <array>
#include <cmath>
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

double dot(const V2 &a, const V2 &b) { return a.x * b.x + a.y * b.y; }
double det(const V2 &a, const V2 &b, const V2 &c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

double hermite(double p0, double m0, double p1, double m1, double t)
{
  const double t2 = t * t;
  const double t3 = t2 * t;
  return (2 * t3 - 3 * t2 + 1) * p0 + (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) * p1 + (t3 - t2) * m1;
}

double hermiteDeriv(double p0, double m0, double p1, double m1, double t)
{
  const double t2 = t * t;
  return (6 * t2 - 6 * t) * p0 + (3 * t2 - 4 * t + 1) * m0 + (-6 * t2 + 6 * t) * p1 + (3 * t2 - 2 * t) * m1;
}

struct Tri
{
  std::array<V2, 3> u;
  std::array<double, 3> f;
  std::array<std::array<double, 2>, 3> g;
};

double gdot(const std::array<double, 2> &g, const V2 &v) { return g[0] * v.x + g[1] * v.y; }

// Radial operator Q_i (vertex i → point S on opposite edge) and its weight ω_i.
std::array<double, 2> operatorQ(const Tri &tr, const std::array<double, 3> &b, int i)
{
  const std::size_t si = static_cast<std::size_t>(i);
  const std::size_t j = static_cast<std::size_t>((i + 1) % 3);
  const std::size_t k = static_cast<std::size_t>((i + 2) % 3);
  const double w = b[si] * (1 - b[j]) * (1 - b[k]);
  const double bjk = b[j] + b[k];
  if (bjk < 1e-12) // at vertex i: limit Q_i = f_i
  {
    return {tr.f[si], w};
  }
  const double s = b[k] / bjk; // parameter on edge Vj→Vk
  const V2 sp = {(b[j] * tr.u[j].x + b[k] * tr.u[k].x) / bjk, (b[j] * tr.u[j].y + b[k] * tr.u[k].y) / bjk};
  const V2 dir = {sp.x - tr.u[si].x, sp.y - tr.u[si].y};
  const V2 ev = {tr.u[k].x - tr.u[j].x, tr.u[k].y - tr.u[j].y}; // edge Vj→Vk
  const double mEj = gdot(tr.g[j], ev);
  const double mEk = gdot(tr.g[k], ev);
  const double eval = hermite(tr.f[j], mEj, tr.f[k], mEk, s); // value on edge at S
  const double len2 = dot(ev, ev);
  const V2 nrm = {-ev.y, ev.x};                                                     // normal to edge (length |ev|)
  const double along = hermiteDeriv(tr.f[j], mEj, tr.f[k], mEk, s) / len2;          // d/ds /|ev| → coeff of ev
  const double nd = ((1 - s) * gdot(tr.g[j], nrm) + s * gdot(tr.g[k], nrm)) / len2; // normal derivative
  const V2 gradS = {along * ev.x + nd * nrm.x, along * ev.y + nd * nrm.y};          // surface gradient at S
  const double m0 = gdot(tr.g[si], dir);
  const double m1 = dot(gradS, dir);
  return {hermite(tr.f[si], m0, eval, m1, 1 - b[si]), w}; // t = 1 − b_i
}

std::array<double, 3> baryW(const Tri &tr, const V2 &q)
{
  const double d = det(tr.u[0], tr.u[1], tr.u[2]);
  return {det(q, tr.u[1], tr.u[2]) / d, det(tr.u[0], q, tr.u[2]) / d, det(tr.u[0], tr.u[1], q) / d};
}

Tri faceTri(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> idx = {t.a, t.b, t.c};
  Tri tr;
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(idx[i])];
    tr.u[i] = {static_cast<double>(p.x), static_cast<double>(p.y)};
    tr.f[i] = tin.depth[static_cast<std::size_t>(idx[i])];
    tr.g[i] = vgrad[static_cast<std::size_t>(idx[i])];
  }
  return tr;
}

} // namespace

double edgeHermiteZ(double zi, double mi, double zj, double mj, double t) { return hermite(zi, mi, zj, mj, t); }

double nielsonAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q)
{
  const Tri tr = faceTri(tin, vgrad, face);
  const std::array<double, 3> b = baryW(tr, {static_cast<double>(q.x), static_cast<double>(q.y)});
  double num = 0.0;
  double den = 0.0;
  for (int i = 0; i < 3; ++i)
  {
    const std::array<double, 2> qw = operatorQ(tr, b, i);
    num += qw[1] * qw[0];
    den += qw[1];
  }
  return den != 0.0 ? num / den : tr.f[0];
}

} // namespace leadline
