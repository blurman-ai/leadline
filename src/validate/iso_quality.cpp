#include "validate/iso_quality.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <numeric>
#include <sstream>

#include "geomorph/segment_index.h"
#include "validate/iso_eye.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg2Rad = kPi / 180.0;
constexpr double kTol = 1e-3;
constexpr double kDs = 10.0;
constexpr double kDsShort = 3.0;
constexpr double kArm = 25.0;
constexpr double kStick = 100.0;
constexpr double kWorstTurnDeg = 40.0;

struct Chain
{
  std::vector<WorldPoint2> pts;
  std::vector<double> cum;
  double length = 0.0;
  bool closed = false;
};

struct ResampledChain
{
  std::vector<WorldPoint2> pts;
  std::vector<double> arc;
  bool closed = false;
};

struct AnalysisAccum
{
  std::vector<double> turns10;
  std::vector<double> turns25;
  double bendSum = 0.0;
  long flips = 0;
};

double ptDist(const WorldPoint2 &a, const WorldPoint2 &b) { return std::hypot(b.x - a.x, b.y - a.y); }

bool ptLess(const WorldPoint2 &a, const WorldPoint2 &b) { return a.x < b.x || (a.x == b.x && a.y < b.y); }

bool ptEq(const WorldPoint2 &a, const WorldPoint2 &b) { return a.x == b.x && a.y == b.y; }

bool segLess(const WorldSegment2 &u, const WorldSegment2 &v)
{
  const WorldPoint2 ua{u.x1, u.y1};
  const WorldPoint2 va{v.x1, v.y1};
  return !ptEq(ua, va) ? ptLess(ua, va) : ptLess({u.x2, u.y2}, {v.x2, v.y2});
}

double signedTurn(const WorldPoint2 &a, const WorldPoint2 &b, const WorldPoint2 &c)
{
  const double v1x = b.x - a.x;
  const double v1y = b.y - a.y;
  const double v2x = c.x - b.x;
  const double v2y = c.y - b.y;
  return std::atan2(v1x * v2y - v1y * v2x, v1x * v2x + v1y * v2y) / kDeg2Rad;
}

double percentile(std::vector<double> v, double p)
{
  if (v.size() <= 1)
  {
    return v.empty() ? 0.0 : v.front();
  }
  std::sort(v.begin(), v.end());
  const double idx = p * static_cast<double>(v.size() - 1);
  const std::size_t lo = static_cast<std::size_t>(std::floor(idx));
  const std::size_t hi = static_cast<std::size_t>(std::ceil(idx));
  const double frac = idx - static_cast<double>(lo);
  return v[lo] * (1.0 - frac) + v[hi] * frac;
}

WorldPoint2 pointAt(const Chain &c, double s)
{
  if (s <= 0.0)
  {
    return c.pts.front();
  }
  if (s >= c.length)
  {
    return c.pts.back();
  }
  const std::size_t hi = static_cast<std::size_t>(std::upper_bound(c.cum.begin(), c.cum.end(), s) - c.cum.begin());
  const std::size_t lo = hi - 1;
  const double span = c.cum[hi] - c.cum[lo];
  const double t = span > 0.0 ? (s - c.cum[lo]) / span : 0.0;
  return {c.pts[lo].x + t * (c.pts[hi].x - c.pts[lo].x), c.pts[lo].y + t * (c.pts[hi].y - c.pts[lo].y)};
}

std::vector<WorldSegment2> canonicalizeSegments(const std::vector<WorldSegment2> &segs)
{
  std::vector<WorldSegment2> out;
  out.reserve(segs.size());
  for (const WorldSegment2 &s : segs)
  {
    WorldPoint2 a{s.x1, s.y1};
    WorldPoint2 b{s.x2, s.y2};
    if (ptDist(a, b) <= 1e-9)
    {
      continue;
    }
    if (ptLess(b, a))
    {
      std::swap(a, b);
    }
    out.push_back({a.x, a.y, b.x, b.y});
  }
  std::sort(out.begin(), out.end(), segLess);
  return out;
}

struct UnionFind
{
  std::vector<std::size_t> parent;

  explicit UnionFind(std::size_t n) : parent(n) { std::iota(parent.begin(), parent.end(), 0); }

  std::size_t find(std::size_t x)
  {
    while (parent[x] != x)
    {
      parent[x] = parent[parent[x]];
      x = parent[x];
    }
    return x;
  }

  void unite(std::size_t a, std::size_t b)
  {
    a = find(a);
    b = find(b);
    if (a != b)
    {
      parent[std::max(a, b)] = std::min(a, b);
    }
  }
};

struct VertexCluster
{
  std::vector<WorldPoint2> uniquePts;
  std::vector<WorldPoint2> centers;
  std::vector<int> uniqueToCanon;
};

std::vector<WorldPoint2> sortedUniqueEndpoints(const std::vector<WorldSegment2> &segs)
{
  std::vector<WorldPoint2> pts;
  pts.reserve(segs.size() * 2);
  for (const WorldSegment2 &s : segs)
  {
    pts.push_back({s.x1, s.y1});
    pts.push_back({s.x2, s.y2});
  }
  std::sort(pts.begin(), pts.end(), ptLess);
  pts.erase(std::unique(pts.begin(), pts.end(), ptEq), pts.end());
  return pts;
}

UnionFind uniteWithinTol(const std::vector<WorldPoint2> &pts)
{
  UnionFind uf(pts.size());
  for (std::size_t i = 0; i < pts.size(); ++i)
  {
    for (std::size_t j = i + 1; j < pts.size() && pts[j].x - pts[i].x <= kTol; ++j)
    {
      if (std::fabs(pts[j].y - pts[i].y) <= kTol)
      {
        uf.unite(i, j);
      }
    }
  }
  return uf;
}

std::vector<std::pair<WorldPoint2, std::size_t>> clusterCentroids(const std::vector<WorldPoint2> &pts, UnionFind &uf)
{
  std::map<std::size_t, std::pair<WorldPoint2, std::size_t>> sums;
  for (std::size_t i = 0; i < pts.size(); ++i)
  {
    auto &acc = sums[uf.find(i)];
    acc.first.x += pts[i].x;
    acc.first.y += pts[i].y;
    ++acc.second;
  }
  std::vector<std::pair<WorldPoint2, std::size_t>> ordered;
  ordered.reserve(sums.size());
  for (const auto &[root, acc] : sums)
  {
    ordered.push_back({{acc.first.x / acc.second, acc.first.y / acc.second}, root});
  }
  std::sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) { return ptLess(a.first, b.first); });
  return ordered;
}

VertexCluster clusterEndpoints(const std::vector<WorldSegment2> &segs)
{
  VertexCluster vc;
  vc.uniquePts = sortedUniqueEndpoints(segs);
  UnionFind uf = uniteWithinTol(vc.uniquePts);
  const auto ordered = clusterCentroids(vc.uniquePts, uf);
  std::map<std::size_t, int> rootToCanon;
  for (std::size_t i = 0; i < ordered.size(); ++i)
  {
    vc.centers.push_back(ordered[i].first);
    rootToCanon[ordered[i].second] = static_cast<int>(i);
  }
  vc.uniqueToCanon.resize(vc.uniquePts.size());
  for (std::size_t i = 0; i < vc.uniquePts.size(); ++i)
  {
    vc.uniqueToCanon[i] = rootToCanon[uf.find(i)];
  }
  return vc;
}

int lookupVertex(const VertexCluster &vc, const WorldPoint2 &p)
{
  const auto it = std::lower_bound(vc.uniquePts.begin(), vc.uniquePts.end(), p, ptLess);
  return vc.uniqueToCanon[static_cast<std::size_t>(it - vc.uniquePts.begin())];
}

struct CanonicalGraph
{
  std::vector<WorldPoint2> pts;
  std::vector<std::vector<std::pair<int, std::size_t>>> adj;
  std::vector<char> used;
};

std::vector<std::pair<int, int>> canonicalEdges(const std::vector<WorldSegment2> &segs, const VertexCluster &vc)
{
  std::vector<std::pair<int, int>> edges;
  edges.reserve(segs.size());
  for (const WorldSegment2 &s : segs)
  {
    int u = lookupVertex(vc, {s.x1, s.y1});
    int v = lookupVertex(vc, {s.x2, s.y2});
    if (u != v)
    {
      edges.push_back(u < v ? std::make_pair(u, v) : std::make_pair(v, u));
    }
  }
  std::sort(edges.begin(), edges.end());
  return edges;
}

CanonicalGraph buildGraph(const std::vector<WorldSegment2> &segs)
{
  const VertexCluster vc = clusterEndpoints(segs);
  const std::vector<std::pair<int, int>> edges = canonicalEdges(segs, vc);
  CanonicalGraph g;
  g.pts = vc.centers;
  g.adj.resize(g.pts.size());
  g.used.assign(edges.size(), 0);
  for (std::size_t e = 0; e < edges.size(); ++e)
  {
    g.adj[static_cast<std::size_t>(edges[e].first)].push_back({edges[e].second, e});
    g.adj[static_cast<std::size_t>(edges[e].second)].push_back({edges[e].first, e});
  }
  for (auto &nbrs : g.adj)
  {
    std::sort(nbrs.begin(), nbrs.end());
  }
  return g;
}

void canonicalizeClosedChain(Chain &c)
{
  c.pts.pop_back();
  const auto minIt = std::min_element(c.pts.begin(), c.pts.end(), ptLess);
  std::rotate(c.pts.begin(), minIt, c.pts.end());
  if (c.pts.size() >= 3 && ptLess(c.pts.back(), c.pts[1]))
  {
    std::reverse(c.pts.begin() + 1, c.pts.end());
  }
  c.pts.push_back(c.pts.front());
}

void canonicalizeOpenChain(Chain &c)
{
  const std::size_t n = c.pts.size();
  for (std::size_t i = 0; i < n / 2; ++i)
  {
    if (!ptEq(c.pts[i], c.pts[n - 1 - i]))
    {
      if (ptLess(c.pts[n - 1 - i], c.pts[i]))
      {
        std::reverse(c.pts.begin(), c.pts.end());
      }
      return;
    }
  }
}

Chain finishChain(std::vector<WorldPoint2> pts)
{
  Chain c;
  c.pts = std::move(pts);
  c.closed = c.pts.size() >= 4 && ptEq(c.pts.front(), c.pts.back());
  if (c.closed)
  {
    canonicalizeClosedChain(c);
  }
  else
  {
    canonicalizeOpenChain(c);
  }
  c.cum.reserve(c.pts.size());
  c.cum.push_back(0.0);
  for (std::size_t k = 1; k < c.pts.size(); ++k)
  {
    c.cum.push_back(c.cum.back() + ptDist(c.pts[k - 1], c.pts[k]));
  }
  c.length = c.cum.back();
  return c;
}

bool stepGraph(CanonicalGraph &g, int &cur, std::vector<WorldPoint2> &pts)
{
  for (const auto &[nb, e] : g.adj[static_cast<std::size_t>(cur)])
  {
    if (g.used[e] == 0)
    {
      g.used[e] = 1;
      pts.push_back(g.pts[static_cast<std::size_t>(nb)]);
      cur = nb;
      return true;
    }
  }
  return false;
}

std::vector<WorldPoint2> walkFromEdge(CanonicalGraph &g, int start, int next, std::size_t firstEdge,
                                      bool stopAtJunction)
{
  g.used[firstEdge] = 1;
  std::vector<WorldPoint2> pts{g.pts[static_cast<std::size_t>(start)], g.pts[static_cast<std::size_t>(next)]};
  int cur = next;
  while (!(stopAtJunction && g.adj[static_cast<std::size_t>(cur)].size() != 2))
  {
    if (!stepGraph(g, cur, pts) || (!stopAtJunction && cur == start))
    {
      break;
    }
  }
  return pts;
}

bool chainLess(const Chain &a, const Chain &b)
{
  const std::size_t n = std::min(a.pts.size(), b.pts.size());
  for (std::size_t i = 0; i < n; ++i)
  {
    if (!ptEq(a.pts[i], b.pts[i]))
    {
      return ptLess(a.pts[i], b.pts[i]);
    }
  }
  return a.pts.size() < b.pts.size();
}

void collectWalks(CanonicalGraph &g, bool junctionsOnly, std::vector<Chain> &chains)
{
  for (std::size_t v = 0; v < g.pts.size(); ++v)
  {
    if (junctionsOnly && g.adj[v].size() == 2)
    {
      continue;
    }
    for (const auto &[nb, e] : g.adj[v])
    {
      if (g.used[e] == 0)
      {
        chains.push_back(finishChain(walkFromEdge(g, static_cast<int>(v), nb, e, junctionsOnly)));
      }
    }
  }
}

std::vector<Chain> stitchCanonical(const std::vector<WorldSegment2> &segs)
{
  CanonicalGraph g = buildGraph(segs);
  std::vector<Chain> chains;
  collectWalks(g, true, chains);
  collectWalks(g, false, chains);
  std::sort(chains.begin(), chains.end(), chainLess);
  return chains;
}

ResampledChain sampleUniform(const Chain &c, int count, double startArc, double step, bool closed)
{
  ResampledChain out;
  out.closed = closed;
  out.pts.reserve(static_cast<std::size_t>(count));
  out.arc.reserve(static_cast<std::size_t>(count));
  for (int k = 0; k < count; ++k)
  {
    const double s = startArc + static_cast<double>(k) * step;
    out.pts.push_back(pointAt(c, s));
    out.arc.push_back(s);
  }
  return out;
}

ResampledChain resampleCanonical(const Chain &c, double ds)
{
  if (c.closed)
  {
    if (c.length < 3.0 * ds - 1e-9)
    {
      return ResampledChain{{}, {}, true};
    }
    const int n = std::max(3, static_cast<int>(std::llround(c.length / ds)));
    return sampleUniform(c, n, 0.0, c.length / static_cast<double>(n), true);
  }
  if (c.length < ds - 1e-9)
  {
    return ResampledChain{{}, {}, false};
  }
  const int n = static_cast<int>(std::floor(c.length / ds + 1e-9));
  const double s0 = 0.5 * (c.length - static_cast<double>(n) * ds);
  return sampleUniform(c, n + 1, s0, ds, false);
}

std::vector<double> turnsOfResampled(const ResampledChain &rc)
{
  std::vector<double> th;
  const std::size_t n = rc.pts.size();
  if (n < 3)
  {
    return th;
  }
  if (rc.closed)
  {
    th.reserve(n);
    for (std::size_t k = 0; k < n; ++k)
    {
      th.push_back(signedTurn(rc.pts[(k + n - 1) % n], rc.pts[k], rc.pts[(k + 1) % n]));
    }
    return th;
  }
  th.reserve(n - 2);
  for (std::size_t k = 1; k + 1 < n; ++k)
  {
    th.push_back(signedTurn(rc.pts[k - 1], rc.pts[k], rc.pts[k + 1]));
  }
  return th;
}

void rawSegmentsAround(const Chain &c, double s, double &prevM, double &nextM)
{
  const std::size_t n = c.cum.size();
  std::size_t j = static_cast<std::size_t>(std::lower_bound(c.cum.begin(), c.cum.end(), s) - c.cum.begin());
  j = std::min(std::max<std::size_t>(j, 1), n - 2);
  if (j > 1 && std::fabs(c.cum[j - 1] - s) < std::fabs(c.cum[j] - s))
  {
    --j;
  }
  prevM = c.cum[j] - c.cum[j - 1];
  nextM = c.cum[j + 1] - c.cum[j];
}

// One direction change above `minTurnDeg` on a stitched, uniformly resampled polyline — the #198 turn
// population (spikes50 / maxTurn10 are read off the same sampling). Shared by the worst-turn listing,
// the #199 source-break field and the #199 excuse test, so all three see one definition of a break.
struct RawBreak
{
  WorldPoint2 at{};
  double turnDeg = 0.0;
  int chain = 0;
  double arcM = 0.0;
  double segPrevM = 0.0; // raw source arms either side of the break (not the 10 m sample step)
  double segNextM = 0.0;
};

std::vector<RawBreak> breaksOfSegments(const std::vector<WorldSegment2> &segs, double minTurnDeg, double ds)
{
  const std::vector<Chain> chains = stitchCanonical(canonicalizeSegments(segs));
  std::vector<RawBreak> out;
  for (std::size_t ci = 0; ci < chains.size(); ++ci)
  {
    const Chain &c = chains[ci];
    if (c.pts.size() < 3)
    {
      continue;
    }
    const ResampledChain rc = resampleCanonical(c, ds);
    const std::vector<double> th = turnsOfResampled(rc);
    for (std::size_t i = 0; i < th.size(); ++i)
    {
      if (std::fabs(th[i]) <= minTurnDeg)
      {
        continue;
      }
      const std::size_t idx = rc.closed ? i : i + 1;
      RawBreak b{rc.pts[idx], th[i], static_cast<int>(ci), rc.arc[idx], 0.0, 0.0};
      rawSegmentsAround(c, b.arcM, b.segPrevM, b.segNextM);
      out.push_back(b);
    }
  }
  return out;
}

// Median world-metre link of one rung (the fallback near radius of a rung with no neighbour).
double medianWorldLinkM(const std::vector<WorldSegment2> &segs)
{
  std::vector<double> lens;
  lens.reserve(segs.size());
  for (const WorldSegment2 &s : segs)
  {
    lens.push_back(std::hypot(s.x2 - s.x1, s.y2 - s.y1));
  }
  if (lens.empty())
  {
    return 0.0;
  }
  std::sort(lens.begin(), lens.end());
  return lens[lens.size() / 2];
}

long countInflections(const std::vector<double> &th, bool closed)
{
  std::vector<int> signs;
  signs.reserve(th.size());
  for (const double t : th)
  {
    if (std::fabs(t) >= 5.0)
    {
      signs.push_back(t > 0.0 ? 1 : -1);
    }
  }
  long flips = 0;
  for (std::size_t i = 1; i < signs.size(); ++i)
  {
    if (signs[i] != signs[i - 1])
    {
      ++flips;
    }
  }
  if (closed && signs.size() >= 2 && signs.front() != signs.back())
  {
    ++flips;
  }
  return flips;
}

double wrapArc(double s, double len)
{
  const double r = std::fmod(s, len);
  return r < 0.0 ? r + len : r;
}

void accumulateArmTurns(const Chain &c, const ResampledChain &rc, std::vector<double> &turns25)
{
  if (c.closed)
  {
    if (c.length <= 2.0 * kArm + 1e-9)
    {
      return;
    }
    for (const double s : rc.arc)
    {
      turns25.push_back(
          signedTurn(pointAt(c, wrapArc(s - kArm, c.length)), pointAt(c, s), pointAt(c, wrapArc(s + kArm, c.length))));
    }
    return;
  }
  for (const double s : rc.arc)
  {
    if (s - kArm >= -1e-9 && s + kArm <= c.length + 1e-9)
    {
      turns25.push_back(signedTurn(pointAt(c, s - kArm), pointAt(c, s), pointAt(c, s + kArm)));
    }
  }
}

double maxChainStickTurn(const Chain &c)
{
  double best = 0.0;
  for (std::size_t i = 1; i + 1 < c.pts.size(); ++i)
  {
    if (ptDist(c.pts[i - 1], c.pts[i]) > kStick || ptDist(c.pts[i], c.pts[i + 1]) > kStick)
    {
      best = std::max(best, std::fabs(signedTurn(c.pts[i - 1], c.pts[i], c.pts[i + 1])));
    }
  }
  if (c.closed && c.pts.size() >= 4)
  {
    const WorldPoint2 &prev = c.pts[c.pts.size() - 2];
    if (ptDist(prev, c.pts[0]) > kStick || ptDist(c.pts[0], c.pts[1]) > kStick)
    {
      best = std::max(best, std::fabs(signedTurn(prev, c.pts[0], c.pts[1])));
    }
  }
  return best;
}

std::uint64_t hashChains(const std::vector<Chain> &chains)
{
  std::uint64_t h = kFnv1aOffset;
  fnv1aHashInt64(h, static_cast<std::int64_t>(chains.size()));
  for (const Chain &c : chains)
  {
    fnv1aHashInt64(h, static_cast<std::int64_t>(c.pts.size()));
    fnv1aHashInt64(h, c.closed ? 1 : 0);
    for (const WorldPoint2 &p : c.pts)
    {
      fnv1aHashRounded(h, p.x);
      fnv1aHashRounded(h, p.y);
    }
  }
  return h;
}

void accumulateChain(const Chain &c, IsoQualityMetrics &m, AnalysisAccum &acc)
{
  m.totalLengthM += c.length;
  if (c.pts.size() < 2)
  {
    return;
  }
  const ResampledChain rc = resampleCanonical(c, kDs);
  const std::vector<double> th = turnsOfResampled(rc);
  const double effDs = (c.closed && !rc.pts.empty()) ? c.length / static_cast<double>(rc.pts.size()) : kDs;
  for (const double t : th)
  {
    acc.turns10.push_back(t);
    const double rad = t * kDeg2Rad;
    acc.bendSum += rad * rad / effDs;
  }
  for (const double t : turnsOfResampled(resampleCanonical(c, kDsShort)))
  {
    m.maxTurn3 = std::max(m.maxTurn3, std::fabs(t));
  }
  acc.flips += countInflections(th, c.closed);
  accumulateArmTurns(c, rc, acc.turns25);
  m.maxStickTurn = std::max(m.maxStickTurn, maxChainStickTurn(c));
}

void finalizeMetrics(const AnalysisAccum &acc, IsoQualityMetrics &m)
{
  std::vector<double> abs10;
  abs10.reserve(acc.turns10.size());
  for (const double t : acc.turns10)
  {
    abs10.push_back(std::fabs(t));
    if (std::fabs(t) > 50.0)
    {
      ++m.spikes50;
    }
  }
  m.maxTurn10 = abs10.empty() ? 0.0 : *std::max_element(abs10.begin(), abs10.end());
  m.p99Turn10 = percentile(abs10, 0.99);
  for (const double t : acc.turns25)
  {
    m.maxTurn25 = std::max(m.maxTurn25, std::fabs(t));
  }
  if (m.totalLengthM > 1e-9)
  {
    m.wiggleKm = static_cast<double>(acc.flips) / (m.totalLengthM / 1000.0);
    m.bendEnergy = (acc.bendSum / m.totalLengthM) * 1e4;
  }
}

void appendReason(std::string &reason, const char *tag)
{
  if (!reason.empty())
  {
    reason += ",";
  }
  reason += tag;
}

// What the gate judges: the raw turn population, or the #199 breaks the derived rule does not excuse.
int spikesOf(const IsoQualityMetrics &m) { return m.hasBreakField ? m.unexcusedSpikes50 : m.spikes50; }

double worstTurnOf(const IsoQualityMetrics &m) { return m.hasBreakField ? m.maxUnexcusedTurn10 : m.maxTurn10; }

void checkShapeThresholds(const IsoQualityMetrics &ref, const IsoQualityMetrics &rec, IsoQualityGate &g)
{
  if (spikesOf(rec) > spikesOf(ref) + 2)
  {
    appendReason(g.reason, "spikes50");
  }
  if (worstTurnOf(rec) > std::max(60.0, worstTurnOf(ref) + 15.0))
  {
    appendReason(g.reason, "maxTurn10");
  }
  if (rec.maxTurn3 > std::max(65.0, 1.4 * ref.maxTurn3))
  {
    appendReason(g.reason, "maxTurn3");
  }
  if (g.wiggleRatio > 1.6)
  {
    appendReason(g.reason, "wiggleRatio");
  }
  if (rec.maxStickTurn > 50.0)
  {
    appendReason(g.reason, "maxStickTurn");
  }
}

bool parseDoubleToken(const std::string &token, const std::string &prefix, double &out)
{
  if (token.rfind(prefix, 0) != 0)
  {
    return false;
  }
  std::istringstream ss(token.substr(prefix.size()));
  double v = 0.0;
  if (!(ss >> v))
  {
    return false;
  }
  out = v;
  return true;
}

void parseMetaLine(std::istringstream &ss, PlotMetaDistance &meta)
{
  std::string tok;
  while (ss >> tok)
  {
    if (parseDoubleToken(tok, "recon_mean=", meta.reconMean))
    {
      meta.hasReconMean = true;
    }
    else if (parseDoubleToken(tok, "recon_p95=", meta.reconP95))
    {
      meta.hasReconP95 = true;
    }
  }
}

SegmentIndex buildWorldSegIndex(const std::vector<WorldSegment2> &segs)
{
  std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> pairs(segs.size());
  std::transform(segs.begin(), segs.end(), pairs.begin(), [](const WorldSegment2 &s)
                 { return std::make_pair(std::array<double, 2>{s.x1, s.y1}, std::array<double, 2>{s.x2, s.y2}); });
  SegmentIndex idx;
  idx.build(pairs);
  return idx;
}

} // namespace

WorldBox2 bboxOfSegments(const std::vector<WorldSegment2> &segs, double padM)
{
  WorldBox2 box;
  if (segs.empty())
  {
    return box;
  }
  box.x0 = std::numeric_limits<double>::infinity();
  box.y0 = std::numeric_limits<double>::infinity();
  box.x1 = -std::numeric_limits<double>::infinity();
  box.y1 = -std::numeric_limits<double>::infinity();
  for (const WorldSegment2 &s : segs)
  {
    box.x0 = std::min({box.x0, s.x1, s.x2});
    box.x1 = std::max({box.x1, s.x1, s.x2});
    box.y0 = std::min({box.y0, s.y1, s.y2});
    box.y1 = std::max({box.y1, s.y1, s.y2});
  }
  box.x0 -= padM;
  box.x1 += padM;
  box.y0 -= padM;
  box.y1 += padM;
  box.valid = true;
  return box;
}

std::vector<WorldSegment2> filterSegmentsByBox(const std::vector<WorldSegment2> &segs, const WorldBox2 &box,
                                               IsoQualityFilterReport &report)
{
  report = {};
  report.inputSegments = segs.size();
  std::vector<WorldSegment2> out;
  out.reserve(segs.size());
  for (const WorldSegment2 &s : segs)
  {
    const double len = std::hypot(s.x2 - s.x1, s.y2 - s.y1);
    report.inputLengthM += len;
    const bool inside = !box.valid || (s.x1 >= box.x0 && s.x1 <= box.x1 && s.x2 >= box.x0 && s.x2 <= box.x1 &&
                                       s.y1 >= box.y0 && s.y1 <= box.y1 && s.y2 >= box.y0 && s.y2 <= box.y1);
    if (inside)
    {
      out.push_back(s);
      ++report.keptSegments;
      report.keptLengthM += len;
    }
    else
    {
      ++report.excludedSegments;
      report.excludedLengthM += len;
    }
  }
  return out;
}

IsoQualityMetrics analyzeIsoQuality(const std::vector<WorldSegment2> &segs)
{
  IsoQualityMetrics m;
  const std::vector<WorldSegment2> canon = canonicalizeSegments(segs);
  m.segmentCount = canon.size();
  std::vector<double> segLens;
  segLens.reserve(canon.size());
  for (const WorldSegment2 &s : canon)
  {
    segLens.push_back(std::hypot(s.x2 - s.x1, s.y2 - s.y1));
  }
  m.maxSegM = segLens.empty() ? 0.0 : *std::max_element(segLens.begin(), segLens.end());
  m.p95SegM = percentile(segLens, 0.95);
  const std::vector<Chain> chains = stitchCanonical(canon);
  m.chainCount = chains.size();
  m.sampleHash = hashChains(chains);
  AnalysisAccum acc;
  for (const Chain &c : chains)
  {
    accumulateChain(c, m, acc);
  }
  finalizeMetrics(acc, m);
  return m;
}

IsoQualityMetrics analyzeIsoQuality(const std::vector<WorldSegment2> &segs, const IsoBreakField &field,
                                    const IsoStrip &strip)
{
  IsoQualityMetrics m = analyzeIsoQuality(segs);
  const IsoBreakReport rep = field.excuse(segs, strip);
  m.hasBreakField = true;
  m.unexcusedSpikes50 = static_cast<int>(rep.unexcused);
  m.maxUnexcusedTurn10 = rep.maxUnexcusedTurnDeg;
  return m;
}

IsoQualityGate evaluateIsoQualityGate(const IsoQualityMetrics &ref, const IsoQualityMetrics &rec,
                                      const IsoQualityFilterReport *filterReport, bool voidZeroMeta)
{
  IsoQualityGate g;
  g.reason.clear();
  if (ref.segmentCount == 0 || ref.totalLengthM <= 1e-9)
  {
    appendReason(g.reason, "empty_ref");
  }
  if (rec.segmentCount == 0 || rec.totalLengthM <= 1e-9)
  {
    const bool dropped = filterReport != nullptr && filterReport->inputSegments > 0;
    appendReason(g.reason, dropped ? "empty_after_filter" : "empty_recon");
  }
  if (voidZeroMeta)
  {
    appendReason(g.reason, "zero_meta_distance");
  }
  g.wiggleRatio = ref.wiggleKm > 1e-9 ? rec.wiggleKm / ref.wiggleKm : (rec.wiggleKm > 1e-9 ? 1e9 : 1.0);
  g.energyRatio = ref.bendEnergy > 1e-12 ? rec.bendEnergy / ref.bendEnergy : (rec.bendEnergy > 1e-12 ? 1e9 : 1.0);
  if (g.reason.empty())
  {
    checkShapeThresholds(ref, rec, g);
  }
  g.fail = !g.reason.empty();
  g.reason = g.fail ? g.reason : "PASS";
  return g;
}

void collectIsoQualityWorstTurns(const std::vector<WorldSegment2> &segs, const std::string &file,
                                 std::vector<IsoQualityTurnHit> &hits)
{
  for (const RawBreak &b : breaksOfSegments(segs, kWorstTurnDeg, kDs))
  {
    hits.push_back(IsoQualityTurnHit{file, b.chain, b.at, b.turnDeg, b.segPrevM, b.segNextM});
  }
}
std::optional<PlotDistanceStats> measureSegmentMidpointDistances(const std::vector<WorldSegment2> &fromSegs,
                                                                 const std::vector<WorldSegment2> &toSegs)
{
  if (fromSegs.empty() || toSegs.empty())
  {
    return std::nullopt;
  }
  const SegmentIndex idx = buildWorldSegIndex(toSegs);
  std::vector<double> dists;
  dists.reserve(fromSegs.size());
  double sum = 0.0;
  for (const WorldSegment2 &s : fromSegs)
  {
    std::array<double, 2> q{};
    const std::array<double, 2> mid{0.5 * (s.x1 + s.x2), 0.5 * (s.y1 + s.y2)};
    if (idx.nearest(mid, q))
    {
      const double d = std::hypot(q[0] - mid[0], q[1] - mid[1]);
      dists.push_back(d);
      sum += d;
    }
  }
  return dists.empty() ? std::nullopt
                       : std::optional<PlotDistanceStats>(PlotDistanceStats{
                             dists.size(), sum / static_cast<double>(dists.size()), percentile(dists, 0.95)});
}

bool hasVoidZeroMetaDistance(const PlotMetaDistance &meta, const std::vector<WorldSegment2> &refSegs,
                             const std::vector<WorldSegment2> &reconSegs)
{
  if (!meta.hasReconMean || !meta.hasReconP95 || meta.reconMean != 0.0 || meta.reconP95 != 0.0)
  {
    return false;
  }
  const std::optional<PlotDistanceStats> actual = measureSegmentMidpointDistances(reconSegs, refSegs);
  return actual.has_value() && actual->meanM > 1e-3;
}

void parsePlanLine(std::istringstream &ss, std::map<std::string, std::size_t> &index, PlotFileData &out)
{
  std::string label;
  WorldSegment2 seg;
  if (ss >> label >> seg.x1 >> seg.y1 >> seg.x2 >> seg.y2)
  {
    auto [it, inserted] = index.emplace(label, out.groups.size());
    if (inserted)
    {
      out.groups.push_back({label, {}});
    }
    out.groups[it->second].second.push_back(seg);
  }
}

bool readIsoQualityPlot(const std::string &path, PlotFileData &out)
{
  out = {};
  std::ifstream in(path);
  if (!in)
  {
    return false;
  }
  std::map<std::string, std::size_t> index;
  std::string line;
  while (std::getline(in, line))
  {
    std::istringstream ss(line);
    std::string kind;
    if (!(ss >> kind))
    {
      continue;
    }
    if (kind == "META")
    {
      parseMetaLine(ss, out.meta);
    }
    else if (kind == "PLAN")
    {
      parsePlanLine(ss, index, out);
    }
  }
  return true;
}

// ---- #199: "near a source-isobath break", derived from the chart's own density ---------------

std::vector<IsoLevelSegments> isoLevelSegmentsFromChart(const SparseChart &chart, const Quantizer &quant)
{
  std::map<double, std::vector<WorldSegment2>> byLevel;
  for (const Contour &c : chart.contours)
  {
    std::vector<WorldSegment2> &segs = byLevel[c.level];
    for (const Segment &s : c.segments)
    {
      segs.push_back({quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x), quant.toWorldY(s.b.y)});
    }
  }
  std::vector<IsoLevelSegments> out;
  out.reserve(byLevel.size());
  for (auto &[level, segs] : byLevel)
  {
    out.push_back(IsoLevelSegments{level, std::move(segs)});
  }
  return out;
}

void IsoBreakField::build(const std::vector<IsoLevelSegments> &contours)
{
  contours_ = contours;
  std::sort(contours_.begin(), contours_.end(),
            [](const IsoLevelSegments &a, const IsoLevelSegments &b) { return a.level < b.level; });
  index_.clear();
  medianLinkM_.clear();
  sites_.clear();
  index_.reserve(contours_.size());
  medianLinkM_.reserve(contours_.size());
  for (const IsoLevelSegments &rung : contours_)
  {
    index_.push_back(buildWorldSegIndex(canonicalizeSegments(rung.segments)));
    medianLinkM_.push_back(medianWorldLinkM(rung.segments));
  }
  for (std::size_t i = 0; i < contours_.size(); ++i)
  {
    appendRungSites(i);
  }
}

void IsoBreakField::appendRungSites(std::size_t rung)
{
  for (const RawBreak &b : breaksOfSegments(contours_[rung].segments, kIsoBreakDeg, kIsoBreakStepM))
  {
    const double shallower = rung > 0 ? reachM(rung, rung - 1, b.at) : 0.0;
    const double deeper = rung + 1 < contours_.size() ? reachM(rung, rung + 1, b.at) : 0.0;
    const double fallback = medianLinkM_[rung];
    sites_.push_back(IsoBreakSite{b.at, contours_[rung].level, std::fabs(b.turnDeg),
                                  shallower > 0.0 ? shallower : fallback, deeper > 0.0 ? deeper : fallback,
                                  std::max({shallower, deeper, fallback})});
  }
}

IsoStrip IsoBreakField::bracketStrip(double level) const
{
  IsoStrip out;
  bool haveLower = false;
  std::size_t lower = 0;
  for (std::size_t i = 0; i < contours_.size(); ++i)
  {
    if (contours_[i].level < level - 1e-9)
    {
      lower = i;
      haveLower = true;
    }
    else if (contours_[i].level > level + 1e-9)
    {
      if (!haveLower)
      {
        return out;
      }
      out.shallow = lower;
      out.deep = i;
      return out;
    }
  }
  return out;
}

double IsoBreakField::reachM(std::size_t rung, std::size_t other, const WorldPoint2 &p) const
{
  if (rung >= index_.size() || other >= index_.size() || rung == other)
  {
    return 0.0;
  }
  std::array<double, 2> q{};
  if (!index_[other].nearest({p.x, p.y}, q))
  {
    return 0.0;
  }
  return std::hypot(q[0] - p.x, q[1] - p.y);
}

double IsoBreakField::nearRadiusAt(std::size_t rung, const WorldPoint2 &p) const
{
  if (rung >= index_.size())
  {
    return 0.0;
  }
  double best = 0.0;
  if (rung > 0)
  {
    best = std::max(best, reachM(rung, rung - 1, p));
  }
  if (rung + 1 < index_.size())
  {
    best = std::max(best, reachM(rung, rung + 1, p));
  }
  return best > 0.0 ? best : medianLinkM_[rung];
}

namespace
{

// The reach of one source break into the strip (shallow, deep). A break on the shallow rung reaches
// with its deep-side radius, a break on the deep rung with its shallow-side radius; a break on any
// other rung is not evidence for this strip.
bool siteReach(const IsoBreakField &field, const IsoBreakSite &site, const IsoStrip &strip, double &reachM)
{
  if (!strip.valid() || strip.shallow >= field.contours().size() || strip.deep >= field.contours().size())
  {
    return false;
  }
  if (site.level == field.contours()[strip.shallow].level)
  {
    reachM = site.nearDeepM;
    return true;
  }
  if (site.level == field.contours()[strip.deep].level)
  {
    reachM = site.nearShallowM;
    return true;
  }
  return false;
}

} // namespace

namespace
{

// The reach of every field site into `strip` (-1 = not evidence for this strip); `emptySource` stays
// true when no site can speak for the strip at all.
std::vector<double> reachTable(const IsoBreakField &field, const IsoStrip &strip, bool &emptySource)
{
  std::vector<double> reach(field.sites().size(), -1.0);
  emptySource = true;
  for (std::size_t si = 0; si < field.sites().size(); ++si)
  {
    double r = 0.0;
    if (siteReach(field, field.sites()[si], strip, r))
    {
      reach[si] = r;
      emptySource = false;
    }
  }
  return reach;
}

// One measured break and the best source break over it: the one with the smallest (distance - reach).
struct BreakCover
{
  bool excused = false;
  IsoBreakHit hit{};
};

BreakCover coverOf(const std::vector<IsoBreakSite> &sites, const std::vector<double> &reach, const RawBreak &b)
{
  BreakCover out;
  bool found = false;
  double bestScore = 0.0;
  for (std::size_t si = 0; si < sites.size(); ++si)
  {
    if (reach[si] < 0.0)
    {
      continue;
    }
    const double d = std::hypot(sites[si].at.x - b.at.x, sites[si].at.y - b.at.y);
    const double score = d - reach[si];
    if (!found || score < bestScore)
    {
      found = true;
      bestScore = score;
      out.hit = IsoBreakHit{b.at, std::fabs(b.turnDeg), d, reach[si]};
    }
  }
  out.excused = found && bestScore <= 0.0;
  return out;
}

// Book one measured break into the report: excused breaks go to the worst-excused list, everything
// else (including a field that cannot speak for the strip) counts as unexcused.
void recordBreak(IsoBreakReport &rep, const BreakCover &cover, const RawBreak &b)
{
  if (cover.excused)
  {
    ++rep.excused;
    rep.worstExcused.push_back(cover.hit);
    return;
  }
  ++rep.unexcused;
  rep.maxUnexcusedTurnDeg = std::max(rep.maxUnexcusedTurnDeg, std::fabs(b.turnDeg));
  if (cover.hit.nearM > 0.0)
  {
    rep.worstUnexcused.push_back(cover.hit);
  }
}

void keepWorstBreaks(std::vector<IsoBreakHit> &worst, std::size_t worstMax)
{
  std::sort(worst.begin(), worst.end(),
            [](const IsoBreakHit &a, const IsoBreakHit &b)
            {
              if (a.turnDeg != b.turnDeg)
              {
                return a.turnDeg > b.turnDeg;
              }
              return a.at.x < b.at.x || (a.at.x == b.at.x && a.at.y < b.at.y);
            });
  if (worst.size() > worstMax)
  {
    worst.resize(worstMax);
  }
}

} // namespace

IsoBreakReport IsoBreakField::excuse(const std::vector<WorldSegment2> &measuredSegs, const IsoStrip &strip,
                                     std::size_t worstMax) const
{
  IsoBreakReport rep;
  const std::vector<RawBreak> measured = breaksOfSegments(measuredSegs, kIsoBreakDeg, kIsoBreakStepM);
  rep.breaks = measured.size();
  rep.emptySample = measured.empty();
  const std::vector<double> reach = reachTable(*this, strip, rep.emptySource);
  std::vector<IsoBreakHit> hits;
  for (const RawBreak &b : measured)
  {
    recordBreak(rep, coverOf(sites_, reach, b), b);
  }
  keepWorstBreaks(rep.worstExcused, worstMax);
  keepWorstBreaks(rep.worstUnexcused, worstMax);
  return rep;
}

} // namespace leadline
