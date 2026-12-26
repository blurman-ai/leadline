#include "geomorph/channel_net.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>

#include "geomorph/channel_middle.h"
#include "geomorph/channel_ways.h"
#include "geomorph/charted_lines.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "predicates.h"

namespace leadline
{

namespace
{

double lengthOf(const std::vector<Point> &line)
{
  double out = 0.0;
  for (std::size_t i = 1; i < line.size(); ++i)
  {
    out += dist(line[i - 1], line[i]);
  }
  return out;
}

std::vector<const IsobathPair *> deepestFirst(const std::vector<IsobathPair> &pairs)
{
  std::vector<const IsobathPair *> out;
  for (const IsobathPair &pair : pairs)
  {
    if (pair.channel >= 0 && pair.ring.size() >= 4)
    {
      out.push_back(&pair);
    }
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const IsobathPair *a, const IsobathPair *b) { return a->level > b->level; });
  return out;
}

// Steps of at most half the width.
std::int64_t stepsOf(Point a, Point b, double width)
{
  constexpr double kMostSteps = 64.0;
  return static_cast<std::int64_t>(std::clamp(std::ceil(2.0 * dist(a, b) / std::max(1.0, width)), 1.0, kMostSteps));
}

void reverse(ThalwegLine &line)
{
  std::reverse(line.line.begin(), line.line.end());
  std::reverse(line.width.begin(), line.width.end());
}

// The way on from an end meets the line itself.
bool comesBack(const std::vector<Point> &line, Point end, Point to)
{
  for (std::size_t i = 1; i < line.size(); ++i)
  {
    const Point a = line[i - 1];
    const Point b = line[i];
    if (a != end && b != end && segmentsTouch(end, to, a, b))
    {
      return true;
    }
  }
  return false;
}

// Leads an end to p, with vertices on the way: other lines join at vertices.
void extend(ThalwegLine &line, bool last, Point p, double width)
{
  const Point from = last ? line.line.back() : line.line.front();
  const double wide = last ? line.width.back() : line.width.front();
  const std::int64_t n = stepsOf(from, p, std::min(wide, width));
  for (std::int64_t k = 1; k <= n; ++k)
  {
    const double t = static_cast<double>(k) / static_cast<double>(n);
    const Point at{from.x + (p.x - from.x) * k / n, from.y + (p.y - from.y) * k / n};
    line.line.insert(last ? line.line.end() : line.line.begin(), at);
    line.width.insert(last ? line.width.end() : line.width.begin(), (1.0 - t) * wide + t * width);
  }
}

} // namespace

void ChannelNet::Stretch::add(Point p, double wide)
{
  at.push_back(p);
  width.push_back(wide);
}

void ChannelNet::Stretch::dropBack()
{
  at.pop_back();
  width.pop_back();
}

void ChannelNet::Stretch::turn()
{
  std::reverse(at.begin(), at.end());
  std::reverse(width.begin(), width.end());
}

bool ChannelNet::Box::holds(Point p) const { return p.x >= low.x && p.x <= high.x && p.y >= low.y && p.y <= high.y; }

bool ChannelNet::Water::holds(Point p) const { return box.holds(p) && region.side(p) != RingSide::Outside; }

ChannelNet::Box ChannelNet::boxOf(const std::vector<Point> &points, double margin)
{
  Box out{points.front(), points.front()};
  const auto more = static_cast<std::int64_t>(std::ceil(margin));
  for (const Point p : points)
  {
    out.low = {std::min(out.low.x, p.x - more), std::min(out.low.y, p.y - more)};
    out.high = {std::max(out.high.x, p.x + more), std::max(out.high.y, p.y + more)};
  }
  return out;
}

ChannelNet::ChannelNet(const ChartedLines &charted, ChartedFaces faces, const std::vector<IsobathPair> &pairs)
    : charted_(charted), faces_(std::move(faces))
{
  const std::vector<const IsobathPair *> channels = deepestFirst(pairs);
  for (std::size_t i = 0; i < channels.size(); ++i)
  {
    add(*channels[i]);
    if (i + 1 == channels.size() || channels[i + 1]->level < channels[i]->level)
    {
      closeGaps();
    }
  }
  for (const ThalwegLine &l : lines_)
  {
    boxes_.push_back(boxOf(l.line, *std::max_element(l.width.begin(), l.width.end())));
    for (std::size_t i = 1; i < l.line.size(); ++i)
    {
      steps_.emplace_back(l.line[i - 1], l.line[i]);
    }
  }
  index_.build(steps_);
}

std::optional<ChannelNet::Junction> ChannelNet::from(Point p, double level, double told, double reached) const
{
  const std::vector<Junction> close = within(p);
  for (std::size_t w = 0; w < waters_.size() && !close.empty(); ++w)
  {
    const Water &water = waters_[w];
    if (!water.holds(p))
    {
      continue;
    }
    const auto seen = std::find_if(close.begin(), close.end(),
                                   [&](const Junction &j)
                                   {
                                     return water.holds(at(j)) && isFirstMet(p, j) &&
                                            charted_.descends(p, at(j), std::max(level, water.level)) &&
                                            charted_.holds(p, at(j), surely(told)) &&
                                            !charted_.descent(p, at(j), reached).climbs;
                                   });
    if (seen != close.end())
    {
      return *seen;
    }
  }
  return std::nullopt;
}

bool ChannelNet::crosses(Point a, Point b) const
{
  return index_.anyAlong(a, b,
                         [&](std::size_t i) { return segProperlyCross(a, b, steps_[i].first, steps_[i].second); });
}

bool ChannelNet::isFirstMet(Point p, const Junction &to) const
{
  const ThalwegLine &line = lines_[static_cast<std::size_t>(to.line)];
  return p == at(to) || (!comesBack(line.line, at(to), p) && !crosses(p, at(to)));
}

// Vertices not farther than their channel is wide, the nearest first.
std::vector<ChannelNet::Junction> ChannelNet::within(Point p) const
{
  std::vector<std::pair<double, Junction>> found;
  for (std::size_t l = 0; l < lines_.size(); ++l)
  {
    const Box &box = boxes_[l];
    const std::size_t count = box.holds(p) ? lines_[l].line.size() : 0;
    for (Junction j{static_cast<int>(l), 0}; j.vertex < count; ++j.vertex)
    {
      const double d = dist(p, at(j));
      if (d <= widthAt(j))
      {
        found.emplace_back(d, j);
      }
    }
  }
  std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
  std::vector<Junction> out;
  std::transform(found.begin(), found.end(), std::back_inserter(out), [](const auto &f) { return f.second; });
  return out;
}

void ChannelNet::add(const IsobathPair &pair)
{
  for (const ChannelWay &way : channelWays(pair, [&](Point a, Point b) { return charted_.deepestAcross(a, b); }))
  {
    std::vector<Stretch> parts;
    for (const Stretch &wet : wetParts(pair, way.middle))
    {
      const std::vector<Stretch> free = freeParts(wet, pair.level);
      parts.insert(parts.end(), free.begin(), free.end());
    }
    std::for_each(parts.begin(), parts.end(), [&](const Stretch &part) { addPart(way, pair.level, part); });
  }
  waters_.push_back({RingRegion(pair.ring), pair.level, boxOf(pair.ring, 0.0)});
}

// The middle of the outer walls may run over an island or a bank. There the line goes around it through the water of
// the channel, or is cut if the banks leave no way. Vertices on land smaller than a triangle are left out.
std::vector<ChannelNet::Stretch> ChannelNet::wetParts(const IsobathPair &pair, const ChannelMiddle &middle)
{
  const std::set<int> water = faces_.waterOf(pair.ring, pair.level);
  std::vector<Stretch> out;
  bool next = false; // no vertex off the water since the last one laid
  for (std::size_t i = 0; i < middle.at.size(); ++i)
  {
    const Point p = middle.at[i];
    if (!faces_.inParts(p, water, pair.level))
    {
      next = false;
      continue;
    }
    const bool sight = next && charted_.goesDown(out.back().at.back(), p, pair.level);
    const bool found = !out.empty() && !sight && goAround(out.back(), p, water, pair.level);
    if (next && !sight && !found && dist(out.back().at.back(), p) <= middle.width[i])
    {
      continue;
    }
    if (!sight && !found)
    {
      out.emplace_back();
    }
    out.back().add(p, middle.width[i]);
    next = true;
  }
  std::for_each(out.begin(), out.end(), [&](Stretch &s) { tidy(s, pair.level); });
  return out;
}

void ChannelNet::tidy(Stretch &line, double level) const
{
  smooth(line);
  eraseLoops(line);
  cutLoops(line, level);
}

// Not where the banks leave only a way several times as long as the gap and the water there: that is another channel.
bool ChannelNet::goAround(Stretch &line, Point to, const std::set<int> &water, double level)
{
  std::vector<Point> way = faces_.wayAround(line.at.back(), to, water, level);
  double left = 4.0 * std::max(dist(line.at.back(), to), line.width.back()); // ours
  Point from = line.at.back();
  way.push_back(to);
  for (const Point p : way)
  {
    left -= dist(from, p);
    if (left < 0.0 || !charted_.staysWet(from, p))
    {
      return false;
    }
    from = p;
  }
  way.pop_back();
  for (const Point p : way)
  {
    line.add(p, 2.0 * charted_.distance(p));
  }
  line.around = line.around || !way.empty();
  return !way.empty();
}

// A way that comes back to a place goes on from there: what lies between is a way there and back.
void ChannelNet::eraseLoops(Stretch &line)
{
  Stretch out;
  for (std::size_t i = 0; i < line.at.size(); ++i)
  {
    const auto seen = std::find(out.at.begin(), out.at.end(), line.at[i]);
    out.width.resize(static_cast<std::size_t>(seen - out.at.begin()));
    out.at.erase(seen, out.at.end());
    out.add(line.at[i], line.width[i]);
  }
  line.at = std::move(out.at);
  line.width = std::move(out.width);
}

// Nor does it cross itself: from the stretch that it comes back to it goes straight to where it left.
void ChannelNet::cutLoops(Stretch &line, double level) const
{
  Stretch out;
  for (std::size_t i = 0; i < line.at.size(); ++i)
  {
    const Point p = line.at[i];
    std::size_t k = 1;
    while (k + 1 < out.at.size() && !segmentsTouch(out.at[k - 1], out.at[k], out.at.back(), p))
    {
      ++k;
    }
    if (k + 1 < out.at.size() && charted_.goesDown(out.at[k - 1], p, level))
    {
      out.at.resize(k);
      out.width.resize(k);
    }
    out.add(p, line.width[i]);
  }
  line.at = std::move(out.at);
  line.width = std::move(out.width);
}

bool ChannelNet::isOn(Point p, const Junction &line) const
{
  const std::vector<Point> &other = lines_[static_cast<std::size_t>(line.line)].line;
  return std::find(other.begin(), other.end(), p) != other.end();
}

// A part that reaches the line it joins before its end ends there. So does one that its last stretch would cross.
void ChannelNet::trimBack(Stretch &part, std::optional<Junction> &joint, double level) const
{
  while (joint && part.at.size() >= 2 && isOn(part.at.back(), *joint))
  {
    const std::vector<Point> &other = lines_[static_cast<std::size_t>(joint->line)].line;
    joint->vertex = static_cast<std::size_t>(std::find(other.begin(), other.end(), part.at.back()) - other.begin());
    part.dropBack();
  }
  const Stretch whole = part;
  while (joint && part.at.size() >= 2 && comesBack(part.at, part.at.back(), at(*joint)))
  {
    part.dropBack();
  }
  if (joint && part.at.size() < whole.at.size() && !charted_.goesDown(part.at.back(), at(*joint), level))
  {
    part = whole;
    joint = std::nullopt;
  }
}

void ChannelNet::trim(Stretch &part, Joints &joints, double level) const
{
  trimBack(part, joints.back, level);
  part.turn();
  trimBack(part, joints.front, level);
  part.turn();
}

// The way from an end to a line lies beside some line already half way.
bool ChannelNet::runsBeside(Point end, Point to, double width) const
{
  const Point middle{(end.x + to.x) / 2, (end.y + to.y) / 2};
  return dist(end, to) > 0.5 * width &&
         std::any_of(lines_.begin(), lines_.end(), [&](const ThalwegLine &l)
                     { return footOn(l.line, 0, l.line.size(), middle).distance < 0.25 * width; });
}

// Vertices at least every half width: other lines join at vertices.
ChannelNet::Stretch ChannelNet::spaced(const Stretch &line)
{
  Stretch out;
  out.add(line.at.front(), line.width.front());
  for (std::size_t i = 1; i < line.at.size(); ++i)
  {
    const Point a = line.at[i - 1];
    const Point b = line.at[i];
    const std::int64_t n = stepsOf(a, b, std::min(line.width[i - 1], line.width[i]));
    for (std::int64_t k = 1; k <= n; ++k)
    {
      const double t = static_cast<double>(k) / static_cast<double>(n);
      out.add({a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n},
              (1.0 - t) * line.width[i - 1] + t * line.width[i]);
    }
  }
  return out;
}

// Of a line that goes around a bank: passes the coves by, then spaces the vertices again.
void ChannelNet::smooth(Stretch &line) const
{
  if (!line.around)
  {
    return;
  }
  Stretch out;
  for (std::size_t i = 0; i < line.at.size(); ++i)
  {
    out.at.push_back(line.at[i]);
    out.width.push_back(line.width[i]);
    while (i + 1 < line.at.size() && out.at.size() >= 2 &&
           charted_.passesBy(out.at[out.at.size() - 2], out.at.back(), line.at[i + 1]))
    {
      out.at.pop_back();
      out.width.pop_back();
    }
  }
  line = spaced(out);
}

// A deeper channel holds the place, or a line runs within the circle that fits between the banks here.
bool ChannelNet::isTaken(Point p, double width, double level, const std::vector<Junction> &laid) const
{
  return std::any_of(waters_.begin(), waters_.end(), [&](const Water &w) { return w.level > level && w.holds(p); }) ||
         std::any_of(laid.begin(), laid.end(), [&](const Junction &j)
                     { return dist(p, at(j)) <= 0.5 * width && charted_.goesDown(p, at(j), level); });
}

// What the lines laid before leave of a middle.
std::vector<ChannelNet::Stretch> ChannelNet::freeParts(const Stretch &middle, double level) const
{
  const std::vector<Junction> laid = allVertices();
  std::vector<Stretch> out;
  bool before = true; // the place before is taken
  for (std::size_t i = 0; i < middle.at.size(); ++i)
  {
    const bool here = isTaken(middle.at[i], middle.width[i], level, laid);
    if (here && !before)
    {
      out.back().backCut = true;
    }
    if (!here && before)
    {
      out.emplace_back();
      out.back().frontCut = i > 0;
    }
    if (!here)
    {
      out.back().at.push_back(middle.at[i]);
      out.back().width.push_back(middle.width[i]);
    }
    before = here;
  }
  return out;
}

// Where the middle was cut the part is led to the line it was cut by.
void ChannelNet::addPart(const ChannelWay &way, double level, Stretch part)
{
  const std::vector<Junction> all = allVertices();
  Joints joints;
  joints.front = part.frontCut ? nearest(all, level, part.at.front(), part.width.front()) : std::nullopt;
  joints.back = part.backCut ? nearest(all, level, part.at.back(), part.width.back()) : std::nullopt;
  trim(part, joints, level);
  ThalwegLine line;
  line.rank = ThalwegRank::Channel;
  line.line = part.at;
  line.width = part.width;
  if (joints.front)
  {
    extend(line, false, at(*joints.front), widthAt(*joints.front));
  }
  if (joints.back)
  {
    extend(line, true, at(*joints.back), widthAt(*joints.back));
  }
  if (line.line.size() >= 2 && isArm(part, joints, lengthOf(line.line), level))
  {
    const State state{level, part.frontCut ? !joints.front : way.frontOpen, part.backCut ? !joints.back : way.backOpen,
                      static_cast<int>(lines_.size())};
    lay(std::move(line), state, joints);
  }
}

// What is left of a middle is an arm of its own only if it joins two networks, or is longer than wide and does not run
// in sight of the one it comes back to.
bool ChannelNet::isArm(const Stretch &part, const Joints &joints, double length, double level) const
{
  if (!joints.front || !joints.back)
  {
    return (!part.frontCut && !part.backCut) || length >= *std::max_element(part.width.begin(), part.width.end());
  }
  if (states_[static_cast<std::size_t>(joints.front->line)].network !=
      states_[static_cast<std::size_t>(joints.back->line)].network)
  {
    return true;
  }
  const std::vector<Junction> all = allVertices();
  for (std::size_t i = 0; i < part.at.size(); ++i)
  {
    if (!nearest(all, level, part.at[i], part.width[i]))
    {
      return true;
    }
  }
  return false;
}

void ChannelNet::lay(ThalwegLine line, State state, const Joints &joints)
{
  line.source.assign(line.line.size(), ThalwegSource::Channel);
  if (joints.front && !joints.back)
  {
    reverse(line);
    std::swap(state.frontOpen, state.backOpen);
  }
  const int own = static_cast<int>(lines_.size());
  line.joins = joints.back ? joints.back->line : (joints.front ? joints.front->line : -1);
  lines_.push_back(std::move(line));
  states_.push_back(state);
  for (const std::optional<Junction> &j : {joints.front, joints.back})
  {
    if (j)
    {
      closeEnd(*j);
      unite(own, j->line);
    }
  }
}

// An end that another line has come to is joined.
void ChannelNet::closeEnd(const Junction &at)
{
  State &state = states_[static_cast<std::size_t>(at.line)];
  state.frontOpen = state.frontOpen && at.vertex != 0;
  state.backOpen = state.backOpen && at.vertex + 1 != lines_[static_cast<std::size_t>(at.line)].line.size();
}

void ChannelNet::unite(int a, int b)
{
  const int from = states_[static_cast<std::size_t>(a)].network;
  const int to = states_[static_cast<std::size_t>(b)].network;
  for (State &s : states_)
  {
    s.network = s.network == from ? to : s.network;
  }
}

// Parts of one channel, and channels that fork, stop short of each other.
void ChannelNet::closeGaps()
{
  for (std::size_t l = 0; l < lines_.size(); ++l)
  {
    joinEnd(l, true); // first: joining the front of a line that joins nothing yet turns it around
    joinEnd(l, false);
  }
}

void ChannelNet::joinEnd(std::size_t line, bool last)
{
  if (!(last ? states_[line].backOpen : states_[line].frontOpen))
  {
    return;
  }
  const std::optional<Junction> to = ahead(line, last);
  if (!to)
  {
    return;
  }
  closeEnd(*to);
  State &state = states_[line];
  (last ? state.backOpen : state.frontOpen) = false;
  unite(static_cast<int>(line), to->line);
  ThalwegLine &own = lines_[line];
  extend(own, last, at(*to), widthAt(*to));
  own.source.assign(own.line.size(), ThalwegSource::Channel);
  if (!last && own.joins < 0)
  {
    reverse(own);
    std::swap(state.frontOpen, state.backOpen);
  }
  own.joins = own.joins < 0 ? to->line : own.joins;
}

// The nearest line in sight before an open end, not farther than both are wide together; the gap is shorter than either
// line and than four times the narrower one is wide (ours). It may be longer where the isobaths on the way tell that it
// goes down into a deeper channel, but only at one end: water does not leave a channel both ways.
std::optional<ChannelNet::Junction> ChannelNet::ahead(std::size_t line, bool last) const
{
  const ThalwegLine &own = lines_[line];
  const Point end = last ? own.line.back() : own.line.front();
  const Point inner = last ? own.line[own.line.size() - 2] : own.line[1];
  const double width = last ? own.width.back() : own.width.front();
  const double length = lengthOf(own.line);
  std::vector<Junction> found;
  for (std::size_t l = 0; l < lines_.size(); ++l)
  {
    const double most = l == line ? 0.0 : std::min(length, lengthOf(lines_[l].line));
    for (Junction j{static_cast<int>(l), 0}; l != line && j.vertex < lines_[l].line.size(); ++j.vertex)
    {
      const Point to = at(j);
      const double along = static_cast<double>(end.x - inner.x) * static_cast<double>(to.x - end.x) +
                           static_cast<double>(end.y - inner.y) * static_cast<double>(to.y - end.y);
      if (along > 0.0 && dist(end, to) <= most && !runsBeside(end, to, width) && !comesBack(own.line, end, to) &&
          (dist(end, to) <= 4.0 * std::min(widthAt(j), width) || leadsDown(line, end, j)))
      {
        found.push_back(j);
      }
    }
  }
  return nearest(found, states_[line].level, end, width);
}

bool ChannelNet::leadsDown(std::size_t line, Point end, const Junction &to) const
{
  const double level = states_[line].level;
  return lines_[line].joins < 0 && states_[static_cast<std::size_t>(to.line)].level > level &&
         charted_.descends(end, at(to), level);
}

double ChannelNet::widthAt(const Junction &j) const { return lines_[static_cast<std::size_t>(j.line)].width[j.vertex]; }

std::vector<ChannelNet::Junction> ChannelNet::allVertices() const
{
  std::vector<Junction> all;
  for (std::size_t l = 0; l < lines_.size(); ++l)
  {
    for (std::size_t v = 0; v < lines_[l].line.size(); ++v)
    {
      all.push_back({static_cast<int>(l), v});
    }
  }
  return all;
}

// Not farther than the channel is wide there, and `more`.
std::optional<ChannelNet::Junction> ChannelNet::nearest(const std::vector<Junction> &among, double level, Point p,
                                                        double more) const
{
  std::vector<std::pair<double, std::size_t>> near;
  for (std::size_t i = 0; i < among.size(); ++i)
  {
    const double d = dist(p, at(among[i]));
    if (d <= widthAt(among[i]) + more)
    {
      near.emplace_back(d, i);
    }
  }
  std::sort(near.begin(), near.end());
  const auto seen = std::find_if(near.begin(), near.end(), [&](const std::pair<double, std::size_t> &n)
                                 { return charted_.goesDown(p, at(among[n.second]), level); });
  return seen == near.end() ? std::nullopt : std::optional<Junction>(among[seen->second]);
}

} // namespace leadline
