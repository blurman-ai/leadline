#include "geomorph/bank_pit.h"

#include <algorithm>
#include <array>
#include <cmath>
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

// Пространственный грид: контурные сегменты и соундинги по ячейкам — O(локального) поиск вместо O(всех)
// (банки на реальных чартах: тысячи сегментов × тысячи соундингов = зависание). Консервативная разбивка
// (сегмент в каждую ячейку своего bbox) → результат ИДЕНТИЧЕН перебору, но кандидатов мало.
struct Grid
{
  double cell = 1.0;
  std::int64_t ox = 0;
  std::int64_t oy = 0;
  int nx = 1;
  int ny = 1;
  std::vector<Segment> segs;
  std::vector<std::vector<int>> segBin;
  std::vector<std::vector<int>> sndBin; // индексы в chart.soundings
};

int cellOf(double v, double org, double cell, int n)
{
  const long c = static_cast<long>((v - org) / cell);
  return c < 0 ? 0 : (c >= n ? n - 1 : static_cast<int>(c));
}

void binBbox(std::vector<std::vector<int>> &bin, const Grid &g, const Point &a, const Point &b, int idx)
{
  for (int cy = cellOf(static_cast<double>(std::min(a.y, b.y)), static_cast<double>(g.oy), g.cell, g.ny);
       cy <= cellOf(static_cast<double>(std::max(a.y, b.y)), static_cast<double>(g.oy), g.cell, g.ny); ++cy)
  {
    for (int cx = cellOf(static_cast<double>(std::min(a.x, b.x)), static_cast<double>(g.ox), g.cell, g.nx);
         cx <= cellOf(static_cast<double>(std::max(a.x, b.x)), static_cast<double>(g.ox), g.cell, g.nx); ++cx)
    {
      bin[static_cast<std::size_t>(cy * g.nx + cx)].push_back(idx);
    }
  }
}

struct Bounds
{
  double lo[2] = {1e18, 1e18};
  double hi[2] = {-1e18, -1e18};
};

// Собрать контурные сегменты в g.segs и габариты всех точек (сегменты + соундинги).
Bounds collectSegs(const SparseChart &chart, Grid &g)
{
  Bounds b;
  const auto upd = [&](const Point &p)
  {
    b.lo[0] = std::min(b.lo[0], static_cast<double>(p.x));
    b.lo[1] = std::min(b.lo[1], static_cast<double>(p.y));
    b.hi[0] = std::max(b.hi[0], static_cast<double>(p.x));
    b.hi[1] = std::max(b.hi[1], static_cast<double>(p.y));
  };
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      g.segs.push_back(s);
      upd(s.a);
      upd(s.b);
    }
  }
  for (const Sounding &s : chart.soundings)
  {
    upd(s.pos);
  }
  return b;
}

// Габариты + размер ячейки (~extent/256) + пустые корзины. Заполнение — buildGrid.
Grid initGrid(const SparseChart &chart)
{
  Grid g;
  const Bounds b = collectSegs(chart, g);
  if (b.hi[0] >= b.lo[0])
  {
    g.cell = std::max(1.0, std::max(b.hi[0] - b.lo[0], b.hi[1] - b.lo[1]) / 256.0);
    g.ox = static_cast<std::int64_t>(b.lo[0]);
    g.oy = static_cast<std::int64_t>(b.lo[1]);
    g.nx = cellOf(b.hi[0], b.lo[0], g.cell, 1 << 30) + 1;
    g.ny = cellOf(b.hi[1], b.lo[1], g.cell, 1 << 30) + 1;
  }
  g.segBin.assign(static_cast<std::size_t>(g.nx * g.ny), {});
  g.sndBin.assign(static_cast<std::size_t>(g.nx * g.ny), {});
  return g;
}

Grid buildGrid(const SparseChart &chart)
{
  Grid g = initGrid(chart);
  for (int i = 0; i < static_cast<int>(g.segs.size()); ++i)
  {
    binBbox(g.segBin, g, g.segs[static_cast<std::size_t>(i)].a, g.segs[static_cast<std::size_t>(i)].b, i);
  }
  for (int i = 0; i < static_cast<int>(chart.soundings.size()); ++i)
  {
    const Point &p = chart.soundings[static_cast<std::size_t>(i)].pos;
    binBbox(g.sndBin, g, p, p, i);
  }
  return g;
}

// Видимость через грид: отрезок from→to не пересекает контурных рёбер. Кандидаты — сегменты из ячеек bbox
// отрезка (консервативно). Повторные тесты одного сегмента допустимы (корректность сохранена).
bool visibleTo(const Grid &g, const Point &from, const Point &to)
{
  const int cx0 = cellOf(static_cast<double>(std::min(from.x, to.x)), static_cast<double>(g.ox), g.cell, g.nx);
  const int cx1 = cellOf(static_cast<double>(std::max(from.x, to.x)), static_cast<double>(g.ox), g.cell, g.nx);
  const int cy0 = cellOf(static_cast<double>(std::min(from.y, to.y)), static_cast<double>(g.oy), g.cell, g.ny);
  const int cy1 = cellOf(static_cast<double>(std::max(from.y, to.y)), static_cast<double>(g.oy), g.cell, g.ny);
  for (int cy = cy0; cy <= cy1; ++cy)
  {
    for (int cx = cx0; cx <= cx1; ++cx)
    {
      for (const int si : g.segBin[static_cast<std::size_t>(cy * g.nx + cx)])
      {
        const Segment &s = g.segs[static_cast<std::size_t>(si)];
        if (segmentsCross(from, to, s.a, s.b))
        {
          return false;
        }
      }
    }
  }
  return true;
}

// Виден ли target хотя бы из ОДНОЙ вершины грани (инцидентные контурные рёбра не блокируют — общий конец).
bool visibleFromFace(const Grid &g, const TinField &tin, int face, const Point &target)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  for (const int vi : {t.a, t.b, t.c})
  {
    if (visibleTo(g, v[static_cast<std::size_t>(vi)], target))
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

double faceCx(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return static_cast<double>(v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x +
                             v[static_cast<std::size_t>(t.c)].x) /
         3.0;
}
double faceCy(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return static_cast<double>(v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y +
                             v[static_cast<std::size_t>(t.c)].y) /
         3.0;
}

// SHOAL-BIAS экстремальный ВИДИМЫЙ ЛОКАЛЬНЫЙ соундинг на нужной стороне: для банки — САМЫЙ МЕЛКИЙ (min
// depth), для ямы — САМЫЙ ГЛУБОКИЙ (max depth), а НЕ ближайший — безопасную мель усреднять/срезать нельзя
// (Calder & Mayer 2003 CUBE; IHO S-44; см. DECISIONS 2026-06-21). Локальность (cap по радиусу) и видимость
// (одна монотонная полоса, 059 B4) остаются фильтрами «какой соундинг законно связывать»; среди прошедших
// берём экстремум по глубине. Кандидаты — из ячеек cap-bbox (грид), видимость (дорогая) — последней.
// Результат идентичен перебору. Нет такого соундинга → nullopt (не банка, не выдумываем).
std::optional<double> shoalVisible(const Grid &g, const SparseChart &chart, const TinField &tin, const FlatFeature &f)
{
  const double cap = kLocalRadius * kLocalRadius * faceMaxEdge2(tin, f.face);
  const double r = kLocalRadius * std::sqrt(faceMaxEdge2(tin, f.face));
  const double cx = faceCx(tin, f.face);
  const double cy = faceCy(tin, f.face);
  std::optional<double> best;
  for (int cyi = cellOf(cy - r, static_cast<double>(g.oy), g.cell, g.ny);
       cyi <= cellOf(cy + r, static_cast<double>(g.oy), g.cell, g.ny); ++cyi)
  {
    for (int cxi = cellOf(cx - r, static_cast<double>(g.ox), g.cell, g.nx);
         cxi <= cellOf(cx + r, static_cast<double>(g.ox), g.cell, g.nx); ++cxi)
    {
      for (const int si : g.sndBin[static_cast<std::size_t>(cyi * g.nx + cxi)])
      {
        const Sounding &s = chart.soundings[static_cast<std::size_t>(si)];
        // support-опора кромки — не наблюдение (095); shoal-bias: банка → мельчайшую, яма → глубочайшую
        const bool side = f.isBank ? (s.depth < f.level) : (s.depth > f.level);
        const bool moreExtreme = !best || (f.isBank ? (s.depth < *best) : (s.depth > *best));
        if (s.role == SoundingRole::NeatlineSupport || !side || !moreExtreme ||
            centroidDist2(tin, f.face, s.pos) > cap || !visibleFromFace(g, tin, f.face, s.pos))
        {
          continue;
        }
        best = s.depth;
      }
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
  const Grid grid = buildGrid(chart);
  std::vector<BankLift> out;
  for (const FlatFeature &f : detectFlatFeatures(tin, dcel))
  {
    if (!onContourLevel(chart, f.level))
    {
      continue; // плоскость не на изобате (соундинги) → не PST-артефакт, не трогаем
    }
    const std::optional<double> tgt = shoalVisible(grid, chart, tin, f);
    if (tgt)
    {
      out.push_back(BankLift{f.face, f.level, *tgt, f.isBank});
    }
  }
  return out;
}

std::vector<Point> bankFootprint(const TinField &tin, const SparseChart &chart, int face, double level)
{
  const Grid grid = buildGrid(chart);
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
        if (seen.insert({v.x, v.y}).second && visibleFromFace(grid, tin, face, v))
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

namespace
{

// Параметр s пересечения луча P(s)=center+s·dir (dir=q−center) с ребром ring[j]→ring[i], либо 0 если нет
// валидного пересечения (s≤0 / вне ребра / параллельно). Луч·ребро через 2×2 систему.
double rayEdgeParam(Point center, double dx, double dy, const Point &pj, const Point &pi)
{
  const double ex = static_cast<double>(pi.x - pj.x);
  const double ey = static_cast<double>(pi.y - pj.y);
  const double denom = dx * ey - dy * ex; // crossproduct луча и ребра
  if (denom == 0.0)
  {
    return 0.0; // параллельно
  }
  const double wx = static_cast<double>(pj.x - center.x);
  const double wy = static_cast<double>(pj.y - center.y);
  const double s = (wx * ey - wy * ex) / denom; // параметр вдоль луча
  const double u = (wx * dy - wy * dx) / denom; // параметр вдоль ребра [0,1]
  return (s > 0.0 && u >= 0.0 && u <= 1.0) ? s : 0.0;
}

// Максимальный параметр s выхода луча center→q (dir=q−center) через границу кольца; 0 если не пересёк.
// Нормировка: q соответствует s=1, граница — s=sMax ⇒ нормированный радиус t = 1/sMax.
double maxBoundaryParam(const std::vector<Point> &ring, Point center, double dx, double dy)
{
  double best = 0.0;
  const std::size_t m = ring.size();
  for (std::size_t i = 0, j = m - 1; i < m; j = i++)
  {
    best = std::max(best, rayEdgeParam(center, dx, dy, ring[j], ring[i]));
  }
  return best;
}

} // namespace

RegionDome buildRegionDome(const ContourLoop &loop, double amp)
{
  std::int64_t sx = 0;
  std::int64_t sy = 0;
  for (const Point &p : loop.ring)
  {
    sx += p.x;
    sy += p.y;
  }
  const auto n = static_cast<std::int64_t>(loop.ring.size());
  const Point center{n > 0 ? sx / n : 0, n > 0 ? sy / n : 0};
  return RegionDome{center, loop.level, amp > 0.0 ? amp : 0.0};
}

double regionDomeAt(const RegionDome &dome, const std::vector<Point> &ring, Point q)
{
  if (dome.amp <= 0.0 || !pointInLoop(ring, q))
  {
    return dome.level; // вне региона / нет подъёма — плоско, не трогаем
  }
  const double dx = static_cast<double>(q.x - dome.center.x);
  const double dy = static_cast<double>(q.y - dome.center.y);
  double t = 0.0; // q==center → пик (t=0)
  if (dx != 0.0 || dy != 0.0)
  {
    const double sMax = maxBoundaryParam(ring, dome.center, dx, dy);
    if (sMax <= 0.0)
    {
      return dome.level; // луч не нашёл границу (вырождение) — не трогаем
    }
    t = 1.0 / sMax; // q на s=1, граница на s=sMax ⇒ нормированный радиус
  }
  t = std::min(1.0, std::max(0.0, t));
  const double profile = (1.0 - t * t) * (1.0 - t * t); // плоская вершина, гладко к 0 на t=1
  return dome.level - dome.amp * profile;               // банка: мельче уровня на amp·profile
}

} // namespace leadline
