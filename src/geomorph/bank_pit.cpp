#include "geomorph/bank_pit.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>

#include "predicates.h"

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

// Точное «правильное» пересечение отрезков p1p2 × p3p4 (касание/коллинеарность — НЕ пересечение).
// Рёбра, инцидентные общему концу (вершине грани), дают orient2d=0 и не блокируют — это и нужно.
bool segmentsCross(const Point &p1, const Point &p2, const Point &p3, const Point &p4)
{
  const int d1 = orient2d(p3, p4, p1);
  const int d2 = orient2d(p3, p4, p2);
  const int d3 = orient2d(p1, p2, p3);
  const int d4 = orient2d(p1, p2, p4);
  return d1 != 0 && d2 != 0 && d3 != 0 && d4 != 0 && (d1 > 0) != (d2 > 0) && (d3 > 0) != (d4 > 0);
}

// Видимость: отрезок from→to не пересекает НИ ОДНОГО контурного ребра (ни своего уровня, ни чужого)
// ⇒ оба конца в одной монотонной полосе между смежными контурами (Thibault-Gold).
bool visibleTo(const SparseChart &chart, const Point &from, const Point &to)
{
  for (const Contour &cnt : chart.contours)
  {
    for (const Segment &s : cnt.segments)
    {
      if (segmentsCross(from, to, s.a, s.b))
      {
        return false;
      }
    }
  }
  return true;
}

// Виден ли target хотя бы из ОДНОЙ вершины грани («точка изобаты»: вершина плоской грани лежит на контуре,
// инцидентные ей контурные рёбра не блокируют — общий конец).
bool visibleFromFace(const SparseChart &chart, const TinField &tin, int face, const Point &target)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  for (const int vi : {t.a, t.b, t.c})
  {
    if (visibleTo(chart, v[static_cast<std::size_t>(vi)], target))
    {
      return true;
    }
  }
  return false;
}

double centroidDist2(const TinField &tin, int face, Point p)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const double cx = static_cast<double>(v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x +
                                        v[static_cast<std::size_t>(t.c)].x) /
                    3;
  const double cy = static_cast<double>(v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y +
                                        v[static_cast<std::size_t>(t.c)].y) /
                    3;
  const double dx = cx - static_cast<double>(p.x);
  const double dy = cy - static_cast<double>(p.y);
  return dx * dx + dy * dy;
}

double faceMaxEdge2(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const auto d2 = [](const Point &a, const Point &b)
  {
    const double dx = static_cast<double>(a.x - b.x);
    const double dy = static_cast<double>(a.y - b.y);
    return dx * dx + dy * dy;
  };
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  return std::max({d2(a, b), d2(b, c), d2(c, a)});
}

// «Соундинг должен быть рядом»: в пределах kLocalRadius собственных рёбер грани (scale-relative, не
// абсолютный порог). Без локального соундинга плоская грань — НЕ банка (042: нечего поднимать).
constexpr double kLocalRadius = 3.0;

// БЛИЖАЙШИЙ ВИДИМЫЙ ЛОКАЛЬНЫЙ соундинг на нужной стороне (банка → мельче level; яма → глубже). Видимость =
// одна монотонная полоса (B4); локальность = не грабить далёкий видимый. Нет такого → nullopt (не банка).
std::optional<double> nearestVisible(const SparseChart &chart, const TinField &tin, const FlatFeature &f)
{
  const double cap = kLocalRadius * kLocalRadius * faceMaxEdge2(tin, f.face);
  std::optional<double> best;
  double bestD2 = 0.0;
  for (const Sounding &s : chart.soundings)
  {
    const bool side = f.isBank ? (s.depth < f.level) : (s.depth > f.level);
    if (!side || !visibleFromFace(chart, tin, f.face, s.pos))
    {
      continue;
    }
    const double d2 = centroidDist2(tin, f.face, s.pos);
    if (d2 > cap)
    {
      continue; // видимый, но далёкий → не локальная банка
    }
    if (!best || d2 < bestD2)
    {
      bestD2 = d2;
      best = s.depth;
    }
  }
  return best;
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

// Уровень плоской грани совпадает с уровнем контура чарта? Только такая плоскость — артефакт PST (вершины
// НА изобате, Ware 1998). Плоскость из 3 соундингов (уровень не кратен интервалу) — измеренное дно, не банка.
bool onContourLevel(const SparseChart &chart, double level)
{
  for (const Contour &c : chart.contours)
  {
    if (c.level == level)
    {
      return true;
    }
  }
  return false;
}

} // namespace

std::vector<BankLift> detectBankLifts(const TinField &tin, const Dcel &dcel, const SparseChart &chart)
{
  std::vector<BankLift> out;
  for (const FlatFeature &f : detectFlatFeatures(tin, dcel))
  {
    if (!onContourLevel(chart, f.level))
    {
      continue; // плоскость не на изобате (соундинги) → не PST-артефакт, не трогаем
    }
    const std::optional<double> tgt = nearestVisible(chart, tin, f);
    if (tgt)
    {
      out.push_back(BankLift{f.face, f.level, *tgt, f.isBank});
    }
  }
  return out;
}

std::vector<Point> bankFootprint(const TinField &tin, const SparseChart &chart, int face, double level)
{
  std::set<std::pair<std::int64_t, std::int64_t>> seen;
  std::vector<Point> out;
  for (const Contour &c : chart.contours)
  {
    if (c.level != level)
    {
      continue;
    }
    for (const Segment &s : c.segments)
    {
      for (const Point &v : {s.a, s.b})
      {
        if (seen.insert({v.x, v.y}).second && visibleFromFace(chart, tin, face, v))
        {
          out.push_back(v);
        }
      }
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
