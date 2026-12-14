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

void checkShapeThresholds(const IsoQualityMetrics &ref, const IsoQualityMetrics &rec, IsoQualityGate &g)
{
  if (rec.spikes50 > ref.spikes50 + 2)
  {
    appendReason(g.reason, "spikes50");
  }
  if (rec.maxTurn10 > std::max(60.0, ref.maxTurn10 + 15.0))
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
  const std::vector<Chain> chains = stitchCanonical(canonicalizeSegments(segs));
  for (std::size_t ci = 0; ci < chains.size(); ++ci)
  {
    const Chain &c = chains[ci];
    if (c.pts.size() < 3)
    {
      continue;
    }
    const ResampledChain rc = resampleCanonical(c, kDs);
    const std::vector<double> th = turnsOfResampled(rc);
    for (std::size_t i = 0; i < th.size(); ++i)
    {
      if (std::fabs(th[i]) <= kWorstTurnDeg)
      {
        continue;
      }
      const std::size_t idx = rc.closed ? i : i + 1;
      IsoQualityTurnHit h{file, static_cast<int>(ci), rc.pts[idx], th[i], 0.0, 0.0};
      rawSegmentsAround(c, rc.arc[idx], h.segPrevM, h.segNextM);
      hits.push_back(h);
    }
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

} // namespace leadline
