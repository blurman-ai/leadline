#include "geomorph/channel_ways.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <utility>

#include "geomorph/channel_chords.h"
#include "geomorph/charted_lines.h"
#include "geomorph/isobath_channels.h"

namespace leadline
{

namespace
{

// A side of triangles across the water, as vertices of the mesh of the ring.
using Side = std::pair<int, int>;

// The way on from a side at a fork. `open`: water goes on past its end.
struct Course
{
  Side mouth;
  double length = 0.0;
  bool open = false;
  std::function<const Side *(const Side &)> next; // the side after this one, or null
};

// A place where an arm leaves the middle, between two chords of it that follow each other.
struct Fork
{
  std::size_t before = 0; // index of the chord on the near side
  std::vector<Side> arm;
  bool armOpen = false;
  bool nearEnds = false; // the near part of the middle ends here, otherwise the far one
};

// The best way on from every side of an arm, and its length.
struct Arm
{
  std::map<Side, Side> onward;
  std::map<Side, double> length;
  std::set<Side> open; // the way from here comes to a place where the water goes on past the banks

  [[nodiscard]] Course from(Side s) const
  {
    const auto next = [this](const Side &at)
    {
      const auto found = onward.find(at);
      return found == onward.end() ? nullptr : &found->second;
    };
    return {s, length.at(s), open.count(s) != 0, next};
  }
};

// The sleeves and junctions of the chordal axis (Prasad 1997) of the whole ring.
class RingAxis
{
public:
  RingAxis(const IsobathPair &pair, const DeepestAcross &deepest);

  [[nodiscard]] const std::vector<Side> &middle() const { return middle_; }
  [[nodiscard]] std::vector<Fork> forks() const;
  [[nodiscard]] Midpoint midpoint(Side s, bool inArm) const;

private:
  [[nodiscard]] Point at(int v) const { return mesh_.ct.mesh.vertices[static_cast<std::size_t>(v)]; }
  [[nodiscard]] double width(Side s) const { return dist(at(s.first), at(s.second)); }
  [[nodiscard]] bool onNearBank(int v) const { return mesh_.first[static_cast<std::size_t>(v)] < far_; }
  [[nodiscard]] bool joinsBanks(Side s) const { return onNearBank(s.first) != onNearBank(s.second); }
  [[nodiscard]] std::array<Side, 3> sidesOf(int triangle) const;
  [[nodiscard]] int beyond(Side s, int triangle) const;
  [[nodiscard]] std::vector<std::pair<Side, int>> treeFrom(Side mouth, int triangle) const;
  [[nodiscard]] Arm armFrom(Side mouth, int triangle) const;
  [[nodiscard]] double step(Side a, Side b) const { return dist(midpoint(a, false).at, midpoint(b, false).at); }
  // The channel is a way wherever it goes on; what leaves it has to be longer than its mouth is wide.
  [[nodiscard]] bool isArm(const Course &c) const
  {
    return c.length > width(c.mouth) || (c.open && joinsBanks(c.mouth));
  }
  void findGaps();
  [[nodiscard]] bool hasGap(int triangle) const;
  [[nodiscard]] double passOf(const Course &c, double length) const;
  [[nodiscard]] int deeperPass(const Course &a, const Course &b) const;
  [[nodiscard]] bool leadsDeeper(const Course &a, const Course &b) const;
  [[nodiscard]] bool takesOver(const Course &arm, const Course &rest) const;
  [[nodiscard]] Course toNear(std::size_t from) const;
  [[nodiscard]] Course toFar(std::size_t from) const;
  void addFork(int triangle, Side mouth, std::vector<Fork> &found) const;

  const IsobathPair &pair_;
  const DeepestAcross &deepest_;
  RingMesh mesh_;
  int far_;
  std::vector<double> along_;               // of `middle_`
  std::vector<Side> middle_;                // chords from bank to bank, from the near end on
  std::map<Side, std::size_t> place_;       // in `middle_`
  std::set<Side> gaps_;                     // steps of a bank without a line: the water goes on there
  std::map<Side, std::vector<int>> across_; // sides that are no bank: the triangles in the water at them
};

RingAxis::RingAxis(const IsobathPair &pair, const DeepestAcross &deepest)
    : pair_(pair), deepest_(deepest), mesh_(triangulateRing(pair.ring)), far_(static_cast<int>(pair.farEnd))
{
  std::map<int, int> vertex; // by the first ring index
  for (std::size_t v = 0; v < mesh_.first.size(); ++v)
  {
    vertex.emplace(mesh_.first[v], static_cast<int>(v));
  }
  for (const auto &[a, b] : chordsAcross(pair, mesh_))
  {
    middle_.emplace_back(std::minmax(vertex.at(a), vertex.at(b)));
    place_.emplace(middle_.back(), middle_.size() - 1);
    along_.push_back(along_.empty() ? 0.0 : along_.back() + step(middle_[middle_.size() - 2], middle_.back()));
  }
  const std::set<Side> banks(mesh_.edges.begin(), mesh_.edges.end());
  for (const int t : waterTriangles(pair, mesh_))
  {
    for (const Side &s : sidesOf(t))
    {
      if (banks.count(s) == 0)
      {
        across_[s].push_back(t);
      }
    }
  }
  findGaps();
}

void RingAxis::findGaps()
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> vertex;
  for (std::size_t v = 0; v < mesh_.first.size(); ++v)
  {
    vertex.emplace(std::pair{at(static_cast<int>(v)).x, at(static_cast<int>(v)).y}, static_cast<int>(v));
  }
  for (const std::size_t i : pair_.openSteps)
  {
    const Point a = pair_.ring[i];
    const Point b = pair_.ring[(i + 1) % pair_.ring.size()];
    gaps_.insert(std::minmax(vertex.at({a.x, a.y}), vertex.at({b.x, b.y})));
  }
}

bool RingAxis::hasGap(int triangle) const
{
  const std::array<Side, 3> sides = sidesOf(triangle);
  return std::any_of(sides.begin(), sides.end(), [&](Side s) { return gaps_.count(s) != 0; });
}

std::array<Side, 3> RingAxis::sidesOf(int triangle) const
{
  const Triangle &t = mesh_.ct.mesh.triangles[static_cast<std::size_t>(triangle)];
  return {std::minmax(t.a, t.b), std::minmax(t.b, t.c), std::minmax(t.c, t.a)};
}

Midpoint RingAxis::midpoint(Side s, bool inArm) const
{
  const Point a = at(s.first);
  const Point b = at(s.second);
  return {{(a.x + b.x) / 2, (a.y + b.y) / 2}, dist(a, b), inArm};
}

// The triangle on the other side, or -1.
int RingAxis::beyond(Side s, int triangle) const
{
  const auto found = across_.find(s);
  const std::vector<int> none;
  const std::vector<int> &both = found == across_.end() ? none : found->second;
  const auto other = std::find_if(both.begin(), both.end(), [&](int t) { return t != triangle; });
  return other == both.end() ? -1 : *other;
}

// The least depth that has to be passed to get that far. The water is not shallower than its banks.
double RingAxis::passOf(const Course &c, double length) const
{
  double out = std::numeric_limits<double>::infinity();
  double gone = 0.0;
  for (const Side *s = &c.mouth; s != nullptr && gone <= length;)
  {
    out = std::min(out, std::max(pair_.level, deepest_(at(s->first), at(s->second))));
    const Side *next = c.next(*s);
    gone += next != nullptr ? step(*s, *next) : 0.0;
    s = next;
  }
  return out;
}

// Which of two ways has the deeper pass (Favalli & Pareschi 2004): 1 the first, -1 the second, 0 if the chart does not
// tell them apart. What is not longer than its mouth is wide is a cove (#118), so both are followed for as long as the
// wider mouth is wide.
int RingAxis::deeperPass(const Course &a, const Course &b) const
{
  const double length = std::max(width(a.mouth), width(b.mouth));
  const double passA = passOf(a, length);
  const double passB = passOf(b, length);
  return passB < surely(passA) ? 1 : (passA < surely(passB) ? -1 : 0);
}

// Of two ways on from a fork the first is the main one. Between equal passes that is the longer one.
bool RingAxis::leadsDeeper(const Course &a, const Course &b) const
{
  if (isArm(a) != isArm(b))
  {
    return isArm(a);
  }
  if (const int deeper = isArm(a) ? deeperPass(a, b) : 0; deeper != 0)
  {
    return deeper > 0;
  }
  return a.open != b.open ? a.open : !b.open && a.length > b.length;
}

// The line leaves the rest of the middle for an arm with a deeper pass. Between equal passes it stays where the channel
// has an open end, because the channel goes on past what is known of it. It also stays at the very end of a channel,
// where the rest is no longer than wide: a corner of the water there is no way on. Otherwise the longer way is the main
// one, and an arm with an open end is longer than any closed one.
bool RingAxis::takesOver(const Course &arm, const Course &rest) const
{
  if (!isArm(arm))
  {
    return false;
  }
  const int deeper = deeperPass(arm, rest);
  return deeper != 0 ? deeper > 0 : !rest.open && isArm(rest) && (arm.open || arm.length > rest.length);
}

// The sides of an arm with the triangle that each leads into, from the mouth on: the triangles of a ring make a tree.
std::vector<std::pair<Side, int>> RingAxis::treeFrom(Side mouth, int triangle) const
{
  std::vector<std::pair<Side, int>> found{{mouth, triangle}};
  std::set<int> seen{triangle};
  for (std::size_t i = 0; i < found.size(); ++i)
  {
    const auto [from, t] = found[i];
    for (const Side &s : sidesOf(t))
    {
      const int next = s == from ? -1 : beyond(s, t);
      if (next >= 0 && seen.insert(next).second)
      {
        found.emplace_back(s, next);
      }
    }
  }
  return found;
}

// From the tips back to the mouth every triangle takes the better one of the two ways that go on from it.
Arm RingAxis::armFrom(Side mouth, int triangle) const
{
  const std::vector<std::pair<Side, int>> tree = treeFrom(mouth, triangle);
  Arm out;
  for (auto f = tree.rbegin(); f != tree.rend(); ++f)
  {
    const Side from = f->first;
    out.length[from] = 0.0;
    for (const Side &s : sidesOf(f->second))
    {
      if (s == from || out.length.count(s) == 0)
      {
        continue;
      }
      const auto best = out.onward.find(from);
      if (best == out.onward.end() || leadsDeeper(out.from(s), out.from(best->second)))
      {
        out.onward[from] = s;
        out.length[from] = step(from, s) + out.length[s];
      }
    }
    const auto best = out.onward.find(from);
    if (hasGap(f->second) || (best != out.onward.end() && out.open.count(best->second) != 0))
    {
      out.open.insert(from);
    }
  }
  return out;
}

Course RingAxis::toNear(std::size_t from) const
{
  const auto next = [this](const Side &s)
  {
    const std::size_t i = place_.at(s);
    return i > 0 ? &middle_[i - 1] : nullptr;
  };
  return {middle_[from], along_[from], pair_.nearOpen, next};
}

Course RingAxis::toFar(std::size_t from) const
{
  const auto next = [this](const Side &s)
  {
    const std::size_t i = place_.at(s) + 1;
    return i < middle_.size() ? &middle_[i] : nullptr;
  };
  return {middle_[from], along_.back() - along_[from], pair_.farOpen, next};
}

void RingAxis::addFork(int triangle, Side mouth, std::vector<Fork> &found) const
{
  std::vector<std::size_t> chords;
  for (const Side &s : sidesOf(triangle))
  {
    if (const auto p = place_.find(s); p != place_.end())
    {
      chords.push_back(p->second);
    }
  }
  const int inside = beyond(mouth, triangle);
  if (chords.size() != 2 || inside < 0)
  {
    return;
  }
  const auto [before, after] = std::minmax(chords[0], chords[1]);
  const Arm ways = armFrom(mouth, inside);
  const Course arm = ways.from(mouth);
  const Course near = toNear(before);
  const Course far = toFar(after);
  const bool nearEnds = leadsDeeper(far, near);
  if (takesOver(arm, nearEnds ? near : far))
  {
    found.push_back({before, {mouth}, arm.open, nearEnds});
    for (const Side *s = arm.next(mouth); s != nullptr; s = arm.next(*s))
    {
      found.back().arm.push_back(*s);
    }
  }
}

// Only where the arm takes the main line over: other arms have lines of their own that run down into this one (#118).
std::vector<Fork> RingAxis::forks() const
{
  std::vector<Fork> out;
  for (const auto &[mouth, triangles] : across_)
  {
    for (const int t : triangles)
    {
      const std::array<Side, 3> sides = sidesOf(t);
      if (!joinsBanks(mouth) && std::any_of(sides.begin(), sides.end(), [&](Side s) { return joinsBanks(s); }))
      {
        addFork(t, mouth, out);
      }
    }
  }
  std::sort(out.begin(), out.end(), [](const Fork &a, const Fork &b) { return a.before < b.before; });
  return out;
}

// A way while it is put together.
struct Draft
{
  std::vector<Midpoint> through;
  bool frontOpen = false;
};

// Follows the middle from the near end and changes the line at every fork.
class WayBuilder
{
public:
  WayBuilder(const IsobathPair &pair, const RingAxis &axis) : pair_(pair), axis_(axis) {}

  std::vector<ChannelWay> build(const std::vector<Fork> &forks)
  {
    draft_.frontOpen = pair_.nearOpen;
    std::size_t next = 0; // chord of the middle
    bool first = false;   // the line in work goes before those that are finished
    for (const Fork &f : forks)
    {
      follow(next, f.before + 1);
      next = f.before + 1;
      if (f.nearEnds)
      {
        add(next, false);
        finish(true, first);
        draft_.frontOpen = f.armOpen;
        std::for_each(f.arm.rbegin(), f.arm.rend(), [&](Side s) { draft_.through.push_back(axis_.midpoint(s, true)); });
      }
      else
      {
        std::for_each(f.arm.begin(), f.arm.end(), [&](Side s) { draft_.through.push_back(axis_.midpoint(s, true)); });
        finish(f.armOpen, first);
        draft_.frontOpen = true;
        add(f.before, false);
      }
      first = f.nearEnds;
    }
    follow(next, axis_.middle().size());
    finish(pair_.farOpen, first);
    return std::move(ways_);
  }

private:
  void add(std::size_t chord, bool inArm) { draft_.through.push_back(axis_.midpoint(axis_.middle()[chord], inArm)); }

  void follow(std::size_t from, std::size_t to)
  {
    for (std::size_t i = from; i < to; ++i)
    {
      add(i, false);
    }
  }

  void finish(bool backOpen, bool first)
  {
    ways_.insert(first ? ways_.begin() : ways_.end(),
                 {middleThrough(pair_, draft_.through), draft_.frontOpen, backOpen});
    draft_ = {};
  }

  const IsobathPair &pair_;
  const RingAxis &axis_;
  Draft draft_;
  std::vector<ChannelWay> ways_;
};

} // namespace

std::vector<ChannelWay> channelWays(const IsobathPair &pair, const DeepestAcross &deepest)
{
  const RingAxis axis(pair, deepest);
  return WayBuilder(pair, axis).build(axis.forks());
}

} // namespace leadline
