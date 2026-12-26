#include "validate/isobath_corners.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

#include "chart_quantizer.h"

namespace leadline
{

namespace
{

using Key = std::pair<double, double>;

struct Line
{
  std::vector<WorldPoint2> at;
  bool closed = false;
};

double dist(const WorldPoint2 &a, const WorldPoint2 &b) { return std::hypot(b.x - a.x, b.y - a.y); }

// Joins the segments of one level. Both faces of an edge cut it at the same bits, so ends are compared exactly.
class Joiner
{
public:
  Joiner(const IsoLevel &iso, const Quantizer &q) : iso_(&iso), scaleX_(q.toWorldX(1)), scaleY_(q.toWorldY(1))
  {
    for (std::size_t i = 0; i < iso.segs.size(); ++i)
    {
      const IsoSeg &s = iso.segs[i];
      if (s.ax != s.bx || s.ay != s.by)
      {
        at_[{s.ax, s.ay}].push_back(i);
        at_[{s.bx, s.by}].push_back(i);
      }
    }
    used_.assign(iso.segs.size(), 0);
  }

  std::vector<Line> lines()
  {
    std::vector<Line> out;
    for (const bool ends : {true, false})
    {
      for (const auto &[key, segs] : at_)
      {
        for (std::size_t s : segs)
        {
          if (used_[s] == 0 && (!ends || segs.size() != 2))
          {
            out.push_back(walk(key, s));
          }
        }
      }
    }
    return out;
  }

private:
  Line walk(Key from, std::size_t s)
  {
    const Key start = from;
    Line line;
    line.at.push_back(world(from));
    for (bool on = true; on;)
    {
      used_[s] = 1;
      const IsoSeg &seg = iso_->segs[s];
      from = Key{seg.ax, seg.ay} == from ? Key{seg.bx, seg.by} : Key{seg.ax, seg.ay};
      line.at.push_back(world(from));
      const std::vector<std::size_t> &next = at_[from];
      on = false;
      for (std::size_t n : next)
      {
        if (next.size() == 2 && used_[n] == 0)
        {
          s = n;
          on = true;
        }
      }
    }
    line.closed = from == start;
    return line;
  }

  [[nodiscard]] WorldPoint2 world(const Key &k) const { return {k.first * scaleX_, k.second * scaleY_}; }

  const IsoLevel *iso_;
  double scaleX_;
  double scaleY_;
  std::map<Key, std::vector<std::size_t>> at_;
  std::vector<char> used_;
};

// Points every `step` along the line; a closed line gets a whole number of steps.
std::vector<WorldPoint2> samples(const Line &line, double step, double &length)
{
  std::vector<double> cum{0.0};
  for (std::size_t i = 1; i < line.at.size(); ++i)
  {
    cum.push_back(cum.back() + dist(line.at[i - 1], line.at[i]));
  }
  length = cum.back();
  const auto count = static_cast<std::size_t>(length / step);
  const double each = line.closed && count > 0 ? length / static_cast<double>(count) : step;
  std::vector<WorldPoint2> out;
  std::size_t k = 1;
  for (std::size_t i = 0; i < count + (line.closed ? 0 : 1); ++i)
  {
    const double s = std::min(length, static_cast<double>(i) * each);
    while (k + 1 < cum.size() && cum[k] < s)
    {
      ++k;
    }
    const double span = cum[k] - cum[k - 1];
    const double t = span > 0.0 ? (s - cum[k - 1]) / span : 0.0;
    const WorldPoint2 &a = line.at[k - 1];
    const WorldPoint2 &b = line.at[k];
    out.push_back({a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)});
  }
  return out;
}

// Turn at every sample, 0 where a chord would leave an open line.
std::vector<double> turnsOf(const std::vector<WorldPoint2> &at, bool closed, int chord)
{
  const int n = static_cast<int>(at.size());
  std::vector<double> out(at.size(), 0.0);
  for (int i = closed ? 0 : chord; n > 2 * chord && i < (closed ? n : n - chord); ++i)
  {
    const WorldPoint2 &a = at[static_cast<std::size_t>((i - chord + n) % n)];
    const WorldPoint2 &b = at[static_cast<std::size_t>(i)];
    const WorldPoint2 &c = at[static_cast<std::size_t>((i + chord) % n)];
    const double cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
    const double along = (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y);
    out[static_cast<std::size_t>(i)] = std::abs(std::atan2(cross, along)) * 180.0 / 3.14159265358979323846;
  }
  return out;
}

// No sharper turn within two chords, and none as sharp before it.
bool sharpest(const std::vector<double> &turn, bool closed, int i, int reach)
{
  const int n = static_cast<int>(turn.size());
  for (int d = -reach; d <= reach; ++d)
  {
    const int j = closed ? ((i + d) % n + n) % n : i + d;
    if (j < 0 || j >= n || j == i)
    {
      continue;
    }
    const double other = turn[static_cast<std::size_t>(j)];
    const double own = turn[static_cast<std::size_t>(i)];
    if (other > own || (other == own && j < i))
    {
      return false;
    }
  }
  return true;
}

double toSegment(const WorldPoint2 &p, const WorldSegment2 &s)
{
  const double ux = s.x2 - s.x1;
  const double uy = s.y2 - s.y1;
  const double len2 = ux * ux + uy * uy;
  const double t = len2 > 0.0 ? std::clamp(((p.x - s.x1) * ux + (p.y - s.y1) * uy) / len2, 0.0, 1.0) : 0.0;
  return std::hypot(p.x - s.x1 - t * ux, p.y - s.y1 - t * uy);
}

CornerGround groundOf(const IsobathCorner &c, const IsoBreakField &field, double step)
{
  for (const IsoLevelSegments &rung : field.contours())
  {
    if (rung.level == c.level && std::any_of(rung.segments.begin(), rung.segments.end(),
                                             [&](const WorldSegment2 &s) { return toSegment(c.at, s) < step; }))
    {
      return CornerGround::SourceLine;
    }
  }
  const IsoStrip strip = field.bracketStrip(c.level);
  if (!strip.valid())
  {
    return CornerGround::None;
  }
  const double shallow = field.contours()[strip.shallow].level;
  const double deep = field.contours()[strip.deep].level;
  for (const IsoBreakSite &site : field.sites())
  {
    const double near = site.level == shallow ? site.nearDeepM : (site.level == deep ? site.nearShallowM : -1.0);
    if (dist(site.at, c.at) <= near)
    {
      return CornerGround::SourceBreak;
    }
  }
  return CornerGround::None;
}

} // namespace

IsobathCornerReport findIsobathCorners(const std::vector<IsoLevel> &isobaths, const Quantizer &q,
                                       const IsoBreakField &field, const IsobathCornerParams &p)
{
  IsobathCornerReport out;
  for (const IsoLevel &iso : isobaths)
  {
    for (const Line &line : Joiner(iso, q).lines())
    {
      double length = 0.0;
      const std::vector<WorldPoint2> at = samples(line, p.stepM, length);
      out.lengthM += length;
      const std::vector<double> turn = turnsOf(at, line.closed, p.chordSteps);
      for (std::size_t i = 0; i < at.size(); ++i)
      {
        if (turn[i] >= p.leastTurnDeg && sharpest(turn, line.closed, static_cast<int>(i), 2 * p.chordSteps))
        {
          out.corners.push_back({at[i], iso.level, turn[i], CornerGround::None});
          out.corners.back().ground = groundOf(out.corners.back(), field, p.stepM);
        }
      }
    }
  }
  return out;
}

} // namespace leadline
