#include "geomorph/thalweg.h"

#include <algorithm>
#include <cstddef>
#include <vector>

#include "geomorph/curvature.h"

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

} // namespace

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
