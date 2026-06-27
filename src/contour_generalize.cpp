#include "contour_generalize.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

namespace leadline
{

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;
Key key(const Point &p) { return {p.x, p.y}; }

// Stitch graph: points + adjacency (neighbor, edge index) + used-edge flags.
struct StitchGraph
{
  std::vector<Point> pts;
  std::vector<std::vector<std::pair<int, std::size_t>>> adj;
  std::vector<bool> used;

  bool hasFree(int v) const
  {
    for (const auto &[nb, e] : adj[static_cast<std::size_t>(v)])
    {
      (void)nb;
      if (!used[e])
      {
        return true;
      }
    }
    return false;
  }

  // Walk chain from start via unused edges to dead-end; marks traversed edges.
  std::vector<Point> walk(int start)
  {
    std::vector<Point> chain{pts[static_cast<std::size_t>(start)]};
    int cur = start;
    bool advanced = true;
    while (advanced)
    {
      advanced = false;
      for (const auto &[nb, e] : adj[static_cast<std::size_t>(cur)])
      {
        if (!used[e])
        {
          used[e] = true;
          chain.push_back(pts[static_cast<std::size_t>(nb)]);
          cur = nb;
          advanced = true;
          break;
        }
      }
    }
    return chain;
  }
};

// Bidirectional adjacency from edges (each edge — both vertices) + reset used flags.
void buildAdjacency(StitchGraph &g, const std::vector<std::array<int, 2>> &edge)
{
  g.adj.resize(g.pts.size());
  for (std::size_t e = 0; e < edge.size(); ++e)
  {
    g.adj[static_cast<std::size_t>(edge[e][0])].push_back({edge[e][1], e});
    g.adj[static_cast<std::size_t>(edge[e][1])].push_back({edge[e][0], e});
  }
  g.used.assign(edge.size(), false);
}

// Build stitch graph: intern points to indices, gather edges, then adjacency.
StitchGraph buildStitchGraph(const std::vector<Segment> &segs)
{
  std::map<Key, int> id;
  StitchGraph g;
  auto intern = [&](const Point &p)
  {
    auto it = id.find(key(p));
    if (it != id.end())
    {
      return it->second;
    }
    const int n = static_cast<int>(g.pts.size());
    id.emplace(key(p), n);
    g.pts.push_back(p);
    return n;
  };
  std::vector<std::array<int, 2>> edge;
  edge.reserve(segs.size());
  for (const Segment &s : segs)
  {
    edge.push_back({intern(s.a), intern(s.b)});
  }
  buildAdjacency(g, edge);
  return g;
}

// Stitch unordered segments into polylines. Endpoints of adjacent marching-squares crossings
// coincide exactly (one quantization of same point), so joining by exact equality is correct.
// Closed ring arrives as chain with front() == back(); open arc has degree-1 endpoints.
std::vector<std::vector<Point>> stitch(const std::vector<Segment> &segs)
{
  StitchGraph g = buildStitchGraph(segs);
  std::vector<std::vector<Point>> chains;
  for (std::size_t v = 0; v < g.pts.size(); ++v) // open arcs start from endpoints (odd degree)
  {
    if (g.adj[v].size() % 2 == 1)
    {
      while (g.hasFree(static_cast<int>(v)))
      {
        chains.push_back(g.walk(static_cast<int>(v)));
      }
    }
  }
  for (std::size_t v = 0; v < g.pts.size(); ++v) // remainder — closed rings
  {
    while (g.hasFree(static_cast<int>(v)))
    {
      chains.push_back(g.walk(static_cast<int>(v)));
    }
  }
  return chains;
}

// Is perpendicular from p to line a-b greater than eps? Exactly: cross^2 > eps^2*len^2 (a==b → |ap| > eps).
bool farther(const Point &a, const Point &b, const Point &p, std::int64_t eps)
{
  const __int128 dx = b.x - a.x;
  const __int128 dy = b.y - a.y;
  const __int128 ex = p.x - a.x;
  const __int128 ey = p.y - a.y;
  const __int128 e2 = static_cast<__int128>(eps) * eps;
  const __int128 len2 = dx * dx + dy * dy;
  if (len2 == 0)
  {
    return ex * ex + ey * ey > e2;
  }
  const __int128 cross = dx * ey - dy * ex;
  return cross * cross > e2 * len2;
}

// |cross(a->b, a->p)|^2 — distance measure of p from line a-b with common denominator len2.
__int128 crossSq(const Point &a, const Point &b, const Point &p)
{
  const __int128 cross =
      (static_cast<__int128>(b.x - a.x) * (p.y - a.y)) - (static_cast<__int128>(b.y - a.y) * (p.x - a.x));
  return cross * cross;
}

// Douglas-Peucker over indices [lo,hi]: kept stores preserved interior indices (ascending).
void douglasPeucker(const std::vector<Point> &pl, int lo, int hi, std::int64_t eps, std::vector<int> &keep)
{
  if (hi <= lo + 1)
  {
    return;
  }
  __int128 best = -1;
  int bi = -1;
  for (int k = lo + 1; k < hi; ++k)
  {
    const __int128 d =
        crossSq(pl[static_cast<std::size_t>(lo)], pl[static_cast<std::size_t>(hi)], pl[static_cast<std::size_t>(k)]);
    if (d > best)
    {
      best = d;
      bi = k;
    }
  }
  if (bi >= 0 && farther(pl[static_cast<std::size_t>(lo)], pl[static_cast<std::size_t>(hi)],
                         pl[static_cast<std::size_t>(bi)], eps))
  {
    douglasPeucker(pl, lo, bi, eps, keep);
    keep.push_back(bi);
    douglasPeucker(pl, bi, hi, eps, keep);
  }
}

// Is distance² from p to segment a-b ≤ m²? Exactly in __int128 (clamped to segment ends).
bool withinMargin(const Point &p, const Point &a, const Point &b, std::int64_t m)
{
  const __int128 abx = b.x - a.x;
  const __int128 aby = b.y - a.y;
  const __int128 apx = p.x - a.x;
  const __int128 apy = p.y - a.y;
  const __int128 m2 = static_cast<__int128>(m) * m;
  const __int128 dot = apx * abx + apy * aby;
  if (dot <= 0)
  {
    return apx * apx + apy * apy <= m2;
  }
  const __int128 len2 = abx * abx + aby * aby;
  if (dot >= len2)
  {
    const __int128 bpx = p.x - b.x;
    const __int128 bpy = p.y - b.y;
    return bpx * bpx + bpy * bpy <= m2;
  }
  // perp² = |ap|² - dot²/len2 ; multiply by len2 to stay in integers
  return (apx * apx + apy * apy) * len2 - dot * dot <= m2 * len2;
}

// Vertex near break-line — NOT simplified (DP anchor), else contour along constraint gives sliver.
bool nearBreakLine(const Point &p, const std::vector<Segment> &lines, std::int64_t margin)
{
  if (margin <= 0)
  {
    return false;
  }
  for (const Segment &s : lines)
  {
    if (withinMargin(p, s.a, s.b, margin))
    {
      return true;
    }
  }
  return false;
}

// Indices of kept chain vertices: endpoints + vertices at break-lines are anchors, Douglas-Peucker between them.
std::vector<int> keepIndices(const std::vector<Point> &chain, std::int64_t eps, const std::vector<Segment> &lines,
                             std::int64_t margin)
{
  const int last = static_cast<int>(chain.size()) - 1;
  std::vector<int> anchors{0}; // endpoints + protected vertices break chain into DP segments
  for (int k = 1; k < last; ++k)
  {
    if (nearBreakLine(chain[static_cast<std::size_t>(k)], lines, margin))
    {
      anchors.push_back(k);
    }
  }
  anchors.push_back(last);
  std::vector<int> keep{anchors.front()};
  for (std::size_t i = 0; i + 1 < anchors.size(); ++i)
  {
    douglasPeucker(chain, anchors[i], anchors[i + 1], eps, keep);
    keep.push_back(anchors[i + 1]);
  }
  return keep;
}

// Corner at v sharper than 120° (deflection from straight > 60°)? Exact integer, a=v-u, b=w-v:
// deflection>60° ⟺ angle(a,b)>60° ⟺ cos<1/2. dot<0 → true; else dot≥0 and 4·dot² < |a|²|b|².
bool tooSharp(const Point &u, const Point &v, const Point &w)
{
  const __int128 ax = v.x - u.x;
  const __int128 ay = v.y - u.y;
  const __int128 bx = w.x - v.x;
  const __int128 by = w.y - v.y;
  const __int128 dot = ax * bx + ay * by;
  if (dot < 0)
  {
    return true;
  }
  return 4 * dot * dot < (ax * ax + ay * ay) * (bx * bx + by * by);
}

// Chaikin cut point ¼ from v toward o, snapped to the integer grid (≤0.5 cell — v2-relax; predicates
// stay exact). 0.75/0.25 are exact in binary, so llround is deterministic across platforms.
Point cutToward(const Point &v, const Point &o)
{
  return Point{
      static_cast<std::int64_t>(std::llround(0.75 * static_cast<double>(v.x) + 0.25 * static_cast<double>(o.x))),
      static_cast<std::int64_t>(std::llround(0.75 * static_cast<double>(v.y) + 0.25 * static_cast<double>(o.y)))};
}

// Pointwise Chaikin corner-cutting: replace ONLY vertices forming a corner sharper than 120° by two cut
// points (¼ toward each neighbour); smooth runs untouched, so points are added only at sharp corners
// (not ×8 everywhere). Iterate until no corner exceeds the threshold (guarded). Endpoints and break-line
// anchors are fixed. Chaikin 1974 (GLOSSARY). For the SYNTHETIC test chart only (DECISIONS 2026-06-27).
std::vector<Point> roundSharpCorners(std::vector<Point> pts, const std::vector<Segment> &lines, std::int64_t margin)
{
  for (int pass = 0; pass < 8 && pts.size() >= 3; ++pass)
  {
    std::vector<Point> out{pts.front()};
    bool changed = false;
    for (std::size_t i = 1; i + 1 < pts.size(); ++i)
    {
      const Point &v = pts[i];
      if (nearBreakLine(v, lines, margin) || !tooSharp(pts[i - 1], v, pts[i + 1]))
      {
        out.push_back(v);
        continue;
      }
      out.push_back(cutToward(v, pts[i - 1]));
      out.push_back(cutToward(v, pts[i + 1]));
      changed = true;
    }
    out.push_back(pts.back());
    pts = std::move(out);
    if (!changed)
    {
      break;
    }
  }
  return pts;
}

// One chain's generalization parameters (bundled to keep appendSimplified within the arg-count limit).
struct GenParams
{
  std::int64_t eps;
  const std::vector<Segment> &lines;
  std::int64_t margin;
  bool smoothCorners;
};

void appendSimplified(const std::vector<Point> &chain, const GenParams &p, std::vector<Segment> &out)
{
  if (chain.size() < 2)
  {
    return;
  }
  const std::vector<int> keep = keepIndices(chain, p.eps, p.lines, p.margin);
  std::vector<Point> pts;
  pts.reserve(keep.size());
  for (int k : keep)
  {
    pts.push_back(chain[static_cast<std::size_t>(k)]);
  }
  if (p.smoothCorners)
  {
    pts = roundSharpCorners(std::move(pts), p.lines, p.margin);
  }
  for (std::size_t k = 0; k + 1 < pts.size(); ++k)
  {
    if (pts[k] != pts[k + 1])
    {
      out.push_back(Segment{pts[k], pts[k + 1]});
    }
  }
}

} // namespace

Contour generalizeContour(const Contour &contour, std::int64_t epsilonGrid, const std::vector<Segment> &breakLines,
                          std::int64_t protectMargin, bool smoothCorners)
{
  if (epsilonGrid <= 0)
  {
    return contour;
  }
  Contour out;
  out.level = contour.level;
  const GenParams params{epsilonGrid, breakLines, protectMargin, smoothCorners};
  for (const std::vector<Point> &chain : stitch(contour.segments))
  {
    appendSimplified(chain, params, out.segments);
  }
  return out;
}

} // namespace leadline
