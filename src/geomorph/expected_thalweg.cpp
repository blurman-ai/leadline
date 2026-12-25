#include "geomorph/expected_thalweg.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <ostream>
#include <set>
#include <tuple>
#include <utility>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "geomorph/channel_net.h"
#include "geomorph/charted_faces.h"
#include "geomorph/charted_lines.h"
#include "geomorph/flat_drain.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/thalweg_meetings.h"
#include "geomorph/water_faces.h"
#include "tin_field.h"

namespace leadline
{

namespace
{

double leastLength(const TinField &base)
{
  const std::vector<Point> &v = base.ct.mesh.vertices;
  const auto [left, right] = std::minmax_element(v.begin(), v.end(), [](Point a, Point b) { return a.x < b.x; });
  const auto [down, up] = std::minmax_element(v.begin(), v.end(), [](Point a, Point b) { return a.y < b.y; });
  const IsobathPairParams scale; // the detail of #119, as for channels
  const double extent = dist({left->x, down->y}, {right->x, up->y}) / std::sqrt(2.0);
  return scale.minLengthDetails * extent / scale.detailsPerExtent;
}

// What the lines laid so far go over: per bridge or vertex the line and its place there. Waters of two levels may share
// bridges; a line that comes to such a place ends on the line that is there.
struct Laid
{
  using Key = std::array<std::int64_t, 4>;
  struct Place
  {
    int line = -1;
    Point at;
  };

  static Key keyOf(const DrainNode &n)
  {
    const bool swap = std::tie(n.b.x, n.b.y) < std::tie(n.a.x, n.a.y);
    return swap ? Key{n.b.x, n.b.y, n.a.x, n.a.y} : Key{n.a.x, n.a.y, n.b.x, n.b.y};
  }

  std::map<Key, Place> places;
};

WetBetween descendsOn(const ChartedLines &charted)
{
  return [&charted](const DrainNode &a, const DrainNode &b) { return !charted.descent(a.at, b.at, a.told).climbs; };
}

// The lines of one drain: the farthest head first, every other one until it meets a line that is there.
class DrainLines
{
public:
  DrainLines(const ChartedLines &charted, const ChannelNet &net, FlatDrain drain, Laid &laid)
      : charted_(charted), net_(net), drain_(std::move(drain)), laid_(laid), least_(drain_.least),
        owner_(drain_.nodes.size(), -1), fixed_(drain_.nodes.size(), 0)
  {
    for (std::size_t n = 0; n < drain_.nodes.size(); ++n)
    {
      const auto there = laid_.places.find(Laid::keyOf(drain_.nodes[n]));
      if (there != laid_.places.end())
      {
        owner_[n] = there->second.line;
        fixed_[n] = 1;
        placed_[static_cast<int>(n)] = there->second.at;
      }
    }
  }

  // Bays first, then ways between banks, not a second time around the same shoal. Lines that ended on a bank of this
  // water go on in it if it is flat there; they have proved to be valleys above.
  void appendTo(std::vector<ThalwegLine> &out)
  {
    first_ = static_cast<int>(out.size());
    const int first = first_;
    const std::map<Key, int> above = endsOf(out);
    std::vector<DrainHead> passages;
    for (const DrainHead &head : byLength(above))
    {
      Path path = pathFrom(head);
      const auto from = above.find({head.at.x, head.at.y});
      if (from != above.end() && path.joins >= 0 && comesTo(out, path.joins, from->second))
      {
        continue;
      }
      if (from != above.end())
      {
        out[static_cast<std::size_t>(from->second)].joins = first + static_cast<int>(paths_.size());
      }
      if (from != above.end() || sticksOut(path, [](const DrainNode &n) { return n.banks[0] == n.banks[1]; }))
      {
        take(std::move(path), first);
        continue;
      }
      passages.push_back(head);
    }
    addPassages(passages, first);
    settle();
    std::for_each(paths_.begin(), paths_.end(),
                  [&](const Path &path) { out.push_back(lineOf(path, static_cast<int>(out.size()))); });
  }

private:
  struct Path
  {
    Point head;
    std::vector<int> nodes; // the last one may belong to the line that is joined
    int joins = -1;
    double reached = -std::numeric_limits<double>::infinity(); // deepest place on the way
  };

  // A way between banks shows a valley only if one of them has no line beside it yet.
  void addPassages(const std::vector<DrainHead> &heads, int first)
  {
    const auto fresh = [&](const DrainNode &n)
    { return passed_.count(n.banks[0]) == 0 || passed_.count(n.banks[1]) == 0; };
    for (const DrainHead &head : heads)
    {
      Path path = pathFrom(head);
      if (sticksOut(path, fresh))
      {
        take(std::move(path), first);
      }
    }
  }

  void take(Path path, int first)
  {
    const int own = first + static_cast<int>(paths_.size());
    for (const int n : path.nodes)
    {
      owner_[node(n)] = owner_[node(n)] < 0 ? own : owner_[node(n)];
      passed_.insert(at(n).banks.begin(), at(n).banks.end());
    }
    if (path.joins >= 0)
    {
      fixed_[node(path.nodes.back())] = 1;
    }
    drain_.leadTo(path.nodes, descendsOn(charted_));
    paths_.push_back(std::move(path));
  }

  static std::size_t node(int n) { return static_cast<std::size_t>(n); }
  [[nodiscard]] const DrainNode &at(int n) const { return drain_.nodes[node(n)]; }

  using Key = std::pair<std::int64_t, std::int64_t>;

  static std::map<Key, int> endsOf(const std::vector<ThalwegLine> &lines)
  {
    std::map<Key, int> out;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
      if (lines[i].rank != ThalwegRank::Channel && lines[i].joins < 0)
      {
        out.emplace(Key{lines[i].line.back().x, lines[i].line.back().y}, static_cast<int>(i));
      }
    }
    return out;
  }

  // From an end on a bank the way goes along the bridge that has the shortest way down.
  void addInflows(const std::map<Key, int> &above, std::vector<DrainHead> &heads) const
  {
    std::map<Key, DrainHead> best;
    for (std::size_t n = 0; n < drain_.nodes.size(); ++n)
    {
      const DrainNode &bridge = drain_.nodes[n];
      for (const Point end : {bridge.a, bridge.b})
      {
        if (bridge.width == 0.0 || !drains(static_cast<int>(n)) || above.count({end.x, end.y}) == 0)
        {
          continue;
        }
        const DrainHead head{end, static_cast<int>(n)};
        const auto [it, fresh] = best.emplace(Key{end.x, end.y}, head);
        it->second = fresh || wayOf(it->second) <= wayOf(head) ? it->second : head;
      }
    }
    heads.erase(std::remove_if(heads.begin(), heads.end(),
                               [&](const DrainHead &h) { return best.count({h.at.x, h.at.y}) != 0; }),
                heads.end());
    std::transform(best.begin(), best.end(), std::back_inserter(heads), [](const auto &entry) { return entry.second; });
  }

  // Bridges in water without any depth lead nowhere.
  [[nodiscard]] bool drains(int n) const { return !std::isinf(at(n).way) && (at(n).next >= 0 || at(n).way > 0.0); }
  [[nodiscard]] double wayOf(const DrainHead &h) const { return at(h.node).way + dist(h.at, at(h.node).at); }

  [[nodiscard]] std::vector<DrainHead> byLength(const std::map<Key, int> &above) const
  {
    std::vector<DrainHead> out = drain_.heads;
    addInflows(above, out);
    out.erase(
        std::remove_if(out.begin(), out.end(), [&](const DrainHead &h) { return net_.crosses(h.at, at(h.node).at); }),
        out.end());
    const auto rank = [&](const DrainHead &h) { return std::make_tuple(-wayOf(h), h.at.x, h.at.y, h.node); };
    std::sort(out.begin(), out.end(), [&](const DrainHead &a, const DrainHead &b) { return rank(a) < rank(b); });
    return out;
  }

  // The line that is joined goes on, or a channel is near, but its bottom is higher than a place the way went over.
  [[nodiscard]] bool climbsBeyond(const Path &path) const
  {
    int end = path.nodes.back();
    double reached = path.reached;
    for (int line = path.joins - first_; line >= 0 && line < static_cast<int>(paths_.size());
         line = paths_[node(line)].joins - first_)
    {
      const std::vector<int> &way = paths_[node(line)].nodes;
      for (auto n = std::find(way.begin(), way.end(), end); n != way.end(); ++n)
      {
        const ChartedLines::Descent down = charted_.descent(at(end).at, at(*n).at, reached);
        if (down.climbs)
        {
          return true;
        }
        reached = std::max(down.reached, at(*n).told);
        end = *n;
      }
    }
    const double level = std::max(drain_.level, at(end).bank);
    return net_.from(at(end).at, level, at(end).told, at(end).told) &&
           !net_.from(at(end).at, level, at(end).told, reached);
  }

  [[nodiscard]] Path pathFrom(const DrainHead &head) const
  {
    Path out{head.at, {}, -1};
    std::size_t upTo = 0; // nodes as far as the deepest place
    double deepest = out.reached;
    for (int n = head.node; n >= 0 && out.joins < 0; n = at(n).next)
    {
      const ChartedLines::Descent way = out.nodes.empty()
                                            ? ChartedLines::Descent{out.reached}
                                            : charted_.descent(at(out.nodes.back()).at, at(n).at, out.reached);
      if (way.climbs)
      {
        out.nodes.resize(way.reached > out.reached ? out.nodes.size() : upTo);
        return out;
      }
      out.reached = std::max({out.reached, way.reached, at(n).told});
      out.nodes.push_back(n);
      out.joins = owner_[node(n)];
      upTo = deepest < out.reached ? out.nodes.size() : upTo;
      deepest = out.reached;
    }
    if (climbsBeyond(out))
    {
      out.nodes.resize(upTo);
      out.joins = -1;
    }
    return out;
  }

  // The straight distance to the head does not grow with the number of vertices on the banks, as the way does.
  template <typename Tells> [[nodiscard]] bool sticksOut(const Path &path, const Tells &tells) const
  {
    return std::any_of(path.nodes.begin(), path.nodes.end(),
                       [&](int n)
                       {
                         const double far = dist(path.head, at(n).at);
                         return owner_[node(n)] < 0 && at(n).width > 0.0 && far >= least_ && far >= at(n).width &&
                                tells(at(n));
                       });
  }

  [[nodiscard]] bool stays(int n) const { return at(n).width == 0.0 || fixed_[node(n)] != 0; }

  // From a bridge to the farthest one within half its width that no charted line hides, as in a channel.
  [[nodiscard]] std::size_t nextOf(const std::vector<int> &nodes, const std::vector<Point> &place, std::size_t i) const
  {
    std::size_t next = i + 1;
    for (std::size_t j = i + 2; j < nodes.size() && !stays(nodes[i]) && !stays(nodes[j - 1]) &&
                                dist(place[i], place[j]) <= 0.5 * at(nodes[i]).width;
         ++j)
    {
      const bool seen = charted_.clear(place[i], place[j]);
      next = seen && !charted_.descent(place[i], place[j], at(nodes[i]).told).climbs ? j : next;
    }
    return next;
  }

  // A node has one place for all lines that go over it. The links of the drain keep off the land; where the way between
  // two places on the axis does not, both go back to the middles of their bridges. So does an end from where only that
  // sees a channel.
  void settle()
  {
    keepOffLand();
    for (const Path &path : paths_)
    {
      const int end = path.nodes.back();
      const Point before = placeOf(end);
      if (path.joins < 0 && before != at(end).at && !channelFrom(end, path.reached))
      {
        placed_[end] = at(end).at;
        placed_[end] = channelFrom(end, path.reached) ? at(end).at : before;
      }
    }
    keepOffLand();
  }

  void keepOffLand()
  {
    for (bool moved = true; moved;)
    {
      moved = false;
      for (const Path &path : paths_)
      {
        moved = putBack(path.head, path.nodes.front(), path.nodes.front()) || moved;
        for (std::size_t i = 1; i < path.nodes.size(); ++i)
        {
          moved = putBack(placeOf(path.nodes[i - 1]), path.nodes[i - 1], path.nodes[i]) || moved;
        }
      }
    }
  }

  bool putBack(Point from, int first, int second)
  {
    const auto there = laid_.places.find(Laid::keyOf(at(second)));
    if (there != laid_.places.end())
    {
      return false;
    }
    if ((placeOf(first) == at(first).at && placeOf(second) == at(second).at) ||
        (charted_.staysWet(from, placeOf(second)) && !net_.crosses(from, placeOf(second)) &&
         (first == second ||
          (charted_.holds(from, placeOf(second), surely(std::min(at(first).told, at(second).told))) &&
           !charted_.descent(from, placeOf(second), at(first).told).climbs))))
    {
      return false;
    }
    placed_[first] = at(first).at;
    placed_[second] = at(second).at;
    return true;
  }

  // Coves of the way are passed by, also a sounding in one when no other sounding comes next to it.
  void leaveCoves(std::vector<int> &nodes, std::vector<Point> &place) const
  {
    for (std::size_t i = 1; i + 1 < nodes.size();)
    {
      const bool told = at(nodes[i]).width == 0.0 && at(nodes[i - 1]).width == 0.0 && at(nodes[i + 1]).width == 0.0;
      const bool around = charted_.passesBy(place[i - 1], place[i], place[i + 1]) ||
                          (at(nodes[i]).width > 0.0 && charted_.widensEvenly(place[i - 1], place[i + 1]));
      if (fixed_[node(nodes[i])] == 0 && !told && around &&
          !charted_.descent(place[i - 1], place[i + 1], at(nodes[i - 1]).told).climbs)
      {
        nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(i));
        place.erase(place.begin() + static_cast<std::ptrdiff_t>(i));
        i = std::max<std::size_t>(i, 2) - 1;
        continue;
      }
      ++i;
    }
  }

  [[nodiscard]] ThalwegLine lineOf(const Path &path, int own)
  {
    ThalwegLine out;
    out.rank = path.joins < 0 ? ThalwegRank::Main : ThalwegRank::Branch;
    out.joins = path.joins;
    std::vector<Point> place;
    std::transform(path.nodes.begin(), path.nodes.end(), std::back_inserter(place), [&](int n) { return placeOf(n); });
    std::vector<int> nodes = path.nodes;
    leaveCoves(nodes, place);
    const std::optional<ChannelNet::Junction> channel =
        path.joins < 0 ? channelFrom(path.nodes.back(), path.reached) : std::optional<ChannelNet::Junction>();
    if (channel)
    {
      dropReturn(path.head, nodes, place, *channel);
    }
    append(out, path.head, 0.0);
    for (std::size_t i = 0; i < place.size(); i = nextOf(nodes, place, i))
    {
      append(out, place[i], at(nodes[i]).width);
      laid_.places.emplace(Laid::keyOf(at(nodes[i])), Laid::Place{own, place[i]});
    }
    if (channel)
    {
      append(out, net_.at(*channel), 0.0);
      out.joins = channel->line;
    }
    tellSources(out);
    return out;
  }

  [[nodiscard]] std::optional<ChannelNet::Junction> channelFrom(int n, double reached)
  {
    return net_.from(placeOf(n), std::max(drain_.level, at(n).bank), at(n).told, reached);
  }

  // The water that led to the channel may have led past it: then the line does not go there and back.
  void dropReturn(Point head, std::vector<int> &nodes, std::vector<Point> &place, const ChannelNet::Junction &end) const
  {
    const Point to = net_.at(end);
    while (!place.empty() && fixed_[node(nodes.back())] == 0)
    {
      const Point a = place.size() >= 2 ? place[place.size() - 2] : head;
      const double told = place.size() >= 2 ? at(nodes[nodes.size() - 2]).told : drain_.level;
      const Point b = place.back();
      const double along = static_cast<double>(b.x - a.x) * static_cast<double>(to.x - b.x) +
                           static_cast<double>(b.y - a.y) * static_cast<double>(to.y - b.y);
      if (along >= 0.0 || !net_.isFirstMet(a, end) || !charted_.descends(a, to, drain_.level) ||
          !charted_.holds(a, to, surely(told)) || charted_.descent(a, to, told).climbs)
      {
        return;
      }
      nodes.pop_back();
      place.pop_back();
    }
  }

  static void append(ThalwegLine &out, Point p, double width)
  {
    if (out.line.empty() || out.line.back() != p)
    {
      out.line.push_back(p);
      out.width.push_back(width);
    }
  }

  static void tellSources(ThalwegLine &out)
  {
    for (std::size_t i = 0; i < out.line.size(); ++i)
    {
      const std::size_t next = std::min(i + 1, out.line.size() - 1);
      const bool told = i > 0 && out.width[i] == 0.0 && out.width[next] == 0.0;
      out.source.push_back(told ? ThalwegSource::Depths : ThalwegSource::Shape);
    }
  }

  Point placeOf(int n)
  {
    const auto it = placed_.find(n);
    if (it != placed_.end())
    {
      return it->second;
    }
    return placed_.emplace(n, at(n).width > 0.0 ? charted_.middleOf(at(n).a, at(n).b) : at(n).at).first->second;
  }

  const ChartedLines &charted_;
  const ChannelNet &net_;
  FlatDrain drain_;
  Laid &laid_;
  double least_;
  std::vector<int> owner_;
  std::vector<char> fixed_; // another line ends here
  std::set<int> passed_;    // banks with a line beside them
  std::map<int, Point> placed_;
  std::vector<Path> paths_;
  int first_ = 0; // number of the first of them
};

// Links of a drain lie in triangles of water: from one of them to the land there is a coast to cross.
DrainRules rulesOf(const ChartedLines &charted, const ChannelNet &net, double least)
{
  DrainRules rules;
  rules.least = least;
  rules.wet = [&charted, &net](const DrainNode &a, const DrainNode &b)
  {
    return charted.keepsOffCoast(a.at, b.at) && !net.crosses(a.at, b.at) &&
           charted.holds(a.at, b.at, surely(std::min(a.told, b.told)));
  };
  rules.descends = descendsOn(charted);
  rules.outlet = [&charted, &net](const DrainNode &n) -> std::optional<double>
  {
    const std::optional<ChannelNet::Junction> to = net.from(n.at, n.bank, n.told, n.told);
    return to ? std::optional<double>(dist(n.at, net.at(*to))) : std::nullopt;
  };
  return rules;
}

} // namespace

std::vector<ThalwegLine> findThalwegs(const SparseChart &chart, const TinField &asCharted,
                                      const std::vector<IsobathPair> &pairs)
{
  if (asCharted.ct.mesh.vertices.empty())
  {
    return {};
  }
  const std::optional<TinField> withLand = withLandEdges(chart, asCharted);
  const TinField &base = withLand ? *withLand : asCharted;
  const ChartedLines charted(chart, base, asCharted);
  const std::vector<char> water = offLand(chart, base);
  const ChannelNet net(charted, ChartedFaces(base, water), pairs);
  Laid laid;
  std::vector<ThalwegLine> out = net.lines();
  for (const FlatDrain &drain : flatDrains(chart, base, water, rulesOf(charted, net, leastLength(base))))
  {
    DrainLines(charted, net, drain, laid).appendTo(out);
  }
  endAtMeetings(out);
  return out;
}

void writeThalwegs(std::ostream &out, const SparseChart &chart, const std::vector<ThalwegLine> &lines)
{
  out << "# leadline thalwegs v1 (#118): world m of the chart META frame; per line \"LINE n rank joins\" (rank 0\n"
         "# channel, 1 main line from a head, 2 branch; joins: number of the line it ends on, from 0, or -1), then n\n"
         "# lines \"x y width_m source\", from the head down. Source of the stretch that follows: 0 middle of a\n"
         "# channel, 1 charted depths, 2 shape of the water only. Expected, not measured. Not for navigation.\n";
  const Quantizer q = quantizerFromChart(chart);
  const auto precision = out.precision(10);
  for (const ThalwegLine &l : lines)
  {
    out << "LINE " << l.line.size() << " " << static_cast<int>(l.rank) << " " << l.joins << "\n";
    for (std::size_t i = 0; i < l.line.size(); ++i)
    {
      out << q.toWorldX(l.line[i].x) << " " << q.toWorldY(l.line[i].y) << " " << l.width[i] / q.scaleX() << " "
          << static_cast<int>(l.source[i]) << "\n";
    }
  }
  out.precision(precision);
}

} // namespace leadline
