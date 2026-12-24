#include "geomorph/water_reach.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <future>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <semaphore>
#include <set>
#include <thread>
#include <tuple>
#include <utility>

#include "geomorph/ring_topology.h"
#include "geomorph/water_junction.h"
#include "predicates.h"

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

bool isShoreless(const WaterMesh &mesh, int he) { return !mesh.isShore(he) && mesh.at(he).twin >= 0; }

// The four corners on the two sides of a free side lie on one circle: the other diagonal would do as well.
bool isTie(const WaterMesh &mesh, int he)
{
  if (!isShoreless(mesh, he))
  {
    return false;
  }
  const int twin = mesh.at(he).twin;
  const Point a = mesh.origin(he), b = mesh.origin(mesh.at(he).next), c = mesh.origin(mesh.at(mesh.at(he).next).next);
  return inCircle(a, b, c, mesh.origin(mesh.at(mesh.at(twin).next).next)) == 0;
}

// The triangles that share one empty circle with `face`. Which diagonals divide such a cell depends on the order of
// the vertices, so what is decided about one of its triangles must hold for the cell.
std::vector<int> cellOf(const WaterMesh &mesh, int face)
{
  std::vector<int> cell{face};
  for (std::size_t k = 0; k < cell.size(); ++k)
  {
    for (int he = 3 * cell[k]; he < 3 * cell[k] + 3; ++he)
    {
      if (isTie(mesh, he) && std::find(cell.begin(), cell.end(), mesh.at(he).twin / 3) == cell.end())
      {
        cell.push_back(mesh.at(he).twin / 3);
      }
    }
  }
  return cell;
}

// Of the sides of `cell`: those that open to the water around it, or the diagonals inside.
std::vector<int> cellSides(const ChannelGraph &g, const std::vector<int> &cell, bool inside)
{
  std::vector<int> out;
  for (const int face : cell)
  {
    for (int he = 3 * face; he < 3 * face + 3; ++he)
    {
      const bool within =
          isShoreless(*g.mesh, he) && std::find(cell.begin(), cell.end(), g.mesh->at(he).twin / 3) != cell.end();
      if (within == inside && (inside || flagged(g.open, he)))
      {
        out.push_back(he);
      }
    }
  }
  return out;
}

// Behind side `he` of a triangle lies `target`, a side of the same cell, with only diagonals of the cell between.
bool leadsTo(const WaterMesh &mesh, int he, int target)
{
  if (he == target || !isTie(mesh, he))
  {
    return he == target;
  }
  const int next = mesh.at(mesh.at(he).twin).next;
  return leadsTo(mesh, next, target) || leadsTo(mesh, mesh.at(next).next, target);
}

bool opensToThreeSides(const ChannelGraph &g, int face)
{
  return flagged(g.open, 3 * face) && flagged(g.open, 3 * face + 1) && flagged(g.open, 3 * face + 2);
}

// A triangle that opens to three sides is a branching point. A side much narrower than the other two is a
// side mouth: the main channel passes it. Otherwise the channel ends here on all sides of the cell.
void cutJunction(const ChannelGraph &g, const WaterReachRules &rules, int face, std::vector<char> &cut)
{
  if (!opensToThreeSides(g, face))
  {
    return;
  }
  const std::vector<int> cell = cellOf(*g.mesh, face);
  std::vector<int> side = cellSides(g, cell, false);
  std::sort(side.begin(), side.end(),
            [&](int a, int b) { return std::make_pair(sideLength(g, a), a) < std::make_pair(sideLength(g, b), b); });
  const bool passes = side.size() == 3 && sideLength(g, side[0]) < rules.minForkWidthRatio * sideLength(g, side[1]);
  if (passes)
  {
    const int narrowest = side[0];
    side = {3 * face, 3 * face + 1, 3 * face + 2};
    side.erase(std::remove_if(side.begin(), side.end(), [&](int he) { return !leadsTo(*g.mesh, he, narrowest); }),
               side.end());
  }
  else
  {
    const std::vector<int> diagonals = cellSides(g, cell, true);
    side.insert(side.end(), diagonals.begin(), diagonals.end());
  }
  std::for_each(side.begin(), side.end(), [&](int he) { cut[static_cast<std::size_t>(he)] = 1; });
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
    appendBank({view.graph->mesh, view.graph->metric, &view.graph->open, 0.0}, side, out.ring);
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
    std::reverse(reach.course.begin(), reach.course.end());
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
    const int first = 3 * ((s.in >= 0 ? s.in : s.out) / 3);
    const WaterMesh &mesh = *view.graph->mesh;
    out.course.push_back({{mesh.origin(first), mesh.origin(first + 1), mesh.origin(first + 2)}, s.lengthM, s.widthM});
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

bool noVertexTwice(const std::vector<WaterReach::Edge> &ring)
{
  std::vector<std::pair<std::int64_t, std::int64_t>> seen;
  std::transform(ring.begin(), ring.end(), std::back_inserter(seen),
                 [](const WaterReach::Edge &e) { return std::make_pair(e.from.x, e.from.y); });
  std::sort(seen.begin(), seen.end());
  return std::adjacent_find(seen.begin(), seen.end()) == seen.end();
}

// The ring is made of edges of one triangulation, which never cross, so it is simple when no vertex repeats.
bool usableRing(const WaterReach &reach, const ChartQueries &chart)
{
  for (std::size_t i = 0; i < reach.ring.size(); ++i)
  {
    const WaterReach::Edge &edge = reach.ring[i];
    if (edge.shore == WaterMesh::kSplitShore ||
        (edge.shore == WaterReach::kClosure &&
         !chart.closureClear(edge.from, reach.ring[(i + 1) % reach.ring.size()].from)))
    {
      return false;
    }
  }
  return reach.ring.size() >= 3 && noVertexTwice(reach.ring);
}

// One end of a run, looking back into it.
struct RunEnd
{
  RunView &view;
  bool far = true;

  [[nodiscard]] std::size_t section() const { return far ? view.run.last : view.run.first; }
  [[nodiscard]] int chord() const { return far ? view.farSide() : view.nearSide(); }
  [[nodiscard]] int chordBehind() const { return far ? view.at(section()).in : view.at(section()).out; }
  [[nodiscard]] bool canStep() const { return view.run.first < view.run.last; }
  void step() { far ? --view.run.last : ++view.run.first; }
};

// The chord is at most sqrt(2) times as long as the shortest way from either of its ends to the opposite bank. Past
// the cape where one bank ends, chords from the cape swing down the other coast: each is square to the link
// it meets, so the bank is measured over one chord length back along the channel, not at one link.
bool squareToBanks(const RunEnd &end)
{
  const ChannelGraph &g = *end.view.graph;
  const int chord = end.chord();
  const double reach = sideLength(g, chord);
  const Point right = end.far ? g.mesh->origin(chord) : endOf(*g.mesh, chord);
  const Point left = end.far ? endOf(*g.mesh, chord) : g.mesh->origin(chord);
  const auto nearer = [&](Point p, int side)
  {
    return side >= 0 &&
           std::sqrt(2.0) * pointSegmentDist(*g.metric, p, g.mesh->origin(side), endOf(*g.mesh, side)) < reach;
  };
  double along = 0.0;
  for (std::size_t k = end.section(); along <= reach; end.far ? --k : ++k)
  {
    const auto [rightSide, leftSide] = bankSides(*g.mesh, end.view.at(k));
    if (nearer(left, rightSide) || nearer(right, leftSide))
    {
      return false;
    }
    along += end.view.at(k).lengthM;
    if (k == (end.far ? end.view.run.first : end.view.run.last))
    {
      break;
    }
  }
  return true;
}

// The chord one section back starts at the same vertex `pivot` and is shorter.
bool shortensAround(const RunEnd &end, Point pivot)
{
  const WaterMesh &mesh = *end.view.graph->mesh;
  const int behind = end.chordBehind();
  return behind >= 0 && (mesh.origin(behind) == pivot || endOf(mesh, behind) == pivot) &&
         sideLength(*end.view.graph, behind) < sideLength(*end.view.graph, end.chord());
}

bool closureClear(const RunEnd &end, const ChartQueries &chart)
{
  const WaterMesh &mesh = *end.view.graph->mesh;
  return chart.closureClear(mesh.origin(end.chord()), endOf(mesh, end.chord()));
}

// A chord that runs along the last bank link to some distant vertex, or over an island left out of a coarser scale,
// closes nothing: step back to a usable section.
void retreatToUsableEnds(RunView &view, const ChartQueries &chart)
{
  for (RunEnd end : {RunEnd{view, false}, RunEnd{view, true}})
  {
    while (end.canStep() && end.chord() >= 0 &&
           !(sideLength(*view.graph, end.chord()) <= std::sqrt(2.0) * view.at(end.section()).widthM &&
             closureClear(end, chart)))
    {
      end.step();
    }
  }
}

// An end that opens into water without a reach goes across the channel, within 45 degrees of square to its banks.
// A run that had left the channel past a cape ends at the shortest chord from that cape, which is the mouth.
void retreatToMouth(RunEnd end, const ChartQueries &chart)
{
  const WaterMesh &mesh = *end.view.graph->mesh;
  const std::size_t start = end.section();
  while (end.canStep() && end.chord() >= 0 && !(squareToBanks(end) && closureClear(end, chart)))
  {
    end.step();
  }
  const int behind = end.section() != start && end.chord() >= 0 ? end.chordBehind() : -1;
  if (behind < 0)
  {
    return;
  }
  const Point a = mesh.origin(end.chord()), b = endOf(mesh, end.chord());
  const Point pivot = a == mesh.origin(behind) || a == endOf(mesh, behind) ? a : b;
  while (end.canStep() && shortensAround(end, pivot))
  {
    end.step();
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

// Everything found at one island scale. Reaches and junctions refer to each other within the scale.
struct ScaleResult
{
  std::vector<WaterReach> reaches;
  std::vector<std::size_t> islandsHeld; // per reach: islands left out at this scale that lie inside
  std::vector<ReachJunction> junctions;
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

// Accept one run if it is long enough for its width, lies in charted water and has a usable ring.
bool readReach(const Search &search, const RunView &view, WaterReachSet &counts, WaterReach &reach)
{
  reach = {};
  measureRun(view, reach);
  if (reach.facingLengthM < search.rules->minLengthM ||
      reach.facingLengthM * reach.lengthM < search.rules->minElongation * reach.areaM2)
  {
    return false;
  }
  traceRing(view, reach);
  skipDetours(reach);
  orientRing(reach);
  // A notch in the chart limits also lies between two land areas. Real water is known by a depth area over
  // it or by a coast on both sides; some cells chart rivers without any depth area.
  if (!mostlyInDepthAreas(view, reach, *search.chart) && !banksAreCoast(search, reach))
  {
    ++counts.unchartedReaches;
    return false;
  }
  if (!usableRing(reach, *search.chart))
  {
    ++counts.unusableRings;
    return false;
  }
  return true;
}

ReachPlace placeOf(const RunView &view, int reach)
{
  ReachPlace out{reach, {}, view.nearSide(), view.farSide()};
  for (std::size_t k = view.run.first; k <= view.run.last; ++k)
  {
    const Section &s = view.at(k);
    out.faces.push_back((s.in >= 0 ? s.in : s.out) / 3);
  }
  return out;
}

// The runs of one scale that qualify as reaches. Whether an end opens into other reaches or into water without any
// decides where it lies, and that depends on which runs qualify. So all ends start out as far as the channel
// goes, junctions are looked for, and ends without a junction move back to their mouth, until nothing changes.
class ScaleSearch
{
public:
  ScaleSearch(const Search &search, const ChannelGraph &graph, WaterReachSet &counts)
      : search_(search), graph_(graph), counts_(counts)
  {
  }

  ScaleResult run()
  {
    const std::vector<std::vector<Section>> channelList = channels(graph_);
    for (const std::vector<Section> &sections : channelList)
    {
      for (const Run &run : RunGrower(sections, *search_.rules).runs())
      {
        Found found{{&graph_, &sections, run}, {}, {}};
        retreatToUsableEnds(found.view, *search_.chart);
        if (readReach(search_, found.view, counts_, found.reach))
        {
          found_.push_back(std::move(found));
        }
      }
    }
    std::vector<ReachJunction> junctions = meetings();
    while (settleEnds(junctions))
    {
      junctions = meetings();
    }
    ScaleResult out;
    out.junctions = std::move(junctions);
    std::transform(found_.begin(), found_.end(), std::back_inserter(out.reaches),
                   [](Found &f) { return std::move(f.reach); });
    return out;
  }

private:
  struct Found
  {
    RunView view;
    WaterReach reach;
    std::array<bool, 2> settled; // near and far end: moved back to the mouth
  };

  // A side without a reach was never tested: an island left out at this scale may lie across it.
  [[nodiscard]] std::vector<ReachJunction> meetings() const
  {
    std::vector<ReachPlace> places;
    for (const Found &f : found_)
    {
      places.push_back(placeOf(f.view, static_cast<int>(places.size())));
    }
    std::vector<ReachJunction> out =
        findJunctions({graph_.mesh, graph_.metric, &graph_.open, search_.rules->minElongation}, places);
    const auto unusable = [&](const ReachJunction &j)
    {
      return !noVertexTwice(j.ring) || std::any_of(j.ends.begin(), j.ends.end(), [&](const ReachJunction::End &e)
                                                   { return !search_.chart->closureClear(e.a, e.b); });
    };
    out.erase(std::remove_if(out.begin(), out.end(), unusable), out.end());
    return out;
  }

  using EndKey = std::array<std::int64_t, 5>;

  // Move every end of `found` that takes part in no junction back to its mouth, once. True if the run got shorter.
  bool settle(Found &found, int index, const std::set<EndKey> &meeting) const
  {
    const Run before = found.view.run;
    for (const bool far : {false, true})
    {
      const RunEnd end{found.view, far};
      const int he = end.chord();
      if (he < 0 || found.settled[far])
      {
        continue;
      }
      const Point a = graph_.mesh->origin(he), b = endOf(*graph_.mesh, he);
      if (meeting.count({index, a.x, a.y, b.x, b.y}) == 0)
      {
        retreatToMouth(end, *search_.chart);
        found.settled[far] = true;
      }
    }
    return before.first != found.view.run.first || before.last != found.view.run.last;
  }

  // True if an end has moved; a run that no longer qualifies is dropped.
  bool settleEnds(const std::vector<ReachJunction> &junctions)
  {
    std::set<EndKey> meeting;
    for (const ReachJunction &j : junctions)
    {
      std::for_each(j.ends.begin(), j.ends.end(),
                    [&](const ReachJunction::End &e) { meeting.insert({e.reach, e.a.x, e.a.y, e.b.x, e.b.y}); });
    }
    bool moved = false;
    std::vector<Found> kept;
    for (std::size_t i = 0; i < found_.size(); ++i)
    {
      Found &f = found_[i];
      const bool shorter = settle(f, static_cast<int>(i), meeting);
      moved = moved || shorter;
      if (!shorter || readReach(search_, f.view, counts_, f.reach))
      {
        kept.push_back(std::move(f));
      }
    }
    found_ = std::move(kept);
    return moved;
  }

  const Search &search_;
  const ChannelGraph &graph_;
  WaterReachSet &counts_;
  std::vector<Found> found_;
};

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

struct Island
{
  double extentM = 0.0;
  Point vertex; // any one of its vertices
};

// Extent of the island that each shore edge belongs to; infinite for a shore that is not a closed ring.
std::vector<double> islandSizes(const std::vector<ShoreEdge> &shore, const GridMetric &metric,
                                std::vector<Island> &islands)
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
      islands.push_back({extent, shore[seed].a});
    }
  }
  return size;
}

// Readings of the shore at several island scales, with the accepted ones in WaterReachSet::reaches. Two readings
// with a common piece of shore on both banks describe the same water, and one of them stays. A wider scale has
// something to add only if islands that it leaves out lie inside: the reading with the most of them goes first.
// Of readings with the same islands the finest scale is exact; a wider one may have lost the land at a fork.
// Passages beside an island share only one bank with the strait that contains it, so all of them remain.
class ReachSelection
{
public:
  ReachSelection(std::size_t shoreEdges, std::vector<ScaleResult> &scales) : scales_(scales), owners_(shoreEdges)
  {
    for (std::size_t s = 0; s < scales.size(); ++s)
    {
      for (std::size_t r = 0; r < scales[s].reaches.size(); ++r)
      {
        order_.push_back({s, r});
      }
      kept_.emplace_back(scales[s].reaches.size(), -1);
      same_.emplace_back(scales[s].reaches.size());
    }
    const auto rank = [&](const Reading &a)
    {
      return std::make_tuple(-static_cast<std::ptrdiff_t>(scales[a.scale].islandsHeld[a.index]), a.scale,
                             -reading(a).lengthM);
    };
    std::stable_sort(order_.begin(), order_.end(),
                     [&](const Reading &a, const Reading &b) { return rank(a) < rank(b); });
  }

  void select(WaterReachSet &out)
  {
    for (const Reading &r : order_)
    {
      std::vector<int> &same = same_[r.scale][r.index];
      same = sameWater(reading(r));
      if (same.empty())
      {
        const int id = static_cast<int>(out.reaches.size());
        forEachShore(reading(r),
                     [&](int edge, int bank) { owners_[static_cast<std::size_t>(edge)].emplace_back(id, bank); });
        kept_[r.scale][r.index] = id;
        out.reaches.push_back(reading(r));
        current_.push_back(r);
      }
    }
    pinned_.assign(out.reaches.size(), 0);
    selectJunctions(out);
  }

private:
  using EndKey = std::array<std::int64_t, 5>;

  struct Reading
  {
    std::size_t scale = 0;
    std::size_t index = 0;
  };

  [[nodiscard]] const WaterReach &reading(const Reading &r) const { return scales_[r.scale].reaches[r.index]; }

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

  // Accepted reaches that describe the same water.
  [[nodiscard]] std::vector<int> sameWater(const WaterReach &reach) const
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
    std::vector<int> out;
    for (const auto &[owner, pairs] : met)
    {
      if ((pairs & 0b1001U) == 0b1001U || (pairs & 0b0110U) == 0b0110U)
      {
        out.push_back(owner);
      }
    }
    return out;
  }

  // The accepted reach that ends at `end`: the reading itself or another one with the same closure; -1 for none.
  [[nodiscard]] int owner(std::size_t scale, const std::vector<WaterReach> &accepted,
                          const ReachJunction::End &end) const
  {
    if (end.reach < 0)
    {
      return -1;
    }
    const std::size_t index = static_cast<std::size_t>(end.reach);
    const std::vector<int> &same = same_[scale][index];
    const auto it = std::find_if(same.begin(), same.end(),
                                 [&](int id) { return hasClosure(accepted[static_cast<std::size_t>(id)], end); });
    return kept_[scale][index] >= 0 || it == same.end() ? kept_[scale][index] : *it;
  }

  // The accepted reach that has the water of `end`: the reading itself, another one that ends at the same closure
  // from the same side, or one that runs on through the junction. An accepted reading with the same islands gives
  // way to the one that this junction was read with, as long as no other junction relies on it.
  void resolve(std::size_t scale, std::vector<WaterReach> &accepted, ReachJunction::End &end)
  {
    if (end.reach < 0)
    {
      return;
    }
    const Reading own{scale, static_cast<std::size_t>(end.reach)};
    const std::vector<int> &same = same_[own.scale][own.index];
    end.reach = owner(scale, accepted, end);
    if (end.reach < 0 && same.size() == 1 && replace(static_cast<std::size_t>(same[0]), own, accepted))
    {
      end.reach = kept_[own.scale][own.index];
    }
    for (std::size_t k = 0; k < same.size() && end.reach < 0; ++k)
    {
      end.through = covers(accepted[static_cast<std::size_t>(same[k])], end);
      end.reach = end.through ? same[k] : -1;
    }
  }

  bool replace(std::size_t id, const Reading &by, std::vector<WaterReach> &accepted)
  {
    const Reading old = current_[id];
    if (pinned_[id] || scales_[old.scale].islandsHeld[old.index] != scales_[by.scale].islandsHeld[by.index])
    {
      return false;
    }
    kept_[old.scale][old.index] = -1;
    same_[old.scale][old.index] = {static_cast<int>(id)};
    kept_[by.scale][by.index] = static_cast<int>(id);
    current_[id] = by;
    accepted[id] = reading(by);
    return true;
  }

  static bool hasClosure(const WaterReach &reach, const ReachJunction::End &end)
  {
    for (std::size_t i = 0; i < reach.ring.size(); ++i)
    {
      if (reach.ring[i].shore < 0 && reach.ring[i].from == end.a &&
          reach.ring[(i + 1) % reach.ring.size()].from == end.b)
      {
        return true;
      }
    }
    return false;
  }

  static bool covers(const WaterReach &reach, const ReachJunction::End &end)
  {
    std::vector<Point> ring;
    std::transform(reach.ring.begin(), reach.ring.end(), std::back_inserter(ring),
                   [](const WaterReach::Edge &e) { return e.from; });
    return !RingRegion(ring).left(end.a, end.b);
  }

  // One fork is seen at every scale. The reading with the most ends at accepted reaches stays, the finest of equals.
  void selectJunctions(WaterReachSet &out)
  {
    std::vector<std::tuple<std::ptrdiff_t, std::size_t, const ReachJunction *>> found;
    for (std::size_t s = 0; s < scales_.size(); ++s)
    {
      for (const ReachJunction &j : scales_[s].junctions)
      {
        const auto kept = std::count_if(j.ends.begin(), j.ends.end(),
                                        [&](const ReachJunction::End &e) { return owner(s, out.reaches, e) >= 0; });
        found.emplace_back(-kept, s, &j);
      }
    }
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b)
                     { return std::tie(std::get<0>(a), std::get<1>(a)) < std::tie(std::get<0>(b), std::get<1>(b)); });
    std::set<EndKey> taken;
    std::vector<ReachJunction> missed;
    for (const auto &[kept, scale, junction] : found)
    {
      ReachJunction j = *junction;
      std::for_each(j.ends.begin(), j.ends.end(),
                    [&, s = scale](ReachJunction::End &e) { resolve(s, out.reaches, e); });
      (accept(j, taken) ? out.junctions : missed).push_back(std::move(j));
    }
    countUnlinked(missed, taken, out);
  }

  // At least two ends must be known and one of them real, and no end may belong to two junctions.
  bool accept(const ReachJunction &j, std::set<EndKey> &taken)
  {
    const auto isKnown = [](const ReachJunction::End &e) { return e.reach >= 0; };
    const auto isTaken = [&](const ReachJunction::End &e) { return isExact(e) && taken.count(keyOf(e)) != 0; };
    if (std::count_if(j.ends.begin(), j.ends.end(), isKnown) < 2 ||
        std::none_of(j.ends.begin(), j.ends.end(), isExact) || std::any_of(j.ends.begin(), j.ends.end(), isTaken))
    {
      return false;
    }
    for (const ReachJunction::End &e : j.ends)
    {
      if (isExact(e))
      {
        taken.insert(keyOf(e));
        pinned_[static_cast<std::size_t>(e.reach)] = 1;
      }
    }
    return true;
  }

  static void countUnlinked(const std::vector<ReachJunction> &missed, const std::set<EndKey> &taken, WaterReachSet &out)
  {
    std::set<EndKey> ends;
    for (const ReachJunction &j : missed)
    {
      for (const ReachJunction::End &e : j.ends)
      {
        if (isExact(e) && taken.count(keyOf(e)) == 0 && hasClosure(out.reaches[static_cast<std::size_t>(e.reach)], e))
        {
          ends.insert(keyOf(e));
        }
      }
    }
    out.unlinkedEnds = static_cast<int>(ends.size());
  }

  static bool isExact(const ReachJunction::End &e) { return e.reach >= 0 && !e.through; }

  static EndKey keyOf(const ReachJunction::End &e)
  {
    const bool swap = e.b.x < e.a.x || (e.b.x == e.a.x && e.b.y < e.a.y);
    const Point a = swap ? e.b : e.a, b = swap ? e.a : e.b;
    return {e.reach, a.x, a.y, b.x, b.y};
  }

  const std::vector<ScaleResult> &scales_;
  std::vector<Reading> order_;
  std::vector<Reading> current_;                    // per accepted reach
  std::vector<char> pinned_;                        // per accepted reach: a junction shares one of its closures
  std::vector<std::vector<int>> kept_;              // per scale and reach: accepted id, or -1
  std::vector<std::vector<std::vector<int>>> same_; // per scale and reach: accepted reaches with the same water
  std::vector<std::vector<std::pair<int, int>>> owners_;
};

// Shore edges of islands of at least `scale`, with their indices in the full list.
struct ShoreAtScale
{
  double scaleM = 0.0;
  std::vector<ShoreEdge> edges;
  std::vector<int> original;
};

ShoreAtScale shoreAtScale(const std::vector<ShoreEdge> &shore, const std::vector<double> &size, double scale)
{
  ShoreAtScale out;
  out.scaleM = scale;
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

// Islands below `scale` inside the reach. A ring passes over no shore vertex, so one vertex of each decides.
std::size_t countHeld(const WaterReach &reach, const std::vector<Island> &islands, double scale)
{
  std::vector<Point> ring;
  std::transform(reach.ring.begin(), reach.ring.end(), std::back_inserter(ring),
                 [](const WaterReach::Edge &e) { return e.from; });
  Point low = ring.front();
  Point high = low;
  for (const Point p : ring)
  {
    low = {std::min(low.x, p.x), std::min(low.y, p.y)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y)};
  }
  const RingRegion region(ring);
  return static_cast<std::size_t>(std::count_if(islands.begin(), islands.end(),
                                                [&](const Island &i)
                                                {
                                                  return i.extentM < scale && low.x <= i.vertex.x &&
                                                         i.vertex.x <= high.x && low.y <= i.vertex.y &&
                                                         i.vertex.y <= high.y &&
                                                         region.side(i.vertex) == RingSide::Inside;
                                                }));
}

// What one island scale finds, with its share of the counts.
struct ScaleReading
{
  ScaleResult found;
  WaterReachSet counts;
};

// One place for each triangulation that may be in memory at once, over all searches of the process: the levels of an
// isobath search run side by side as well, and their product took gigabytes on a large chart.
std::counting_semaphore<> &meshPlaces()
{
  constexpr unsigned kMost = 8;
  static std::counting_semaphore<> places(std::clamp(std::thread::hardware_concurrency(), 1U, kMost));
  return places;
}

ScaleReading searchScale(const Search &search, const ShoreAtScale &shore, const std::vector<Island> &islands)
{
  meshPlaces().acquire();
  const std::unique_ptr<std::counting_semaphore<>, void (*)(std::counting_semaphore<> *)> place(
      &meshPlaces(), [](std::counting_semaphore<> *p) { p->release(); });
  WaterMesh mesh = buildWaterMesh(shore.edges, *search.metric);
  std::for_each(mesh.shore.begin(), mesh.shore.end(),
                [&](int &s) { s = s >= 0 ? shore.original[static_cast<std::size_t>(s)] : s; });
  const ChannelGraph graph = buildGraph(mesh, *search.metric, *search.rules);
  ScaleReading out;
  out.found = ScaleSearch(search, graph, out.counts).run();
  std::transform(out.found.reaches.begin(), out.found.reaches.end(), std::back_inserter(out.found.islandsHeld),
                 [&](const WaterReach &r) { return countHeld(r, islands, shore.scaleM); });
  return out;
}

// The shore at scale 0 and then with the islands below 1, 2, 4... times the first scale left out, each different from
// the one before. The first scale above the largest island keeps only shores that are not islands.
std::vector<ShoreAtScale> shoreSeries(const std::vector<ShoreEdge> &shore, const std::vector<double> &size,
                                      double smallestIslandM)
{
  const double largest = std::accumulate(size.begin(), size.end(), 0.0, [](double best, double s)
                                         { return std::isfinite(s) ? std::max(best, s) : best; });
  std::vector<ShoreAtScale> out;
  double scale = 0.0;
  for (bool more = true; more; scale = scale > 0.0 ? 2.0 * scale : smallestIslandM)
  {
    ShoreAtScale kept = shoreAtScale(shore, size, scale);
    more = smallestIslandM > 0.0 && scale <= largest && kept.edges.size() >= 3;
    if (kept.edges.size() >= 3 && (out.empty() || kept.edges.size() != out.back().edges.size()))
    {
      out.push_back(std::move(kept));
    }
  }
  return out;
}

// Each scale has a triangulation of its own, which takes most of the time, and no scale needs another one. They are
// searched side by side; the result does not depend on how many run at once.
std::vector<ScaleReading> searchScales(const Search &search, const std::vector<ShoreAtScale> &series,
                                       const std::vector<Island> &islands)
{
  constexpr std::size_t kMaxWorkers = 8;
  std::vector<ScaleReading> out(series.size());
  std::atomic<std::size_t> next{0};
  const auto work = [&]
  {
    for (std::size_t i = next++; i < series.size(); i = next++)
    {
      out[i] = searchScale(search, series[i], islands);
    }
  };
  const std::size_t cores = std::max(1U, std::thread::hardware_concurrency());
  std::vector<std::future<void>> helpers;
  for (std::size_t k = 1; k < std::min({kMaxWorkers, cores, series.size()}); ++k)
  {
    helpers.push_back(std::async(std::launch::async, work));
  }
  work();
  std::for_each(helpers.begin(), helpers.end(), [](std::future<void> &f) { f.get(); });
  return out;
}

} // namespace

// An island narrows a strait and at the same time lies in it. Both readings come from one scale series:
// islands below 1, 2, 4... details are left out in turn, and what was left out is a hole of the wider reach.
WaterReachSet findWaterReaches(const std::vector<ShoreEdge> &shore, const GridMetric &metric,
                               const WaterReachRules &rules, const ChartQueries &chart)
{
  WaterReachSet out;
  const Search search{&shore, &metric, &rules, &chart};
  std::vector<Island> islands;
  const std::vector<double> size = islandSizes(shore, metric, islands);
  std::vector<ScaleResult> scales;
  for (ScaleReading &r : searchScales(search, shoreSeries(shore, size, rules.smallestIslandM), islands))
  {
    out.unchartedReaches += r.counts.unchartedReaches;
    out.unusableRings += r.counts.unusableRings;
    scales.push_back(std::move(r.found));
  }
  ReachSelection(shore.size(), scales).select(out);
  return out;
}

} // namespace leadline
