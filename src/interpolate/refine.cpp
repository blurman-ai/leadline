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

// Один проход: для каждой грани-кандидата центроид строго внутри и не дубликат — добавить как
// Steiner-узел (координата, барицентрическая глубина) в io; обновить счётчики. Возврат: добавлено.
int collectPass(const TinField &cur, const RefineParams &params, std::set<Key> &taken, CdtInput &io, RefineStats &stats)
{
  int added = 0;
  const int nf = static_cast<int>(cur.ct.mesh.triangles.size());
  for (int f = 0; f < nf; ++f)
  {
    if (!isCandidate(cur, f, params))
    {
      continue;
    }
    const Point c = centroid(cur.ct.mesh, f);
    if (!strictlyInside(cur.ct.mesh, f, c) || taken.count({c.x, c.y}) != 0)
    {
      ++stats.rejected;
      continue;
    }
    taken.insert({c.x, c.y});
    const double z = baryDepth(cur, f, c);
    stats.bracketViolations += inBracket(cur, f, z) ? 0 : 1;
    io.nodes.push_back(c);
    io.depth.push_back(z);
    io.wallNode.push_back(false);
    ++stats.inserted;
    ++added;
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

} // namespace

RefineResult refine(const TinField &tin, const CdtInput &in, const RefineParams &params)
{
  RefineResult res;
  res.input = in;
  res.stats.flatBefore = flatFaceCount(tin);
  std::set<Key> taken = nodeKeys(in.nodes);
  TinField cur = tin;
  const int iters = std::max(1, params.maxIterations);
  for (int it = 0; it < iters; ++it)
  {
    const int added = collectPass(cur, params, taken, res.input, res.stats);
    if (added == 0)
    {
      break;
    }
    const ConstrainedTriangulation ct = delaunayConstrained(res.input.nodes, res.input.constraints);
    cur = buildTinField(ct, res.input.depth);
    ++res.stats.iterations;
  }
  res.tin = cur;
  res.stats.flatAfter = flatFaceCount(cur);
  return res;
}

} // namespace leadline
