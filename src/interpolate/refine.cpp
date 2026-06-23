#include "interpolate/refine.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <set>
#include <utility>

#include "geomorph/flat_correct.h"
#include "interpolate/sample.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;

// Целочисленный центроид грани (snap деления — ≤1 клетки, v2-relax DECISIONS). Точные предикаты
// ниже работают по этой целой точке, robustness цела.
Point centroid(const Triangulation &mesh, int face)
{
  const Triangle &t = mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  return Point{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
}

// q СТРОГО внутри грани face: знак точного orient2d по 3 рёбрам положителен (грань CCW), ни один не
// ноль (на ребре/вершине → не внутри). Никаких построенных пересечений.
bool strictlyInside(const Triangulation &mesh, int face, const Point &q)
{
  const Triangle &t = mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  return orient2d(a, b, q) > 0 && orient2d(b, c, q) > 0 && orient2d(c, a, q) > 0;
}

// Грань — кандидат на уплотнение. Основной критерий: КРУПНАЯ И НЕ ПЛОСКАЯ (mean-edge > порога,
// разные уровни → центроид даёт промежуточную глубину, дробит реально). Плоская грань исключена:
// её дробление множит плоские грани и даёт фантомный bracket-«выход» (барицентрика равных глубин
// = тот же уровень с ошибкой последнего бита double) — находка 040. refineFlat — отдельный
// диагностический режим (включает ИМЕННО плоские грани, чтобы ПОКАЗАТЬ, что геометрия их не берёт).
bool isCandidate(const TinField &tin, int face, const RefineParams &p)
{
  const bool flat = isFlatFace(tin, face);
  if (p.refineFlat)
  {
    return flat;
  }
  return !flat && p.maxMeanEdge > 0.0 && faceMeanEdge(tin, face) > p.maxMeanEdge;
}

// z Steiner-вершины в bracket грани: min ≤ z ≤ max угловых глубин (следствие выпуклой барицентрики;
// проверяем явно для инварианта).
bool inBracket(const TinField &tin, int face, double z)
{
  const std::array<double, 3> d = faceDepths(tin, face);
  return z >= std::min({d[0], d[1], d[2]}) && z <= std::max({d[0], d[1], d[2]});
}

// Один проход: для каждой грани-кандидата ВЫЧИСЛЯЕМ центроид и барицентрическую глубину, проверяем
// «строго внутри и не дубликат», и ВСТАВЛЯЕМ через sink (хук решает: в набор / ещё и в probe).
// Вычисление и вставка разделены: оператор не знает, что делает sink. Возврат: добавлено за проход.
// Принять центроид грани f как вставку через sink (если строго внутри и не дубликат). Возврат: принято.
bool acceptCentroid(const TinField &cur, int f, std::set<Key> &taken, InsertSink &sink, RefineStats &stats)
{
  const Point c = centroid(cur.ct.mesh, f);
  if (!strictlyInside(cur.ct.mesh, f, c) || taken.count({c.x, c.y}) != 0)
  {
    ++stats.rejected;
    return false;
  }
  taken.insert({c.x, c.y});
  const double z = baryDepth(cur, f, c);
  stats.bracketViolations += inBracket(cur, f, z) ? 0 : 1;
  sink.insert(c, z); // вставка через хук
  ++stats.inserted;
  return true;
}

// Жадно: вставить центроид ЕДИНСТВЕННОЙ самой крупной грани-кандидата (за проход — одна точка).
int collectWorst(const TinField &cur, const RefineParams &params, std::set<Key> &taken, InsertSink &sink,
                 RefineStats &stats)
{
  int best = -1;
  double bestEdge = 0.0;
  const int nf = static_cast<int>(cur.ct.mesh.triangles.size());
  for (int f = 0; f < nf; ++f)
  {
    if (!isCandidate(cur, f, params))
    {
      continue;
    }
    const double e = faceMeanEdge(cur, f);
    if (e > bestEdge)
    {
      bestEdge = e;
      best = f;
    }
  }
  return (best >= 0 && acceptCentroid(cur, best, taken, sink, stats)) ? 1 : 0;
}

int collectPass(const TinField &cur, const RefineParams &params, std::set<Key> &taken, InsertSink &sink,
                RefineStats &stats)
{
  if (params.greedyWorstFirst)
  {
    return collectWorst(cur, params, taken, sink, stats);
  }
  int added = 0;
  const int nf = static_cast<int>(cur.ct.mesh.triangles.size());
  for (int f = 0; f < nf; ++f)
  {
    if (isCandidate(cur, f, params) && acceptCentroid(cur, f, taken, sink, stats))
    {
      ++added;
    }
  }
  return added;
}

std::set<Key> nodeKeys(const std::vector<Point> &nodes)
{
  std::set<Key> taken;
  for (const Point &v : nodes)
  {
    taken.insert({v.x, v.y});
  }
  return taken;
}

// Ядро уплотнения: проходы вставки центроидов через sink, пересборка TIN между проходами.
// Возвращает уплотнённый TIN. sink.io() по ходу пополняется Steiner-узлами.
TinField refineCore(const TinField &tin, const RefineParams &params, InsertSink &sink, RefineStats &stats)
{
  stats.flatBefore = flatFaceCount(tin);
  std::set<Key> taken = nodeKeys(sink.io().nodes);
  TinField cur = tin;
  const int iters = std::max(1, params.maxIterations);
  for (int it = 0; it < iters; ++it)
  {
    if (collectPass(cur, params, taken, sink, stats) == 0)
    {
      break;
    }
    const ConstrainedTriangulation ct = delaunayConstrained(sink.io().nodes, sink.io().constraints);
    cur = buildTinField(ct, sink.io().depth);
    ++stats.iterations;
  }
  stats.flatAfter = flatFaceCount(cur);
  return cur;
}

} // namespace

RefineResult refine(const TinField &tin, const CdtInput &in, const RefineParams &params)
{
  RefineResult res;
  res.input = in;
  InputSink sink(res.input); // дефолтный хук: только в набор узлов (без probe)
  res.tin = refineCore(tin, params, sink, res.stats);
  return res;
}

RefineStats refine(const TinField &tin, const RefineParams &params, InsertSink &sink)
{
  RefineStats stats;
  refineCore(tin, params, sink, stats);
  return stats;
}

} // namespace leadline
