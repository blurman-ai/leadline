#include "validate/iso_quality.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <sstream>
#include <string>
#include <unordered_map>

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

namespace
{

// Shoelace area of a closed ring given without its repeated tail point.
double ringAreaM2(const std::vector<WorldPoint2> &ring)
{
  double twice = 0.0;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const WorldPoint2 &p = ring[i];
    const WorldPoint2 &q = ring[(i + 1) % ring.size()];
    twice += p.x * q.y - q.x * p.y;
  }
  return 0.5 * twice;
}

IsoClosedLoop loopOf(const Chain &c)
{
  const std::vector<WorldPoint2> ring(c.pts.begin(), c.pts.end() - 1);
  IsoClosedLoop loop;
  loop.perimeterM = c.length;
  loop.areaM2 = std::fabs(ringAreaM2(ring));
  loop.bbox.valid = true;
  loop.bbox.x0 = loop.bbox.x1 = ring.front().x;
  loop.bbox.y0 = loop.bbox.y1 = ring.front().y;
  double ax = 0.0;
  double ay = 0.0;
  for (const WorldPoint2 &p : ring)
  {
    loop.bbox.x0 = std::min(loop.bbox.x0, p.x);
    loop.bbox.x1 = std::max(loop.bbox.x1, p.x);
    loop.bbox.y0 = std::min(loop.bbox.y0, p.y);
    loop.bbox.y1 = std::max(loop.bbox.y1, p.y);
    ax += p.x;
    ay += p.y;
  }
  loop.centroid = WorldPoint2{ax / static_cast<double>(ring.size()), ay / static_cast<double>(ring.size())};
  return loop;
}

} // namespace

std::vector<IsoClosedLoop> closedLoops(const std::vector<WorldSegment2> &segs)
{
  std::vector<IsoClosedLoop> loops;
  for (const Chain &c : stitchCanonical(canonicalizeSegments(segs)))
  {
    if (!c.closed || c.pts.size() < 4 || !(c.length > 1e-9))
    {
      continue;
    }
    loops.push_back(loopOf(c));
  }
  return loops;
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

// ---- #207: whole-file x-ray of a product `.iso` ---------------------------------------------

namespace
{

// Even-odd ray cast in world metres. Boundary hits are ambiguous and resolve to one side; a ring's own
// segments are measure-zero against the chart's data, so this never decides a verdict on its own.
bool polygonContains(const std::vector<WorldPoint2> &poly, double x, double y)
{
  if (poly.size() < 3)
  {
    return false;
  }
  bool inside = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
  {
    const WorldPoint2 &a = poly[i];
    const WorldPoint2 &b = poly[j];
    if ((a.y > y) == (b.y > y))
    {
      continue;
    }
    const double crossingX = a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
    if (crossingX > x)
    {
      inside = !inside;
    }
  }
  return inside;
}

// Endpoint snapping for ring assembly: quantized cell lookup with a 3x3 neighbourhood probe, so two
// endpoints of the same TIN edge join whatever side of a cell boundary they fell on. Ids are handed out
// in segment order, which is what makes the assembler deterministic.
class RingNodeTable
{
public:
  explicit RingNodeTable(double tolM) : tol_(tolM > 0.0 ? tolM : kRingJoinTolM) {}

  [[nodiscard]] std::size_t node(const WorldPoint2 &p)
  {
    const long long qx = static_cast<long long>(std::llround(p.x / tol_));
    const long long qy = static_cast<long long>(std::llround(p.y / tol_));
    std::size_t found = 0;
    if (nearestAround(qx, qy, p, found))
    {
      return found;
    }
    pos_.push_back(p);
    cells_[cellKey(qx, qy)].push_back(pos_.size() - 1);
    return pos_.size() - 1;
  }

  [[nodiscard]] const std::vector<WorldPoint2> &positions() const { return pos_; }

private:
  [[nodiscard]] static std::uint64_t cellKey(long long qx, long long qy)
  {
    return static_cast<std::uint64_t>(qx) * 0x9E3779B97F4A7C15ull ^ (static_cast<std::uint64_t>(qy) << 1);
  }

  // Nearest existing node within the snap tolerance over the 3x3 cell neighbourhood of (qx, qy).
  [[nodiscard]] bool nearestAround(long long qx, long long qy, const WorldPoint2 &p, std::size_t &id) const
  {
    bool found = false;
    double bestD = tol_;
    for (int dy = -1; dy <= 1; ++dy)
    {
      for (int dx = -1; dx <= 1; ++dx)
      {
        const auto cell = cells_.find(cellKey(qx + dx, qy + dy));
        if (cell == cells_.end())
        {
          continue;
        }
        for (const std::size_t candidate : cell->second)
        {
          const double d = std::hypot(pos_[candidate].x - p.x, pos_[candidate].y - p.y);
          if (d <= tol_ && (!found || d < bestD))
          {
            bestD = d;
            id = candidate;
            found = true;
          }
        }
      }
    }
    return found;
  }

  double tol_;
  std::vector<WorldPoint2> pos_;
  std::unordered_map<std::uint64_t, std::vector<std::size_t>> cells_;
};

using RingAdjacency = std::vector<std::vector<std::pair<std::size_t, std::size_t>>>; // node -> (node, segment)

// The snapped segment graph of one level plus what the assembler needs to consume it exactly once.
struct RingGraph
{
  std::vector<std::pair<std::size_t, std::size_t>> ends;
  RingAdjacency adj;
  std::vector<bool> segmentSeen;
  std::vector<WorldPoint2> positions;
};

// One connected piece of that graph.
struct RingComponent
{
  std::vector<std::size_t> segments;
  std::vector<std::size_t> nodes;
};

// How a component closes. Only a Cycle is a ring; the other two are counted, never dropped silently.
enum class ComponentShape : std::uint8_t
{
  Cycle,
  Open,   // has a degree-1 end: a line that stops (chart/TIN boundary, or a masked-out break)
  Pinched // no degree-1 end but not 2-regular: two loops touching at one vertex
};

void buildRingGraph(const std::vector<WorldSegment2> &segs, double joinTolM, RingGraph &graph)
{
  RingNodeTable nodes(joinTolM);
  graph.ends.clear();
  graph.ends.reserve(segs.size());
  for (const WorldSegment2 &s : segs)
  {
    const std::size_t u = nodes.node({s.x1, s.y1});
    const std::size_t v = nodes.node({s.x2, s.y2});
    if (u != v)
    {
      graph.ends.push_back({u, v});
    }
  }
  graph.positions = nodes.positions();
  graph.adj.assign(graph.positions.size(), {});
  for (std::size_t i = 0; i < graph.ends.size(); ++i)
  {
    graph.adj[graph.ends[i].first].push_back({graph.ends[i].second, i});
    graph.adj[graph.ends[i].second].push_back({graph.ends[i].first, i});
  }
  graph.segmentSeen.assign(graph.ends.size(), false);
}

// Both endpoints of the seed segment seed the stack: the caller has already marked it seen, so seeding
// one endpoint only would make the traversal unable to cross it and split the component in two.
void collectComponent(std::size_t firstSegment, RingGraph &graph, RingComponent &out)
{
  std::vector<std::size_t> stack{graph.ends[firstSegment].first, graph.ends[firstSegment].second};
  std::vector<bool> nodeSeen(graph.adj.size(), false);
  while (!stack.empty())
  {
    const std::size_t n = stack.back();
    stack.pop_back();
    if (nodeSeen[n])
    {
      continue;
    }
    nodeSeen[n] = true;
    out.nodes.push_back(n);
    for (const auto &e : graph.adj[n])
    {
      if (graph.segmentSeen[e.second])
      {
        continue;
      }
      graph.segmentSeen[e.second] = true;
      out.segments.push_back(e.second);
      stack.push_back(e.first);
    }
  }
}

ComponentShape shapeOf(const RingComponent &component, const RingAdjacency &adj)
{
  bool allDegreeTwo = true;
  bool anyDegreeOne = false;
  for (const std::size_t n : component.nodes)
  {
    allDegreeTwo = allDegreeTwo && adj[n].size() == 2;
    anyDegreeOne = anyDegreeOne || adj[n].size() == 1;
  }
  return allDegreeTwo ? ComponentShape::Cycle : (anyDegreeOne ? ComponentShape::Open : ComponentShape::Pinched);
}

// Walk one 2-regular component into an ordered vertex ring. Adjacency insertion order (segment order)
// makes the walk deterministic, and the direction is irrelevant to every metric computed from it.
bool walkRing(std::size_t start, const RingAdjacency &adj, const std::vector<WorldPoint2> &pos,
              std::vector<WorldPoint2> &out)
{
  std::size_t cur = start;
  std::size_t incoming = std::numeric_limits<std::size_t>::max();
  do
  {
    out.push_back(pos[cur]);
    std::size_t next = std::numeric_limits<std::size_t>::max();
    for (const auto &e : adj[cur])
    {
      if (e.second != incoming)
      {
        next = e.first;
        incoming = e.second;
        break;
      }
    }
    if (next == std::numeric_limits<std::size_t>::max())
    {
      return false;
    }
    cur = next;
  } while (cur != start);
  return out.size() >= 3;
}

void finishRing(IsoRing &ring, const std::vector<WorldPoint2> &vertices)
{
  double area2 = 0.0;
  for (std::size_t i = 0, j = vertices.size() - 1; i < vertices.size(); j = i++)
  {
    ring.perimeterM += std::hypot(vertices[i].x - vertices[j].x, vertices[i].y - vertices[j].y);
    area2 += vertices[j].x * vertices[i].y - vertices[i].x * vertices[j].y;
  }
  ring.areaM2 = std::fabs(0.5 * area2);
  for (const WorldPoint2 &p : vertices)
  {
    ring.box.x0 = ring.box.valid ? std::min(ring.box.x0, p.x) : p.x;
    ring.box.y0 = ring.box.valid ? std::min(ring.box.y0, p.y) : p.y;
    ring.box.x1 = ring.box.valid ? std::max(ring.box.x1, p.x) : p.x;
    ring.box.y1 = ring.box.valid ? std::max(ring.box.y1, p.y) : p.y;
    ring.box.valid = true;
  }
  ring.vertices = vertices;
}

void bookSounding(IsoRingEvidence &ev, double depth, double level)
{
  const double delta = std::fabs(depth - level);
  if (ev.soundingsInside == 0)
  {
    ev.minDepthInside = depth;
    ev.maxDepthInside = depth;
    ev.minLevelDeltaM = delta;
    ev.maxLevelDeltaM = delta;
  }
  else
  {
    ev.minDepthInside = std::min(ev.minDepthInside, depth);
    ev.maxDepthInside = std::max(ev.maxDepthInside, depth);
    ev.minLevelDeltaM = std::min(ev.minLevelDeltaM, delta);
    ev.maxLevelDeltaM = std::max(ev.maxLevelDeltaM, delta);
  }
  ++ev.soundingsInside;
}

void growBox(WorldBox2 &box, double x, double y)
{
  box.x0 = box.valid ? std::min(box.x0, x) : x;
  box.y0 = box.valid ? std::min(box.y0, y) : y;
  box.x1 = box.valid ? std::max(box.x1, x) : x;
  box.y1 = box.valid ? std::max(box.y1, y) : y;
  box.valid = true;
}

} // namespace

namespace
{

// One `L <level> <count>` row plus its segment rows; a short row (an ISO2 file missing its confidence
// columns) is a parse failure, never a defaulted 0. ISO2 has a seventh column since #257, the evidence class.
bool readIsoLevel(std::istream &in, std::size_t columns, IsoGridLevel &level)
{
  std::size_t count = 0;
  if (!(in >> level.level >> count))
  {
    return false;
  }
  level.segments.clear();
  level.segments.reserve(count);
  for (std::size_t i = 0; i < count; ++i)
  {
    IsoGridSegment seg;
    if (!(in >> seg.ax >> seg.ay >> seg.bx >> seg.by))
    {
      return false;
    }
    std::string rest;
    std::getline(in, rest);
    std::istringstream trailing(rest);
    const auto extra = std::distance(std::istream_iterator<double>(trailing), std::istream_iterator<double>());
    if (static_cast<std::size_t>(extra) + 4 < columns)
    {
      return false;
    }
    level.segments.push_back(seg);
  }
  return true;
}

// `ISO <scale> <originX> <originY>` / `ISO2 ...`; returns the segment-row column count.
bool readIsoHeader(std::istream &in, IsoFileData &file, std::size_t &columns)
{
  std::string keyword;
  if (!(in >> keyword) || (keyword != "ISO" && keyword != "ISO2"))
  {
    return false;
  }
  file.version = keyword;
  if (!(in >> file.scale >> file.originX >> file.originY) || !(file.scale > 0.0))
  {
    return false;
  }
  columns = file.version == "ISO2" ? 6 : 4;
  return true;
}

// Every row after the header: META (kept verbatim) and `L` blocks. An unknown keyword is a failure —
// a silently skipped block would understate the file it is supposed to x-ray.
bool readIsoBody(std::istream &in, std::size_t columns, IsoFileData &file)
{
  std::string keyword;
  while (in >> keyword)
  {
    if (keyword == "META")
    {
      std::getline(in, file.meta);
      continue;
    }
    IsoGridLevel level;
    if (keyword != "L" || !readIsoLevel(in, columns, level))
    {
      return false;
    }
    file.levels.push_back(std::move(level));
  }
  return true;
}

} // namespace

bool readIsoFile(const std::string &path, IsoFileData &out)
{
  std::ifstream in(path);
  if (!in)
  {
    return false;
  }
  IsoFileData file;
  std::size_t columns = 4;
  if (!readIsoHeader(in, file, columns) || !readIsoBody(in, columns, file))
  {
    return false;
  }
  out = std::move(file);
  return true;
}

Quantizer isoFileQuantizer(const IsoFileData &file) { return Quantizer(file.scale, file.originX, file.originY); }

std::vector<IsoLevelSegments> isoWorldLevels(const IsoFileData &file, const Quantizer &quant)
{
  const double sx = quant.scaleX();
  const double sy = quant.scaleY();
  const double ox = quant.originX();
  const double oy = quant.originY();
  std::vector<IsoLevelSegments> out;
  out.reserve(file.levels.size());
  for (const IsoGridLevel &level : file.levels)
  {
    IsoLevelSegments world;
    world.level = level.level;
    world.segments.reserve(level.segments.size());
    for (const IsoGridSegment &s : level.segments)
    {
      world.segments.push_back({ox + s.ax / sx, oy + s.ay / sy, ox + s.bx / sx, oy + s.by / sy});
    }
    out.push_back(std::move(world));
  }
  return out;
}

namespace
{

// Book one connected piece: a cycle becomes a ring (or a pinch, if it cannot be walked), the rest are
// counted by shape so a component is never silently lost.
void appendComponentIsoRing(RingGraph &graph, RingComponent &component, double level, IsoRingSet &out)
{
  graph.segmentSeen[component.segments.front()] = true;
  collectComponent(component.segments.front(), graph, component);
  const ComponentShape shape = shapeOf(component, graph.adj);
  if (shape != ComponentShape::Cycle)
  {
    ++(shape == ComponentShape::Open ? out.openComponents : out.pinchedComponents);
    return;
  }
  IsoRing ring;
  ring.level = level;
  std::vector<WorldPoint2> vertices;
  const std::size_t start = component.nodes.empty() ? 0 : component.nodes[0];
  if (!walkRing(start, graph.adj, graph.positions, vertices))
  {
    ++out.pinchedComponents;
    return;
  }
  finishRing(ring, vertices);
  out.rings.push_back(std::move(ring));
}

} // namespace

IsoRingSet isoClosedRings(const std::vector<WorldSegment2> &segs, double level, double joinTolM)
{
  IsoRingSet out;
  RingGraph graph;
  buildRingGraph(segs, joinTolM, graph);
  out.degenerateSegments = segs.size() - graph.ends.size();
  for (std::size_t e = 0; e < graph.ends.size(); ++e)
  {
    if (graph.segmentSeen[e])
    {
      continue;
    }
    RingComponent component;
    component.segments.push_back(e);
    appendComponentIsoRing(graph, component, level, out);
  }
  return out;
}

void ChartWorldEvidence::loadContours(const SparseChart &chart, const Quantizer &quant, std::vector<WorldBox2> &boxes,
                                      WorldBox2 &box)
{
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const WorldSegment2 w{quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x), quant.toWorldY(s.b.y)};
      contour_.push_back(ContourItem{c.level, w});
      WorldBox2 segBox;
      growBox(segBox, w.x1, w.y1);
      growBox(segBox, w.x2, w.y2);
      boxes.push_back(segBox);
      growBox(box, segBox.x0, segBox.y0);
      growBox(box, segBox.x1, segBox.y1);
    }
  }
}

void ChartWorldEvidence::loadSoundings(const SparseChart &chart, const Quantizer &quant, std::vector<WorldBox2> &boxes,
                                       WorldBox2 &box)
{
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue; // neatline scaffolding is triangulation support, not a depth observation
    }
    const SoundingItem item{quant.toWorldX(s.pos.x), quant.toWorldY(s.pos.y), s.depth};
    soundings_.push_back(item);
    WorldBox2 point;
    growBox(point, item.x, item.y);
    boxes.push_back(point);
    growBox(box, item.x, item.y);
  }
}

WorldBox2 ChartWorldEvidence::loadChart(const SparseChart &chart, const Quantizer &quant,
                                        std::vector<WorldBox2> &contourBoxes, std::vector<WorldBox2> &soundingBoxes)
{
  WorldBox2 box;
  loadContours(chart, quant, contourBoxes, box);
  loadSoundings(chart, quant, soundingBoxes, box);
  return box;
}

void ChartWorldEvidence::allocGrid(const WorldBox2 &box)
{
  x0_ = std::floor(box.x0 / cellM_) * cellM_;
  y0_ = std::floor(box.y0 / cellM_) * cellM_;
  nx_ = static_cast<int>(std::floor((box.x1 - x0_) / cellM_)) + 1;
  ny_ = static_cast<int>(std::floor((box.y1 - y0_) / cellM_)) + 1;
}

void ChartWorldEvidence::build(const SparseChart &chart, const Quantizer &quant, double cellM)
{
  contour_.clear();
  soundings_.clear();
  contourCells_.clear();
  soundingCells_.clear();
  x0_ = 0.0;
  y0_ = 0.0;
  nx_ = 0;
  ny_ = 0;
  cellM_ = cellM > 0.0 ? cellM : kCellM;
  std::vector<WorldBox2> contourBoxes;
  std::vector<WorldBox2> soundingBoxes;
  const WorldBox2 box = loadChart(chart, quant, contourBoxes, soundingBoxes);
  if (!box.valid)
  {
    return;
  }
  allocGrid(box);
  indexCells(contour_.size(), contourBoxes, contourCells_);
  indexCells(soundings_.size(), soundingBoxes, soundingCells_);
}

void ChartWorldEvidence::indexCells(std::size_t count, const std::vector<WorldBox2> &boxes,
                                    std::vector<std::vector<std::size_t>> &cells)
{
  cells.assign(static_cast<std::size_t>(nx_) * static_cast<std::size_t>(ny_), {});
  for (std::size_t i = 0; i < count; ++i)
  {
    const int iy0 = cellY(boxes[i].y0);
    const int iy1 = cellY(boxes[i].y1);
    const int ix0 = cellX(boxes[i].x0);
    const int ix1 = cellX(boxes[i].x1);
    for (int iy = iy0; iy <= iy1; ++iy)
    {
      for (int ix = ix0; ix <= ix1; ++ix)
      {
        cells[static_cast<std::size_t>(iy) * static_cast<std::size_t>(nx_) + static_cast<std::size_t>(ix)].push_back(i);
      }
    }
  }
}

int ChartWorldEvidence::cellX(double x) const
{
  const int ix = static_cast<int>(std::floor((x - x0_) / cellM_));
  return std::min(std::max(ix, 0), nx_ - 1);
}

int ChartWorldEvidence::cellY(double y) const
{
  const int iy = static_cast<int>(std::floor((y - y0_) / cellM_));
  return std::min(std::max(iy, 0), ny_ - 1);
}

void ChartWorldEvidence::gather(const std::vector<std::vector<std::size_t>> &cells, const WorldBox2 &query,
                                std::vector<std::size_t> &out) const
{
  out.clear();
  if (!query.valid || nx_ <= 0 || ny_ <= 0)
  {
    return;
  }
  const int iy0 = cellY(query.y0);
  const int iy1 = cellY(query.y1);
  const int ix0 = cellX(query.x0);
  const int ix1 = cellX(query.x1);
  for (int iy = iy0; iy <= iy1; ++iy)
  {
    for (int ix = ix0; ix <= ix1; ++ix)
    {
      const std::vector<std::size_t> &cell =
          cells[static_cast<std::size_t>(iy) * static_cast<std::size_t>(nx_) + static_cast<std::size_t>(ix)];
      out.insert(out.end(), cell.begin(), cell.end());
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
}

void ChartWorldEvidence::collectSoundings(const IsoRing &ring, IsoRingEvidence &ev) const
{
  std::vector<std::size_t> candidates;
  gather(soundingCells_, ring.box, candidates);
  for (const std::size_t i : candidates)
  {
    const SoundingItem &s = soundings_[i];
    if (polygonContains(ring.vertices, s.x, s.y))
    {
      bookSounding(ev, s.depth, ring.level);
    }
  }
}

void ChartWorldEvidence::collectContours(const IsoRing &ring, IsoRingEvidence &ev) const
{
  std::vector<std::size_t> candidates;
  gather(contourCells_, ring.box, candidates);
  for (const std::size_t i : candidates)
  {
    const WorldSegment2 &s = contour_[i].seg;
    if (polygonContains(ring.vertices, 0.5 * (s.x1 + s.x2), 0.5 * (s.y1 + s.y2)))
    {
      ++ev.contourSegmentsInside;
    }
  }
}

IsoRingEvidence ChartWorldEvidence::classify(const IsoRing &ring) const
{
  IsoRingEvidence ev;
  if (ring.vertices.size() < 3 || !ring.box.valid)
  {
    return ev;
  }
  collectSoundings(ring, ev);
  collectContours(ring, ev);
  ev.levelMarkOnly = ev.soundingsInside > 0 && ev.maxLevelDeltaM <= kRingLevelMatchDepthM + 1e-9;
  if (ev.contourSegmentsInside > 0)
  {
    ev.support = RingSupport::Contour;
  }
  else if (ev.soundingsInside > 0 && !ev.levelMarkOnly)
  {
    ev.support = RingSupport::Sounding;
  }
  return ev;
}

namespace
{

// Cross-level collectors a per-level auditor appends its worst cases to; `auditProductIso` ranks and
// truncates them once, so a level's ranking cannot hide a worse case on another level.
struct AuditSink
{
  std::size_t worstN = 5;
  std::vector<IsoLevelBreakHit> breaks;
  std::vector<IsoRingDefect> unsupported;
  std::vector<IsoRingDefect> smallest;
};

bool ringPerimeterLess(const IsoRingDefect &a, const IsoRingDefect &b)
{
  if (a.ring.perimeterM != b.ring.perimeterM)
  {
    return a.ring.perimeterM < b.ring.perimeterM;
  }
  if (a.ring.areaM2 != b.ring.areaM2)
  {
    return a.ring.areaM2 < b.ring.areaM2;
  }
  if (a.ring.level != b.ring.level)
  {
    return a.ring.level < b.ring.level;
  }
  return a.ring.box.x0 < b.ring.box.x0 || (a.ring.box.x0 == b.ring.box.x0 && a.ring.box.y0 < b.ring.box.y0);
}

bool breakHitWorse(const IsoLevelBreakHit &a, const IsoLevelBreakHit &b)
{
  if (a.hit.turnDeg != b.hit.turnDeg)
  {
    return a.hit.turnDeg > b.hit.turnDeg;
  }
  if (a.level != b.level)
  {
    return a.level < b.level;
  }
  return a.hit.at.x < b.hit.at.x || (a.hit.at.x == b.hit.at.x && a.hit.at.y < b.hit.at.y);
}

void bookRingCensus(IsoLevelAudit &a, const IsoRingDefect &d)
{
  const double per = d.ring.perimeterM;
  a.loopsUnder100M += per < 100.0 ? 1 : 0;
  a.loopsUnder300M += per < 300.0 ? 1 : 0;
  a.loopsUnder1000M += per < 1000.0 ? 1 : 0;
  a.levelMarkLoops += d.evidence.levelMarkOnly ? 1 : 0;
  if (d.evidence.support != RingSupport::None)
  {
    return;
  }
  ++a.unsupportedLoops;
  a.unsupportedUnder100M += per < 100.0 ? 1 : 0;
  a.unsupportedUnder300M += per < 300.0 ? 1 : 0;
  a.unsupportedUnder1000M += per < 1000.0 ? 1 : 0;
}

void auditLevelBreaks(const IsoLevelSegments &level, const IsoBreakField &field, AuditSink &sink, IsoLevelAudit &a)
{
  const IsoStrip strip = field.bracketStrip(level.level);
  a.bracketed = strip.valid();
  const IsoBreakReport rep = field.excuse(level.segments, strip, sink.worstN);
  a.breaks = rep.breaks;
  a.excused = rep.excused;
  a.unexcused = rep.unexcused;
  a.maxUnexcusedTurnDeg = rep.maxUnexcusedTurnDeg;
  a.emptySource = rep.emptySource;
  for (const IsoBreakHit &hit : rep.worstUnexcused)
  {
    sink.breaks.push_back(IsoLevelBreakHit{level.level, hit});
  }
}

void auditLevelRings(const IsoLevelSegments &level, const ChartWorldEvidence &evidence, AuditSink &sink,
                     IsoLevelAudit &a)
{
  const IsoRingSet set = isoClosedRings(level.segments, level.level, kRingJoinTolM);
  a.closedLoops = set.rings.size();
  a.openComponents = set.openComponents;
  a.pinchedComponents = set.pinchedComponents;
  a.degenerateSegments = set.degenerateSegments;
  std::vector<IsoRingDefect> defects;
  defects.reserve(set.rings.size());
  for (const IsoRing &ring : set.rings)
  {
    defects.push_back(IsoRingDefect{ring, evidence.classify(ring)});
  }
  std::sort(defects.begin(), defects.end(), ringPerimeterLess);
  for (const IsoRingDefect &d : defects)
  {
    bookRingCensus(a, d);
  }
  const std::size_t shown = std::min(sink.worstN, defects.size());
  sink.smallest.insert(sink.smallest.end(), defects.begin(), defects.begin() + static_cast<long>(shown));
  for (const IsoRingDefect &d : defects)
  {
    if (d.evidence.support == RingSupport::None)
    {
      sink.unsupported.push_back(d);
    }
  }
}

void accumulateLevel(IsoAuditReport &rep, const IsoLevelAudit &a)
{
  rep.segments += a.segments;
  rep.breaks += a.breaks;
  rep.excused += a.excused;
  rep.unexcused += a.unexcused;
  rep.maxUnexcusedTurnDeg = std::max(rep.maxUnexcusedTurnDeg, a.maxUnexcusedTurnDeg);
  rep.closedLoops += a.closedLoops;
  rep.unsupportedLoops += a.unsupportedLoops;
  rep.levelMarkLoops += a.levelMarkLoops;
  rep.loopsUnder100M += a.loopsUnder100M;
  rep.loopsUnder300M += a.loopsUnder300M;
  rep.loopsUnder1000M += a.loopsUnder1000M;
  rep.unsupportedUnder100M += a.unsupportedUnder100M;
  rep.unsupportedUnder300M += a.unsupportedUnder300M;
  rep.unsupportedUnder1000M += a.unsupportedUnder1000M;
  rep.openComponents += a.openComponents;
  rep.pinchedComponents += a.pinchedComponents;
  rep.degenerateSegments += a.degenerateSegments;
}

} // namespace

namespace
{

// Rank the cross-level collectors once and take the worst N of each: a per-level shortlist could hide
// a worse case on another level.
void rankSink(AuditSink &sink, IsoAuditReport &rep)
{
  std::sort(sink.breaks.begin(), sink.breaks.end(), breakHitWorse);
  std::sort(sink.unsupported.begin(), sink.unsupported.end(), ringPerimeterLess);
  std::sort(sink.smallest.begin(), sink.smallest.end(), ringPerimeterLess);
  sink.breaks.resize(std::min(sink.worstN, sink.breaks.size()));
  sink.unsupported.resize(std::min(sink.worstN, sink.unsupported.size()));
  sink.smallest.resize(std::min(sink.worstN, sink.smallest.size()));
  rep.worstUnexcused = std::move(sink.breaks);
  rep.worstUnsupported = std::move(sink.unsupported);
  rep.smallestLoops = std::move(sink.smallest);
}

} // namespace

IsoAuditReport auditProductIso(const IsoFileData &file, const SparseChart &chart, const Quantizer &quant,
                               const IsoAuditOptions &opts)
{
  IsoAuditReport rep;
  IsoBreakField field;
  field.build(isoLevelSegmentsFromChart(chart, quant));
  ChartWorldEvidence evidence;
  evidence.build(chart, quant);
  AuditSink sink;
  sink.worstN = opts.worstN > 0 ? opts.worstN : 1;
  const std::vector<IsoLevelSegments> levels = isoWorldLevels(file, quant);
  rep.levels = levels.size();
  for (const IsoLevelSegments &level : levels)
  {
    IsoLevelAudit a;
    a.level = level.level;
    a.segments = level.segments.size();
    auditLevelBreaks(level, field, sink, a);
    auditLevelRings(level, evidence, sink, a);
    accumulateLevel(rep, a);
    rep.perLevel.push_back(a);
  }
  rankSink(sink, rep);
  return rep;
}

} // namespace leadline
