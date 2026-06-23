#include "geomorph/skeleton.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace leadline
{

namespace
{

// Контур-вершины: инцидентны хотя бы одному constrained-НЕ-wall полуребру (= звену изобаты).
// Соундинги ни одному constraint'у не принадлежат; узлы стен — только wall-рёбрам. Тегируем ОБА
// конца: у контура НА границе оболочки существует лишь одно полуребро (обратное — вне оболочки),
// поэтому origin-only пропустил бы dest-вершину пограничного контура.
std::vector<bool> contourVertices(const Dcel &dcel)
{
  std::vector<bool> isC(dcel.vertices.size(), false);
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.constrained && !e.wall)
    {
      isC[static_cast<std::size_t>(e.origin)] = true;
      isC[static_cast<std::size_t>(halfEdgeDest(dcel, he))] = true;
    }
  }
  return isC;
}

// Середина ребра двух целых вершин, snap к целой сетке (целое деление — ≤0.5 клетки, v2-relax).
Point edgeMidpoint(const Point &p, const Point &q) { return Point{(p.x + q.x) / 2, (p.y + q.y) / 2}; }

// Евклидова длина ребра (advisory-геометрия скелета — для значимости, не предикат).
double edgeLen(const Point &p, const Point &q)
{
  const double dx = static_cast<double>(p.x - q.x);
  const double dy = static_cast<double>(p.y - q.y);
  return std::sqrt(dx * dx + dy * dy);
}

// Дедупликация совпадающих по координатам вершин в компактные индексы (общая для prune/polylines).
struct PointIds
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> id;
  std::vector<Point> pts;
  int of(const Point &p)
  {
    const auto key = std::make_pair(p.x, p.y);
    const auto it = id.find(key);
    if (it != id.end())
    {
      return it->second;
    }
    const int n = static_cast<int>(pts.size());
    id.emplace(key, n);
    pts.push_back(p);
    return n;
  }
};

} // namespace

std::vector<AxisSegment> contourSkeleton(const TinField &tin, const Dcel &dcel)
{
  const std::vector<bool> isC = contourVertices(dcel);
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  std::vector<AxisSegment> axis;
  for (std::size_t f = 0; f < tin.ct.mesh.triangles.size(); ++f)
  {
    std::array<Point, 3> mids{};
    int nChords = 0;
    for (int k = 0; k < 3; ++k)
    {
      const int he = 3 * static_cast<int>(f) + k;
      const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
      const int w = halfEdgeDest(dcel, he);
      if (!e.constrained && e.twin >= 0 && isC[static_cast<std::size_t>(e.origin)] &&
          isC[static_cast<std::size_t>(w)] && nChords < 3)
      {
        mids[static_cast<std::size_t>(nChords)] =
            edgeMidpoint(v[static_cast<std::size_t>(e.origin)], v[static_cast<std::size_t>(w)]);
        ++nChords;
      }
    }
    if (nChords == 2)
    {
      axis.push_back(AxisSegment{mids[0], mids[1], static_cast<int>(f)});
    }
  }
  return axis;
}

namespace
{

// Union-find по концам отрезков (середины хорд): индекс точки -> представитель компоненты.
struct Dsu
{
  std::vector<int> parent;
  int find(int x)
  {
    while (parent[static_cast<std::size_t>(x)] != x)
    {
      parent[static_cast<std::size_t>(x)] = parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
      x = parent[static_cast<std::size_t>(x)];
    }
    return x;
  }
  void unite(int a, int b) { parent[static_cast<std::size_t>(find(a))] = find(b); }
};

// DSU над дедуплицированными вершинами: регистрирует концы, затем объединяет концы каждого сегмента.
Dsu buildSegmentDsu(const std::vector<AxisSegment> &segments, PointIds &ids)
{
  for (const AxisSegment &s : segments)
  {
    ids.of(s.a); // оба конца зарегистрированы, чтобы знать размер до построения DSU
    ids.of(s.b);
  }
  Dsu dsu;
  dsu.parent.resize(ids.pts.size());
  for (int i = 0; i < static_cast<int>(ids.pts.size()); ++i)
  {
    dsu.parent[static_cast<std::size_t>(i)] = i;
  }
  for (const AxisSegment &s : segments)
  {
    dsu.unite(ids.of(s.a), ids.of(s.b));
  }
  return dsu;
}

// Суммарная длина рёбер каждой компоненты связности (ключ — представитель DSU).
std::map<int, double> componentLengths(const std::vector<AxisSegment> &segments, Dsu &dsu, PointIds &ids)
{
  std::map<int, double> compLen;
  for (const AxisSegment &s : segments)
  {
    compLen[dsu.find(ids.of(s.a))] += edgeLen(s.a, s.b);
  }
  return compLen;
}

} // namespace

std::vector<AxisSegment> pruneSkeletonComponents(const std::vector<AxisSegment> &segments, double minLength)
{
  PointIds ids;
  Dsu dsu = buildSegmentDsu(segments, ids);
  const std::map<int, double> compLen = componentLengths(segments, dsu, ids);
  std::vector<AxisSegment> out;
  for (const AxisSegment &s : segments)
  {
    if (compLen.at(dsu.find(ids.of(s.a))) >= minLength)
    {
      out.push_back(s);
    }
  }
  return out;
}

namespace
{

// Самая дальняя от хорды [lo,hi] вершина: её индекс и перпендикулярное отклонение.
struct FarPoint
{
  std::size_t idx;
  double dist;
};
FarPoint farthestFromChord(const std::vector<Point> &pts, std::size_t lo, std::size_t hi)
{
  const Point &a = pts[lo];
  const Point &b = pts[hi];
  const double dx = static_cast<double>(b.x - a.x);
  const double dy = static_cast<double>(b.y - a.y);
  const double len = std::sqrt(dx * dx + dy * dy);
  FarPoint far{lo, -1.0};
  for (std::size_t i = lo + 1; i < hi; ++i)
  {
    const double px = static_cast<double>(pts[i].x - a.x);
    const double py = static_cast<double>(pts[i].y - a.y);
    const double d = len > 0.0 ? std::fabs(px * dy - py * dx) / len : std::sqrt(px * px + py * py);
    if (d > far.dist)
    {
      far = {i, d};
    }
  }
  return far;
}

// Douglas-Peucker: пометить keep[] вершины, чьё перпендикулярное отклонение от хорды [lo,hi] > tol.
void douglasPeucker(const std::vector<Point> &pts, std::size_t lo, std::size_t hi, double tol, std::vector<char> &keep)
{
  if (hi <= lo + 1)
  {
    return;
  }
  const FarPoint far = farthestFromChord(pts, lo, hi);
  if (far.dist > tol)
  {
    keep[far.idx] = 1;
    douglasPeucker(pts, lo, far.idx, tol, keep);
    douglasPeucker(pts, far.idx, hi, tol, keep);
  }
}

std::vector<Point> simplify(const std::vector<Point> &pts, double tol)
{
  if (pts.size() < 3)
  {
    return pts;
  }
  std::vector<char> keep(pts.size(), 0);
  keep.front() = 1;
  keep.back() = 1;
  douglasPeucker(pts, 0, pts.size() - 1, tol, keep);
  std::vector<Point> out;
  for (std::size_t i = 0; i < pts.size(); ++i)
  {
    if (keep[i] != 0)
    {
      out.push_back(pts[i]);
    }
  }
  return out;
}

// Граф смежности скелета: вершины дедуплицируются в ids, nbr[v] — список соседних вершин.
std::vector<std::vector<int>> buildAdjacency(const std::vector<AxisSegment> &segments, PointIds &ids)
{
  std::vector<std::vector<int>> nbr;
  for (const AxisSegment &s : segments)
  {
    const int a = ids.of(s.a);
    const int b = ids.of(s.b);
    nbr.resize(static_cast<std::size_t>(std::max(a, b)) + 1);
    nbr[static_cast<std::size_t>(a)].push_back(b);
    nbr[static_cast<std::size_t>(b)].push_back(a);
  }
  return nbr;
}

std::pair<int, int> edgeKey(int a, int b) { return std::make_pair(std::min(a, b), std::max(a, b)); }

// Пройти цепочку из (s -> start) до конца/ветвления; помечает пройденные рёбра в usedEdge.
std::vector<Point> traceChain(const std::vector<std::vector<int>> &nbr, const std::vector<Point> &pt,
                              std::set<std::pair<int, int>> &usedEdge, int s, int start)
{
  std::vector<Point> poly{pt[static_cast<std::size_t>(s)]};
  int prev = s;
  int cur = start;
  while (true)
  {
    usedEdge.insert(edgeKey(prev, cur));
    poly.push_back(pt[static_cast<std::size_t>(cur)]);
    const std::vector<int> &nb = nbr[static_cast<std::size_t>(cur)];
    if (nb.size() != 2)
    {
      break;
    }
    const int next = nb[0] == prev ? nb[1] : nb[0];
    if (usedEdge.count(edgeKey(cur, next)) != 0)
    {
      break;
    }
    prev = cur;
    cur = next;
  }
  return poly;
}

} // namespace

std::vector<std::vector<Point>> skeletonPolylines(const std::vector<AxisSegment> &segments, double tol)
{
  PointIds ids;
  const std::vector<std::vector<int>> nbr = buildAdjacency(segments, ids);
  std::set<std::pair<int, int>> usedEdge;
  std::vector<std::vector<Point>> out;
  for (int s = 0; s < static_cast<int>(nbr.size()); ++s)
  {
    if (nbr[static_cast<std::size_t>(s)].size() == 2) // цепочку начинаем только с конца/ветвления
    {
      continue;
    }
    for (const int start : nbr[static_cast<std::size_t>(s)])
    {
      if (usedEdge.count(edgeKey(s, start)) == 0)
      {
        out.push_back(simplify(traceChain(nbr, ids.pts, usedEdge, s, start), tol));
      }
    }
  }
  return out;
}

} // namespace leadline
