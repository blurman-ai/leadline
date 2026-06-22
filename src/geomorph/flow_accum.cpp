#include "geomorph/flow_accum.h"

#include <cmath>
#include <cstddef>
#include <optional>
#include <set>

#include "geomorph/flow_direction.h"

namespace leadline
{

namespace
{

// Площадь грани f (м²): 0.5·|кросс| в double из ЦЕЛЫХ координат (точно: |coord|<2^23 ⇒ кросс<2^53).
double faceArea(const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const double cross = static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) -
                       static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x);
  return 0.5 * std::fabs(cross);
}

// Длина полуребра he (мировой масштаб неважен — координаты целые; для SCA b нужна относительная длина).
double edgeLength(const Dcel &dcel, int he)
{
  const Point &a = dcel.vertices[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(he)].origin)];
  const Point &b = dcel.vertices[static_cast<std::size_t>(halfEdgeDest(dcel, he))];
  return std::hypot(static_cast<double>(b.x - a.x), static_cast<double>(b.y - a.y));
}

// Downstream-грань и длина out-flow ребра b_i для каждой грани (down=-1, если барьер/граница/pit).
void buildFlowGraph(const TinField &tin, const Dcel &dcel, std::vector<int> &down, std::vector<double> &outLen)
{
  for (int f = 0; f < static_cast<int>(down.size()); ++f)
  {
    const std::optional<int> e = downstreamEdge(tin, dcel, f);
    if (e)
    {
      down[static_cast<std::size_t>(f)] = neighborFace(dcel, *e);
      outLen[static_cast<std::size_t>(f)] = edgeLength(dcel, *e);
    }
  }
}

// Полустепень захода каждой грани во flow-DAG (сколько граней стекают прямо в неё).
std::vector<int> computeIndegree(const std::vector<int> &down)
{
  std::vector<int> indeg(down.size(), 0);
  for (int f = 0; f < static_cast<int>(down.size()); ++f)
  {
    if (down[static_cast<std::size_t>(f)] >= 0)
    {
      ++indeg[static_cast<std::size_t>(down[static_cast<std::size_t>(f)])];
    }
  }
  return indeg;
}

// Топологическое накопление (Kahn): ready-набор по возрастанию face-index (детерминизм). Грани, не
// эмитированные (остались в цикле/депрессии), помечаются sink. Возвращает done-маску.
std::vector<char> accumulateKahn(const std::vector<int> &down, std::vector<double> &area)
{
  const int nf = static_cast<int>(down.size());
  std::vector<int> indeg = computeIndegree(down);
  std::set<int> ready;
  for (int f = 0; f < nf; ++f)
  {
    if (indeg[static_cast<std::size_t>(f)] == 0)
    {
      ready.insert(f);
    }
  }
  std::vector<char> done(static_cast<std::size_t>(nf), 0);
  while (!ready.empty())
  {
    const int f = *ready.begin();
    ready.erase(ready.begin());
    done[static_cast<std::size_t>(f)] = 1;
    const int g = down[static_cast<std::size_t>(f)];
    if (g >= 0)
    {
      area[static_cast<std::size_t>(g)] += area[static_cast<std::size_t>(f)];
      if (--indeg[static_cast<std::size_t>(g)] == 0)
      {
        ready.insert(g);
      }
    }
  }
  return done;
}

} // namespace

FlowAccum flowAccumulate(const TinField &tin, const Dcel &dcel)
{
  const int nf = static_cast<int>(tin.ct.mesh.triangles.size());
  FlowAccum fa;
  fa.area.resize(static_cast<std::size_t>(nf));
  fa.sca.resize(static_cast<std::size_t>(nf));
  fa.slope.resize(static_cast<std::size_t>(nf));
  fa.sink.assign(static_cast<std::size_t>(nf), 0);
  std::vector<int> down(static_cast<std::size_t>(nf), -1);
  std::vector<double> outLen(static_cast<std::size_t>(nf), 0.0);
  for (int f = 0; f < nf; ++f)
  {
    fa.area[static_cast<std::size_t>(f)] = faceArea(tin, f); // r_i·Δ_i, r=1
    fa.slope[static_cast<std::size_t>(f)] = faceFlowDirection(tin, f).slope;
  }
  buildFlowGraph(tin, dcel, down, outLen);
  const std::vector<char> done = accumulateKahn(down, fa.area);
  for (int f = 0; f < nf; ++f)
  {
    fa.sink[static_cast<std::size_t>(f)] = done[static_cast<std::size_t>(f)] ? 0 : 1; // в цикле = депрессия
    const double b = outLen[static_cast<std::size_t>(f)] > 0.0 ? outLen[static_cast<std::size_t>(f)] : 1.0;
    fa.sca[static_cast<std::size_t>(f)] = fa.area[static_cast<std::size_t>(f)] / b;
  }
  return fa;
}

} // namespace leadline
