#include "geomorph/expected_thalweg.h"

#include <algorithm>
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

// The lines of one drain: the farthest head first, every other one until it meets a line that is there.
class DrainLines
{
public:
  DrainLines(const ChartedLines &charted, const ChannelNet &net, FlatDrain drain, double least)
      : charted_(charted), net_(net), drain_(std::move(drain)), least_(least), owner_(drain_.nodes.size(), -1),
        fixed_(drain_.nodes.size(), 0)
  {
  }

  // Bays first, then ways between banks, not a second time around the same shoal. Lines that ended on a bank of this
  // water go on in it if it is flat there; they have proved to be valleys above.
  void appendTo(std::vector<ThalwegLine> &out)
  {
    const int first = static_cast<int>(out.size());
    const std::map<Key, int> above = endsOf(out);
    std::vector<DrainHead> passages;
    for (const DrainHead &head : byLength(above))
    {
      Path path = pathFrom(head);
      const auto from = above.find({head.at.x, head.at.y});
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
    std::transform(paths_.begin(), paths_.end(), std::back_inserter(out), [&](const Path &p) { return lineOf(p); });
  }

private:
  struct Path
  {
    Point head;
    std::vector<int> nodes; // the last one may belong to the line that is joined
    int joins = -1;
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
    drain_.leadTo(path.nodes);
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
    const auto rank = [&](const DrainHead &h) { return std::make_tuple(-wayOf(h), h.at.x, h.at.y, h.node); };
    std::sort(out.begin(), out.end(), [&](const DrainHead &a, const DrainHead &b) { return rank(a) < rank(b); });
    return out;
  }

  [[nodiscard]] Path pathFrom(const DrainHead &head) const
  {
    Path out{head.at, {}, -1};
    double deepest = -std::numeric_limits<double>::infinity();
    std::size_t upTo = 0; // nodes as far as the deepest one
    for (int n = head.node; n >= 0 && out.joins < 0; n = at(n).next)
    {
      const double z = at(n).depth;
      if (z < deepest - (0.5 + 0.01 * std::abs(deepest)))
      {
        out.nodes.resize(upTo);
        return out;
      }
      out.nodes.push_back(n);
      out.joins = owner_[node(n)];
      if (z > deepest)
      {
        deepest = z;
        upTo = out.nodes.size();
      }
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
      next = charted_.clear(place[i], place[j]) ? j : next;
    }
    return next;
  }

  // The links of the drain keep off the land. Where the way between two places on the axis does not, both go back to
  // the middles of their bridges.
  void backToLinks(const std::vector<int> &nodes, std::vector<Point> &place) const
  {
    for (std::size_t i = 1; i < nodes.size();)
    {
      const Point a = at(nodes[i - 1]).at;
      const Point b = at(nodes[i]).at;
      const bool moved = place[i - 1] != a || place[i] != b;
      if (!moved || charted_.staysWet(place[i - 1], place[i]))
      {
        ++i;
        continue;
      }
      place[i - 1] = a;
      place[i] = b;
      i = std::max<std::size_t>(i, 2) - 1;
    }
  }

  // Coves of the way are passed by, also a sounding in one when no other sounding comes next to it.
  void leaveCoves(std::vector<int> &nodes, std::vector<Point> &place) const
  {
    for (std::size_t i = 1; i + 1 < nodes.size();)
    {
      const bool told = at(nodes[i]).width == 0.0 && at(nodes[i - 1]).width == 0.0 && at(nodes[i + 1]).width == 0.0;
      const bool around = charted_.passesBy(place[i - 1], place[i], place[i + 1]) ||
                          (at(nodes[i]).width > 0.0 && charted_.widensEvenly(place[i - 1], place[i + 1]));
      if (fixed_[node(nodes[i])] == 0 && !told && around)
      {
        nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(i));
        place.erase(place.begin() + static_cast<std::ptrdiff_t>(i));
        i = std::max<std::size_t>(i, 2) - 1;
        continue;
      }
      ++i;
    }
  }

  [[nodiscard]] ThalwegLine lineOf(const Path &path)
  {
    ThalwegLine out;
    out.rank = path.joins < 0 ? ThalwegRank::Main : ThalwegRank::Branch;
    out.joins = path.joins;
    std::vector<Point> place;
    std::transform(path.nodes.begin(), path.nodes.end(), std::back_inserter(place),
                   [&](int n) { return at(n).width > 0.0 ? middle(n) : at(n).at; });
    std::vector<int> nodes = path.nodes;
    backToLinks(nodes, place);
    leaveCoves(nodes, place);
    const std::optional<ChannelNet::Junction> channel =
        path.joins < 0 ? channelFrom(at(path.nodes.back()), place.back()) : std::optional<ChannelNet::Junction>();
    if (channel)
    {
      dropReturn(nodes, place, net_.at(*channel));
    }
    append(out, path.head, 0.0);
    for (std::size_t i = 0; i < place.size(); i = nextOf(nodes, place, i))
    {
      append(out, place[i], at(nodes[i]).width);
    }
    if (channel)
    {
      append(out, net_.at(*channel), 0.0);
      out.joins = channel->line;
    }
    tellSources(out);
    return out;
  }

  // The drain ended here because a channel is in sight from its last link; `place` is the same end moved to the axis.
  [[nodiscard]] std::optional<ChannelNet::Junction> channelFrom(const DrainNode &link, Point &place) const
  {
    const double level = std::max(drain_.level, link.bank);
    const std::optional<ChannelNet::Junction> found = net_.from(place, level);
    if (found || place == link.at)
    {
      return found;
    }
    const std::optional<ChannelNet::Junction> other = net_.from(link.at, level);
    place = other ? link.at : place;
    return other;
  }

  // The water that led to the channel may have led past it: then the line does not go there and back.
  void dropReturn(std::vector<int> &nodes, std::vector<Point> &place, Point to) const
  {
    while (place.size() >= 2 && fixed_[node(nodes.back())] == 0)
    {
      const Point a = place[place.size() - 2];
      const Point b = place.back();
      const double along = static_cast<double>(b.x - a.x) * static_cast<double>(to.x - b.x) +
                           static_cast<double>(b.y - a.y) * static_cast<double>(to.y - b.y);
      if (along >= 0.0 || !charted_.descends(a, to, drain_.level))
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

  Point middle(int n)
  {
    const auto it = middles_.find(n);
    return it != middles_.end() ? it->second : middles_.emplace(n, charted_.middleOf(at(n).a, at(n).b)).first->second;
  }

  const ChartedLines &charted_;
  const ChannelNet &net_;
  FlatDrain drain_;
  double least_;
  std::vector<int> owner_;
  std::vector<char> fixed_; // another line ends here
  std::set<int> passed_;    // banks with a line beside them
  std::map<int, Point> middles_;
  std::vector<Path> paths_;
};

} // namespace

std::vector<ThalwegLine> findThalwegs(const SparseChart &chart, const TinField &base,
                                      const std::vector<IsobathPair> &pairs)
{
  if (base.ct.mesh.vertices.empty())
  {
    return {};
  }
  const ChartedLines charted(chart, base);
  const std::vector<char> water = offLand(chart, base);
  const ChannelNet net(charted, ChartedFaces(base, water), pairs);
  const double least = leastLength(base);
  DrainRules rules;
  rules.wet = [&](Point a, Point b) { return charted.staysWet(a, b); };
  rules.outlet = [&](Point p, double level) -> std::optional<double>
  {
    const std::optional<ChannelNet::Junction> to = net.from(p, level);
    return to ? std::optional<double>(dist(p, net.at(*to))) : std::nullopt;
  };
  std::vector<ThalwegLine> out = net.lines();
  for (const FlatDrain &drain : flatDrains(chart, base, water, rules))
  {
    DrainLines(charted, net, drain, least).appendTo(out);
  }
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
