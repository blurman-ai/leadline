#include "cdt.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <utility>

#include "predicates.h"
#include "profile/profiler.h"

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

std::array<int, 3> verts(const Triangle &t) { return {t.a, t.b, t.c}; }

// k-е ребро треугольника (CCW): сторона, противоположная вершине k = (verts[(k+1)%3], verts[(k+2)%3]).
Edge triEdge(const Triangle &t, int k)
{
  const std::array<int, 3> idx = verts(t);
  return Edge{idx[static_cast<std::size_t>((k + 1) % 3)], idx[static_cast<std::size_t>((k + 2) % 3)]};
}

// Слот ребра (u,v) в треугольнике t (как неориентированного), либо -1.
int edgeSlot(const Triangle &t, int u, int v)
{
  for (int k = 0; k < 3; ++k)
  {
    const Edge e = triEdge(t, k);
    if (sameEdge(e, u, v))
    {
      return k;
    }
  }
  return -1;
}

// Граничное ребро полости: основание (u,v), идущее в новый треугольник (u,v,ip), и внешний сосед.
struct Bound
{
  int u = 0;
  int v = 0;
  int nb = -1;
};

// Инкрементальный Bowyer–Watson с поддержкой смежности треугольников: это и есть структура,
// которой не хватало для walk-based point location (Shewchuk, Triangle). nbr_[t][k] — сосед
// через k-е ребро (противоположное вершине k) или -1 на границе. Локализация точки — jump-and-walk
// (Mücke–Saias–Zhu 1997), полость растёт BFS по соседям (inCircle только у границы полости).
struct Builder
{
  const std::vector<Point> &v;
  std::vector<Triangle> tris_;
  std::vector<std::array<int, 3>> nbr_;
  std::vector<bool> dead_;
  std::vector<int> vertTri_; // вершина -> любой инцидентный живой треугольник (старт walk)
  int lastLive_ = 0; // запасной старт walk, если сэмпл вершин пуст

  explicit Builder(const std::vector<Point> &points) : v(points), vertTri_(points.size(), -1) {}

  int add(const Triangle &t, const std::array<int, 3> &nb)
  {
    const int id = static_cast<int>(tris_.size());
    tris_.push_back(t);
    nbr_.push_back(nb);
    dead_.push_back(false);
    setVertTri(t, id);
    lastLive_ = id;
    return id;
  }

  void setVertTri(const Triangle &t, int id)
  {
    for (const int w : verts(t))
    {
      vertTri_[static_cast<std::size_t>(w)] = id;
    }
  }

  // Переписать у соседа nb ссылку через ребро (u,v) на newT (фиксап смежности после ретриангуляции).
  void relink(int nb, int u, int v, int newT)
  {
    if (nb < 0)
    {
      return;
    }
    nbr_[static_cast<std::size_t>(nb)][static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(nb)], u, v))] =
        newT;
  }

  int sampleStart(int ip) const;
  int walkTo(int start, const Point &p) const;
  int locate(int ip) const;
  std::vector<int> cavity(int start, int ip) const;
  std::vector<Bound> boundary(const std::vector<int> &bad, const std::vector<bool> &inBad) const;
  void linkSpoke(int nt, int w, int ip, std::map<int, int> &seen);
  void insert(int ip);
};

// Старт walk по jump-and-walk (Mücke–Saias–Zhu 1997): детерминированно (без RNG) сэмплируем
// ~n^(1/3) уже вставленных вершин фиксированным шагом и берём треугольник ближайшей к p.
int Builder::sampleStart(int ip) const
{
  const Point p = v[static_cast<std::size_t>(ip)];
  int step = 1;
  while (step * step * step < (ip > 0 ? ip : 1))
  {
    ++step;
  }
  int t = -1;
  std::int64_t best = -1;
  for (int s = 0; s < ip; s += step)
  {
    const int cand = vertTri_[static_cast<std::size_t>(s)];
    if (cand < 0)
    {
      continue;
    }
    const std::int64_t dx = v[static_cast<std::size_t>(s)].x - p.x;
    const std::int64_t dy = v[static_cast<std::size_t>(s)].y - p.y;
    const std::int64_t d = dx * dx + dy * dy;
    if (best < 0 || d < best)
    {
      best = d;
      t = cand;
    }
  }
  return t < 0 ? lastLive_ : t;
}

// Lawson-walk: пока точка p лежит «за» каким-то ребром (orient2d<0), шагаем к соседу через него;
// остановка — когда ни за одно ребро не вышли -> p внутри (либо на ребре/границе). Предикат точный.
int Builder::walkTo(int start, const Point &p) const
{
  int t = start;
  for (;;)
  {
    int next = -1;
    for (int k = 0; k < 3; ++k)
    {
      const Edge e = triEdge(tris_[static_cast<std::size_t>(t)], k);
      if (orient2d(v[static_cast<std::size_t>(e.u)], v[static_cast<std::size_t>(e.v)], p) < 0)
      {
        next = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
        break;
      }
    }
    if (next < 0)
    {
      return t;
    }
    t = next;
  }
}

int Builder::locate(int ip) const { return walkTo(sampleStart(ip), v[static_cast<std::size_t>(ip)]); }

// Полость Боуэра–Уотсона вокруг ip: BFS от start по соседям, inCircle тестируется только у
// границы растущей полости (а не по всем треугольникам — в этом и есть переход O(n²)->локально).
std::vector<int> Builder::cavity(int start, int ip) const
{
  std::vector<int> bad = {start};
  std::vector<bool> inBad(tris_.size(), false);
  inBad[static_cast<std::size_t>(start)] = true;
  for (std::size_t qi = 0; qi < bad.size(); ++qi)
  {
    const int t = bad[qi];
    for (int k = 0; k < 3; ++k)
    {
      const int nb = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
      if (nb < 0 || inBad[static_cast<std::size_t>(nb)])
      {
        continue;
      }
      if (inCircumcircle(v, tris_[static_cast<std::size_t>(nb)], ip))
      {
        inBad[static_cast<std::size_t>(nb)] = true;
        bad.push_back(nb);
      }
    }
  }
  return bad;
}

// Граница полости bad = рёбра, чей сосед вне полости; в порядке (u,v) как в исходном треугольнике
// (CCW), чтобы (u,v,ip) был CCW «снаружи внутрь».
std::vector<Bound> Builder::boundary(const std::vector<int> &bad, const std::vector<bool> &inBad) const
{
  std::vector<Bound> out;
  for (const int t : bad)
  {
    for (int k = 0; k < 3; ++k)
    {
      const int nb = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
      if (nb >= 0 && inBad[static_cast<std::size_t>(nb)])
      {
        continue;
      }
      const Edge e = triEdge(tris_[static_cast<std::size_t>(t)], k);
      out.push_back(Bound{e.u, e.v, nb});
    }
  }
  return out;
}

// Сшить спицы (ip,w): каждая вершина основания w делится ровно двумя новыми треугольниками.
// seen[w] помнит первый — связываем его с текущим nt через общее ребро (ip,w).
void Builder::linkSpoke(int nt, int w, int ip, std::map<int, int> &seen)
{
  const auto it = seen.find(w);
  if (it == seen.end())
  {
    seen.emplace(w, nt);
    return;
  }
  const int other = it->second;
  nbr_[static_cast<std::size_t>(nt)][static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(nt)], ip, w))] =
      other;
  nbr_[static_cast<std::size_t>(other)]
      [static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(other)], ip, w))] = nt;
}

// Вставить вершину ip: локализовать, вырезать полость, заполнить веером (u,v,ip) по её границе,
// восстановить смежность (внешний сосед через основание + спицы (ip,w) между соседними веер-треуг.).
void Builder::insert(int ip)
{
  const std::vector<int> bad = cavity(locate(ip), ip);
  std::vector<bool> inBad(tris_.size(), false);
  for (const int t : bad)
  {
    inBad[static_cast<std::size_t>(t)] = true;
    dead_[static_cast<std::size_t>(t)] = true;
  }
  const std::vector<Bound> bnd = boundary(bad, inBad);
  std::map<int, int> seen;
  for (const Bound &b : bnd)
  {
    const int nt = add(makeCcw(v, b.u, b.v, ip), {-1, -1, -1});
    relink(b.nb, b.u, b.v, nt);
    nbr_[static_cast<std::size_t>(nt)]
        [static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(nt)], b.u, b.v))] = b.nb;
    linkSpoke(nt, b.u, ip, seen);
    linkSpoke(nt, b.v, ip, seen);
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

// Упаковка неориентированного ребра в int64 (min<<32|max) — ключ edgeMap для O(1)-смежности.
std::int64_t packEdge(int u, int v)
{
  const std::int64_t lo = std::min(u, v);
  const std::int64_t hi = std::max(u, v);
  return (lo << 32) | hi;
}

// --- Вставка constrained-рёбер (Anglada; см. DECISIONS 2026-06-20). Концы — существующие
// вершины, новых точек не вводим. Пересекающиеся ограничения детектируются заранее (crossesLocked).

std::pair<int, int> edgeKey(int u, int v) { return {std::min(u, v), std::max(u, v)}; }

// Неориентированное ребро -> индексы инцидентных треугольников (внутреннее ребро — ровно 2).
// unordered_map (не std::map): на реальном чарте strip-walk строит эту карту над всей сеткой
// сотни раз, и red-black-tree давал секунды лишнего времени на вставках/балансировке.
struct EdgeTris
{
  std::array<int, 2> t = {-1, -1};
};
using EdgeMap = std::unordered_map<std::int64_t, EdgeTris>;

void addIncidence(EdgeMap &m, int u, int v, int ti)
{
  EdgeTris &et = m[packEdge(u, v)];
  (et.t[0] < 0 ? et.t[0] : et.t[1]) = ti;
}

EdgeMap buildEdgeMap(const std::vector<Triangle> &tris)
{
  EdgeMap m;
  m.reserve(tris.size() * 3);
  for (int ti = 0; ti < static_cast<int>(tris.size()); ++ti)
  {
    const Triangle &t = tris[static_cast<std::size_t>(ti)];
    addIncidence(m, t.a, t.b, ti);
    addIncidence(m, t.b, t.c, ti);
    addIncidence(m, t.c, t.a, ti);
  }
  return m;
}

int neighborAcross(const EdgeMap &m, int u, int v, int cur)
{
  const auto it = m.find(packEdge(u, v));
  if (it == m.end())
  {
    return -1;
  }
  for (const int ti : it->second.t)
  {
    if (ti >= 0 && ti != cur)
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

// Концы вставляемого ограничения (упаковка, чтобы держать число аргументов strip-функций ≤5).
struct Seg
{
  int u = 0;
  int v = 0;
};

// Продолжить полосу от текущего ребра (last left/right) до seg.v. Текущие pl/pr/cur — это
// back() цепочек left/right/crossed, поэтому отдельного состояния не нужно.
void walkStrip(const std::vector<Triangle> &tris, const std::vector<Point> &P, const EdgeMap &m, Seg seg, Strip &s)
{
  while (true)
  {
    const int pl = s.left.back();
    const int pr = s.right.back();
    const int nti = neighborAcross(m, pl, pr, s.crossed.back());
    s.crossed.push_back(nti);
    const int r = triApex(tris[static_cast<std::size_t>(nti)], pl, pr);
    if (r == seg.v)
    {
      return;
    }
    const int side = orient2d(P[seg.u], P[seg.v], P[r]);
    if (side == 0)
    {
      s.split = r;
      return;
    }
    (side > 0 ? s.left : s.right).push_back(r);
  }
}

// Полоса треугольников, пересечённых (seg), и две цепочки граничных вершин (лево/право).
// m — актуальный edgeMap сетки (даёт neighborAcross в strip-walk без пересборки на каждый шаг).
Strip collectStrip(const std::vector<Triangle> &tris, const std::vector<Point> &P, const EdgeMap &m, Seg seg)
{
  Strip s;
  const Entry en = findEntry(tris, P, seg.u, seg.v);
  if (en.split >= 0)
  {
    s.split = en.split;
    return s;
  }
  s.crossed.push_back(en.tri);
  s.left.push_back(en.left);
  s.right.push_back(en.right);
  walkStrip(tris, P, m, seg, s);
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

// «(u,v) уже ребро сетки?» по edgeMap — O(1). collectStrip нельзя звать для существующего ребра
// (findEntry вернёт пусто -> UB), поэтому проверка обязательна перед ним.
bool isMeshEdge(const EdgeMap &m, int u, int v) { return m.find(packEdge(u, v)) != m.end(); }

// Актуальный edgeMap сетки + флаг устаревания: после реальной перестройки (dirty) карта
// пересобирается из tris ЛЕНИВО — между перестройками тысячи уже-рёбер используют O(1)-карту.
struct LiveEdges
{
  EdgeMap map;
  bool dirty = false;
};

void freshen(LiveEdges &le, const std::vector<Triangle> &tris)
{
  if (le.dirty)
  {
    le.map = buildEdgeMap(tris);
    le.dirty = false;
  }
}

// Вставить ограничение c: дробит на коллинеарной вершине; иначе перестраивает полость. produced
// собирает фактические рёбра (после дробления). le — ленивый edgeMap сетки (см. LiveEdges).
void insertConstraintEdge(std::vector<Triangle> &tris, const std::vector<Point> &P, const ConstraintSegment &c,
                          LiveEdges &le, std::vector<ConstraintSegment> &produced)
{
  freshen(le, tris); // strip-walk и проверка «уже ребро?» требуют свежей карты после перестройки
  if (isMeshEdge(le.map, c.u, c.v))
  {
    produced.push_back(c);
    return;
  }
  const Strip s = collectStrip(tris, P, le.map, Seg{c.u, c.v});
  if (s.split >= 0)
  {
    insertConstraintEdge(tris, P, ConstraintSegment{c.u, s.split, c.wall}, le, produced);
    insertConstraintEdge(tris, P, ConstraintSegment{s.split, c.v, c.wall}, le, produced);
    return;
  }
  rebuildCavity(tris, P, s, c.u, c.v);
  le.dirty = true;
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
  Builder b(tri.vertices);
  b.add(makeCcw(tri.vertices, s0, s0 + 1, s0 + 2), {-1, -1, -1});
  for (int ip = 0; ip < static_cast<int>(points.size()); ++ip)
  {
    b.insert(ip);
  }
  for (std::size_t i = 0; i < b.tris_.size(); ++i)
  {
    const Triangle &t = b.tris_[i];
    if (!b.dead_[i] && t.a < s0 && t.b < s0 && t.c < s0)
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
  LL_PROFILE_FUNC();
  ConstrainedTriangulation out;
  out.mesh = delaunay(points);
  if (out.mesh.triangles.empty())
  {
    return out;
  }
  std::set<std::pair<int, int>> locked;
  LiveEdges le{buildEdgeMap(out.mesh.triangles), false};
  for (const ConstraintSegment &c : constraints)
  {
    freshen(le, out.mesh.triangles);
    // Ограничение, уже являющееся ребром, не может properly-пересечь другое ребро сетки -> скан
    // locked не нужен (он и был O(constraints^2)). Проверяем пересечение лишь для реально вставляемых.
    if (!isMeshEdge(le.map, c.u, c.v) && crossesLocked(out.mesh.vertices, c.u, c.v, locked))
    {
      throw std::runtime_error("delaunayConstrained: crossing constraints unsupported (v1, single chart)");
    }
    std::vector<ConstraintSegment> pieces;
    insertConstraintEdge(out.mesh.triangles, out.mesh.vertices, c, le, pieces);
    for (const ConstraintSegment &p : pieces)
    {
      locked.insert(edgeKey(p.u, p.v));
      out.constrained.push_back(p);
    }
  }
  return out;
}

// --- 078: инкрементальная локальная вставка ------------------------------------------------
// Долгоживущая сетка = тот же Builder 076 (смежность + walk + BFS-каверна), но super-triangle и
// vertTri_ переживают вставки. Новая точка дописывается в общий буфер вершин (Builder.v — ссылка
// на него, identity вектора стабильна при push_back), затем локально вставляется b.insert(ip).
struct IncrementalDelaunay::Impl
{
  std::vector<Point> verts_; // seed + super-вершины (Builder.v ссылается сюда)
  int superBase_ = 0;        // индекс первой super-вершины (== число seed-точек)
  Builder b_;

  explicit Impl(const std::vector<Point> &seed) : verts_(seed), b_(verts_)
  {
    superBase_ = static_cast<int>(verts_.size());
    addSuperTriangle(verts_);
    b_.vertTri_.assign(verts_.size(), -1);
    b_.add(makeCcw(verts_, superBase_, superBase_ + 1, superBase_ + 2), {-1, -1, -1});
    for (int ip = 0; ip < superBase_; ++ip)
    {
      b_.insert(ip);
    }
  }

  int insertVertex(const Point &p)
  {
    const int ip = static_cast<int>(verts_.size());
    verts_.push_back(p);
    b_.vertTri_.push_back(-1);
    b_.insert(ip);
    return ip;
  }

  // Снимок как у delaunay(): живые треугольники без super-вершин, исходные вершины (включая
  // инкрементально добавленные, но БЕЗ super-троицы).
  Triangulation snapshot() const
  {
    Triangulation tri;
    tri.vertices.assign(verts_.begin(), verts_.begin() + superBase_);
    tri.vertices.insert(tri.vertices.end(), verts_.begin() + superBase_ + 3, verts_.end());
    for (std::size_t i = 0; i < b_.tris_.size(); ++i)
    {
      const Triangle &t = b_.tris_[i];
      if (b_.dead_[i] || t.a == superBase_ || t.a == superBase_ + 1 || t.a == superBase_ + 2 || t.b == superBase_ ||
          t.b == superBase_ + 1 || t.b == superBase_ + 2 || t.c == superBase_ || t.c == superBase_ + 1 ||
          t.c == superBase_ + 2)
      {
        continue;
      }
      tri.triangles.push_back(remapTri(t));
    }
    return tri;
  }

  // super-вершины занимают [superBase_, superBase_+3); реальные вершины после них сдвинуты на -3.
  Triangle remapTri(const Triangle &t) const { return Triangle{remap(t.a), remap(t.b), remap(t.c)}; }

  int remap(int idx) const { return idx < superBase_ ? idx : idx - 3; }
};

IncrementalDelaunay::IncrementalDelaunay(const std::vector<Point> &seed) : impl_(std::make_unique<Impl>(seed)) {}

IncrementalDelaunay::~IncrementalDelaunay() = default;

int IncrementalDelaunay::insertVertex(const Point &p)
{
  const int ip = impl_->insertVertex(p);
  return impl_->remap(ip);
}

Triangulation IncrementalDelaunay::snapshot() const { return impl_->snapshot(); }

} // namespace leadline
