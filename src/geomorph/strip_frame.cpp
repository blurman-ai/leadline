#include "geomorph/strip_frame.h"

#include <cmath>
#include <limits>
#include <utility>

namespace leadline
{

namespace
{

constexpr double kEps = 1e-9;

} // namespace

WorldSeg segmentToWorld(const Segment &s, const Quantizer &quant)
{
  return WorldSeg{quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x), quant.toWorldY(s.b.y)};
}

std::vector<WorldSeg> segmentsToWorld(const std::vector<Segment> &segs, const Quantizer &quant)
{
  std::vector<WorldSeg> out;
  out.reserve(segs.size());
  for (const Segment &s : segs)
  {
    out.push_back(segmentToWorld(s, quant));
  }
  return out;
}

std::vector<WorldSeg> worldLevelSegments(const SparseChart &chart, double level, const Quantizer &quant)
{
  const std::map<double, std::vector<WorldSeg>> ladder = worldLadderSegments(chart, quant);
  for (const auto &[ladderLevel, segs] : ladder)
  {
    if (std::abs(ladderLevel - level) <= kEps)
    {
      return segs;
    }
  }
  return {};
}

std::map<double, std::vector<WorldSeg>> worldLadderSegments(const SparseChart &chart, const Quantizer &quant)
{
  std::map<double, std::vector<WorldSeg>> out;
  for (const Contour &c : chart.contours)
  {
    std::vector<WorldSeg> &level = out[c.level];
    for (const Segment &s : c.segments)
    {
      level.push_back(segmentToWorld(s, quant));
    }
  }
  return out;
}

SegmentIndex indexWorldSegments(const std::vector<WorldSeg> &segs)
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

bool StripFrame::inside(double reachM) const
{
  if (!have || widthM <= kEps || (reachM >= 0.0 && widthM > reachM))
  {
    return false;
  }
  if (projectionT < 0.0 || projectionT > 1.0)
  {
    return false;
  }
  return d1 + d2 <= 1.5 * widthM + kEps;
}

StripFrame stripFrameAt(const SegmentIndex &l1, const SegmentIndex &l2, const std::array<double, 2> &p)
{
  StripFrame out;
  if (l1.empty() || l2.empty() || !l1.nearest(p, out.q1) || !l2.nearest(p, out.q2))
  {
    return out;
  }
  const double ex = out.q2[0] - out.q1[0];
  const double ey = out.q2[1] - out.q1[1];
  out.widthM = std::hypot(ex, ey);
  if (out.widthM <= kEps)
  {
    return out;
  }
  out.have = true;
  out.axis = {ex / out.widthM, ey / out.widthM};
  const double px = p[0] - out.q1[0];
  const double py = p[1] - out.q1[1];
  out.crossM = px * out.axis[0] + py * out.axis[1];
  out.alongM = -px * out.axis[1] + py * out.axis[0];
  out.projectionT = out.crossM / out.widthM;
  out.d1 = std::hypot(px, py);
  out.d2 = std::hypot(p[0] - out.q2[0], p[1] - out.q2[1]);
  return out;
}

} // namespace leadline
