#include "cdt.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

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
  for (const ConstraintSegment &c : constraints)
  {
    if (!isMeshEdge(out.mesh.triangles, c.u, c.v))
    {
      throw std::logic_error("delaunayConstrained: crossing-constraint insertion not yet implemented");
    }
    out.constrained.push_back(c);
  }
  return out;
}

} // namespace leadline
