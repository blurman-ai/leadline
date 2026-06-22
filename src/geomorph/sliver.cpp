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
// --- 077: единый кластер-рефайнмент depth-spanning щепок -------------------------------------------------

namespace
{

// Контекст одного прохода кластер-рефайнмента: занятые позиции, дроблёные constraint-индексы, margin.
struct ClusterCtx
{
  std::set<std::pair<std::int64_t, std::int64_t>> occ;
  std::set<int> splitDone;
};

constexpr double kSpanEps = 1e-3; // перепад глубин вершин грани > kSpanEps ⇒ depth-spanning (не плоская)

// Перепад глубин вершин грани t (max−min по in.depth). >0 ⇒ есть градиент (depth-spanning).
double triDepthSpan(const Triangle &t, const CdtInput &in)
{
  const double da = in.depth[static_cast<std::size_t>(t.a)];
  const double db = in.depth[static_cast<std::size_t>(t.b)];
  const double dc = in.depth[static_cast<std::size_t>(t.c)];
  return std::max({da, db, dc}) - std::min({da, db, dc});
}

bool isSpanningSliver(const Triangle &t, const Triangulation &mesh, const CdtInput &in, double minAngleDeg)
{
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  return minAngle(a, b, c) < minAngleDeg && triDepthSpan(t, in) > kSpanEps;
}

// Индекс вершины грани с НАИМЕНЬШИМ углом — острый «кончик» щепки.
int minAngleVertex(const Triangle &t, const Triangulation &mesh)
{
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  const double aa = angleAt(a, b, c);
  const double ab = angleAt(b, c, a);
  const double ac = angleAt(c, a, b);
  if (aa <= ab && aa <= ac)
  {
    return t.a;
  }
  return (ab <= ac) ? t.b : t.c;
}

// Маска: вершина — конец какого-либо КОНСТРЕЙНД-ребра (контур/стена) ⇒ «на фиксированном ребре».
std::vector<bool> fixedVertexMask(const CdtInput &in, std::size_t nv)
{
  std::vector<bool> mask(nv, false);
  for (const ConstraintSegment &c : in.constraints)
  {
    mask[static_cast<std::size_t>(c.u)] = true;
    mask[static_cast<std::size_t>(c.v)] = true;
  }
  return mask;
}

// Вершина → индексы инцидентных DEPTH-SPANNING щепок, где вершина — АПЕКС (острый min-угол кончик) щепки.
// Владелец у щепки ровно один (её апекс) → один центр на фэн, без тройной обработки (по разу с каждой вершины).
// ПРАВИЛО АВТОРА: апекс на фиксированном ребре ⇒ прижата к контуру, оставляем в покое (без bloat-каскада).
std::vector<std::vector<int>> spanningSliverIncidence(const Triangulation &mesh, const CdtInput &in,
                                                      const std::vector<bool> &fixedVert, double minAngleDeg)
{
  std::vector<std::vector<int>> inc(mesh.vertices.size());
  for (int t = 0; t < static_cast<int>(mesh.triangles.size()); ++t)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!isSpanningSliver(tr, mesh, in, minAngleDeg))
    {
      continue;
    }
    const int apex = minAngleVertex(tr, mesh);
    if (fixedVert[static_cast<std::size_t>(apex)])
    {
      continue; // острый кончик на контуре/стене → не трогаем
    }
    inc[static_cast<std::size_t>(apex)].push_back(t); // владелец = апекс, ровно один
  }
  return inc;
}

// Направление-биссектриса от вершины-апекса v внутрь грани tr (угол в [0,360) градусов). Для углового
// упорядочивания инцидентных щепок: смежные по углу веера группируются, разнесённые — режутся.
double apexAngleDeg(const Triangulation &mesh, int v, const Triangle &tr)
{
  const Point &p = mesh.vertices[static_cast<std::size_t>(v)];
  std::int64_t sx = 0;
  std::int64_t sy = 0;
  for (const int w : {tr.a, tr.b, tr.c})
  {
    if (w == v)
    {
      continue;
    }
    sx += mesh.vertices[static_cast<std::size_t>(w)].x - p.x;
    sy += mesh.vertices[static_cast<std::size_t>(w)].y - p.y;
  }
  const double ang = std::atan2(static_cast<double>(sy), static_cast<double>(sx)) * 180.0 / kPi;
  return ang < 0.0 ? ang + 360.0 : ang;
}

// Кластеры инцидентных вершине v щепок: упорядочить по апекс-углу, резать там, где разрыв > maxSpanDeg.
// Каждый кластер — смежная по углу группа (веер); большой угловой разрыв ⇒ отдельные кластеры (одиночки).
std::vector<std::vector<int>> angularClusters(const Triangulation &mesh, int v, const std::vector<int> &tris,
                                              double maxSpanDeg)
{
  std::vector<std::pair<double, int>> byAngle;
  byAngle.reserve(tris.size());
  for (const int t : tris)
  {
    byAngle.emplace_back(apexAngleDeg(mesh, v, mesh.triangles[static_cast<std::size_t>(t)]), t);
  }
  std::sort(byAngle.begin(), byAngle.end());
  std::vector<std::vector<int>> out;
  for (std::size_t i = 0; i < byAngle.size(); ++i)
  {
    if (i == 0 || byAngle[i].first - byAngle[i - 1].first > maxSpanDeg)
    {
      out.emplace_back();
    }
    out.back().push_back(byAngle[i].second);
  }
  return out;
}

// Уникальные вершины кластера щепок.
std::set<int> clusterVerts(const Triangulation &mesh, const std::vector<int> &tris)
{
  std::set<int> verts;
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    verts.insert({tr.a, tr.b, tr.c});
  }
  return verts;
}

// Circumcenter грани в double, округлённый на ближайший целый грид (snap ≤√2/2 < 1 клетки, v2-relax).
// Для одиночной (N=1) щепки: центроид лёг бы на длинное ребро, circumcenter равноудалён от 3 вершин.
std::optional<Point> circumcenterSnapped(const Point &a, const Point &b, const Point &c)
{
  const double ax = static_cast<double>(a.x);
  const double ay = static_cast<double>(a.y);
  const double bx = static_cast<double>(b.x);
  const double by = static_cast<double>(b.y);
  const double cx = static_cast<double>(c.x);
  const double cy = static_cast<double>(c.y);
  const double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
  if (std::fabs(d) < 1e-9)
  {
    return std::nullopt; // вырожденная грань
  }
  const double a2 = ax * ax + ay * ay;
  const double b2 = bx * bx + by * by;
  const double c2 = cx * cx + cy * cy;
  const double ux = (a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by)) / d;
  const double uy = (a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax)) / d;
  return Point{static_cast<std::int64_t>(std::llround(ux)), static_cast<std::int64_t>(std::llround(uy))};
}

constexpr double kOffCenter = 1.5; // прокси «локальный масштаб × k» (наш, JOURNEY §46)

// Середина САМОГО КОРОТКОГО ребра грани + длина САМОГО ДЛИННОГО (локальный масштаб L для off-center).
std::pair<Point, double> shortMidLongLen(const Point &a, const Point &b, const Point &c)
{
  const std::array<std::pair<Point, Point>, 3> e = {{{a, b}, {b, c}, {c, a}}};
  double shortLen = 1e300;
  double maxLen = 0.0;
  Point mid{};
  for (const std::pair<Point, Point> &pr : e)
  {
    const double len =
        std::hypot(static_cast<double>(pr.first.x - pr.second.x), static_cast<double>(pr.first.y - pr.second.y));
    maxLen = std::max(maxLen, len);
    if (len < shortLen)
    {
      shortLen = len;
      mid = Point{(pr.first.x + pr.second.x) / 2, (pr.first.y + pr.second.y) / 2};
    }
  }
  return {mid, maxLen};
}

// off-center (Üngör 2009, DECISIONS): circumcenter, ПРИЖАТЫЙ к локальному масштабу L (длина длинного ребра
// ≈ контурный шаг). Точку двигаем по лучу mid(коротк.ребро)→cc, НЕ дальше k·L → ребро короче локального
// шага не возникает → нет каскада новых фанов. Снап на грид. Прокси L×k — наш (JOURNEY §46).
std::optional<Point> offCenterSnapped(const Point &a, const Point &b, const Point &c, double k)
{
  const std::optional<Point> cc = circumcenterSnapped(a, b, c);
  if (!cc)
  {
    return std::nullopt;
  }
  const std::pair<Point, double> sm = shortMidLongLen(a, b, c);
  const double dx = static_cast<double>(cc->x - sm.first.x);
  const double dy = static_cast<double>(cc->y - sm.first.y);
  const double dist = std::hypot(dx, dy);
  if (dist < 1.0 || sm.second <= 0.0)
  {
    return cc;
  }
  const double t = std::min(1.0, k * sm.second / dist);
  return Point{static_cast<std::int64_t>(std::llround(static_cast<double>(sm.first.x) + t * dx)),
               static_cast<std::int64_t>(std::llround(static_cast<double>(sm.first.y) + t * dy))};
}

} // namespace

namespace
{

// Z поверхности в точке p (барицентрия по грани t), ЗАЖАТАЯ в [min,max] глубин вершин грани (bracket-инвариант:
// 12 не выходит из 10–15). Источник клампа: интерполяция внутри грани и так в диапазоне, кламп — страховка.
double bracketZ(const Triangle &t, const Triangulation &mesh, const CdtInput &in, const Point &p)
{
  const std::array<double, 3> w = baryWeights(t, mesh, p);
  const double da = in.depth[static_cast<std::size_t>(t.a)];
  const double db = in.depth[static_cast<std::size_t>(t.b)];
  const double dc = in.depth[static_cast<std::size_t>(t.c)];
  const double z = w[0] * da + w[1] * db + w[2] * dc;
  return std::min(std::max(z, std::min({da, db, dc})), std::max({da, db, dc}));
}

// Encroachment (Ruppert): попадает ли p в диаметральный круг отрезка (s,e)? Точка внутри ⇔ угол при p тупой
// ⇔ dot(s−p, e−p) < 0. На грани круга (=0) считаем encroached (консервативно). Целочисленно (точно).
bool encroaches(const Point &s, const Point &e, const Point &p)
{
  const std::int64_t dx1 = s.x - p.x;
  const std::int64_t dy1 = s.y - p.y;
  const std::int64_t dx2 = e.x - p.x;
  const std::int64_t dy2 = e.y - p.y;
  return static_cast<__int128>(dx1) * dx2 + static_cast<__int128>(dy1) * dy2 <= 0;
}

// Первый КОНСТРЕЙНД-субсегмент, чей диаметральный круг накрывает p (encroached). −1 ⇒ ни один.
// Обход по индексам (детерминизм). Концы субсегмента — из in.nodes (= mesh.vertices по индексам).
int encroachedConstraint(const CdtInput &in, const Point &p)
{
  for (int i = 0; i < static_cast<int>(in.constraints.size()); ++i)
  {
    const ConstraintSegment &cs = in.constraints[static_cast<std::size_t>(i)];
    if (encroaches(in.nodes[static_cast<std::size_t>(cs.u)], in.nodes[static_cast<std::size_t>(cs.v)], p))
    {
      return i;
    }
  }
  return -1;
}

// Грань кластера, содержащая p И не прижатая к своему констрейнд-ребру (margin). Иначе −1.
int containingFace(const Triangulation &mesh, const std::vector<int> &tris,
                   const std::map<std::pair<int, int>, int> &cmap, const Point &p, double margin)
{
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!inTri(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
               mesh.vertices[static_cast<std::size_t>(tr.c)], p))
    {
      continue;
    }
    if (nearConstraint(tr, cmap, baryWeights(tr, mesh, p), margin))
    {
      return -1; // прижата к фикс. ребру → не вставляем
    }
    return t;
  }
  return -1;
}

// Грань ВСЕГО меша, содержащая p и не прижатая к констрейнду (margin). Для N=1 circumcenter уходит ЗА тонкую
// грань (Ruppert) — ищем фат-грань, куда он лёг. Обход по индексам (детерминизм). −1 ⇒ не нашли/прижато.
int containingFaceGlobal(const Triangulation &mesh, const std::map<std::pair<int, int>, int> &cmap, const Point &p,
                         double margin)
{
  for (int t = 0; t < static_cast<int>(mesh.triangles.size()); ++t)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!inTri(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
               mesh.vertices[static_cast<std::size_t>(tr.c)], p))
    {
      continue;
    }
    return nearConstraint(tr, cmap, baryWeights(tr, mesh, p), margin) ? -1 : t;
  }
  return -1;
}

// Грань под центр кластера: для веера (N≥2) — внутри самого кластера; для одиночки (N=1, circumcenter за
// тонкой гранью) — по всему мешу. Разделение сохраняет дешевизну веера и находит фат-грань одиночки.
int faceForCenter(const Triangulation &mesh, const std::vector<int> &cluster,
                  const std::map<std::pair<int, int>, int> &cmap, const Point &p, double margin)
{
  if (cluster.size() >= 2)
  {
    return containingFace(mesh, cluster, cmap, p, margin);
  }
  return containingFaceGlobal(mesh, cmap, p, margin);
}

// Кандидат-центр кластера: центроид вершин при N≥2; circumcenter+snap единственной грани при N=1.
std::optional<Point> clusterCenter(const Triangulation &mesh, const std::vector<int> &tris)
{
  if (tris.size() >= 2)
  {
    const std::set<int> verts = clusterVerts(mesh, tris);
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
  const Triangle &tr = mesh.triangles[static_cast<std::size_t>(tris.front())];
  return offCenterSnapped(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
                          mesh.vertices[static_cast<std::size_t>(tr.c)], kOffCenter);
}

// Добавить целый узел p с bracket-Z (z посчитан в вызывающем по грани) если позиция свободна. true ⇒ вставлено.
bool addCenterNode(CdtInput &out, std::set<std::pair<std::int64_t, std::int64_t>> &occ, const Point &p, double z)
{
  if (!occ.insert({p.x, p.y}).second)
  {
    return false;
  }
  out.nodes.push_back(p);
  out.depth.push_back(z);
  out.wallNode.push_back(false);
  return true;
}

} // namespace

int spanningSliverCount(const Triangulation &mesh, const CdtInput &in, double minAngleDeg)
{
  int n = 0;
  for (const Triangle &t : mesh.triangles)
  {
    n += isSpanningSliver(t, mesh, in, minAngleDeg) ? 1 : 0;
  }
  return n;
}

namespace
{

// Неизменяемый вид на меш/вход/констрейнд-карту/margin одного прохода — чтобы не таскать 3-4 const-аргумента.
struct RefineView
{
  const Triangulation &mesh;
  const CdtInput &in;
  const std::map<std::pair<int, int>, int> &cmap;
  double margin;
};

// Реакция на один кластер: вставить центр (центроид/circumcenter) ЛИБО при encroachment дробить субсегмент.
void processCluster(CdtInput &out, const RefineView &rv, const std::vector<int> &cluster, ClusterCtx &ctx)
{
  const std::optional<Point> p = clusterCenter(rv.mesh, cluster);
  if (!p)
  {
    return;
  }
  if (encroachedConstraint(rv.in, *p) >= 0)
  {
    return; // ЭКСПЕРИМЕНТ: НЕ дробим контур на encroachment (не сыплем точки на контур) → проверяем bloat
  }
  const int face = faceForCenter(rv.mesh, cluster, rv.cmap, *p, rv.margin);
  if (face >= 0)
  {
    addCenterNode(out, ctx.occ, *p, bracketZ(rv.mesh.triangles[static_cast<std::size_t>(face)], rv.mesh, rv.in, *p));
  }
}

} // namespace

CdtInput refineSliverClusters(const CdtInput &in, const Triangulation &mesh, double minAngleDeg, double maxSpanDeg,
                              double kMargin)
{
  const std::vector<bool> fixedVert = fixedVertexMask(in, mesh.vertices.size());
  const std::vector<std::vector<int>> inc = spanningSliverIncidence(mesh, in, fixedVert, minAngleDeg);
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  const RefineView rv{mesh, in, cmap, kMargin};
  ClusterCtx ctx;
  for (const Point &p : in.nodes)
  {
    ctx.occ.insert({p.x, p.y});
  }
  CdtInput out = in;
  for (std::size_t v = 0; v < inc.size(); ++v)
  {
    if (inc[v].empty())
    {
      continue;
    }
    for (const std::vector<int> &cluster : angularClusters(mesh, static_cast<int>(v), inc[v], maxSpanDeg))
    {
      processCluster(out, rv, cluster, ctx);
    }
  }
  return out;
}

CdtInput refineSliverClustersIter(const CdtInput &in, double minAngleDeg, double maxSpanDeg, double kMargin,
                                  int maxPasses)
{
  CdtInput cur = in;
  for (int pass = 0; pass < maxPasses; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    CdtInput next = refineSliverClusters(cur, ct.mesh, minAngleDeg, maxSpanDeg, kMargin);
    if (next.nodes.size() == cur.nodes.size() && next.constraints.size() == cur.constraints.size())
    {
      break; // фикс-точка: ни центров, ни сплитов
    }
    cur = std::move(next);
  }
  return cur;
}

} // namespace leadline
