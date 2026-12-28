#include "geomorph/thalweg_meetings.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <set>
#include <utility>

#include "contour_types.h"
#include "geomorph/segment_index.h"
#include "predicates.h"

namespace leadline
{

namespace
{

// Where two stretches cross, to the grid.
std::optional<Point> crossingOf(const Segment &s, const Segment &t)
{
  if (!segProperlyCross(s.a, s.b, t.a, t.b))
  {
    return std::nullopt;
  }
  const auto side = [&](Point p)
  {
    return static_cast<double>(t.b.x - t.a.x) * static_cast<double>(p.y - t.a.y) -
           static_cast<double>(t.b.y - t.a.y) * static_cast<double>(p.x - t.a.x);
  };
  const double share = side(s.a) / (side(s.a) - side(s.b));
  return Point{s.a.x + std::llround(share * static_cast<double>(s.b.x - s.a.x)),
               s.a.y + std::llround(share * static_cast<double>(s.b.y - s.a.y))};
}

void cutAfter(ThalwegLine &line, std::size_t count, Point end)
{
  line.line.resize(count);
  line.width.resize(count);
  line.source.resize(count);
  line.line.push_back(end);
  line.width.push_back(0.0);
  line.source.push_back(line.source.back());
}

// Another line ends on this one behind its first `count` vertices.
bool isJoinedAfter(const std::vector<ThalwegLine> &lines, int line, std::size_t count)
{
  const std::vector<Point> &own = lines[static_cast<std::size_t>(line)].line;
  const auto tail = own.begin() + static_cast<std::ptrdiff_t>(count);
  return std::any_of(lines.begin(), lines.end(), [&](const ThalwegLine &l)
                     { return l.joins == line && std::find(tail, own.end(), l.line.back()) != own.end(); });
}

// Ends a line where it first crosses another one, unless that leads back to it or the way beyond has lines of its own.
bool endAtMeeting(std::vector<ThalwegLine> &lines, int which, int other)
{
  ThalwegLine &line = lines[static_cast<std::size_t>(which)];
  ThalwegLine &joined = lines[static_cast<std::size_t>(other)];
  for (std::size_t i = 1; i < line.line.size() && !comesTo(lines, other, which); ++i)
  {
    for (std::size_t j = 1; j < joined.line.size(); ++j)
    {
      const auto at = crossingOf({line.line[i - 1], line.line[i]}, {joined.line[j - 1], joined.line[j]});
      if (!at)
      {
        continue;
      }
      if (isJoinedAfter(lines, which, i))
      {
        return false;
      }
      const auto k = static_cast<std::ptrdiff_t>(j);
      joined.line.insert(joined.line.begin() + k, *at);
      joined.width.insert(joined.width.begin() + k, std::min(joined.width[j - 1], joined.width[j]));
      // With a count: g++ 13 -O3 takes the insertion of one value for an overflow.
      joined.source.insert(joined.source.begin() + k, 1, joined.source[j - 1]);
      cutAfter(line, i, *at);
      line.joins = other;
      line.rank = ThalwegRank::Branch;
      return true;
    }
  }
  return false;
}

// Pairs of lines that cross, but for those of channels; the later line first.
std::set<std::pair<int, int>> crossingsOf(const std::vector<ThalwegLine> &lines)
{
  std::vector<std::pair<Point, Point>> steps;
  std::vector<int> owner;
  for (std::size_t l = 0; l < lines.size(); ++l)
  {
    for (std::size_t i = 1; i < lines[l].line.size() && lines[l].rank != ThalwegRank::Channel; ++i)
    {
      steps.emplace_back(lines[l].line[i - 1], lines[l].line[i]);
      owner.push_back(static_cast<int>(l));
    }
  }
  SegmentIndex index;
  index.build(steps);
  std::set<std::pair<int, int>> out;
  for (std::size_t s = 0; s < steps.size(); ++s)
  {
    const auto [a, b] = steps[s];
    const auto note = [&, from = a, to = b](std::size_t i)
    {
      if (owner[i] < owner[s] && segProperlyCross(from, to, steps[i].first, steps[i].second))
      {
        out.insert({owner[s], owner[i]});
      }
      return false;
    };
    (void)index.anyAlong(a, b, note);
  }
  return out;
}

} // namespace

bool comesTo(const std::vector<ThalwegLine> &lines, int next, int line)
{
  while (next >= 0 && next != line && next < static_cast<int>(lines.size()))
  {
    next = lines[static_cast<std::size_t>(next)].joins;
  }
  return next == line;
}

void endAtMeetings(std::vector<ThalwegLine> &lines)
{
  for (const auto &[later, earlier] : crossingsOf(lines))
  {
    if (!endAtMeeting(lines, later, earlier))
    {
      endAtMeeting(lines, earlier, later);
    }
  }
}

} // namespace leadline
