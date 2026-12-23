#include "geomorph/water_reach.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <utility>

namespace leadline
{

namespace
{

// One triangle of a channel, crossed from side `in` to side `out`; -1 where the channel has no such side.
struct Section
{
  int in = -1;
  int out = -1;
  double widthM = 0.0;
  double lengthM = 0.0;
  double areaM2 = 0.0;
};

struct Run
{
  std::size_t first = 0;
  std::size_t last = 0;
};

// Links between water triangles across the channel, derived once per mesh.
struct ChannelGraph
{
  const WaterMesh *mesh = nullptr;
  const GridMetric *metric = nullptr;
  std::vector<char> open; // per half-edge: free, and the water behind it is longer than it is wide
  std::vector<char> link; // per half-edge: the channel continues across it
};

double sideLength(const ChannelGraph &g, int he)
{
  return g.metric->distance(g.mesh->origin(he), g.mesh->origin(g.mesh->at(he).next));
}

// Neighbouring sections often share their shortest chord; both must report the same number for it, so the
// distance to an end of the segment is the plain vertex distance.
double pointSegmentDist(const GridMetric &metric, Point p, Point a, Point b)
{
  const double ux = static_cast<double>(b.x - a.x) * metric.x, uy = static_cast<double>(b.y - a.y) * metric.y;
  const double vx = static_cast<double>(p.x - a.x) * metric.x, vy = static_cast<double>(p.y - a.y) * metric.y;
  const double len2 = ux * ux + uy * uy;
  const double t = len2 > 0.0 ? (ux * vx + uy * vy) / len2 : 0.0;
  if (t <= 0.0 || t >= 1.0)
  {
    return metric.distance(p, t <= 0.0 ? a : b);
  }
  return std::hypot(vx - t * ux, vy - t * uy);
}

double triangleArea(const ChannelGraph &g, int face)
{
  const Point a = g.mesh->origin(3 * face), b = g.mesh->origin(3 * face + 1), c = g.mesh->origin(3 * face + 2);
  const double twice = static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) -
                       static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x);
  return 0.5 * twice * g.metric->x * g.metric->y;
}

bool flagged(const std::vector<char> &flags, int he) { return he >= 0 && flags[static_cast<std::size_t>(he)] != 0; }

// A triangle that opens to three sides is a branching point. A side much narrower than the other two is a
// side mouth: the main channel passes it. Otherwise the channel ends here on all three sides.
void cutJunction(const ChannelGraph &g, const WaterReachRules &rules, int face, std::vector<char> &cut)
{
  std::array<int, 3> side{3 * face, 3 * face + 1, 3 * face + 2};
  if (!std::all_of(side.begin(), side.end(), [&](int he) { return flagged(g.open, he); }))
  {
    return;
  }
  std::sort(side.begin(), side.end(),
            [&](int a, int b) { return std::make_pair(sideLength(g, a), a) < std::make_pair(sideLength(g, b), b); });
  const bool passes = sideLength(g, side[0]) < rules.minForkWidthRatio * sideLength(g, side[1]);
  for (std::size_t k = 0; k < (passes ? 1U : 3U); ++k)
  {
    cut[static_cast<std::size_t>(side[k])] = 1;
  }
}

ChannelGraph buildGraph(const WaterMesh &mesh, const GridMetric &metric, const WaterReachRules &rules)
{
  ChannelGraph g{&mesh, &metric, {}, {}};
  const int count = static_cast<int>(mesh.dcel.halfEdges.size());
  g.open.assign(static_cast<std::size_t>(count), 0);
  g.link.assign(static_cast<std::size_t>(count), 0);
  for (int he = 0; he < count; ++he)
  {
    if (mesh.water[static_cast<std::size_t>(he / 3)] && !mesh.isShore(he))
    {
      g.open[static_cast<std::size_t>(he)] = mesh.shoreBehindM(he) >= rules.minBranchArcRatio * sideLength(g, he);
    }
  }
  std::vector<char> cut(static_cast<std::size_t>(count), 0);
  for (int face = 0; face < count / 3; ++face)
  {
    cutJunction(g, rules, face, cut);
  }
  for (int he = 0; he < count; ++he)
  {
    const int twin = mesh.at(he).twin;
    g.link[static_cast<std::size_t>(he)] =
        flagged(g.open, he) && flagged(g.open, twin) && !flagged(cut, he) && !flagged(cut, twin);
  }
  return g;
}

int linkCount(const ChannelGraph &g, int face)
{
  return static_cast<int>(flagged(g.link, 3 * face)) + static_cast<int>(flagged(g.link, 3 * face + 1)) +
         static_cast<int>(flagged(g.link, 3 * face + 2));
}

// Side of the triangle on which the channel stops, other than `known`: its widest open side, or -1 at a head.
int stopSide(const ChannelGraph &g, int face, int known)
{
  int best = -1;
  for (int he = 3 * face; he < 3 * face + 3; ++he)
  {
    if (he != known && flagged(g.open, he) && (best < 0 || sideLength(g, he) > sideLength(g, best)))
    {
      best = he;
    }
  }
  return best;
}

int linkSide(const ChannelGraph &g, int face, int known)
{
  for (int he = 3 * face; he < 3 * face + 3; ++he)
  {
    if (he != known && flagged(g.link, he))
    {
      return he;
    }
  }
  return -1;
}

// Width is measured from the vertex on one bank to the shore edge opposite, so it does not depend on how
// densely a bank is digitized. Area over width is the progress along the channel; it stays zero while
// the banks only recede from each other.
void measureSection(const ChannelGraph &g, Section &s)
{
  const int face = (s.in >= 0 ? s.in : s.out) / 3;
  s.areaM2 = triangleArea(g, face);
  if (s.in < 0 || s.out < 0)
  {
    s.widthM = sideLength(g, s.in >= 0 ? s.in : s.out);
  }
  else
  {
    const int bank = 9 * face + 3 - s.in - s.out;
    const int next = g.mesh->at(bank).next;
    s.widthM =
        pointSegmentDist(*g.metric, g.mesh->origin(g.mesh->at(next).next), g.mesh->origin(bank), g.mesh->origin(next));
  }
  s.lengthM = s.widthM > 0.0 ? s.areaM2 / s.widthM : 0.0;
}

std::vector<Section> followChannel(const ChannelGraph &g, int face, int in, std::vector<char> &seen)
{
  std::vector<Section> out;
  while (face >= 0 && !seen[static_cast<std::size_t>(face)])
  {
    seen[static_cast<std::size_t>(face)] = 1;
    Section s;
    s.in = in;
    const int onward = linkSide(g, face, in);
    s.out = onward >= 0 ? onward : stopSide(g, face, in);
    if (s.in >= 0 || s.out >= 0)
    {
      measureSection(g, s);
      out.push_back(s);
    }
    in = onward >= 0 ? g.mesh->at(onward).twin : -1;
    face = in >= 0 ? in / 3 : -1;
  }
  return out;
}

std::vector<std::vector<Section>> channels(const ChannelGraph &g)
{
  std::vector<std::vector<Section>> out;
  const int faces = static_cast<int>(g.link.size() / 3);
  std::vector<char> seen(static_cast<std::size_t>(faces), 0);
  // Channels with ends first; what remains are rings of water around an island, opened at any triangle.
  for (const int wanted : {1, 2})
  {
    for (int face = 0; face < faces; ++face)
    {
      if (!seen[static_cast<std::size_t>(face)] && linkCount(g, face) == wanted)
      {
        const int in = wanted == 1 ? stopSide(g, face, linkSide(g, face, -1)) : linkSide(g, face, -1);
        out.push_back(followChannel(g, face, in, seen));
      }
    }
  }
  return out;
}

// Extend a run section by section away from its narrowest one. Opposite banks may open by the flare angle:
// the width may then grow by 2 tan(flare/2) per unit of length, from every section passed. A wider section
// is bridged when the flare catches up within one local width (a cove, a pier); otherwise the banks have
// turned away from each other and the run ends.
class RunGrower
{
public:
  RunGrower(const std::vector<Section> &sections, const WaterReachRules &rules)
      : sections_(sections), taken_(sections.size(), 0),
        slope_(2.0 * std::tan(0.5 * rules.maxBankFlareDeg * 3.14159265358979323846 / 180.0))
  {
  }

  std::vector<Run> runs()
  {
    std::vector<std::size_t> order(sections_.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b) { return sections_[a].widthM < sections_[b].widthM; });
    std::vector<Run> out;
    for (const std::size_t seed : order)
    {
      if (!taken_[seed])
      {
        const Run run{grow(seed, -1), grow(seed, 1)};
        std::fill(taken_.begin() + static_cast<std::ptrdiff_t>(run.first),
                  taken_.begin() + static_cast<std::ptrdiff_t>(run.last) + 1, 1);
        out.push_back(run);
      }
    }
    return out;
  }

private:
  [[nodiscard]] std::size_t grow(std::size_t seed, int step) const
  {
    std::size_t end = seed;
    double along = 0.0;
    double alongEnd = 0.0;
    double base = sections_[seed].widthM; // smallest width met, moved back to the seed along the flare
    for (std::size_t k = seed; canStep(k, step);)
    {
      const std::size_t next = step > 0 ? k + 1 : k - 1;
      along += 0.5 * (sections_[k].lengthM + sections_[next].lengthM);
      const double reduced = sections_[next].widthM - slope_ * along;
      if (reduced <= base)
      {
        end = next;
        alongEnd = along;
        base = reduced;
      }
      else if (along - alongEnd > sections_[end].widthM)
      {
        break;
      }
      k = next;
    }
    return end;
  }

  [[nodiscard]] bool canStep(std::size_t k, int step) const
  {
    return step > 0 ? k + 1 < sections_.size() && !taken_[k + 1] : k > 0 && !taken_[k - 1];
  }

  const std::vector<Section> &sections_;
  std::vector<char> taken_;
  double slope_;
};

Point endOf(const WaterMesh &mesh, int he) { return mesh.origin(mesh.at(he).next); }

// The bank along a triangle side that the channel does not cross. A charted shore edge is the bank itself;
// behind a short cove the bank follows the shore around it; a side mouth is closed by the side.
void appendBank(const ChannelGraph &g, int he, std::vector<WaterReach::Edge> &out)
{
  const WaterMesh &mesh = *g.mesh;
  if (mesh.isShore(he) || flagged(g.open, he))
  {
    out.push_back({mesh.origin(he), mesh.shore[static_cast<std::size_t>(he)]});
    return;
  }
  const int end = mesh.stationOf[static_cast<std::size_t>(mesh.at(he).next)];
  for (int at = mesh.stationOf[static_cast<std::size_t>(he)]; at != end;)
  {
    const WaterMesh::Station &station = mesh.stations[static_cast<std::size_t>(at)];
    out.push_back({mesh.origin(station.side), mesh.shore[static_cast<std::size_t>(station.side)]});
    at = station.next;
  }
}

// Sides of the section's triangle that belong to the right and to the left bank, facing along the run.
std::pair<int, int> bankSides(const WaterMesh &mesh, const Section &s)
{
  if (s.in < 0)
  {
    return {mesh.at(mesh.at(s.out).next).next, mesh.at(s.out).next};
  }
  const int next = mesh.at(s.in).next;
  const int last = mesh.at(next).next;
  return {next == s.out ? -1 : next, last == s.out ? -1 : last};
}

struct RunView
{
  const ChannelGraph *graph = nullptr;
  const std::vector<Section> *sections = nullptr;
  Run run;

  [[nodiscard]] const Section &at(std::size_t k) const { return (*sections)[k]; }
  [[nodiscard]] int nearSide() const { return at(run.first).in; }
  [[nodiscard]] int farSide() const { return at(run.last).out; }
};

void traceBank(const RunView &view, std::size_t section, bool rightBank, WaterReach &out)
{
  const auto [right, left] = bankSides(*view.graph->mesh, view.at(section));
  const int side = rightBank ? right : left;
  if (side >= 0)
  {
    appendBank(*view.graph, side, out.ring);
  }
}

void traceRing(const RunView &view, WaterReach &out)
{
  const auto close = [&](int side) { out.ring.push_back({view.graph->mesh->origin(side), WaterReach::kClosure}); };
  for (std::size_t k = view.run.first; k <= view.run.last; ++k)
  {
    traceBank(view, k, true, out);
  }
  out.farOpen = view.farSide() >= 0;
  if (out.farOpen)
  {
    close(view.farSide());
  }
  out.farEnd = out.ring.size();
  for (std::size_t k = view.run.last + 1; k-- > view.run.first;)
  {
    traceBank(view, k, false, out);
  }
  out.nearOpen = view.nearSide() >= 0;
  if (out.nearOpen)
  {
    close(view.nearSide());
  }
}

// The same reach is met from either end, depending on the numbering of the triangles. Its ring starts with
// the bank whose first vertex is lexicographically smaller.
void orientRing(WaterReach &reach)
{
  const Point a = reach.ring.front().from;
  const Point b = reach.ring[reach.farEnd % reach.ring.size()].from;
  if (b.x < a.x || (b.x == a.x && b.y < a.y))
  {
    std::rotate(reach.ring.begin(), reach.ring.begin() + static_cast<std::ptrdiff_t>(reach.farEnd), reach.ring.end());
    reach.farEnd = reach.ring.size() - reach.farEnd;
    std::swap(reach.nearOpen, reach.farOpen);
  }
}

// Progress along the reach is earned by the bank edges on both sides. A coast that passes a single rock earns
// it on one side only: twice the smaller share is the length over which two shores really face each other.
void measureRun(const RunView &view, WaterReach &out)
{
  double right = 0.0;
  double left = 0.0;
  out.minWidthM = std::numeric_limits<double>::max();
  for (std::size_t k = view.run.first; k <= view.run.last; ++k)
  {
    const Section &s = view.at(k);
    const auto [rightSide, leftSide] = bankSides(*view.graph->mesh, s);
    right += rightSide >= 0 ? s.lengthM : 0.0;
    left += leftSide >= 0 ? s.lengthM : 0.0;
    out.lengthM += s.lengthM;
    out.areaM2 += s.areaM2;
    out.minWidthM = std::min(out.minWidthM, s.widthM);
    out.maxWidthM = std::max(out.maxWidthM, s.widthM);
  }
  out.facingLengthM = std::min(out.lengthM, 2.0 * std::min(right, left));
}

// A pier folds the bank onto itself and land attached at one vertex makes it pass that vertex twice. What lies
// between two visits of a vertex is not part of the bank but something in the water beside it: the bank goes
// on from the first visit, over any side mouth of the detour. The caller reports it as a barrier or a hole.
void skipDetours(WaterReach &reach)
{
  std::vector<WaterReach::Edge> out;
  std::size_t farEnd = reach.farEnd;
  std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> visited;
  for (std::size_t i = 0; i < reach.ring.size(); ++i)
  {
    if (i == reach.farEnd)
    {
      farEnd = out.size();
      visited.clear();
    }
    const WaterReach::Edge &edge = reach.ring[i];
    const auto it = visited.find({edge.from.x, edge.from.y});
    const bool detour = it != visited.end() && it->second < out.size() && out[it->second].from == edge.from;
    if (detour)
    {
      out.resize(it->second);
    }
    visited[{edge.from.x, edge.from.y}] = out.size();
    out.push_back(edge);
  }
  reach.farEnd = reach.farEnd < reach.ring.size() ? farEnd : out.size();
  reach.ring = std::move(out);
}

// The ring is made of edges of one triangulation, which never cross, so it is simple when no vertex repeats.
bool usableRing(const WaterReach &reach, const ChartQueries &chart)
{
  std::vector<std::pair<std::int64_t, std::int64_t>> seen;
  for (std::size_t i = 0; i < reach.ring.size(); ++i)
  {
    const WaterReach::Edge &edge = reach.ring[i];
    seen.emplace_back(edge.from.x, edge.from.y);
    if (edge.shore == WaterMesh::kSplitShore ||
        (edge.shore == WaterReach::kClosure &&
         !chart.closureClear(edge.from, reach.ring[(i + 1) % reach.ring.size()].from)))
    {
      return false;
    }
  }
  std::sort(seen.begin(), seen.end());
  return seen.size() >= 3 && std::adjacent_find(seen.begin(), seen.end()) == seen.end();
}

// An open end goes across the channel. A chord more than 45 degrees off runs along a bank to some distant
// vertex, and an island left out of a coarser scale can lie across it: step back to a usable section.
void retreatToUsableEnds(RunView &view, const ChartQueries &chart)
{
  const auto usable = [&](const Section &s, int he)
  {
    return he < 0 || (sideLength(*view.graph, he) <= std::sqrt(2.0) * s.widthM &&
                      chart.closureClear(view.graph->mesh->origin(he), endOf(*view.graph->mesh, he)));
  };
  while (view.run.first < view.run.last && !usable(view.at(view.run.first), view.nearSide()))
  {
    ++view.run.first;
  }
  while (view.run.first < view.run.last && !usable(view.at(view.run.last), view.farSide()))
  {
    --view.run.last;
  }
}

bool mostlyInDepthAreas(const RunView &view, const WaterReach &reach, const ChartQueries &chart)
{
  double inside = 0.0;
  for (std::size_t k = view.run.first; k <= view.run.last; ++k)
  {
    const WaterMesh &mesh = *view.graph->mesh;
    const Section &s = view.at(k);
    const int first = 3 * ((s.in >= 0 ? s.in : s.out) / 3);
    inside += chart.isCharted(mesh.origin(first), mesh.origin(first + 1), mesh.origin(first + 2)) ? s.areaM2 : 0.0;
  }
  return 2.0 * inside >= reach.areaM2;
}

struct Search
{
  const std::vector<ShoreEdge> *shore = nullptr;
  const GridMetric *metric = nullptr;
  const WaterReachRules *rules = nullptr;
  const ChartQueries *chart = nullptr;
};

// Both banks run mostly along a charted coastline or quay.
bool banksAreCoast(const Search &search, const WaterReach &reach)
{
  std::array<double, 2> coast{};
  std::array<double, 2> total{};
  for (std::size_t i = 0; i < reach.ring.size(); ++i)
  {
    const int edge = reach.ring[i].shore;
    if (edge >= 0)
    {
      const ShoreEdge &shore = (*search.shore)[static_cast<std::size_t>(edge)];
      const std::size_t bank = i < reach.farEnd ? 0 : 1;
      const double length = search.metric->distance(shore.a, shore.b);
      total[bank] += length;
      coast[bank] += shore.coast ? length : 0.0;
    }
  }
  return 2.0 * coast[0] >= total[0] && 2.0 * coast[1] >= total[1];
}

// Keep one run if it is long enough for its width, lies in charted water and has a usable ring.
void appendReach(const Search &search, RunView view, WaterReachSet &out)
{
  retreatToUsableEnds(view, *search.chart);
  WaterReach reach;
  measureRun(view, reach);
  if (reach.facingLengthM < search.rules->minLengthM ||
      reach.facingLengthM * reach.lengthM < search.rules->minElongation * reach.areaM2)
  {
    return;
  }
  traceRing(view, reach);
  skipDetours(reach);
  orientRing(reach);
  // A notch in the chart limits also lies between two land areas. Real water is known by a depth area over
  // it or by a coast on both sides; some cells chart rivers without any depth area.
  if (!mostlyInDepthAreas(view, reach, *search.chart) && !banksAreCoast(search, reach))
  {
    ++out.unchartedReaches;
    return;
  }
  if (!usableRing(reach, *search.chart))
  {
    ++out.unusableRings;
    return;
  }
  out.reaches.push_back(std::move(reach));
}

void appendReaches(const Search &search, const ChannelGraph &graph, WaterReachSet &out)
{
  for (const std::vector<Section> &sections : channels(graph))
  {
    for (const Run &run : RunGrower(sections, *search.rules).runs())
    {
      appendReach(search, {&graph, &sections, run}, out);
    }
  }
}

using GridKey = std::pair<std::int64_t, std::int64_t>;
using ShoreIncidence = std::map<GridKey, std::vector<std::size_t>>;

ShoreIncidence shoreIncidence(const std::vector<ShoreEdge> &shore)
{
  ShoreIncidence at;
  for (std::size_t i = 0; i < shore.size(); ++i)
  {
    at[{shore[i].a.x, shore[i].a.y}].push_back(i);
    at[{shore[i].b.x, shore[i].b.y}].push_back(i);
  }
  return at;
}

// Extent of the closed shore line through `seed`; infinite when that line has an end or a branch.
// `members` receives every edge of the line.
double islandExtent(const std::vector<ShoreEdge> &shore, const ShoreIncidence &at, const GridMetric &metric,
                    std::size_t seed, std::vector<std::size_t> &members)
{
  std::set<std::size_t> seen{seed};
  members = {seed};
  bool closed = true;
  Point low = shore[seed].a;
  Point high = low;
  for (std::size_t k = 0; k < members.size(); ++k)
  {
    const ShoreEdge &edge = shore[members[k]];
    for (const Point p : {edge.a, edge.b})
    {
      low = {std::min(low.x, p.x), std::min(low.y, p.y)};
      high = {std::max(high.x, p.x), std::max(high.y, p.y)};
      const std::vector<std::size_t> &incident = at.at({p.x, p.y});
      closed = closed && incident.size() == 2;
      std::copy_if(incident.begin(), incident.end(), std::back_inserter(members),
                   [&](std::size_t e) { return seen.insert(e).second; });
    }
  }
  return closed ? metric.distance(low, high) : std::numeric_limits<double>::infinity();
}

// Extent of the island that each shore edge belongs to; infinite for a shore that is not a closed ring.
std::vector<double> islandSizes(const std::vector<ShoreEdge> &shore, const GridMetric &metric)
{
  const ShoreIncidence at = shoreIncidence(shore);
  std::vector<double> size(shore.size(), -1.0);
  std::vector<std::size_t> members;
  for (std::size_t seed = 0; seed < shore.size(); ++seed)
  {
    if (size[seed] < 0.0)
    {
      const double extent = islandExtent(shore, at, metric, seed, members);
      std::for_each(members.begin(), members.end(), [&](std::size_t e) { size[e] = extent; });
    }
  }
  return size;
}

// Two reaches with a common piece of shore on both banks describe the same water; the longer one stays.
// Passages beside an island share only one bank with the strait that contains it, so both remain.
class ReachSelection
{
public:
  explicit ReachSelection(std::size_t shoreEdges) : owners_(shoreEdges) {}

  bool accept(const WaterReach &reach)
  {
    std::map<int, unsigned> met; // accepted reach -> bit set of (own bank, its bank) pairs
    forEachShore(reach,
                 [&](int edge, int bank)
                 {
                   for (const auto &[owner, ownerBank] : owners_[static_cast<std::size_t>(edge)])
                   {
                     met[owner] |= 1U << (2 * bank + ownerBank);
                   }
                 });
    const auto sameWater = [](const auto &m)
    { return (m.second & 0b1001U) == 0b1001U || (m.second & 0b0110U) == 0b0110U; };
    if (std::any_of(met.begin(), met.end(), sameWater))
    {
      return false;
    }
    forEachShore(reach,
                 [&](int edge, int bank) { owners_[static_cast<std::size_t>(edge)].emplace_back(count_, bank); });
    ++count_;
    return true;
  }

private:
  template <typename Visit> static void forEachShore(const WaterReach &reach, const Visit &visit)
  {
    for (std::size_t i = 0; i < reach.ring.size(); ++i)
    {
      if (reach.ring[i].shore >= 0)
      {
        visit(reach.ring[i].shore, i < reach.farEnd ? 0 : 1);
      }
    }
  }

  std::vector<std::vector<std::pair<int, int>>> owners_;
  int count_ = 0;
};

void keepLongest(std::size_t shoreEdges, WaterReachSet &set)
{
  std::stable_sort(set.reaches.begin(), set.reaches.end(),
                   [](const WaterReach &a, const WaterReach &b) { return a.lengthM > b.lengthM; });
  ReachSelection selection(shoreEdges);
  std::vector<WaterReach> kept;
  std::copy_if(std::make_move_iterator(set.reaches.begin()), std::make_move_iterator(set.reaches.end()),
               std::back_inserter(kept), [&](const WaterReach &r) { return selection.accept(r); });
  set.reaches = std::move(kept);
}

// Shore edges of islands of at least `scale`, with their indices in the full list.
struct ShoreAtScale
{
  std::vector<ShoreEdge> edges;
  std::vector<int> original;
};

ShoreAtScale shoreAtScale(const std::vector<ShoreEdge> &shore, const std::vector<double> &size, double scale)
{
  ShoreAtScale out;
  for (std::size_t i = 0; i < shore.size(); ++i)
  {
    if (size[i] >= scale)
    {
      out.edges.push_back(shore[i]);
      out.original.push_back(static_cast<int>(i));
    }
  }
  return out;
}

void searchScale(const Search &search, const ShoreAtScale &shore, WaterReachSet &out)
{
  WaterMesh mesh = buildWaterMesh(shore.edges, *search.metric);
  std::for_each(mesh.shore.begin(), mesh.shore.end(),
                [&](int &s) { s = s >= 0 ? shore.original[static_cast<std::size_t>(s)] : s; });
  appendReaches(search, buildGraph(mesh, *search.metric, *search.rules), out);
}

} // namespace

// An island narrows a strait and at the same time lies in it. Both readings come from one scale series:
// islands below 1, 2, 4... details are left out in turn, and what was left out is a hole of the wider reach.
WaterReachSet findWaterReaches(const std::vector<ShoreEdge> &shore, const GridMetric &metric,
                               const WaterReachRules &rules, const ChartQueries &chart)
{
  WaterReachSet out;
  const Search search{&shore, &metric, &rules, &chart};
  const std::vector<double> size = islandSizes(shore, metric);
  const double largest = std::accumulate(size.begin(), size.end(), 0.0, [](double best, double s)
                                         { return std::isfinite(s) ? std::max(best, s) : best; });
  std::size_t previous = 0;
  double scale = 0.0;
  // The first scale above the largest island keeps only shores that are not islands.
  for (bool more = rules.smallestIslandM > 0.0; more; scale = scale > 0.0 ? 2.0 * scale : rules.smallestIslandM)
  {
    const ShoreAtScale kept = shoreAtScale(shore, size, scale);
    more = scale <= largest && kept.edges.size() >= 3;
    if (kept.edges.size() >= 3 && kept.edges.size() != previous)
    {
      searchScale(search, kept, out);
    }
    previous = kept.edges.size();
  }
  keepLongest(shore.size(), out);
  return out;
}

} // namespace leadline
