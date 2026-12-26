#include "geomorph/isobath_channels.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <future>
#include <iterator>
#include <map>
#include <numeric>
#include <ostream>
#include <set>
#include <tuple>
#include <utility>

#include "chart_quantizer.h"
#include "geomorph/hard_lines.h"
#include "geomorph/isobath_breaks.h"
#include "geomorph/ring_topology.h"
#include "geomorph/shore_crossings.h"
#include "geomorph/water_reach.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using GridKey = std::pair<std::int64_t, std::int64_t>;
using EdgeKey = std::pair<GridKey, GridKey>;
using Lines = std::vector<std::vector<Segment>>;

GridKey keyOf(Point p) { return {p.x, p.y}; }

EdgeKey keyOf(const Segment &s)
{
  const GridKey a = keyOf(s.a);
  const GridKey b = keyOf(s.b);
  return a < b ? EdgeKey{a, b} : EdgeKey{b, a};
}

// A charted depth: a sounding or a vertex of an isobath.
struct DepthPoint
{
  Point pos;
  double depth = 0.0;
  bool sounding = false;
};

struct IsobathLine
{
  double level = 0.0;
  std::vector<Segment> segs;
  std::vector<Point> ring; // vertices in order if the line is closed, else empty
};

struct ChartView
{
  const SparseChart *chart = nullptr;
  GridMetric metric;
  double detailM = 0.0;
  Lines shores;                                  // walls, then land areas
  std::vector<IsobathLine> isobaths;             // connected lines, by level
  std::map<double, std::vector<Segment>> breaks; // constructed links per level; holds every level to search
  std::vector<DepthPoint> depths;                // by x, then y
};

enum class LineKind : std::uint8_t
{
  Link = 0, // constructed over a break
  Shore = 1,
  Isobath = 2,
};

// Lines that bound water at one level. With `walls` these are the shores and the isobaths down to the level, which
// enclose the water deeper than it; otherwise the shores and the isobaths of the level alone.
struct LevelLines
{
  double level = 0.0;
  bool walls = false;
  std::vector<ShoreEdge> edges;
  std::vector<LineKind> kind;            // per edge
  std::vector<char> ofLevel;             // per edge: an isobath of `level` itself
  std::vector<std::vector<Point>> rings; // closed isobaths among the lines
  std::set<GridKey> loose;               // where an isobath ends in open water
};

bool byPlace(const DepthPoint &a, const DepthPoint &b)
{
  return std::make_tuple(a.pos.x, a.pos.y, a.depth) < std::make_tuple(b.pos.x, b.pos.y, b.depth);
}

Lines shoreLines(const SparseChart &chart)
{
  Lines out;
  for (const Wall &wall : chart.walls)
  {
    out.emplace_back();
    for (std::size_t i = 0; i + 1 < wall.line.size(); ++i)
    {
      out.back().push_back({wall.line[i], wall.line[i + 1]});
    }
  }
  std::transform(chart.land.begin(), chart.land.end(), std::back_inserter(out),
                 [](const LandArea &land) { return land.boundary; });
  return out;
}

double extentM(const ChartView &view)
{
  std::vector<Point> all;
  std::transform(view.depths.begin(), view.depths.end(), std::back_inserter(all),
                 [](const DepthPoint &d) { return d.pos; });
  for (const std::vector<Segment> &line : view.shores)
  {
    std::transform(line.begin(), line.end(), std::back_inserter(all), [](const Segment &s) { return s.a; });
  }
  if (all.empty())
  {
    return 0.0;
  }
  const auto x = std::minmax_element(all.begin(), all.end(), [](Point a, Point b) { return a.x < b.x; });
  const auto y = std::minmax_element(all.begin(), all.end(), [](Point a, Point b) { return a.y < b.y; });
  return view.metric.distance({x.first->x, y.first->y}, {x.second->x, y.second->y}) / std::sqrt(2.0);
}

void addDepths(const SparseChart &chart, std::vector<DepthPoint> &out)
{
  for (const Contour &contour : chart.contours)
  {
    for (const Segment &s : contour.segments)
    {
      out.push_back({s.a, contour.level, false});
      out.push_back({s.b, contour.level, false});
    }
  }
  for (const Sounding &s : chart.soundings)
  {
    if (s.role == SoundingRole::Cartographic)
    {
      out.push_back({s.pos, s.depth, true});
    }
  }
  std::sort(out.begin(), out.end(), byPlace);
}

std::map<GridKey, std::vector<std::size_t>> segmentsAt(const std::vector<Segment> &segs)
{
  std::map<GridKey, std::vector<std::size_t>> at;
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    at[keyOf(segs[i].a)].push_back(i);
    at[keyOf(segs[i].b)].push_back(i);
  }
  return at;
}

// Isobath segments of one level, one entry per connected line.
Lines connectedLines(const std::vector<Segment> &segs)
{
  std::map<GridKey, std::vector<std::size_t>> at = segmentsAt(segs);
  Lines out;
  std::vector<char> seen(segs.size(), 0);
  for (std::size_t seed = 0; seed < segs.size(); ++seed)
  {
    if (seen[seed])
    {
      continue;
    }
    std::vector<std::size_t> line{seed};
    seen[seed] = 1;
    for (std::size_t k = 0; k < line.size(); ++k)
    {
      for (const Point p : {segs[line[k]].a, segs[line[k]].b})
      {
        std::copy_if(at[keyOf(p)].begin(), at[keyOf(p)].end(), std::back_inserter(line),
                     [&](std::size_t n) { return std::exchange(seen[n], char{1}) == 0; });
      }
    }
    out.emplace_back();
    std::transform(line.begin(), line.end(), std::back_inserter(out.back()), [&](std::size_t i) { return segs[i]; });
  }
  return out;
}

// Vertices of a closed line in order; empty for an open or a branching one.
std::vector<Point> ringOf(const std::vector<Segment> &line)
{
  std::map<GridKey, std::vector<Point>> next;
  for (const Segment &s : line)
  {
    next[keyOf(s.a)].push_back(s.b);
    next[keyOf(s.b)].push_back(s.a);
  }
  if (std::any_of(next.begin(), next.end(), [](const auto &n) { return n.second.size() != 2; }))
  {
    return {};
  }
  std::vector<Point> out{line.front().a, line.front().b};
  while (out.size() < next.size())
  {
    const std::vector<Point> &step = next[keyOf(out.back())];
    out.push_back(step[0] == out[out.size() - 2] ? step[1] : step[0]);
  }
  return out;
}

std::vector<IsobathLine> isobathLines(const SparseChart &chart)
{
  std::map<double, std::vector<Segment>> levels;
  for (const Contour &contour : chart.contours)
  {
    std::copy_if(contour.segments.begin(), contour.segments.end(), std::back_inserter(levels[contour.level]),
                 [](const Segment &s) { return s.a != s.b; });
  }
  std::vector<IsobathLine> out;
  for (const auto &[level, segs] : levels)
  {
    for (std::vector<Segment> &line : connectedLines(segs))
    {
      out.push_back({level, {}, ringOf(line)});
      out.back().segs = std::move(line);
    }
  }
  return out;
}

class LevelBuilder
{
public:
  LevelBuilder(const ChartView &view, double level, bool walls) : view_(view)
  {
    out_.level = level;
    out_.walls = walls;
    Lines all = view.shores;
    std::vector<const IsobathLine *> isobaths;
    for (const IsobathLine &line : view.isobaths)
    {
      if (line.level == level || (walls && line.level < level))
      {
        isobaths.push_back(&line);
        all.push_back(line.segs);
      }
    }
    std::set<std::size_t> crossing;
    for (const CrossingShore &c : findCrossingShores(all, view.metric))
    {
      crossing.insert(static_cast<std::size_t>(c.line));
    }
    for (std::size_t l = 0; l < all.size(); ++l)
    {
      if (crossing.count(l) == 0)
      {
        l < view.shores.size() ? addShore(l) : addIsobath(*isobaths[l - view.shores.size()]);
      }
    }
  }

  LevelLines build()
  {
    for (const auto &[level, links] : view_.breaks)
    {
      if (level == out_.level || (out_.walls && level < out_.level))
      {
        std::for_each(links.begin(), links.end(), [&](const Segment &s) { edgeOf(s).bothSides = true; });
      }
    }
    markLooseEnds();
    return std::move(out_);
  }

private:
  // An isobath that repeats a shore edge is one edge with both properties.
  ShoreEdge &edgeOf(const Segment &s)
  {
    const auto [it, fresh] = place_.emplace(keyOf(s), out_.edges.size());
    if (fresh)
    {
      out_.edges.push_back({s.a, s.b});
      out_.kind.push_back(LineKind::Link);
      out_.ofLevel.push_back(0);
    }
    at_ = it->second;
    return out_.edges[at_];
  }

  void markLooseEnds()
  {
    std::map<GridKey, int> uses;
    for (const ShoreEdge &e : out_.edges)
    {
      ++uses[keyOf(e.a)];
      ++uses[keyOf(e.b)];
    }
    for (std::size_t i = 0; i < out_.edges.size(); ++i)
    {
      for (const Point p : {out_.edges[i].a, out_.edges[i].b})
      {
        if (out_.kind[i] == LineKind::Isobath && uses[keyOf(p)] == 1)
        {
          out_.loose.insert(keyOf(p));
        }
      }
    }
  }

  void addShore(std::size_t index)
  {
    const std::size_t walls = view_.chart->walls.size();
    for (const Segment &s : view_.shores[index])
    {
      ShoreEdge &edge = edgeOf(s);
      edge.landArea = index >= walls ? static_cast<int>(index - walls) : edge.landArea;
      out_.kind[at_] = LineKind::Shore;
    }
  }

  void addIsobath(const IsobathLine &line)
  {
    for (const Segment &s : line.segs)
    {
      edgeOf(s).bothSides = true;
      out_.kind[at_] = LineKind::Isobath;
      out_.ofLevel[at_] = line.level == out_.level ? 1 : out_.ofLevel[at_];
    }
    if (!line.ring.empty())
    {
      out_.rings.push_back(line.ring);
    }
  }

  const ChartView &view_;
  LevelLines out_;
  std::map<EdgeKey, std::size_t> place_;
  std::size_t at_ = 0;
};

ChartView viewOf(const SparseChart &chart, const IsobathPairParams &params)
{
  const Quantizer grid = quantizerFromChart(chart);
  ChartView out{&chart, {1.0 / grid.scaleX(), 1.0 / grid.scaleY()}, 0.0, shoreLines(chart), isobathLines(chart), {},
                {}};
  addDepths(chart, out.depths);
  out.detailM = extentM(out) / params.detailsPerExtent;
  std::vector<Segment> all;
  std::for_each(out.shores.begin(), out.shores.end(),
                [&](const std::vector<Segment> &line) { all.insert(all.end(), line.begin(), line.end()); });
  std::for_each(out.isobaths.begin(), out.isobaths.end(),
                [&](const IsobathLine &line) { all.insert(all.end(), line.segs.begin(), line.segs.end()); });
  const HardLines hard = indexHardLines(std::move(all));
  std::map<double, std::vector<Segment>> links;
  for (const IsobathLine &line : out.isobaths)
  {
    links[line.level];
  }
  for (auto &[level, found] : links)
  {
    found = findIsobathBreaks(LevelBuilder(out, level, false).build().edges, out.metric, hard);
  }
  if (!out.shores.empty())
  {
    links[0.0]; // a coast is at 0 m, whether or not that isobath is drawn
  }
  out.breaks = std::move(links);
  return out;
}

WaterReachSet reachesBetween(const ChartView &view, const LevelLines &lines, const IsobathPairParams &params)
{
  std::vector<Segment> segs;
  std::transform(lines.edges.begin(), lines.edges.end(), std::back_inserter(segs),
                 [](const ShoreEdge &e) { return Segment{e.a, e.b}; });
  const HardLines hard = indexHardLines(std::move(segs));
  const ChartQueries queries{[&](Point a, Point b) { return closureClear(a, b, hard); },
                             [](Point, Point, Point) { return true; }};
  WaterReachRules rules;
  rules.minElongation = params.minElongation;
  rules.minLengthM = params.minLengthDetails * view.detailM;
  rules.smallestIslandM = view.detailM;
  return findWaterReaches(lines.edges, view.metric, rules, queries);
}

// Parts of each bank that are isobath of any drawn level, isobath of the searched level, and shore.
std::array<BankMakeup, 2> makeupOf(const ChartView &view, const LevelLines &lines, const WaterReach &reach)
{
  std::array<BankMakeup, 2> out;
  std::array<double, 2> total{};
  for (std::size_t i = 0; i < reach.ring.size(); ++i)
  {
    if (reach.ring[i].shore >= 0)
    {
      const std::size_t e = static_cast<std::size_t>(reach.ring[i].shore);
      const std::size_t bank = i < reach.farEnd ? 0 : 1;
      const double length = view.metric.distance(lines.edges[e].a, lines.edges[e].b);
      total[bank] += length;
      out[bank].isobath += lines.kind[e] == LineKind::Isobath ? length : 0.0;
      out[bank].ofLevel += lines.ofLevel[e] != 0 ? length : 0.0;
      out[bank].shore += lines.kind[e] == LineKind::Shore ? length : 0.0;
    }
  }
  for (std::size_t bank = 0; bank < 2; ++bank)
  {
    const double scale = total[bank] > 0.0 ? 1.0 / total[bank] : 0.0;
    out[bank].isobath *= scale;
    out[bank].ofLevel *= scale;
    out[bank].shore *= scale;
  }
  return out;
}

struct Box
{
  Point low;
  Point high;

  explicit Box(const std::vector<Point> &ring) : low(ring.front()), high(ring.front())
  {
    for (const Point p : ring)
    {
      low = {std::min(low.x, p.x), std::min(low.y, p.y)};
      high = {std::max(high.x, p.x), std::max(high.y, p.y)};
    }
  }

  [[nodiscard]] bool holds(Point p) const { return low.x <= p.x && p.x <= high.x && low.y <= p.y && p.y <= high.y; }
};

// What the chart says about one place along the pair.
struct Evidence
{
  double alongM = 0.0;
  bool deeper = false;
};

PairInterior merged(PairInterior a, PairInterior b)
{
  return a == b || b == PairInterior::Unknown ? a : a == PairInterior::Unknown ? b : PairInterior::Both;
}

class EvidenceReader
{
public:
  EvidenceReader(const ChartView &view, const LevelLines &lines, const WaterReach &reach, IsobathPair &pair)
      : view_(view), level_(lines.level), pair_(pair), box_(pair.ring), region_(pair.ring)
  {
    for (const std::vector<Point> &ring : lines.rings)
    {
      if (box_.holds(ring.front()) && region_.side(ring.front()) == RingSide::Inside)
      {
        islands_.emplace_back(ring);
      }
    }
    // The banks may simply end where the pair does.
    std::set<GridKey> loose = lines.loose;
    const std::size_t n = pair.ring.size();
    for (const std::size_t end : {std::size_t{0}, n - 1, reach.farEnd % n, (reach.farEnd + n - 1) % n})
    {
      loose.erase(keyOf(pair.ring[end]));
    }
    double along = 0.0;
    for (const WaterReach::Slice &slice : reach.course)
    {
      read(slice, along + 0.5 * slice.lengthM);
      if (std::any_of(slice.corners.begin(), slice.corners.end(), [&](Point p) { return loose.count(keyOf(p)) != 0; }))
      {
        cuts_.push_back(along + 0.5 * slice.lengthM);
      }
      along += slice.lengthM;
    }
  }

  // The side at one place: that of the charted depths next to it in both directions. A depth does not speak for the
  // water beyond a loose end, where the isobath that would part the two sides is missing.
  [[nodiscard]] PairSection sectionAt(double along, double widthM) const
  {
    PairSection out;
    const auto next = std::lower_bound(found_.begin(), found_.end(), along,
                                       [](const Evidence &e, double limit) { return e.alongM < limit; });
    if (next != found_.end())
    {
      consider(next->alongM, along, widthM, out);
    }
    if (next != found_.begin() && (next == found_.end() || next->alongM > along))
    {
      consider(std::prev(next)->alongM, along, widthM, out);
    }
    return out;
  }

private:
  void consider(double place, double along, double widthM, PairSection &out) const
  {
    const double low = std::min(place, along), high = std::max(place, along);
    const auto cut = std::upper_bound(cuts_.begin(), cuts_.end(), low);
    if (cut != cuts_.end() && *cut < high)
    {
      return;
    }
    const auto first = std::lower_bound(found_.begin(), found_.end(), place,
                                        [](const Evidence &e, double limit) { return e.alongM < limit; });
    for (auto it = first; it != found_.end() && it->alongM == place; ++it)
    {
      out.side = merged(out.side, it->deeper ? PairInterior::Deeper : PairInterior::Shallower);
      out.observed = out.observed || high - low <= widthM;
    }
  }

  // Depths on the banks themselves and inside a closed isobath of the level say nothing about this water.
  [[nodiscard]] bool inWater(Point p) const
  {
    return region_.side(p) == RingSide::Inside &&
           std::all_of(islands_.begin(), islands_.end(),
                       [&](const RingRegion &island) { return island.side(p) == RingSide::Outside; });
  }

  static bool inTriangle(const std::array<Point, 3> &t, Point p)
  {
    return orient2d(t[0], t[1], p) >= 0 && orient2d(t[1], t[2], p) >= 0 && orient2d(t[2], t[0], p) >= 0;
  }

  void read(const WaterReach::Slice &slice, double along)
  {
    const Box box({slice.corners.begin(), slice.corners.end()});
    auto it = std::lower_bound(view_.depths.begin(), view_.depths.end(), box.low.x,
                               [](const DepthPoint &d, std::int64_t limit) { return d.pos.x < limit; });
    for (; it != view_.depths.end() && it->pos.x <= box.high.x; ++it)
    {
      const std::size_t index = static_cast<std::size_t>(it - view_.depths.begin());
      if (it->depth != level_ && box.holds(it->pos) && inTriangle(slice.corners, it->pos) && inWater(it->pos) &&
          taken_.insert(index).second)
      {
        found_.push_back({along, it->depth > level_});
        pair_.deeperSoundings += it->sounding && it->depth > level_ ? 1 : 0;
        pair_.shallowerSoundings += it->sounding && it->depth < level_ ? 1 : 0;
      }
    }
  }

  const ChartView &view_;
  double level_;
  IsobathPair &pair_;
  Box box_;
  RingRegion region_;
  std::vector<RingRegion> islands_;
  std::set<std::size_t> taken_; // a depth on the side of two triangles counts once
  std::vector<Evidence> found_; // in order along the pair
  std::vector<double> cuts_;    // places along the pair with a loose end of an isobath
};

void readSections(const WaterReach &reach, const EvidenceReader &evidence, IsobathPair &pair)
{
  double along = 0.0;
  for (const WaterReach::Slice &slice : reach.course)
  {
    PairSection here = evidence.sectionAt(along + 0.5 * slice.lengthM, slice.widthM);
    here.fromM = along;
    here.toM = along += slice.lengthM;
    if (!pair.sections.empty() && pair.sections.back().side == here.side &&
        pair.sections.back().observed == here.observed)
    {
      pair.sections.back().toM = here.toM;
    }
    else
    {
      pair.sections.push_back(here);
    }
    pair.interior = merged(pair.interior, here.side);
    pair.deeperM += here.side == PairInterior::Deeper ? slice.lengthM : 0.0;
  }
}

IsobathPair pairFrom(const ChartView &view, const LevelLines &lines, const WaterReach &reach)
{
  IsobathPair out;
  out.level = lines.level;
  out.farEnd = reach.farEnd;
  out.nearOpen = reach.nearOpen;
  out.farOpen = reach.farOpen;
  out.lengthM = reach.lengthM;
  out.meanWidthM = reach.areaM2 / reach.lengthM;
  out.elongation = reach.facingLengthM / out.meanWidthM;
  out.banks = makeupOf(view, lines, reach);
  out.minWidthM = reach.minWidthM;
  out.maxWidthM = reach.maxWidthM;
  for (const WaterReach::Edge &edge : reach.ring)
  {
    if (edge.shore == WaterReach::kClosure)
    {
      out.openSteps.push_back(out.ring.size());
    }
    out.ring.push_back(edge.from);
    if (edge.shore >= 0 && lines.kind[static_cast<std::size_t>(edge.shore)] == LineKind::Link)
    {
      const ShoreEdge &link = lines.edges[static_cast<std::size_t>(edge.shore)];
      out.breaks.push_back({link.a, link.b});
    }
  }
  const EvidenceReader evidence(view, lines, reach, out);
  readSections(reach, evidence, out);
  return out;
}

// Most bank vertices of `inner` lie in `region`.
bool holdsMost(const Box &box, const RingRegion &region, const std::vector<Point> &inner)
{
  const auto held = std::count_if(inner.begin(), inner.end(),
                                  [&](Point p) { return box.holds(p) && region.side(p) != RingSide::Outside; });
  return 2 * held > static_cast<std::ptrdiff_t>(inner.size());
}

// Pairs come by level, so an outer pair precedes what it holds.
void nest(std::vector<IsobathPair> &pairs)
{
  for (std::size_t o = 0; o < pairs.size(); ++o)
  {
    const Box box(pairs[o].ring);
    const RingRegion region(pairs[o].ring);
    for (std::size_t i = o + 1; i < pairs.size(); ++i)
    {
      const int known = pairs[i].outer;
      const bool narrower = known < 0 || pairs[o].meanWidthM <= pairs[static_cast<std::size_t>(known)].meanWidthM;
      if (pairs[o].level < pairs[i].level && narrower && holdsMost(box, region, pairs[i].ring))
      {
        pairs[i].outer = static_cast<int>(o);
      }
    }
  }
}

// The pairs that go on into each other from `first`, itself included.
std::vector<std::size_t> partsFrom(const std::vector<IsobathPair> &pairs, std::size_t first)
{
  std::vector<std::size_t> out{first};
  for (std::size_t k = 0; k < out.size(); ++k)
  {
    for (const int next : pairs[out[k]].onward)
    {
      if (std::find(out.begin(), out.end(), static_cast<std::size_t>(next)) == out.end())
      {
        out.push_back(static_cast<std::size_t>(next));
      }
    }
  }
  return out;
}

double elongationOf(const std::vector<IsobathPair> &pairs, const std::vector<std::size_t> &parts)
{
  double facing = 0.0;
  double length = 0.0;
  double area = 0.0;
  for (const std::size_t p : parts)
  {
    facing += pairs[p].elongation * pairs[p].meanWidthM;
    length += pairs[p].lengthM;
    area += pairs[p].lengthM * pairs[p].meanWidthM;
  }
  return facing * length / area;
}

// Parts that go on into each other are judged together. They belong to the channel around them, if there is one.
void assignChannels(std::vector<IsobathPair> &pairs, double minElongation)
{
  std::vector<char> done(pairs.size(), 0);
  for (std::size_t i = 0; i < pairs.size(); ++i)
  {
    if (done[i] != 0 || !goesDown(pairs[i]))
    {
      continue;
    }
    const std::vector<std::size_t> parts = partsFrom(pairs, i);
    int channel = elongationOf(pairs, parts) >= minElongation ? static_cast<int>(i) : -1;
    for (const std::size_t p : parts)
    {
      const int around = pairs[p].outer >= 0 ? pairs[static_cast<std::size_t>(pairs[p].outer)].channel : -1;
      channel = around >= 0 && (channel < 0 || around < channel) ? around : channel;
    }
    for (const std::size_t p : parts)
    {
      pairs[p].channel = channel;
      done[p] = 1;
    }
  }
}

// Of the search with walls, water into which both banks go down; of the search on one level, the rest: ridges and pairs
// that no depth names.
bool belongs(const IsobathPair &pair, bool walls, double minShare)
{
  const bool sameLevel = pair.banks[0].ofLevel >= minShare && pair.banks[1].ofLevel >= minShare;
  return walls ? goesDown(pair) : sameLevel && !goesDown(pair);
}

struct Found
{
  std::vector<IsobathPair> pairs;
  std::vector<int> place; // per reach: index of its pair, or -1
};

// The pairs of one search.
Found keepPairs(const ChartView &view, const LevelLines &lines, const std::vector<WaterReach> &reaches, double minShare)
{
  Found out;
  for (const WaterReach &reach : reaches)
  {
    IsobathPair pair = pairFrom(view, lines, reach);
    const bool kept = belongs(pair, lines.walls, minShare);
    out.place.push_back(kept ? static_cast<int>(out.pairs.size()) : -1);
    if (kept)
    {
      out.pairs.push_back(std::move(pair));
    }
  }
  return out;
}

// Where exactly two pairs meet, the other sides of the junction lead into pools and the pairs go on into each other.
// Where three meet the water forks, and nothing says which arm goes on.
void linkOnward(const std::vector<ReachJunction> &junctions, Found &found)
{
  for (const ReachJunction &junction : junctions)
  {
    std::set<int> meeting;
    for (const ReachJunction::End &end : junction.ends)
    {
      if (end.reach >= 0 && found.place[static_cast<std::size_t>(end.reach)] >= 0)
      {
        meeting.insert(found.place[static_cast<std::size_t>(end.reach)]);
      }
    }
    if (meeting.size() == 2)
    {
      found.pairs[static_cast<std::size_t>(*meeting.begin())].onward.push_back(*meeting.rbegin());
      found.pairs[static_cast<std::size_t>(*meeting.rbegin())].onward.push_back(*meeting.begin());
    }
  }
}

// Sort by place on the chart; `onward` follows.
std::vector<IsobathPair> inOrder(std::vector<IsobathPair> pairs)
{
  const auto place = [&](std::size_t i)
  {
    const IsobathPair &p = pairs[i];
    return std::make_tuple(keyOf(p.ring.front()), keyOf(p.ring[p.farEnd % p.ring.size()]), p.ring.size());
  };
  std::vector<std::size_t> order(pairs.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return place(a) < place(b); });
  std::vector<int> moved(pairs.size());
  for (std::size_t i = 0; i < order.size(); ++i)
  {
    moved[order[i]] = static_cast<int>(i);
  }
  std::vector<IsobathPair> out;
  for (const std::size_t i : order)
  {
    out.push_back(std::move(pairs[i]));
    std::vector<int> &onward = out.back().onward;
    std::transform(onward.begin(), onward.end(), onward.begin(),
                   [&](int n) { return moved[static_cast<std::size_t>(n)]; });
    std::sort(onward.begin(), onward.end());
  }
  return out;
}

std::vector<IsobathPair> pairsAt(const ChartView &view, double level, const IsobathPairParams &params)
{
  const LevelLines walls = LevelBuilder(view, level, true).build();
  const WaterReachSet within = reachesBetween(view, walls, params);
  Found out = keepPairs(view, walls, within.reaches, params.minBankShare);
  linkOnward(within.junctions, out);
  if (params.channelsOnly)
  {
    return inOrder(std::move(out.pairs));
  }
  const LevelLines alone = LevelBuilder(view, level, false).build();
  // The level alone has the same lines when no shallower isobath is drawn.
  const bool same = alone.edges.size() == walls.edges.size();
  const std::vector<WaterReach> between = same ? within.reaches : reachesBetween(view, alone, params).reaches;
  Found rest = keepPairs(view, alone, between, params.minBankShare);
  std::move(rest.pairs.begin(), rest.pairs.end(), std::back_inserter(out.pairs));
  return inOrder(std::move(out.pairs));
}

// No level needs another one. They are searched side by side; the result does not depend on how many run at once.
std::vector<std::vector<IsobathPair>> searchLevels(const ChartView &view, const IsobathPairParams &params)
{
  constexpr std::size_t kMaxWorkers = 4; // each search runs its island scales in parallel as well
  std::vector<double> levels;
  std::transform(view.breaks.begin(), view.breaks.end(), std::back_inserter(levels),
                 [](const auto &entry) { return entry.first; });
  std::vector<std::vector<IsobathPair>> out(levels.size());
  std::atomic<std::size_t> next{0};
  const auto work = [&]
  {
    for (std::size_t i = next++; i < levels.size(); i = next++)
    {
      out[i] = pairsAt(view, levels[i], params);
    }
  };
  std::vector<std::future<void>> helpers;
  for (std::size_t k = 1; k < std::min(kMaxWorkers, levels.size()); ++k)
  {
    helpers.push_back(std::async(std::launch::async, work));
  }
  work();
  std::for_each(helpers.begin(), helpers.end(), [](std::future<void> &f) { f.get(); });
  return out;
}

void writeMeasures(std::ostream &out, std::size_t id, const IsobathPair &p)
{
  out << "PAIR " << id << " " << p.level << " " << static_cast<int>(p.interior) << " " << p.lengthM << " "
      << p.meanWidthM << " " << p.minWidthM << " " << p.maxWidthM << " " << p.deeperSoundings << " "
      << p.shallowerSoundings << " " << p.nearOpen << " " << p.farOpen << " " << p.outer << " " << p.farEnd << " "
      << p.elongation << " " << p.deeperM << " " << p.channel;
  for (const BankMakeup &bank : p.banks)
  {
    out << " " << bank.isobath << " " << bank.ofLevel << " " << bank.shore;
  }
  out << "\n";
}

} // namespace

bool goesDown(const IsobathPair &pair) { return 2.0 * pair.deeperM > pair.lengthM; }

std::vector<IsobathPair> findIsobathPairs(const SparseChart &chart, const IsobathPairParams &params)
{
  std::vector<IsobathPair> out;
  for (std::vector<IsobathPair> &found : searchLevels(viewOf(chart, params), params))
  {
    const int first = static_cast<int>(out.size());
    for (IsobathPair &pair : found)
    {
      std::for_each(pair.onward.begin(), pair.onward.end(), [&](int &n) { n += first; });
      out.push_back(std::move(pair));
    }
  }
  nest(out);
  assignChannels(out, params.minChannelElongation);
  return out;
}

void writeIsobathPairs(std::ostream &out, const std::vector<IsobathPair> &pairs)
{
  out << "# leadline isobath pairs v3 (#255); integer grid coordinates, metre measures\n";
  const auto precision = out.precision(10);
  for (std::size_t i = 0; i < pairs.size(); ++i)
  {
    const IsobathPair &p = pairs[i];
    writeMeasures(out, i, p);
    for (const PairSection &s : p.sections)
    {
      out << "SECTION " << i << " " << s.fromM << " " << s.toM << " " << static_cast<int>(s.side) << " " << s.observed
          << "\n";
    }
    for (const int next : p.onward)
    {
      out << "ONWARD " << i << " " << next << "\n";
    }
    for (const Segment &s : p.breaks)
    {
      out << "BREAK " << i << " " << s.a.x << " " << s.a.y << " " << s.b.x << " " << s.b.y << "\n";
    }
    for (const Point v : p.ring)
    {
      out << "RINGPT " << i << " " << v.x << " " << v.y << "\n";
    }
  }
  out.precision(precision);
}

} // namespace leadline
