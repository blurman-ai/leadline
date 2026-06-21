#include "geomorph/bank_pit.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace leadline
{

namespace
{

// Третья вершина грани, не равная o и d.
int thirdVertex(const Triangle &t, int o, int d)
{
  return (t.a != o && t.a != d) ? t.a : ((t.b != o && t.b != d) ? t.b : t.c);
}

// Средняя глубина апексов соседних граней (через НЕ-стенные/НЕ-constrained рёбра), отличных от level.
// Возвращает {сумма, число}.
std::pair<double, int> neighborApexDepth(const TinField &tin, const Dcel &dcel, int face, double level)
{
  const std::vector<HalfEdge> &he = dcel.halfEdges;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  double sum = 0.0;
  int n = 0;
  for (int e = 0; e < 3; ++e)
  {
    const int h = 3 * face + e;
    const HalfEdge &edge = he[static_cast<std::size_t>(h)];
    if (edge.twin < 0 || edge.constrained || edge.wall)
    {
      continue; // через стену/контур окружение не считаем
    }
    const int nf = he[static_cast<std::size_t>(edge.twin)].face;
    const int o = edge.origin;
    const int d = halfEdgeDest(dcel, h);
    const int apex = thirdVertex(tris[static_cast<std::size_t>(nf)], o, d);
    const double z = tin.depth[static_cast<std::size_t>(apex)];
    if (z != level)
    {
      sum += z;
      ++n;
    }
  }
  return {sum, n};
}

bool isFlat(const TinField &tin, const Triangle &t)
{
  const double za = tin.depth[static_cast<std::size_t>(t.a)];
  return za == tin.depth[static_cast<std::size_t>(t.b)] && za == tin.depth[static_cast<std::size_t>(t.c)];
}

} // namespace

std::vector<FlatFeature> detectFlatFeatures(const TinField &tin, const Dcel &dcel)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  std::vector<FlatFeature> out;
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    const Triangle &t = tris[static_cast<std::size_t>(f)];
    if (!isFlat(tin, t))
    {
      continue;
    }
    const double level = tin.depth[static_cast<std::size_t>(t.a)];
    const std::pair<double, int> nbr = neighborApexDepth(tin, dcel, f, level);
    if (nbr.second == 0)
    {
      continue; // окружение всё того же уровня — не классифицируем
    }
    const double mean = nbr.first / nbr.second;
    out.push_back(FlatFeature{f, level, mean > level, mean - level > 0 ? mean - level : level - mean});
  }
  return out;
}

namespace
{

struct C2
{
  double x;
  double y;
};

C2 faceCentroid(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  return {static_cast<double>(a.x + b.x + c.x) / 3, static_cast<double>(a.y + b.y + c.y) / 3};
}

double dist2(double ax, double ay, double bx, double by)
{
  const double dx = ax - bx;
  const double dy = ay - by;
  return dx * dx + dy * dy;
}

double faceMaxEdge2(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  return std::max(
      {dist2(static_cast<double>(a.x), static_cast<double>(a.y), static_cast<double>(b.x), static_cast<double>(b.y)),
       dist2(static_cast<double>(b.x), static_cast<double>(b.y), static_cast<double>(c.x), static_cast<double>(c.y)),
       dist2(static_cast<double>(c.x), static_cast<double>(c.y), static_cast<double>(a.x), static_cast<double>(a.y))});
}

// Мелчайший (банка) / глубочайший (яма) соундинг в радиусе от центроида, перебивший level. nullopt — нет.
std::optional<double> extremeSounding(const SparseChart &chart, const C2 &c, double r2, double level, bool isBank)
{
  double best = level;
  bool found = false;
  for (const Sounding &s : chart.soundings)
  {
    if (dist2(c.x, c.y, static_cast<double>(s.pos.x), static_cast<double>(s.pos.y)) > r2)
    {
      continue;
    }
    if (isBank ? (s.depth < best) : (s.depth > best))
    {
      best = s.depth;
      found = true;
    }
  }
  return found ? std::optional<double>(best) : std::nullopt;
}

std::array<double, 3> baryW(const TinField &tin, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const auto det = [](const Point &p, const Point &x, const Point &y)
  {
    return static_cast<double>(x.x - p.x) * static_cast<double>(y.y - p.y) -
           static_cast<double>(x.y - p.y) * static_cast<double>(y.x - p.x);
  };
  const double d = det(a, b, c);
  return {det(q, b, c) / d, det(a, q, c) / d, det(a, b, q) / d};
}

} // namespace

std::vector<BankLift> detectBankLifts(const TinField &tin, const Dcel &dcel, const SparseChart &chart)
{
  std::vector<BankLift> out;
  for (const FlatFeature &f : detectFlatFeatures(tin, dcel))
  {
    const C2 c = faceCentroid(tin, f.face);
    const std::optional<double> tgt = extremeSounding(chart, c, faceMaxEdge2(tin, f.face), f.level, f.isBank);
    if (tgt)
    {
      out.push_back(BankLift{f.face, f.level, *tgt, f.isBank});
    }
  }
  return out;
}

double bankDomeAt(const TinField &tin, const BankLift &lift, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(lift.face)];
  const std::array<double, 3> w = baryW(tin, lift.face, q);
  const double baseline = w[0] * tin.depth[static_cast<std::size_t>(t.a)] +
                          w[1] * tin.depth[static_cast<std::size_t>(t.b)] +
                          w[2] * tin.depth[static_cast<std::size_t>(t.c)];
  const double dome = 27.0 * w[0] * w[1] * w[2]; // пик 1 в центроиде, 0 на рёбрах
  return baseline + (lift.target - baseline) * dome;
}

} // namespace leadline
