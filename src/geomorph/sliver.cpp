#include "geomorph/sliver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "predicates.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

// Угол при вершине a между рёбрами a→b и a→c (градусы), через atan2(|cross|, dot) — устойчив к тупым углам.
double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x);
  const double uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x);
  const double vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

double minAngle(const Point &a, const Point &b, const Point &c)
{
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

double len2(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return dx * dx + dy * dy;
}

// Середина самого длинного ребра грани (целочисленная).
Point longestEdgeMid(const Point &a, const Point &b, const Point &c)
{
  const double ab = len2(a, b);
  const double bc = len2(b, c);
  const double ca = len2(c, a);
  const Point &p = (ab >= bc && ab >= ca) ? a : (bc >= ca ? b : c);
  const Point &q = (ab >= bc && ab >= ca) ? b : (bc >= ca ? c : a);
  return Point{(p.x + q.x) / 2, (p.y + q.y) / 2};
}

// Индексы вершин самого длинного ребра грани.
std::pair<int, int> longestEdgeIdx(const Triangle &t, const std::vector<Point> &v)
{
  const double ab = len2(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]);
  const double bc = len2(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]);
  const double ca = len2(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)]);
  if (ab >= bc && ab >= ca)
  {
    return {t.a, t.b};
  }
  return (bc >= ca) ? std::pair<int, int>{t.b, t.c} : std::pair<int, int>{t.c, t.a};
}

// Разбить constraint ci пополам: новый узел-середина (Z = средняя глубина концов), (p,q) → (p,m),(m,q).
void splitConstraint(CdtInput &out, int ci, int p, int q)
{
  const std::size_t pu = static_cast<std::size_t>(p);
  const std::size_t qu = static_cast<std::size_t>(q);
  const Point m{(out.nodes[pu].x + out.nodes[qu].x) / 2, (out.nodes[pu].y + out.nodes[qu].y) / 2};
  const int mi = static_cast<int>(out.nodes.size());
  out.nodes.push_back(m);
  out.depth.push_back((out.depth[pu] + out.depth[qu]) / 2.0);
  out.wallNode.push_back(false);
  const bool w = out.constraints[static_cast<std::size_t>(ci)].wall;
  out.constraints[static_cast<std::size_t>(ci)] = ConstraintSegment{p, mi, w};
  out.constraints.push_back(ConstraintSegment{mi, q, w});
}

} // namespace

std::vector<Point> sliverSteiner(const Triangulation &mesh, double minAngleDeg)
{
  std::set<std::pair<std::int64_t, std::int64_t>> seen;
  std::vector<Point> out;
  for (const Triangle &t : mesh.triangles)
  {
    const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
    if (minAngle(a, b, c) >= minAngleDeg)
    {
      continue;
    }
    const Point m = longestEdgeMid(a, b, c);
    if (seen.insert({m.x, m.y}).second)
    {
      out.push_back(m);
    }
  }
  return out;
}

int sliverCount(const Triangulation &mesh, double minAngleDeg)
{
  int n = 0;
  for (const Triangle &t : mesh.triangles)
  {
    n += minAngle(mesh.vertices[static_cast<std::size_t>(t.a)], mesh.vertices[static_cast<std::size_t>(t.b)],
                  mesh.vertices[static_cast<std::size_t>(t.c)]) < minAngleDeg
             ? 1
             : 0;
  }
  return n;
}

std::map<std::pair<int, int>, int> buildConstraintMap(const std::vector<ConstraintSegment> &cs)
{
  std::map<std::pair<int, int>, int> m; // (min,max индекс) → индекс constraint
  for (int i = 0; i < static_cast<int>(cs.size()); ++i)
  {
    m[{std::min(cs[static_cast<std::size_t>(i)].u, cs[static_cast<std::size_t>(i)].v),
       std::max(cs[static_cast<std::size_t>(i)].u, cs[static_cast<std::size_t>(i)].v)}] = i;
  }
  return m;
}

CdtInput refineSliverConstraints(const CdtInput &in, const Triangulation &mesh, double minAngleDeg)
{
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  CdtInput out = in;
  std::set<std::pair<int, int>> done;
  for (const Triangle &t : mesh.triangles)
  {
    const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
    if (minAngle(a, b, c) >= minAngleDeg)
    {
      continue;
    }
    const std::pair<int, int> e = longestEdgeIdx(t, mesh.vertices);
    const std::pair<int, int> key{std::min(e.first, e.second), std::max(e.first, e.second)};
    const auto it = cmap.find(key);
    if (it == cmap.end() || done.count(key) > 0 || out.constraints[static_cast<std::size_t>(it->second)].wall)
    {
      continue; // не контурное / уже разбито / стена
    }
    done.insert(key);
    splitConstraint(out, it->second, e.first, e.second);
  }
  return out;
}

// Добавить плавающий узел-середину ребра (p,q), если позиция свободна. Z — заглушка (среднее концов).
void addFloatingMid(CdtInput &out, std::set<std::pair<std::int64_t, std::int64_t>> &occupied, const CdtInput &in, int p,
                    int q)
{
  const std::size_t pu = static_cast<std::size_t>(p);
  const std::size_t qu = static_cast<std::size_t>(q);
  const Point m{(in.nodes[pu].x + in.nodes[qu].x) / 2, (in.nodes[pu].y + in.nodes[qu].y) / 2};
  if (occupied.insert({m.x, m.y}).second)
  {
    out.nodes.push_back(m);
    out.depth.push_back((in.depth[pu] + in.depth[qu]) / 2.0); // floating-заглушка (Z из геоморфолинии — позже)
    out.wallNode.push_back(false);
  }
}

CdtInput refineSliversInterior(const CdtInput &in, const Triangulation &mesh, double minAngleDeg)
{
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  std::set<std::pair<std::int64_t, std::int64_t>> occupied;
  for (const Point &p : in.nodes)
  {
    occupied.insert({p.x, p.y});
  }
  CdtInput out = in;
  for (const Triangle &t : mesh.triangles)
  {
    const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
    const std::pair<int, int> e = longestEdgeIdx(t, mesh.vertices);
    if (minAngle(a, b, c) < minAngleDeg && cmap.count({std::min(e.first, e.second), std::max(e.first, e.second)}) == 0)
    {
      addFloatingMid(out, occupied, in, e.first, e.second);
    }
  }
  return out;
}

// Вершина → индексы инцидентных ей граней-щепок.
std::vector<std::vector<int>> sliverIncidence(const Triangulation &mesh, double minAngleDeg)
{
  std::vector<std::vector<int>> inc(mesh.vertices.size());
  for (int t = 0; t < static_cast<int>(mesh.triangles.size()); ++t)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (minAngle(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
                 mesh.vertices[static_cast<std::size_t>(tr.c)]) < minAngleDeg)
    {
      inc[static_cast<std::size_t>(tr.a)].push_back(t);
      inc[static_cast<std::size_t>(tr.b)].push_back(t);
      inc[static_cast<std::size_t>(tr.c)].push_back(t);
    }
  }
  return inc;
}

bool inTri(const Point &a, const Point &b, const Point &c, const Point &p)
{
  const int o1 = orient2d(a, b, p);
  const int o2 = orient2d(b, c, p);
  const int o3 = orient2d(c, a, p);
  return (o1 >= 0 && o2 >= 0 && o3 >= 0) || (o1 <= 0 && o2 <= 0 && o3 <= 0);
}

// Барицентрические веса точки p в грани t (wa,wb,wc; сумма=1). Вес ПРОТИВ ребра ∝ расстоянию до него.
std::array<double, 3> baryWeights(const Triangle &t, const Triangulation &mesh, const Point &p)
{
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  const auto cr = [](const Point &u, const Point &v, const Point &w)
  {
    return static_cast<double>(v.x - u.x) * static_cast<double>(w.y - u.y) -
           static_cast<double>(v.y - u.y) * static_cast<double>(w.x - u.x);
  };
  const double area = cr(a, b, c);
  if (area == 0.0)
  {
    return {1.0 / 3, 1.0 / 3, 1.0 / 3};
  }
  return {cr(p, b, c) / area, cr(a, p, c) / area, cr(a, b, p) / area};
}

// Прижата ли точка (веса w) к КОНСТРЕЙНД-ребру грани t? Вес против ребра < margin = близко (ребро bc↔w[0],
// ca↔w[1], ab↔w[2]). Инвариант автора: НЕ подходить близко к фиксированным рёбрам (зона/Z неустойчивы).
bool nearConstraint(const Triangle &t, const std::map<std::pair<int, int>, int> &cmap, const std::array<double, 3> &w,
                    double margin)
{
  const auto con = [&](int u, int v) { return cmap.count({std::min(u, v), std::max(u, v)}) > 0; };
  return (con(t.b, t.c) && w[0] < margin) || (con(t.c, t.a) && w[1] < margin) || (con(t.a, t.b) && w[2] < margin);
}

// Целочисленный центроид уникальных вершин веера щепок.
Point fanCentroid(const Triangulation &mesh, const std::vector<int> &tris)
{
  std::set<int> verts;
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    verts.insert(tr.a);
    verts.insert(tr.b);
    verts.insert(tr.c);
  }
  std::int64_t sx = 0;
  std::int64_t sy = 0;
  for (const int w : verts)
  {
    sx += mesh.vertices[static_cast<std::size_t>(w)].x;
    sy += mesh.vertices[static_cast<std::size_t>(w)].y;
  }
  const auto n = static_cast<std::int64_t>(verts.size());
  return Point{sx / n, sy / n};
}

// Центр веера: центроид вершин веера, ЕСЛИ он ВНУТРИ грани веера И НЕ прижат к её constrained-ребру.
// Тогда инвариант «не за/близко к фикс. ребру» соблюдён, Z = P1 этой грани (на поверхности). Иначе nullopt.
std::optional<std::pair<Point, double>> fanCenter(const Triangulation &mesh, const CdtInput &in,
                                                  const std::vector<int> &tris,
                                                  const std::map<std::pair<int, int>, int> &cmap, double margin)
{
  const Point ctr = fanCentroid(mesh, tris);
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!inTri(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
               mesh.vertices[static_cast<std::size_t>(tr.c)], ctr))
    {
      continue;
    }
    const std::array<double, 3> w = baryWeights(tr, mesh, ctr);
    if (nearConstraint(tr, cmap, w, margin))
    {
      return std::nullopt; // прижата к фиксированному ребру → не вставляем
    }
    return std::make_pair(ctr, w[0] * in.depth[static_cast<std::size_t>(tr.a)] +
                                   w[1] * in.depth[static_cast<std::size_t>(tr.b)] +
                                   w[2] * in.depth[static_cast<std::size_t>(tr.c)]);
  }
  return std::nullopt;
}

CdtInput refineSliverFans(const CdtInput &in, const Triangulation &mesh, double minAngleDeg, int minSliverTris,
                          double kMargin)
{
  const std::vector<std::vector<int>> inc = sliverIncidence(mesh, minAngleDeg);
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  std::set<std::pair<std::int64_t, std::int64_t>> occupied;
  for (const Point &p : in.nodes)
  {
    occupied.insert({p.x, p.y});
  }
  CdtInput out = in;
  for (std::size_t v = 0; v < inc.size(); ++v)
  {
    if (static_cast<int>(inc[v].size()) < minSliverTris)
    {
      continue; // не «фэн» — мало щепок на вершине
    }
    const std::optional<std::pair<Point, double>> c = fanCenter(mesh, in, inc[v], cmap, kMargin);
    if (c && occupied.insert({c->first.x, c->first.y}).second)
    {
      out.nodes.push_back(c->first);
      out.depth.push_back(c->second); // Z = P1 текущей поверхности в точке (bracket-valid, не выдумано)
      out.wallNode.push_back(false);
    }
  }
  return out;
}

// Итеративный фэн-рефайнмент: каждый проход {refineSliverFans → перестроить CDT} работает на НОВОМ меше
// (после ретриангуляции возникают новые веера). Стоп: достигнут maxPasses ИЛИ узлы не добавились (фикс-точка).
// Перестраивает CDT внутри (нужен delaunayConstrained). Детерминирован. Источник: итеративный Delaunay
// refinement (Ruppert 1995) — grid-safe вариант (центр веера вместо circumcenter, без построенных точек).
CdtInput refineSliverFansIter(const CdtInput &in, double minAngleDeg, int minSliverTris, double kMargin, int maxPasses)
{
  CdtInput cur = in;
  for (int pass = 0; pass < maxPasses; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    CdtInput next = refineSliverFans(cur, ct.mesh, minAngleDeg, minSliverTris, kMargin);
    if (next.nodes.size() == cur.nodes.size())
    {
      break; // фикс-точка: ни одного нового центра не вставлено
    }
    cur = std::move(next);
  }
  return cur;
}

} // namespace leadline
