#include "geomorph/flow_accum.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <queue>
#include <set>
#include <utility>
#include <vector>

#include "dcel_ops.h"
#include "geomorph/flow_direction.h"

namespace leadline
{

namespace
{

// Area of face f (m²): 0.5·|cross| in double from INTEGER coordinates (exact: |coord|<2^23 ⇒ cross<2^53).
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

// Length of half-edge he (coordinates integer; for SCA b we need out-flow edge relative length).
double edgeLength(const Dcel &dcel, int he)
{
  const Point &a = dcel.vertices[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(he)].origin)];
  const Point &b = dcel.vertices[static_cast<std::size_t>(halfEdgeDest(dcel, he))];
  return std::hypot(static_cast<double>(b.x - a.x), static_cast<double>(b.y - a.y));
}

// Does face have a domain-boundary edge (wall/hull edge) — such face can drain outside (outlet).
bool hasBoundaryEdge(const Dcel &dcel, int f)
{
  for (int k = 0; k < 3; ++k)
  {
    if (neighborFace(dcel, 3 * f + k) < 0)
    {
      return true;
    }
  }
  return false;
}

// Representative depth of face (average of three vertices). Elevation = −depth (downhill = deeper = lower).
double faceDepth(const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  return (tin.depth[static_cast<std::size_t>(t.a)] + tin.depth[static_cast<std::size_t>(t.b)] +
          tin.depth[static_cast<std::size_t>(t.c)]) /
         3.0;
}

using PqEntry = std::pair<double, int>; // (spill-elevation, face); min-heap by elevation, ties by face-index
using FloodPq = std::priority_queue<PqEntry, std::vector<PqEntry>, std::greater<PqEntry>>;

// Seed PQ with outlet faces (with domain-boundary edge): they drain outside, down stays −1.
void seedOutlets(const TinField &tin, const Dcel &dcel, FloodPq &pq, std::vector<char> &reached)
{
  for (int f = 0; f < static_cast<int>(reached.size()); ++f)
  {
    if (hasBoundaryEdge(dcel, f))
    {
      reached[static_cast<std::size_t>(f)] = 1;
      pq.push({-faceDepth(tin, f), f});
    }
  }
}

// Priority-Flood routing (Barnes, Lehman & Mulla 2014): flood faces from domain boundary inward by
// min-PQ spill-elevation; each face drains to the one FROM which it was flooded → guaranteed to drain to boundary,
// pits drain through saddle (BREACH). Depths do NOT change (no filling) — only directions. down=−1 for
// outlet faces (with boundary edge). reached=0 ⇒ face cut off from boundary (should not happen).
void buildFlowGraph(const TinField &tin, const Dcel &dcel, std::vector<int> &down, std::vector<double> &outLen,
                    std::vector<char> &reached)
{
  FloodPq pq;
  seedOutlets(tin, dcel, pq, reached);
  while (!pq.empty())
  {
    const PqEntry top = pq.top();
    pq.pop();
    const int c = top.second;
    for (int k = 0; k < 3; ++k)
    {
      const int he = 3 * c + k;
      const int n = neighborFace(dcel, he);
      if (n < 0 || reached[static_cast<std::size_t>(n)])
      {
        continue;
      }
      reached[static_cast<std::size_t>(n)] = 1;
      down[static_cast<std::size_t>(n)] = c; // n drains to c (BREACH through saddle if c shallower)
      outLen[static_cast<std::size_t>(n)] = edgeLength(dcel, he);
      pq.push({std::max(-faceDepth(tin, n), top.first), n}); // spill = max(elevation n, spill c)
    }
  }
}

// In-degree of each face in flow-DAG (how many faces drain directly into it).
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

// Topological accumulation (Kahn): ready-set in ascending face-index order (determinism). DAG guaranteed
// by priority-flood (spill-elevation monotonic along flow).
void accumulateKahn(const std::vector<int> &down, std::vector<double> &area)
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
  while (!ready.empty())
  {
    const int f = *ready.begin();
    ready.erase(ready.begin());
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
  std::vector<char> reached(static_cast<std::size_t>(nf), 0);
  for (int f = 0; f < nf; ++f)
  {
    fa.area[static_cast<std::size_t>(f)] = faceArea(tin, f); // r_i·Δ_i, r=1
    fa.slope[static_cast<std::size_t>(f)] = faceFlowDirection(tin, f).slope;
  }
  buildFlowGraph(tin, dcel, down, outLen, reached);
  accumulateKahn(down, fa.area);
  for (int f = 0; f < nf; ++f)
  {
    const int g = down[static_cast<std::size_t>(f)];
    // depression (breach-pit) interior: drains "upward" (neighbor shallower) ⇒ inside closed pit; or
    // face cut off from boundary. Mark as sink (low confidence), but accumulation not lost.
    const bool breachedUp = g >= 0 && faceDepth(tin, g) < faceDepth(tin, f);
    fa.sink[static_cast<std::size_t>(f)] = (!reached[static_cast<std::size_t>(f)] || breachedUp) ? 1 : 0;
    const double b = outLen[static_cast<std::size_t>(f)] > 0.0 ? outLen[static_cast<std::size_t>(f)] : 1.0;
    fa.sca[static_cast<std::size_t>(f)] = fa.area[static_cast<std::size_t>(f)] / b;
  }
  return fa;
}

} // namespace leadline
