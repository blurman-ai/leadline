#include "geomorph/thalweg.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "geomorph/curvature.h"
#include "geomorph/flow_direction.h"
#include "predicates.h"

namespace leadline
{

namespace
{

// Упорядоченное 1-кольцо вершины v (CCW, обход спиц через next(twin)). Пусто, если v на границе оболочки
// (открытый веер — twin<0) или веер не замкнулся.
std::vector<int> oneRing(const Dcel &d, int startHe)
{
  std::vector<int> ring;
  int h = startHe;
  do
  {
    ring.push_back(halfEdgeDest(d, h));
    const int t = d.halfEdges[static_cast<std::size_t>(h)].twin;
    if (t < 0)
    {
      return {}; // граница
    }
    h = d.halfEdges[static_cast<std::size_t>(t)].next;
  } while (h != startHe);
  return ring;
}

CriticalKind classify(const TinField &tin, int v, const std::vector<int> &ring)
{
  if (ring.size() < 3)
  {
    return CriticalKind::Regular;
  }
  const double zv = -tin.depth[static_cast<std::size_t>(v)];
  const auto higher = [&](int u) // elevation выше; равенство ломаем индексом (simulation of simplicity)
  {
    const double zu = -tin.depth[static_cast<std::size_t>(u)];
    return zu > zv || (zu == zv && u > v);
  };
  int flips = 0;
  const int n = static_cast<int>(ring.size());
  for (int i = 0; i < n; ++i)
  {
    flips += higher(ring[static_cast<std::size_t>(i)]) != higher(ring[static_cast<std::size_t>((i + 1) % n)]) ? 1 : 0;
  }
  if (flips >= 4)
  {
    return CriticalKind::Saddle;
  }
  if (flips == 2)
  {
    return CriticalKind::Regular;
  }
  return higher(ring[0]) ? CriticalKind::Pit : CriticalKind::Peak;
}

// Для каждой вершины — одно исходящее полуребро (или -1). Стартовая спица обхода 1-кольца.
std::vector<int> firstHalfEdgePerVertex(const Dcel &dcel)
{
  std::vector<int> vertOut(dcel.vertices.size(), -1);
  for (std::size_t h = 0; h < dcel.halfEdges.size(); ++h)
  {
    const std::size_t o = static_cast<std::size_t>(dcel.halfEdges[h].origin);
    if (vertOut[o] < 0)
    {
      vertOut[o] = static_cast<int>(h);
    }
  }
  return vertOut;
}

// Слоуплайн обходом РЁБЕР от start: шаг к самому крутому соседу вниз (descend) / вверх, пока экстремум или
// граница; seen рвёт циклы на плоском.
std::vector<int> walkSlope(const TinField &tin, const Dcel &d, const std::vector<int> &vertOut, int start, bool descend)
{
  std::vector<int> path{start};
  std::vector<char> seen(tin.depth.size(), 0);
  seen[static_cast<std::size_t>(start)] = 1;
  int v = start;
  while (vertOut[static_cast<std::size_t>(v)] >= 0)
  {
    int best = -1;
    double bestZ = -tin.depth[static_cast<std::size_t>(v)];
    for (const int u : oneRing(d, vertOut[static_cast<std::size_t>(v)]))
    {
      const double zu = -tin.depth[static_cast<std::size_t>(u)];
      if ((descend ? zu < bestZ : zu > bestZ) && !seen[static_cast<std::size_t>(u)])
      {
        bestZ = zu;
        best = u;
      }
    }
    if (best < 0)
    {
      break; // экстремум/граница
    }
    seen[static_cast<std::size_t>(best)] = 1;
    path.push_back(best);
    v = best;
  }
  return path;
}

// Знак плановой кривизны в вершине v (грань = первое инцидентное полуребро / 3; точка = сама вершина).
// <0 конвергентно (канал), >0 дивергентно (гребень), 0 транзит/нет инцидентности.
double curvatureSignAtVertex(const TinField &tin, const Dcel &d, const AnisoField &af, int v)
{
  if (af.incident[static_cast<std::size_t>(v)].empty())
  {
    return 0.0;
  }
  const int face = af.incident[static_cast<std::size_t>(v)][0] / 3;
  return planCurvatureAt(tin, d, af, face, tin.ct.mesh.vertices[static_cast<std::size_t>(v)]);
}

// Неизменяемый вид на меш/поле/стартовые спицы — чтобы type-gate не таскал 4 const-ссылки по отдельности.
struct TraceView
{
  const TinField &tin;
  const Dcel &d;
  const AnisoField &af;
  const std::vector<int> &vertOut;
};

// Доля соседей 1-кольца НИЖЕ вершины v (локальная выпуклость поперёк линии). −1 для граничной вершины.
// Прокси dispersal/drainage-area (025 ещё нет): гребневая вершина — локальный максимум поперёк (>0.5
// соседей ниже), канальная — локальный минимум (<0.5). Источник: Peucker & Douglas (1975), surface-specific.
double lowerFraction(const TraceView &tv, int v)
{
  const int he = tv.vertOut[static_cast<std::size_t>(v)];
  const std::vector<int> ring = (he < 0) ? std::vector<int>{} : oneRing(tv.d, he);
  if (ring.empty())
  {
    return -1.0;
  }
  const double zv = -tv.tin.depth[static_cast<std::size_t>(v)];
  int lower = 0;
  for (const int u : ring)
  {
    lower += (-tv.tin.depth[static_cast<std::size_t>(u)]) < zv ? 1 : 0;
  }
  return static_cast<double>(lower) / static_cast<double>(ring.size());
}

// Проходит ли вершина type-gate линии: гребень — локальный максимум поперёк (lowerFrac>0.5) И κc>0;
// канал — зеркально (lowerFrac<0.5 И κc<0). Двойной критерий prominence + plan-кривизна (Peucker-Douglas
// 1975 + Hooshyar 2016). Это ловит спурийные восходящие сепаратрисы канальных сёдел (лезут по стенкам).
bool vertexMatchesType(const TraceView &tv, int v, bool isChannel)
{
  const double lf = lowerFraction(tv, v);
  if (lf < 0.0)
  {
    return false; // граница оболочки
  }
  const double kc = curvatureSignAtVertex(tv.tin, tv.d, tv.af, v);
  return isChannel ? (lf < 0.5 && kc < 0.0) : (lf > 0.5 && kc > 0.0);
}

// Триммировать КОНЦЫ пути до участка [lo..hi], где концевые вершины проходят type-gate (середину не трогаем
// — слоуплайн зигзагует поперёк линии; срез остаётся непрерывным по рёбрам). Так уходит канальный хвост
// гребня (седло-перевал в русле) и наоборот, а гребень/русловое тело остаётся.
SurfacePath trimToCore(const TraceView &tv, const SurfacePath &p)
{
  int lo = 0;
  int hi = static_cast<int>(p.vertices.size()) - 1;
  while (lo <= hi && !vertexMatchesType(tv, p.vertices[static_cast<std::size_t>(lo)], p.isChannel))
  {
    ++lo;
  }
  while (hi >= lo && !vertexMatchesType(tv, p.vertices[static_cast<std::size_t>(hi)], p.isChannel))
  {
    --hi;
  }
  SurfacePath out;
  out.isChannel = p.isChannel;
  for (int i = lo; i <= hi; ++i)
  {
    out.vertices.push_back(p.vertices[static_cast<std::size_t>(i)]);
  }
  return out;
}

// --- Гладкая (недисперсная) трасса слоуплайна по граням, Orlandini-Moretti 2014 (досье §6.2) ----------

// Полуребро a→b в DCEL (для грани-контейнера и соседа). -1, если нет.
int halfEdgeOf(const Dcel &d, int a, int b)
{
  for (std::size_t h = 0; h < d.halfEdges.size(); ++h)
  {
    if (d.halfEdges[h].origin == a && halfEdgeDest(d, static_cast<int>(h)) == b)
    {
      return static_cast<int>(h);
    }
  }
  return -1;
}

// Точка q НЕ снаружи грани f по ТОЧНОМУ orient2d: для CCW-грани orient2d(edge, q) ≥ 0 на всех трёх рёбрах
// (на ребре = 0 допустимо). Используем для containment новых точек трассы (snap-round на грид ≤1 клетки).
bool insideFace(const Dcel &d, int f, const Point &q)
{
  for (int k = 0; k < 3; ++k)
  {
    const int he = 3 * f + k;
    const Point &a = d.vertices[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(he)].origin)];
    const Point &b = d.vertices[static_cast<std::size_t>(halfEdgeDest(d, he))];
    if (orient2d(a, b, q) < 0)
    {
      return false;
    }
  }
  return true;
}

// Точка на ребре v→other в параметре t∈[0,1], снапнутая на грид.
Point onEdge(const Point &v, const Point &other, double t)
{
  return Point{static_cast<std::int64_t>(std::lround(static_cast<double>(v.x) + t * (other.x - v.x))),
               static_cast<std::int64_t>(std::lround(static_cast<double>(v.y) + t * (other.y - v.y)))};
}

// Контекст одного face-шага трассы: грань f, ребро входа v→other, предыдущая точка трассы prev.
struct CutStep
{
  const TinField &tin;
  const Dcel &d;
  int f;
  Point v;
  Point other;
  Point prev;
};

// Поперечное отклонение точки q от линии ската ff через prev: знаковый |TD| при |dir|=1 (Orlandini-Moretti).
double signedTd(const Point &prev, const Point &q, const FaceFlow &ff)
{
  return static_cast<double>(q.x - prev.x) * ff.dirY - static_cast<double>(q.y - prev.y) * ff.dirX;
}

// Недисперсный кандидат на входящем ребре v→other грани f: позиция t∈(0,1), минимизирующая накопленное
// поперечное отклонение |carry + TD(prev→q)| от линии ската грани (Orlandini-Moretti TD, досье §6.2).
// carry компенсирует снос предыдущих шагов — трасса возвращается к скату (D8-LTD). Точка строго внутри f.
Point slopeCut(const CutStep &s, double &carry)
{
  const FaceFlow ff = faceFlowDirection(s.tin, s.f);
  if (ff.isFlat)
  {
    return onEdge(s.v, s.other, 0.5);
  }
  double bestT = 0.5;
  double bestCost = 1e300;
  for (int i = 1; i <= 7; ++i) // t∈(0,1) открыто: точка СТРОГО на ребре, не в вершине-узле (без дублей)
  {
    const double t = static_cast<double>(i) / 8.0;
    const Point q = onEdge(s.v, s.other, t);
    if (insideFace(s.d, s.f, q) && std::fabs(carry + signedTd(s.prev, q, ff)) < bestCost)
    {
      bestCost = std::fabs(carry + signedTd(s.prev, q, ff));
      bestT = t;
    }
  }
  const Point q = onEdge(s.v, s.other, bestT);
  carry += signedTd(s.prev, q, ff);
  return q;
}

// Гладкая трасса одного vertex-пути: концы (седло/экстремум) immutable, КАЖДАЯ внутренняя вершина заменена
// точкой на входящем ребре, сдвинутой вдоль ската грани — угол при вершине срезан (недисперсно). Точки
// строго внутри грани по orient2d.
SmoothPath smoothOne(const TinField &tin, const Dcel &d, const SurfacePath &p)
{
  SmoothPath out;
  out.isChannel = p.isChannel;
  const std::vector<Point> &V = tin.ct.mesh.vertices;
  const int n = static_cast<int>(p.vertices.size());
  const auto vp = [&](int k) -> const Point &
  { return V[static_cast<std::size_t>(p.vertices[static_cast<std::size_t>(k)])]; };
  out.pts.push_back(vp(0)); // оригинал-старт
  out.face.push_back(n >= 2 ? halfEdgeOf(d, p.vertices[0], p.vertices[1]) / 3 : -1);
  double carry = 0.0;
  for (int k = 1; k + 1 < n; ++k) // только внутренние: концы immutable
  {
    const int he = halfEdgeOf(d, p.vertices[static_cast<std::size_t>(k - 1)], p.vertices[static_cast<std::size_t>(k)]);
    const int f = he < 0 ? -1 : he / 3;
    const Point q = f < 0 ? vp(k) : slopeCut(CutStep{tin, d, f, vp(k), vp(k - 1), out.pts.back()}, carry);
    out.pts.push_back(q);
    out.face.push_back(f);
  }
  out.pts.push_back(vp(n - 1)); // оригинал-конец
  out.face.push_back(
      n >= 2
          ? halfEdgeOf(d, p.vertices[static_cast<std::size_t>(n - 2)], p.vertices[static_cast<std::size_t>(n - 1)]) / 3
          : -1);
  return out;
}

} // namespace

std::vector<SmoothPath> smoothNetwork(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &net)
{
  std::vector<SmoothPath> out;
  out.reserve(net.size());
  for (const SurfacePath &p : net)
  {
    out.push_back(smoothOne(tin, dcel, p));
  }
  return out;
}

std::vector<CriticalPoint> classifyCritical(const TinField &tin, const Dcel &dcel)
{
  const int nv = static_cast<int>(dcel.vertices.size());
  const std::vector<int> vertOut = firstHalfEdgePerVertex(dcel);
  std::vector<CriticalPoint> out(static_cast<std::size_t>(nv));
  for (int v = 0; v < nv; ++v)
  {
    const int he = vertOut[static_cast<std::size_t>(v)];
    const CriticalKind k = (he < 0) ? CriticalKind::Regular : classify(tin, v, oneRing(dcel, he));
    out[static_cast<std::size_t>(v)] = CriticalPoint{v, k};
  }
  return out;
}

std::vector<SurfacePath> traceNetwork(const TinField &tin, const Dcel &dcel)
{
  const std::vector<int> vertOut = firstHalfEdgePerVertex(dcel);
  std::vector<SurfacePath> out;
  for (const CriticalPoint &c : classifyCritical(tin, dcel))
  {
    if (c.kind != CriticalKind::Saddle)
    {
      continue;
    }
    out.push_back(SurfacePath{walkSlope(tin, dcel, vertOut, c.vertex, true), true});   // канал → пит
    out.push_back(SurfacePath{walkSlope(tin, dcel, vertOut, c.vertex, false), false}); // гребень → пик
  }
  return out;
}

std::vector<SurfacePath> traceNetworkPruned(const TinField &tin, const Dcel &dcel, const AnisoField &af,
                                            int minCoreVertices)
{
  const std::vector<int> vertOut = firstHalfEdgePerVertex(dcel);
  const TraceView tv{tin, dcel, af, vertOut};
  std::vector<SurfacePath> out;
  for (const SurfacePath &p : traceNetwork(tin, dcel))
  {
    SurfacePath core = trimToCore(tv, p);
    if (static_cast<int>(core.vertices.size()) >= minCoreVertices)
    {
      out.push_back(std::move(core));
    }
  }
  return out;
}

std::vector<double> vertexAccum(const FlowAccum &fa, const AnisoField &af)
{
  std::vector<double> out(af.incident.size(), 0.0);
  for (std::size_t v = 0; v < af.incident.size(); ++v)
  {
    double mx = 0.0;
    for (const int he : af.incident[v])
    {
      const std::size_t f = static_cast<std::size_t>(he / 3);
      if (f < fa.area.size())
      {
        mx = std::max(mx, fa.area[f]);
      }
    }
    out[v] = mx;
  }
  return out;
}

namespace
{

// Медиана значения накопления по ВНУТРЕННИМ вершинам линии (концы-седло/экстремум исключены). <3 вершин → 0.
double pathSignificance(const SurfacePath &p, const std::vector<double> &vertArea)
{
  const int n = static_cast<int>(p.vertices.size());
  if (n < 3)
  {
    return 0.0;
  }
  std::vector<double> vals;
  vals.reserve(static_cast<std::size_t>(n - 2));
  for (int i = 1; i < n - 1; ++i)
  {
    vals.push_back(vertArea[static_cast<std::size_t>(p.vertices[static_cast<std::size_t>(i)])]);
  }
  std::sort(vals.begin(), vals.end());
  return vals[vals.size() / 2];
}

} // namespace

std::vector<SurfacePath> pruneBySignificance(const std::vector<SurfacePath> &net,
                                             const std::vector<double> &drainageVert,
                                             const std::vector<double> &dispersalVert, double minArea)
{
  std::vector<SurfacePath> out;
  for (const SurfacePath &p : net)
  {
    const std::vector<double> &va = p.isChannel ? drainageVert : dispersalVert;
    if (pathSignificance(p, va) >= minArea)
    {
      out.push_back(p);
    }
  }
  return out;
}

} // namespace leadline
