#include "geomorph/sounding_constraint.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <utility>

#include "contour_tin.h"

namespace leadline
{
namespace
{

using Vec2 = std::array<double, 2>;
using SegPairs = std::vector<std::pair<Vec2, Vec2>>;
constexpr double kEps = 1e-12;

Vec2 worldPoint(const Quantizer &q, const Point &p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }
double dist(const Vec2 &a, const Vec2 &b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

SegPairs levelPairs(const SparseChart &chart, double level)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  SegPairs out;
  for (const Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= 1e-9)
    {
      for (const Segment &s : c.segments)
      {
        out.push_back({worldPoint(q, s.a), worldPoint(q, s.b)});
      }
    }
  }
  return out;
}

struct LineHit
{
  int line = -1;
  int seg = -1;
  double r = 0.0;
  double d2 = std::numeric_limits<double>::infinity();
};

struct ScanSeg
{
  Vec2 p{};
  Vec2 a{};
  Vec2 b{};
  int line = -1;
  int seg = -1;
};

void scanOneSegment(const ScanSeg &in, LineHit &best)
{
  const double ex = in.b[0] - in.a[0];
  const double ey = in.b[1] - in.a[1];
  const double len2 = ex * ex + ey * ey;
  if (len2 <= kEps)
  {
    return;
  }
  const double r = std::clamp(((in.p[0] - in.a[0]) * ex + (in.p[1] - in.a[1]) * ey) / len2, 0.0, 1.0);
  const Vec2 q{in.a[0] + r * ex, in.a[1] + r * ey};
  const double d2 = (q[0] - in.p[0]) * (q[0] - in.p[0]) + (q[1] - in.p[1]) * (q[1] - in.p[1]);
  if (d2 < best.d2)
  {
    best = LineHit{in.line, in.seg, r, d2};
  }
}

LineHit nearestOnLines(const std::vector<MorphLine> &lines, const Vec2 &p)
{
  LineHit best;
  for (std::size_t li = 0; li < lines.size(); ++li)
  {
    const MorphLine &line = lines[li];
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t k = 0; k < nseg; ++k)
    {
      scanOneSegment(
          ScanSeg{p, line.pts[k], line.pts[(k + 1) % line.pts.size()], static_cast<int>(li), static_cast<int>(k)},
          best);
    }
  }
  return best;
}

struct Evidence
{
  bool hasLo = false;
  bool hasHi = false;
  double lo = 0.0;
  double hi = 1.0;
  double shallowWeight = 0.0;
  double deepWeight = 0.0;
};

void addEvidence(Evidence &e, bool shallowEvidence, double u, double weight)
{
  if (shallowEvidence)
  {
    e.lo = e.hasLo ? std::max(e.lo, u) : u;
    e.hasLo = true;
    e.shallowWeight += weight;
  }
  else
  {
    e.hi = e.hasHi ? std::min(e.hi, u) : u;
    e.hasHi = true;
    e.deepWeight += weight;
  }
}

void resolveEvidence(Evidence &e, SoundingConstraintStats &stats)
{
  if (!e.hasLo || !e.hasHi || e.lo <= e.hi)
  {
    return;
  }
  ++stats.conflictVertices;
  const bool dropShallow = e.deepWeight >= e.shallowWeight;
  stats.droppedConstraints += static_cast<int>(std::llround(dropShallow ? e.shallowWeight : e.deepWeight));
  if (dropShallow)
  {
    e.hasLo = false;
  }
  else
  {
    e.hasHi = false;
  }
}

struct Assigned
{
  int line = -1;
  int seg = -1;
  double r = 0.0;
  double u = 0.0;
  bool shallowEvidence = false;
};

void projectOne(Evidence &e, double &x)
{
  if (e.hasLo)
  {
    x = std::max(x, e.lo);
  }
  if (e.hasHi)
  {
    x = std::min(x, e.hi);
  }
  x = std::clamp(x, 0.0, 1.0);
}

void smoothScalarLine(std::vector<double> &x, const std::vector<double> &x0, std::vector<Evidence> &ev,
                      const SoundingConstraintParams &params)
{
  const int n = static_cast<int>(x.size());
  for (int sweep = 0; sweep < params.sweeps; ++sweep)
  {
    for (int step = 0; step < n; ++step)
    {
      const int i = sweep % 2 == 0 ? step : n - 1 - step;
      double num = x0[static_cast<std::size_t>(i)];
      double den = 1.0;
      if (i > 0)
      {
        const std::size_t j = static_cast<std::size_t>(i - 1);
        num += params.smoothLambda * (x[j] + x0[static_cast<std::size_t>(i)] - x0[j]);
        den += params.smoothLambda;
      }
      if (i + 1 < n)
      {
        const std::size_t j = static_cast<std::size_t>(i + 1);
        num += params.smoothLambda * (x[j] + x0[static_cast<std::size_t>(i)] - x0[j]);
        den += params.smoothLambda;
      }
      x[static_cast<std::size_t>(i)] = num / den;
      projectOne(ev[static_cast<std::size_t>(i)], x[static_cast<std::size_t>(i)]);
    }
  }
}

void moveToScalar(MorphLine &line, const std::vector<double> &target, const StripFrame &frame)
{
  for (int pass = 0; pass < 5; ++pass)
  {
    for (std::size_t i = 0; i < line.pts.size(); ++i)
    {
      const StripGeometry g = stripGeometryAt(frame, line.pts[i]);
      if (g.ok)
      {
        const double d = (target[i] - g.u) * g.spanM;
        line.pts[i][0] += d * g.deepDir[0];
        line.pts[i][1] += d * g.deepDir[1];
      }
    }
  }
}

void finishLength(MorphLine &line)
{
  line.lengthM = 0.0;
  const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
  for (std::size_t i = 0; i < nseg; ++i)
  {
    line.lengthM += dist(line.pts[i], line.pts[(i + 1) % line.pts.size()]);
  }
}

void measureResiduals(const std::vector<MorphLine> &lines, const std::vector<Assigned> &assigned,
                      const StripFrame &frame, SoundingConstraintStats &stats)
{
  for (const Assigned &a : assigned)
  {
    const MorphLine &line = lines[static_cast<std::size_t>(a.line)];
    const Vec2 &pa = line.pts[static_cast<std::size_t>(a.seg)];
    const Vec2 &pb = line.pts[static_cast<std::size_t>((a.seg + 1) % line.pts.size())];
    const StripGeometry ga = stripGeometryAt(frame, pa);
    const StripGeometry gb = stripGeometryAt(frame, pb);
    if (!ga.ok || !gb.ok)
    {
      continue;
    }
    const double uLine = (1.0 - a.r) * ga.u + a.r * gb.u;
    const double violation = a.shallowEvidence ? std::max(0.0, a.u - uLine) : std::max(0.0, uLine - a.u);
    stats.residualViolations += violation > 1e-9 ? 1 : 0;
    stats.maxResidualU = std::max(stats.maxResidualU, violation);
  }
}

using DKey = std::pair<double, double>;
using EndRef = std::pair<int, int>;

DKey keyA(const IsoSeg &s) { return {s.ax, s.ay}; }
DKey keyB(const IsoSeg &s) { return {s.bx, s.by}; }

std::vector<DKey> walkIsoChain(const std::vector<IsoSeg> &segs, std::map<DKey, std::vector<EndRef>> &adj,
                               std::vector<bool> &used, DKey start)
{
  std::vector<DKey> chain{start};
  DKey cur = start;
  for (;;)
  {
    int pick = -1;
    for (const EndRef &e : adj[cur])
    {
      if (!used[static_cast<std::size_t>(e.first)])
      {
        pick = e.first;
        break;
      }
    }
    if (pick < 0)
    {
      break;
    }
    used[static_cast<std::size_t>(pick)] = true;
    const IsoSeg &s = segs[static_cast<std::size_t>(pick)];
    cur = keyA(s) == cur ? keyB(s) : keyA(s);
    chain.push_back(cur);
  }
  return chain;
}

std::map<DKey, std::vector<EndRef>> isoAdjacency(const std::vector<IsoSeg> &segs)
{
  std::map<DKey, std::vector<EndRef>> adj;
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    adj[keyA(segs[i])].push_back({static_cast<int>(i), 0});
    adj[keyB(segs[i])].push_back({static_cast<int>(i), 1});
  }
  return adj;
}

void appendIsoChains(const std::vector<IsoSeg> &segs, std::map<DKey, std::vector<EndRef>> &adj, std::vector<bool> &used,
                     bool oddOnly, std::vector<std::vector<DKey>> &chains)
{
  for (const auto &kv : adj)
  {
    if (!oddOnly || kv.second.size() % 2 == 1)
    {
      chains.push_back(walkIsoChain(segs, adj, used, kv.first));
    }
  }
}

std::vector<std::vector<DKey>> stitchIso(const std::vector<IsoSeg> &segs)
{
  std::map<DKey, std::vector<EndRef>> adj = isoAdjacency(segs);
  std::vector<bool> used(segs.size());
  std::vector<std::vector<DKey>> chains;
  appendIsoChains(segs, adj, used, true, chains);
  appendIsoChains(segs, adj, used, false, chains);
  std::vector<std::vector<DKey>> out;
  for (const std::vector<DKey> &c : chains)
  {
    if (c.size() >= 2)
    {
      out.push_back(c);
    }
  }
  return out;
}

Vec2 isoWorld(const Quantizer &q, const DKey &p)
{
  return {q.originX() + p.first / q.scaleX(), q.originY() + p.second / q.scaleY()};
}

MorphLine isoChainLine(const std::vector<DKey> &chain, const Quantizer &quant)
{
  MorphLine out;
  out.closed = chain.size() > 2 && chain.front() == chain.back();
  const std::size_t n = chain.size() - (out.closed ? 1 : 0);
  for (std::size_t i = 0; i < n; ++i)
  {
    out.pts.push_back(isoWorld(quant, chain[i]));
  }
  finishLength(out);
  return out;
}

} // namespace

StripFrame buildStripFrame(const SparseChart &chart, double l1, double l2)
{
  StripFrame out;
  out.shallow.build(levelPairs(chart, l1));
  out.deep.build(levelPairs(chart, l2));
  return out;
}

StripGeometry stripGeometryAt(const StripFrame &frame, const Vec2 &p)
{
  StripGeometry out;
  Vec2 q1{};
  Vec2 q2{};
  if (!frame.shallow.nearest(p, q1) || !frame.deep.nearest(p, q2))
  {
    return out;
  }
  const double dx = q2[0] - q1[0];
  const double dy = q2[1] - q1[1];
  out.widthM = std::hypot(dx, dy);
  if (out.widthM <= kEps)
  {
    return out;
  }
  const double d1 = dist(p, q1);
  const double d2 = dist(p, q2);
  out.spanM = d1 + d2;
  out.u = out.spanM > kEps ? d1 / out.spanM : 0.0;
  out.deepDir = {dx / out.widthM, dy / out.widthM};
  const double proj = ((p[0] - q1[0]) * dx + (p[1] - q1[1]) * dy) / (out.widthM * out.widthM);
  out.inside = proj >= 0.0 && proj <= 1.0 && out.spanM <= 1.5 * out.widthM + 1e-9;
  out.ok = true;
  return out;
}

void initialScalar(const std::vector<MorphLine> &lines, const StripFrame &frame, std::vector<std::vector<double>> &x0)
{
  for (const MorphLine &line : lines)
  {
    std::vector<double> row;
    for (const Vec2 &p : line.pts)
    {
      row.push_back(stripGeometryAt(frame, p).u);
    }
    x0.push_back(row);
  }
}

struct ConstraintWork
{
  std::vector<std::vector<Evidence>> evidence;
  std::vector<Assigned> assigned;
  SoundingConstraintStats stats;
};

void assignSounding(bool shallowEvidence, const LineHit &hit, double u, const std::vector<MorphLine> &lines,
                    ConstraintWork &work)
{
  work.assigned.push_back(Assigned{hit.line, hit.seg, hit.r, u, shallowEvidence});
  const MorphLine &line = lines[static_cast<std::size_t>(hit.line)];
  const int other = (hit.seg + 1) % static_cast<int>(line.pts.size());
  addEvidence(work.evidence[static_cast<std::size_t>(hit.line)][static_cast<std::size_t>(hit.seg)], shallowEvidence, u,
              1.0 - hit.r);
  addEvidence(work.evidence[static_cast<std::size_t>(hit.line)][static_cast<std::size_t>(other)], shallowEvidence, u,
              hit.r);
}

bool soundingInsideStrip(const Sounding &s, const Quantizer &quant, const StripFrame &frame, Vec2 &p, StripGeometry &g)
{
  if (s.role != SoundingRole::Cartographic)
  {
    return false;
  }
  p = worldPoint(quant, s.pos);
  g = stripGeometryAt(frame, p);
  return g.inside;
}

void collectConstraints(const std::vector<MorphLine> &lines, const SparseChart &chart, const StripFrame &frame,
                        const SoundingConstraintParams &params, ConstraintWork &work)
{
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  for (const Sounding &s : chart.soundings)
  {
    Vec2 p{};
    StripGeometry g;
    work.stats.soundings += s.role == SoundingRole::Cartographic ? 1 : 0;
    if (!soundingInsideStrip(s, quant, frame, p, g))
    {
      continue;
    }
    ++work.stats.insideStrip;
    if (std::abs(s.depth - params.zStar) <= params.depthEpsilonM)
    {
      ++work.stats.ignoredBand;
      continue;
    }
    const LineHit hit = nearestOnLines(lines, p);
    const double limit = std::max(250.0, params.assignWidthFactor * g.spanM);
    if (hit.line < 0 || std::sqrt(hit.d2) > limit)
    {
      ++work.stats.skippedFar;
      continue;
    }
    ++work.stats.assigned;
    assignSounding(s.depth < params.zStar, hit, g.u, lines, work);
  }
}

void solveAndMove(const std::vector<std::vector<double>> &x0, ConstraintWork &work,
                  const SoundingConstraintParams &params, const StripFrame &frame, std::vector<MorphLine> &lines)
{
  for (std::size_t li = 0; li < lines.size(); ++li)
  {
    std::vector<double> x = x0[li];
    for (std::size_t vi = 0; vi < work.evidence[li].size(); ++vi)
    {
      Evidence &e = work.evidence[li][vi];
      resolveEvidence(e, work.stats);
      projectOne(e, x[vi]);
      work.stats.constrainedVertices += (e.hasLo || e.hasHi) ? 1 : 0;
    }
    smoothScalarLine(x, x0[li], work.evidence[li], params);
    moveToScalar(lines[li], x, frame);
    finishLength(lines[li]);
  }
}

SoundingConstraintResult deformBySoundings(const std::vector<MorphLine> &lines, const SparseChart &chart,
                                           const StripFrame &frame, const SoundingConstraintParams &params)
{
  SoundingConstraintResult out;
  out.lines = lines;
  std::vector<std::vector<double>> x0;
  initialScalar(lines, frame, x0);
  ConstraintWork work;
  work.evidence.resize(lines.size());
  for (std::size_t li = 0; li < lines.size(); ++li)
  {
    work.evidence[li].resize(lines[li].pts.size());
  }
  collectConstraints(lines, chart, frame, params, work);
  solveAndMove(x0, work, params, frame, out.lines);
  out.stats = work.stats;
  measureResiduals(out.lines, work.assigned, frame, out.stats);
  return out;
}

std::vector<MorphLine> normalizedDistanceLines(const TinField &tin, const StripFrame &frame, const Quantizer &quant,
                                               double fraction)
{
  TinField scalar = tin;
  for (std::size_t i = 0; i < scalar.ct.mesh.vertices.size(); ++i)
  {
    const Point &p = scalar.ct.mesh.vertices[i];
    const StripGeometry g = stripGeometryAt(frame, worldPoint(quant, p));
    scalar.depth[i] = g.ok ? g.u : -1.0;
  }
  const IsoLevel iso = contourLevel(scalar, fraction);
  std::vector<IsoSeg> inside;
  for (const IsoSeg &s : iso.segs)
  {
    const Vec2 mid{(s.ax + s.bx) * 0.5, (s.ay + s.by) * 0.5};
    if (stripGeometryAt(frame, isoWorld(quant, DKey{mid[0], mid[1]})).inside)
    {
      inside.push_back(s);
    }
  }
  std::vector<MorphLine> out;
  for (const std::vector<DKey> &chain : stitchIso(inside))
  {
    out.push_back(isoChainLine(chain, quant));
  }
  return out;
}

SegmentIndex backboneIndex(const std::vector<MorphLine> &backbone)
{
  SegPairs pairs;
  for (const MorphLine &line : backbone)
  {
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t i = 0; i < nseg; ++i)
    {
      pairs.push_back({line.pts[i], line.pts[(i + 1) % line.pts.size()]});
    }
  }
  SegmentIndex idx;
  idx.build(pairs);
  return idx;
}

void flushFallbackRun(MorphLine &run, std::vector<MorphLine> &out)
{
  if (run.pts.size() >= 2)
  {
    finishLength(run);
    out.push_back(run);
  }
  run = MorphLine{};
}

void splitFallbackLine(const MorphLine &line, const SegmentIndex &idx, double radiusM, std::vector<MorphLine> &out)
{
  MorphLine run;
  for (const Vec2 &p : line.pts)
  {
    Vec2 q{};
    const bool near = idx.nearest(p, q) && dist(p, q) <= radiusM;
    if (near)
    {
      flushFallbackRun(run, out);
    }
    else
    {
      run.pts.push_back(p);
    }
  }
  flushFallbackRun(run, out);
}

std::vector<MorphLine> fallbackAwayFromBackbone(const std::vector<MorphLine> &fallback,
                                                const std::vector<MorphLine> &backbone, double radiusM)
{
  const SegmentIndex idx = backboneIndex(backbone);
  std::vector<MorphLine> out;
  for (const MorphLine &line : fallback)
  {
    splitFallbackLine(line, idx, radiusM, out);
  }
  return out;
}

} // namespace leadline
