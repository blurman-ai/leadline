#include "validate/line_deviation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace leadline
{

namespace line_detail
{

namespace
{

constexpr double kEps = 1e-9;

} // namespace

StripDevStats DistAccum::finish() const
{
  StripDevStats s;
  s.n = static_cast<int>(d.size());
  if (d.empty())
  {
    return s;
  }
  double sum = 0.0;
  std::size_t worst = 0;
  for (std::size_t i = 0; i < d.size(); ++i)
  {
    sum += d[i];
    if (d[i] > d[worst] + 1.0e-12) // ties keep the earliest sample (stable "first maximum")
    {
      worst = i;
    }
  }
  s.mean = sum / static_cast<double>(d.size());
  s.max = d[worst];
  s.worstX = x[worst];
  s.worstY = y[worst];
  std::vector<double> sorted = d;
  std::sort(sorted.begin(), sorted.end());
  const std::size_t rank = static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(sorted.size()))) - 1;
  s.p95 = sorted[std::min(rank, sorted.size() - 1)];
  return s;
}

WorldSeg toWorld(const Segment &s, const Quantizer &quant)
{
  return WorldSeg{quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x), quant.toWorldY(s.b.y)};
}

std::vector<WorldSeg> toWorld(const std::vector<Segment> &segs, const Quantizer &quant)
{
  std::vector<WorldSeg> out;
  out.reserve(segs.size());
  for (const Segment &s : segs)
  {
    out.push_back(toWorld(s, quant));
  }
  return out;
}

SegmentIndex indexSegs(const std::vector<WorldSeg> &segs)
{
  std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> pairs;
  pairs.reserve(segs.size());
  for (const WorldSeg &s : segs)
  {
    pairs.push_back({{s.ax, s.ay}, {s.bx, s.by}});
  }
  SegmentIndex idx;
  idx.build(pairs);
  return idx;
}

double nearestDistance(const SegmentIndex &idx, const std::array<double, 2> &p)
{
  std::array<double, 2> q{};
  if (!idx.nearest(p, q))
  {
    return std::numeric_limits<double>::infinity();
  }
  return std::hypot(q[0] - p[0], q[1] - p[1]);
}

bool nearestPointOnSegs(const SegmentIndex &idx, const std::array<double, 2> &p, std::array<double, 2> &out)
{
  return idx.nearest(p, out);
}

std::vector<std::array<double, 2>> sampleWorld(const std::vector<Segment> &segs, const Quantizer &quant, double stepM)
{
  const double step = std::max(stepM, 1.0e-6);
  std::vector<std::array<double, 2>> out;
  for (const Segment &s : segs)
  {
    const WorldSeg w = toWorld(s, quant);
    const double len = std::hypot(w.bx - w.ax, w.by - w.ay);
    const int n = std::max(1, static_cast<int>(std::ceil(len / step)));
    for (int k = 0; k <= n; ++k)
    {
      const double t = static_cast<double>(k) / n;
      out.push_back({w.ax + t * (w.bx - w.ax), w.ay + t * (w.by - w.ay)});
    }
  }
  return out;
}

BracketGeom bracketAt(const SegmentIndex &l1, const SegmentIndex &l2, const std::array<double, 2> &p)
{
  BracketGeom b;
  if (l1.empty() || l2.empty())
  {
    return b;
  }
  if (!nearestPointOnSegs(l1, p, b.q1) || !nearestPointOnSegs(l2, p, b.q2))
  {
    return b;
  }
  b.have = true;
  b.d1 = std::hypot(b.q1[0] - p[0], b.q1[1] - p[1]);
  b.d2 = std::hypot(b.q2[0] - p[0], b.q2[1] - p[1]);
  return b;
}

double bracketWidth(const BracketGeom &b) { return std::hypot(b.q2[0] - b.q1[0], b.q2[1] - b.q1[1]); }

bool insideBracket(const BracketGeom &b, const std::array<double, 2> &p, double reachM)
{
  if (!b.have)
  {
    return false;
  }
  const double w = bracketWidth(b);
  if (w <= kEps || (reachM >= 0.0 && w > reachM))
  {
    return false;
  }
  const double t = ((p[0] - b.q1[0]) * (b.q2[0] - b.q1[0]) + (p[1] - b.q1[1]) * (b.q2[1] - b.q1[1])) / (w * w);
  if (t < 0.0 || t > 1.0)
  {
    return false;
  }
  return b.d1 + b.d2 <= 1.5 * w + kEps;
}

} // namespace line_detail

using namespace line_detail;

StripDevStats deviationStats(const std::vector<Segment> &from, const std::vector<Segment> &to, const Quantizer &quant,
                             double stepM)
{
  DistAccum acc;
  if (to.empty())
  {
    return acc.finish();
  }
  const SegmentIndex idx = indexSegs(toWorld(to, quant));
  for (const std::array<double, 2> &p : sampleWorld(from, quant, stepM))
  {
    acc.add(nearestDistance(idx, p), p);
  }
  return acc.finish();
}

BracketDeviation directionalBracketedDeviation(const BracketDeviationInput &input)
{
  BracketDeviation out;
  if (input.from == nullptr || input.to == nullptr || input.shallow == nullptr || input.deep == nullptr ||
      input.quant == nullptr || input.to->empty())
  {
    return out;
  }
  const SegmentIndex toIdx = indexSegs(toWorld(*input.to, *input.quant));
  const SegmentIndex l1Idx = indexSegs(toWorld(*input.shallow, *input.quant));
  const SegmentIndex l2Idx = indexSegs(toWorld(*input.deep, *input.quant));
  DistAccum inside;
  DistAccum outside;
  for (const std::array<double, 2> &p : sampleWorld(*input.from, *input.quant, input.stepM))
  {
    const BracketGeom b = bracketAt(l1Idx, l2Idx, p);
    DistAccum &acc = insideBracket(b, p, input.reachM) ? inside : outside;
    acc.add(nearestDistance(toIdx, p), p);
  }
  out.bracketed = inside.finish();
  out.unbounded = outside.finish();
  return out;
}

} // namespace leadline
