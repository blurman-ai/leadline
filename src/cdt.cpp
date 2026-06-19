#include "cdt.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

#include "predicates.h"

namespace leadline
{

namespace
{

struct Edge
{
  int u = 0;
  int v = 0;
};

bool sameEdge(const Edge &e, int a, int b) { return (e.u == a && e.v == b) || (e.u == b && e.v == a); }

// CCW-ориентированный треугольник из трёх индексов.
Triangle makeCcw(const std::vector<Point> &v, int a, int b, int c)
{
  if (orient2d(v[a], v[b], v[c]) < 0)
  {
    std::swap(b, c);
  }
  return Triangle{a, b, c};
}

bool inCircumcircle(const std::vector<Point> &v, const Triangle &t, int p)
{
  return inCircle(v[t.a], v[t.b], v[t.c], v[p]) > 0; // t уже CCW
}

// Граница полости = рёбра, встречающиеся ровно в одном «плохом» треугольнике.
std::vector<Edge> cavityBoundary(const std::vector<Triangle> &bad)
{
  std::vector<Edge> edges;
  for (const Triangle &t : bad)
  {
    const std::array<int, 3> idx = {t.a, t.b, t.c};
    for (int e = 0; e < 3; ++e)
    {
      edges.push_back(Edge{idx[static_cast<std::size_t>(e)], idx[static_cast<std::size_t>((e + 1) % 3)]});
    }
  }
  std::vector<Edge> boundary;
  for (std::size_t i = 0; i < edges.size(); ++i)
  {
    bool shared = false;
    for (std::size_t j = 0; j < edges.size(); ++j)
    {
      if (i != j && sameEdge(edges[i], edges[j].u, edges[j].v))
      {
        shared = true;
        break;
      }
    }
    if (!shared)
    {
      boundary.push_back(edges[i]);
    }
  }
  return boundary;
}

void insertPoint(std::vector<Triangle> &tris, const std::vector<Point> &v, int ip)
{
  std::vector<Triangle> good;
  std::vector<Triangle> bad;
  for (const Triangle &t : tris)
  {
    (inCircumcircle(v, t, ip) ? bad : good).push_back(t);
  }
  const std::vector<Edge> boundary = cavityBoundary(bad);
  tris = good;
  for (const Edge &e : boundary)
  {
    tris.push_back(makeCcw(v, e.u, e.v, ip));
  }
}

// Добавить super-triangle, охватывающий все точки; вернуть базовый индекс его вершин.
int addSuperTriangle(std::vector<Point> &v)
{
  std::int64_t minx = v[0].x;
  std::int64_t maxx = v[0].x;
  std::int64_t miny = v[0].y;
  std::int64_t maxy = v[0].y;
  for (const Point &p : v)
  {
    minx = std::min(minx, p.x);
    maxx = std::max(maxx, p.x);
    miny = std::min(miny, p.y);
    maxy = std::max(maxy, p.y);
  }
  const std::int64_t m = std::max(maxx - minx, maxy - miny) + 10;
  const std::int64_t cx = (minx + maxx) / 2;
  const std::int64_t cy = (miny + maxy) / 2;
  const int s0 = static_cast<int>(v.size());
  v.push_back(Point{cx - 3 * m, cy - 2 * m});
  v.push_back(Point{cx + 3 * m, cy - 2 * m});
  v.push_back(Point{cx, cy + 3 * m});
  return s0;
}

// Ребро (u,v) принадлежит треугольнику, если обе вершины — его (любые две образуют ребро).
bool triHasEdge(const Triangle &t, int u, int v)
{
  const bool hu = (t.a == u || t.b == u || t.c == u);
  const bool hv = (t.a == v || t.b == v || t.c == v);
  return hu && hv;
}

bool isMeshEdge(const std::vector<Triangle> &tris, int u, int v)
{
  for (const Triangle &t : tris)
  {
    if (triHasEdge(t, u, v))
    {
      return true;
    }
  }
  return false;
}

// --- Вставка constrained-рёбер (Anglada; см. DECISIONS 2026-06-20). Концы — существующие
// вершины, новых точек не вводим. Пересекающиеся ограничения детектируются заранее (crossesLocked).

using EdgeMap = std::map<std::pair<int, int>, std::vector<int>>;

std::pair<int, int> edgeKey(int u, int v) { return {std::min(u, v), std::max(u, v)}; }

// Неориентированное ребро -> индексы инцидентных треугольников (внутреннее ребро — ровно 2).
EdgeMap buildEdgeMap(const std::vector<Triangle> &tris)
{
  EdgeMap m;
  for (int ti = 0; ti < static_cast<int>(tris.size()); ++ti)
  {
    const Triangle &t = tris[static_cast<std::size_t>(ti)];
    const std::array<int, 3> idx = {t.a, t.b, t.c};
    for (int e = 0; e < 3; ++e)
    {
      m[edgeKey(idx[static_cast<std::size_t>(e)], idx[static_cast<std::size_t>((e + 1) % 3)])].push_back(ti);
    }
  }
  return m;
}

int neighborAcross(const EdgeMap &m, int u, int v, int cur)
{
  const auto it = m.find(edgeKey(u, v));
  if (it == m.end())
  {
    return -1;
  }
  for (const int ti : it->second)
  {
    if (ti != cur)
    {
      return ti;
    }
  }
  return -1;
}

int triApex(const Triangle &t, int u, int v)
{
  if (t.a != u && t.a != v)
  {
    return t.a;
  }
  return (t.b != u && t.b != v) ? t.b : t.c;
}

std::array<int, 2> otherTwo(const Triangle &t, int u)
{
  if (t.a == u)
  {
    return {t.b, t.c};
  }
  return (t.b == u) ? std::array<int, 2>{t.a, t.c} : std::array<int, 2>{t.a, t.b};
}

// Открытые отрезки (a,b) и (c,d) пересекаются строго внутри (без касания концами).
bool segProperlyCross(const Point &a, const Point &b, const Point &c, const Point &d)
{
  return orient2d(a, b, c) * orient2d(a, b, d) < 0 && orient2d(c, d, a) * orient2d(c, d, b) < 0;
}

// d строго внутри окружности через (a,b,c), нормировано по ориентации тройки.
bool strictlyInCircle(const Point &a, const Point &b, const Point &c, const Point &d)
{
  const int o = orient2d(a, b, c);
  if (o == 0)
  {
    return false;
  }
  const int ic = inCircle(a, b, c, d);
  return (o > 0) ? (ic > 0) : (ic < 0);
}

// p строго между коллинеарными a и b (вершина лежит на отрезке-ограничении -> дробление).
bool strictlyBetween(const Point &a, const Point &b, const Point &p)
{
  if (orient2d(a, b, p) != 0)
  {
    return false;
  }
  if (a.x != b.x)
  {
    return std::min(a.x, b.x) < p.x && p.x < std::max(a.x, b.x);
  }
  return std::min(a.y, b.y) < p.y && p.y < std::max(a.y, b.y);
}

// Отрезок (vi,vj) строго пересекает какое-либо уже зафиксированное (constrained) ребро?
bool crossesLocked(const std::vector<Point> &P, int vi, int vj, const std::set<std::pair<int, int>> &locked)
{
  for (const auto &e : locked)
  {
    if (segProperlyCross(P[vi], P[vj], P[e.first], P[e.second]))
    {
      return true;
    }
  }
  return false;
}

struct Entry
{
  int tri = -1;
  int left = -1;
  int right = -1;
  int split = -1;
};

// Классифицировать инцидентный vi треугольник t: split-вершина на отрезке, либо вход
// (tri/left/right). tri<0 && split<0 -> не тот треугольник.
Entry classifyIncident(const Triangle &t, int triIndex, const std::vector<Point> &P, int vi, int vj)
{
  Entry en;
  const std::array<int, 2> o = otherTwo(t, vi);
  if (strictlyBetween(P[vi], P[vj], P[o[0]]))
  {
    en.split = o[0];
    return en;
  }
  if (strictlyBetween(P[vi], P[vj], P[o[1]]))
  {
    en.split = o[1];
    return en;
  }
  if (segProperlyCross(P[vi], P[vj], P[o[0]], P[o[1]]))
  {
    en.tri = triIndex;
    const bool leftFirst = orient2d(P[vi], P[vj], P[o[0]]) > 0;
    en.left = leftFirst ? o[0] : o[1];
    en.right = leftFirst ? o[1] : o[0];
  }
  return en;
}

// Треугольник при vi, через противоположное ребро которого выходит (vi,vj).
Entry findEntry(const std::vector<Triangle> &tris, const std::vector<Point> &P, int vi, int vj)
{
  for (int ti = 0; ti < static_cast<int>(tris.size()); ++ti)
  {
    const Triangle &t = tris[static_cast<std::size_t>(ti)];
    if (t.a != vi && t.b != vi && t.c != vi)
    {
      continue;
    }
    const Entry en = classifyIncident(t, ti, P, vi, vj);
    if (en.tri >= 0 || en.split >= 0)
    {
      return en;
    }
  }
  return Entry{};
}

struct Strip
{
  std::vector<int> crossed;
  std::vector<int> left;
  std::vector<int> right;
  int split = -1;
};

// Продолжить полосу от текущего ребра (last left/right) до vj. Текущие pl/pr/cur — это
// back() цепочек left/right/crossed, поэтому отдельного состояния не нужно.
void walkStrip(const std::vector<Triangle> &tris, const std::vector<Point> &P, int vi, int vj, Strip &s)
{
  const EdgeMap m = buildEdgeMap(tris);
  while (true)
  {
    const int pl = s.left.back();
    const int pr = s.right.back();
    const int nti = neighborAcross(m, pl, pr, s.crossed.back());
    s.crossed.push_back(nti);
    const int r = triApex(tris[static_cast<std::size_t>(nti)], pl, pr);
    if (r == vj)
    {
      return;
    }
    const int side = orient2d(P[vi], P[vj], P[r]);
    if (side == 0)
    {
      s.split = r;
      return;
    }
    (side > 0 ? s.left : s.right).push_back(r);
  }
}

// Полоса треугольников, пересечённых (vi,vj), и две цепочки граничных вершин (лево/право).
Strip collectStrip(const std::vector<Triangle> &tris, const std::vector<Point> &P, int vi, int vj)
{
  Strip s;
  const Entry en = findEntry(tris, P, vi, vj);
  if (en.split >= 0)
  {
    s.split = en.split;
    return s;
  }
  s.crossed.push_back(en.tri);
  s.left.push_back(en.left);
  s.right.push_back(en.right);
  walkStrip(tris, P, vi, vj, s);
  return s;
}

// Триангуляция псевдополигона poly=[a, ..., b] по критерию Делоне (Anglada): выбрать вершину
// с пустой описанной окружностью, выпустить треугольник, рекурсивно — две подцепочки.
void retriangulate(const std::vector<Point> &P, const std::vector<int> &poly, std::vector<Triangle> &out)
{
  if (poly.size() < 3)
  {
    return;
  }
  const int a = poly.front();
  const int b = poly.back();
  std::size_t best = 1;
  for (std::size_t k = 2; k + 1 < poly.size(); ++k)
  {
    if (strictlyInCircle(P[a], P[b], P[poly[best]], P[poly[k]]))
    {
      best = k;
    }
  }
  out.push_back(makeCcw(P, a, poly[best], b));
  retriangulate(P, std::vector<int>(poly.begin(), poly.begin() + static_cast<std::ptrdiff_t>(best) + 1), out);
  retriangulate(P, std::vector<int>(poly.begin() + static_cast<std::ptrdiff_t>(best), poly.end()), out);
}

std::vector<int> chainPoly(int vi, const std::vector<int> &mid, int vj)
{
  std::vector<int> poly;
  poly.push_back(vi);
  poly.insert(poly.end(), mid.begin(), mid.end());
  poly.push_back(vj);
  return poly;
}

// Удалить пересечённую полосу и ре-триангулировать обе псевдополигональные стороны.
void rebuildCavity(std::vector<Triangle> &tris, const std::vector<Point> &P, const Strip &s, int u, int v)
{
  std::vector<bool> removed(tris.size(), false);
  for (const int ti : s.crossed)
  {
    removed[static_cast<std::size_t>(ti)] = true;
  }
  std::vector<Triangle> kept;
  for (std::size_t i = 0; i < tris.size(); ++i)
  {
    if (!removed[i])
    {
      kept.push_back(tris[i]);
    }
  }
  retriangulate(P, chainPoly(u, s.left, v), kept);
  retriangulate(P, chainPoly(u, s.right, v), kept);
  tris = kept;
}

// Вставить ограничение c: дробит на коллинеарной вершине; иначе перестраивает полость.
// produced собирает фактические constrained-рёбра (после возможного дробления).
void insertConstraintEdge(std::vector<Triangle> &tris, const std::vector<Point> &P, const ConstraintSegment &c,
                          std::vector<ConstraintSegment> &produced)
{
  if (isMeshEdge(tris, c.u, c.v))
  {
    produced.push_back(c);
    return;
  }
  const Strip s = collectStrip(tris, P, c.u, c.v);
  if (s.split >= 0)
  {
    insertConstraintEdge(tris, P, ConstraintSegment{c.u, s.split, c.wall}, produced);
    insertConstraintEdge(tris, P, ConstraintSegment{s.split, c.v, c.wall}, produced);
    return;
  }
  rebuildCavity(tris, P, s, c.u, c.v);
  produced.push_back(c);
}

} // namespace

Triangulation delaunay(const std::vector<Point> &points)
{
  Triangulation tri;
  tri.vertices = points;
  if (points.size() < 3)
  {
    return tri;
  }
  const int s0 = addSuperTriangle(tri.vertices);
  std::vector<Triangle> tris = {makeCcw(tri.vertices, s0, s0 + 1, s0 + 2)};
  for (int ip = 0; ip < static_cast<int>(points.size()); ++ip)
  {
    insertPoint(tris, tri.vertices, ip);
  }
  for (const Triangle &t : tris)
  {
    if (t.a < s0 && t.b < s0 && t.c < s0)
    {
      tri.triangles.push_back(t);
    }
  }
  tri.vertices.resize(static_cast<std::size_t>(s0));
  return tri;
}

ConstrainedTriangulation delaunayConstrained(const std::vector<Point> &points,
                                             const std::vector<ConstraintSegment> &constraints)
{
  ConstrainedTriangulation out;
  out.mesh = delaunay(points);
  if (out.mesh.triangles.empty())
  {
    return out;
  }
  std::set<std::pair<int, int>> locked;
  for (const ConstraintSegment &c : constraints)
  {
    if (crossesLocked(out.mesh.vertices, c.u, c.v, locked))
    {
      throw std::runtime_error("delaunayConstrained: crossing constraints unsupported (v1, single chart)");
    }
    std::vector<ConstraintSegment> pieces;
    insertConstraintEdge(out.mesh.triangles, out.mesh.vertices, c, pieces);
    for (const ConstraintSegment &p : pieces)
    {
      locked.insert(edgeKey(p.u, p.v));
      out.constrained.push_back(p);
    }
  }
  return out;
}

} // namespace leadline
