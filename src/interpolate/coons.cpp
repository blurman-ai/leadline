#include "interpolate/coons.h"

#include <array>
#include <cstddef>

#include "interpolate/nielson.h" // edgeHermiteZ — общий кубический Эрмит-кирпич (не дублируем)

namespace leadline
{

namespace
{

struct V2
{
  double x;
  double y;
};

double gdot(const std::array<double, 2> &g, const V2 &v) { return g[0] * v.x + g[1] * v.y; }
double det(const V2 &a, const V2 &b, const V2 &c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

struct Tri
{
  std::array<V2, 3> u;                    // позиции углов (grid)
  std::array<double, 3> f;                // глубины углов
  std::array<std::array<double, 2>, 3> g; // vgrad углов (dz/dx, dz/dy)
};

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

std::array<double, 3> baryW(const Tri &tr, const V2 &q)
{
  const double d = det(tr.u[0], tr.u[1], tr.u[2]);
  return {det(q, tr.u[1], tr.u[2]) / d, det(tr.u[0], q, tr.u[2]) / d, det(tr.u[0], tr.u[1], q) / d};
}

// Граничная кривая ребра (Vi→Vj): кубический Эрмит по концевым глубинам и касательным g·(Vj−Vi).
double edgeCurve(const Tri &tr, int i, int j, double t)
{
  const std::size_t si = static_cast<std::size_t>(i);
  const std::size_t sj = static_cast<std::size_t>(j);
  const V2 e = {tr.u[sj].x - tr.u[si].x, tr.u[sj].y - tr.u[si].y};
  const double mi = gdot(tr.g[si], e);
  const double mj = gdot(tr.g[sj], e);
  return edgeHermiteZ(tr.f[si], mi, tr.f[sj], mj, t);
}

// Coons vertex-проектор P_k: билинейный бленд двух граничных кривых сторон, инцидентных вершине k.
// Точка q проецируется из k наружу на «расстояние» rest=1−b_k; кривые сторон (k→i) и (k→j)
// вычисляются в этом параметре и смешиваются по долям b_i/rest, b_j/rest. На линейных данных
// edgeCurve линеен (Эрмит с точными концевыми производными), а bilinear-бленд воспроизводит f(q)
// точно — основа линейно-точности всей булевой суммы.
double projector(const Tri &tr, const std::array<double, 3> &b, int k)
{
  const int i = (k + 1) % 3;
  const int j = (k + 2) % 3;
  const double bk = b[static_cast<std::size_t>(k)];
  const double bi = b[static_cast<std::size_t>(i)];
  const double bj = b[static_cast<std::size_t>(j)];
  const double rest = 1.0 - bk; // = bi + bj
  if (rest < 1e-12)
  {
    return tr.f[static_cast<std::size_t>(k)]; // в самой вершине k
  }
  const double wi = bi / rest;
  const double wj = bj / rest;
  const double ci = edgeCurve(tr, k, i, rest); // граничная кривая стороны (k→i) в параметре rest
  const double cj = edgeCurve(tr, k, j, rest); // граничная кривая стороны (k→j) в параметре rest
  return wi * ci + wj * cj;
}

} // namespace

double coonsAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q)
{
  const Tri tr = faceTri(tin, vgrad, face);
  const std::array<double, 3> b = baryW(tr, {static_cast<double>(q.x), static_cast<double>(q.y)});

  // Bilinearly-blended Coons на треугольнике как нормированная булева сумма трёх vertex-проекторов.
  // Бленд-веса ω_k = b_k(1−b_i)(1−b_j) (PLOS One 2020) — partition of unity, дают C0 на границе и
  // воспроизводят линейную функцию (линейно-точность == P1).
  double num = 0.0;
  double den = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    const int i = (k + 1) % 3;
    const int j = (k + 2) % 3;
    const double w = b[static_cast<std::size_t>(k)] * (1.0 - b[static_cast<std::size_t>(i)]) *
                     (1.0 - b[static_cast<std::size_t>(j)]);
    num += w * projector(tr, b, k);
    den += w;
  }
  return den > 1e-15 ? num / den : tr.f[0];
}

} // namespace leadline
