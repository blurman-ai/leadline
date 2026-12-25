#include "geomorph/channel_middle.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "geomorph/channel_chords.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/segment_index.h"
#include "predicates.h"

namespace leadline
{

Foot footOn(const std::vector<Point> &points, std::size_t from, std::size_t to, Point p)
{
  Foot best;
  double before = 0.0;
  for (std::size_t i = from; i + 1 < to; ++i)
  {
    const double length = dist(points[i], points[i + 1]);
    const double vx = static_cast<double>(points[i + 1].x - points[i].x);
    const double vy = static_cast<double>(points[i + 1].y - points[i].y);
    const double wx = static_cast<double>(p.x - points[i].x);
    const double wy = static_cast<double>(p.y - points[i].y);
    const double t = length > 0.0 ? std::clamp((wx * vx + wy * vy) / (length * length), 0.0, 1.0) : 0.0;
    const double d = std::hypot(wx - t * vx, wy - t * vy);
    if (d < best.distance)
    {
      best = {d, before + t * length};
    }
    before += length;
  }
  return best;
}

namespace
{

std::vector<Midpoint> midpointsOf(const IsobathPair &pair)
{
  std::vector<Midpoint> out;
  for (const auto &[a, b] : chordsAcross(pair, triangulateRing(pair.ring)))
  {
    const Point p = pair.ring[static_cast<std::size_t>(a)];
    const Point q = pair.ring[static_cast<std::size_t>(b)];
    const Point m{(p.x + q.x) / 2, (p.y + q.y) / 2};
    if (out.empty() || out.back().at != m)
    {
      out.push_back({m, dist(p, q), false});
    }
  }
  return out;
}

// From every midpoint to the farthest one within half a width that the walls do not hide.
std::vector<Midpoint> middleLine(const IsobathPair &pair, const std::vector<Midpoint> &middle)
{
  const std::vector<std::pair<Point, Point>> walls = ringEdges(pair.ring);
  SegmentIndex index;
  index.build(walls);
  const auto seen = [&](Point p, Point q)
  {
    return !index.anyAlong(p, q,
                           [&](std::size_t i) { return segProperlyCross(p, q, walls[i].first, walls[i].second); });
  };
  std::vector<Midpoint> line;
  for (std::size_t i = 0; i < middle.size();)
  {
    line.push_back(middle[i]);
    std::size_t next = i + 1;
    for (std::size_t j = i + 2; j < middle.size() && dist(middle[i].at, middle[j].at) <= 0.5 * middle[i].width; ++j)
    {
      next = seen(middle[i].at, middle[j].at) ? j : next;
    }
    i = next;
  }
  return line;
}

// In an arm both sides are one bank.
double widthAt(const IsobathPair &pair, Point p, bool inArm)
{
  if (inArm)
  {
    return 2.0 * std::min(footOn(pair.ring, 0, pair.ring.size(), p).distance,
                          footOn({pair.ring.back(), pair.ring.front()}, 0, 2, p).distance);
  }
  return footOn(pair.ring, 0, pair.farEnd, p).distance + footOn(pair.ring, pair.farEnd, pair.ring.size(), p).distance;
}

// Appends the way from a to b in steps of at most a quarter of the width: a longer edge makes slivers with the mesh.
void stepTo(Point b, double width, std::vector<Point> &line)
{
  constexpr double kMostSteps = 64.0;
  const Point a = line.back();
  const double steps = width > 0.0 ? std::clamp(std::ceil(4.0 * dist(a, b) / width), 1.0, kMostSteps) : 1.0;
  const auto n = static_cast<std::int64_t>(steps);
  for (std::int64_t k = 1; k <= n; ++k)
  {
    const Point p{a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n};
    if (p != line.back())
    {
      line.push_back(p);
    }
  }
}

} // namespace

ChannelMiddle middleThrough(const IsobathPair &pair, const std::vector<Midpoint> &through)
{
  ChannelMiddle out;
  std::vector<char> inArm;
  for (const Midpoint &m : middleLine(pair, through))
  {
    if (out.at.empty())
    {
      out.at.push_back(m.at);
    }
    else
    {
      stepTo(m.at, std::min(widthAt(pair, out.at.back(), inArm.back() != 0), widthAt(pair, m.at, m.inArm)), out.at);
    }
    inArm.resize(out.at.size(), m.inArm ? 1 : 0);
  }
  double along = 0.0;
  for (std::size_t i = 0; i < out.at.size(); ++i)
  {
    along += i > 0 ? dist(out.at[i - 1], out.at[i]) : 0.0;
    out.along.push_back(along);
    out.width.push_back(widthAt(pair, out.at[i], inArm[i] != 0));
  }
  return out;
}

ChannelMiddle channelMiddle(const IsobathPair &pair) { return middleThrough(pair, midpointsOf(pair)); }

} // namespace leadline
