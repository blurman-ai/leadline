#include "geomorph/flat_drain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <set>
#include <tuple>
#include <utility>

#include "chart_reader.h"
#include "dcel_ops.h"
#include "geomorph/water_faces.h"
#include "tin_field.h"

namespace leadline
{

namespace
{

constexpr double kShore = -std::numeric_limits<double>::infinity(); // rank of coast and quays: above any isobath
constexpr double kNoBank = std::numeric_limits<double>::infinity();

std::size_t idx(int i) { return static_cast<std::size_t>(i); }

// Three times a face number plus 0, 1, 2 is a half-edge, so a side is named by the smaller of its two half-edges.
int sideOf(const Dcel &dcel, int he)
{
  const int twin = dcel.halfEdges[idx(he)].twin;
  return twin < 0 ? he : std::min(he, twin);
}

struct Mesh
{
  const TinField &base;
  Dcel dcel;
  std::vector<double> rank;               // of the line on which a vertex lies; kNoBank for a sounding
  std::set<std::pair<int, double>> meets; // vertex of a coast and level of the isobath that it closes there
  std::vector<char> support;              // a depth that nobody measured
  std::vector<int> bank;                  // per vertex: charted line on which it lies, the same number all along it
  std::vector<int> whole;                 // of every face: the same with the water on the edge of the chart
  std::set<std::pair<int, int>> frame;    // vertex and `whole` of the water that the edge of the chart cuts there
  std::vector<int> part;                  // of every face: water that no line of the chart divides, or -1 off the water
  std::vector<char> island;               // per vertex: on the coast of an island that stands wholly in one such water
};

std::vector<double> ranksOf(const TinField &base)
{
  std::vector<double> rank(base.depth.size(), kNoBank);
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    for (const int v : {c.u, c.v})
    {
      rank[idx(v)] = std::min(rank[idx(v)], c.wall ? kShore : base.depth[idx(v)]);
    }
  }
  return rank;
}

// Vertices of a coast and the level of an isobath that comes to it there.
std::set<std::pair<int, double>> meetingsOf(const TinField &base, const std::vector<double> &rank)
{
  std::set<std::pair<int, double>> out;
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    const double level = std::max(base.depth[idx(c.u)], base.depth[idx(c.v)]);
    for (const int v : {c.u, c.v})
    {
      if (!c.wall && rank[idx(v)] == kShore)
      {
        out.insert({v, level});
      }
    }
  }
  return out;
}

struct Coast
{
  const TinField &base;
  std::map<int, std::vector<int>> beside;
  std::set<std::pair<int, double>> meetings;

  // The vertices from `at` by way of `next` up to where the same isobath comes to the coast again; none if that is
  // farther than `most`.
  [[nodiscard]] std::vector<int> stretchTo(std::pair<int, double> at, int next, double most) const
  {
    std::vector<int> out;
    int before = at.first;
    double left = most - step(before, next);
    while (left >= 0.0 && meetings.count({next, at.second}) == 0 && beside.at(next).size() == 2)
    {
      out.push_back(next);
      const std::vector<int> &two = beside.at(next);
      before = std::exchange(next, two[0] == before ? two[1] : two[0]);
      left -= step(before, next);
    }
    return left >= 0.0 && meetings.count({next, at.second}) != 0 ? out : std::vector<int>();
  }

  [[nodiscard]] double step(int a, int b) const
  {
    return dist(base.ct.mesh.vertices[idx(a)], base.ct.mesh.vertices[idx(b)]);
  }
};

// An isobath that ends on a quay and goes on at its other end is closed by that quay if it is shorter than any line
// drawn here (`most`).
std::set<std::pair<int, double>> closedByCoast(const TinField &base, const std::vector<double> &rank, double most)
{
  Coast coast{base, {}, meetingsOf(base, rank)};
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    if (c.wall)
    {
      coast.beside[c.u].push_back(c.v);
      coast.beside[c.v].push_back(c.u);
    }
  }
  std::set<std::pair<int, double>> out = coast.meetings;
  for (const std::pair<int, double> &at : coast.meetings)
  {
    for (const int next : coast.beside[at.first])
    {
      for (const int v : coast.stretchTo(at, next, most))
      {
        out.insert({v, at.second});
      }
    }
  }
  return out;
}

std::vector<char> supportsOf(const SparseChart &chart, const Dcel &dcel)
{
  std::vector<char> out(dcel.vertices.size(), 0);
  const auto at = vertexIndex(dcel);
  for (const Sounding &s : chart.soundings)
  {
    const auto it = at.find({s.pos.x, s.pos.y});
    if (s.role == SoundingRole::NeatlineSupport && it != at.end())
    {
      out[idx(it->second)] = 1;
    }
  }
  return out;
}

// Sides of one rank that meet belong to one bank.
std::vector<int> banksAt(const TinField &base, const std::vector<double> &rank)
{
  std::vector<int> bank(rank.size());
  std::iota(bank.begin(), bank.end(), 0);
  const auto root = [&](int v)
  {
    while (bank[idx(v)] != v)
    {
      bank[idx(v)] = bank[idx(bank[idx(v)])];
      v = bank[idx(v)];
    }
    return v;
  };
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    if (rank[idx(c.u)] == rank[idx(c.v)])
    {
      bank[idx(root(c.u))] = root(c.v);
    }
  }
  for (std::size_t v = 0; v < bank.size(); ++v)
  {
    bank[v] = root(static_cast<int>(v));
  }
  return bank;
}

// Whether the circle over a-b holds `apex`.
bool seesObtuse(const Dcel &dcel, int apex, int a, int b)
{
  const Point p = dcel.vertices[idx(apex)];
  const Point q = dcel.vertices[idx(a)];
  const Point r = dcel.vertices[idx(b)];
  return static_cast<double>(q.x - p.x) * static_cast<double>(r.x - p.x) +
             static_cast<double>(q.y - p.y) * static_cast<double>(r.y - p.y) <
         0.0;
}

void spreadPart(const Dcel &dcel, const std::vector<char> &water, int from, std::vector<int> &part)
{
  std::vector<int> open{from};
  while (!open.empty())
  {
    const int f = open.back();
    open.pop_back();
    for (int he = 3 * f; he < 3 * f + 3; ++he)
    {
      const HalfEdge &side = dcel.halfEdges[idx(he)];
      const int g = side.constrained ? -1 : neighborFace(dcel, he);
      if (g >= 0 && part[idx(g)] < 0 && water[idx(g)] != 0)
      {
        part[idx(g)] = part[idx(f)];
        open.push_back(g);
      }
    }
  }
}

// Numbers of the parts into which the lines divide the faces that `water` allows.
std::vector<int> partsOf(const Dcel &dcel, const std::vector<char> &water)
{
  std::vector<int> part(water.size(), -1);
  int parts = 0;
  for (std::size_t f = 0; f < water.size(); ++f)
  {
    if (water[f] != 0 && part[f] < 0)
    {
      part[f] = parts++;
      spreadPart(dcel, water, static_cast<int>(f), part);
    }
  }
  return part;
}

// Corners of a face on the edge of the chart: the ends of its open sides and a vertex so near to one that it is seen at
// an obtuse angle. All of them if no side is open: then no survey covers it.
std::vector<int> cutCorners(const Dcel &dcel, int face)
{
  std::vector<int> all;
  std::vector<int> cut;
  for (int he = 3 * face; he < 3 * face + 3; ++he)
  {
    const HalfEdge &side = dcel.halfEdges[idx(he)];
    all.push_back(side.origin);
    if (side.twin < 0 && !side.constrained)
    {
      const int to = halfEdgeDest(dcel, he);
      const int apex = apexOf(dcel, he);
      cut.insert(cut.end(), {side.origin, to, seesObtuse(dcel, apex, side.origin, to) ? apex : to});
    }
  }
  return cut.empty() ? all : cut;
}

// Per vertex the water, by number, that ends there with the chart. The other side of a line is other water.
std::set<std::pair<int, int>> frameOf(const Dcel &dcel, const std::vector<int> &whole, const std::vector<char> &water)
{
  std::set<std::pair<int, int>> out;
  for (std::size_t f = 0; f < water.size(); ++f)
  {
    if (whole[f] >= 0 && water[f] == 0)
    {
      for (const int v : cutCorners(dcel, static_cast<int>(f)))
      {
        out.insert({v, whole[f]});
      }
    }
  }
  return out;
}

struct Extent
{
  Point low{std::numeric_limits<std::int64_t>::max(), std::numeric_limits<std::int64_t>::max()};
  Point high{std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::min()};

  void add(Point p)
  {
    low = {std::min(low.x, p.x), std::min(low.y, p.y)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y)};
  }

  [[nodiscard]] double width() const { return static_cast<double>(std::max(high.x - low.x, high.y - low.y)); }

  [[nodiscard]] bool surrounds(const Extent &o) const
  {
    return low.x < o.low.x && low.y < o.low.y && high.x > o.high.x && high.y > o.high.y;
  }
};

// Coasts of which every side has water next to it. The outline of a mainland runs on along the edge of the chart.
std::set<int> washedAllAround(const Mesh &mesh)
{
  std::set<std::pair<int, int>> washed;
  for (std::size_t f = 0; f < mesh.part.size(); ++f)
  {
    for (int he = 3 * static_cast<int>(f); mesh.whole[f] >= 0 && he < 3 * static_cast<int>(f) + 3; ++he)
    {
      washed.insert(std::minmax({mesh.dcel.halfEdges[idx(he)].origin, halfEdgeDest(mesh.dcel, he)}));
    }
  }
  std::set<int> all;
  std::set<int> dry;
  for (const ConstraintSegment &c : mesh.base.ct.constrained)
  {
    if (c.wall)
    {
      all.insert(mesh.bank[idx(c.u)]);
      (washed.count(std::minmax({c.u, c.v})) != 0 ? all : dry).insert(mesh.bank[idx(c.u)]);
    }
  }
  std::set<int> out;
  std::set_difference(all.begin(), all.end(), dry.begin(), dry.end(), std::inserter(out, out.end()));
  return out;
}

// What lies around a coast.
struct Surroundings
{
  Extent extent;
  std::set<int> waters;
  double widest = 0.0; // longest side from it to an isobath
};

std::map<int, Surroundings> surroundingsOf(const Mesh &mesh)
{
  std::map<int, Surroundings> out;
  for (std::size_t f = 0; f < mesh.part.size(); ++f)
  {
    for (int he = 3 * static_cast<int>(f); mesh.part[f] >= 0 && he < 3 * static_cast<int>(f) + 3; ++he)
    {
      const int from = mesh.dcel.halfEdges[idx(he)].origin;
      const int to = halfEdgeDest(mesh.dcel, he);
      for (const auto &[v, other] : {std::pair{from, to}, std::pair{to, from}})
      {
        if (mesh.rank[idx(v)] == kShore)
        {
          const Point at = mesh.dcel.vertices[idx(v)];
          Surroundings &around = out[mesh.bank[idx(v)]];
          around.extent.add(at);
          around.waters.insert(mesh.part[f]);
          around.widest = std::isinf(mesh.rank[idx(other)])
                              ? around.widest
                              : std::max(around.widest, dist(at, mesh.dcel.vertices[idx(other)]));
        }
      }
    }
  }
  return out;
}

// An island stands in a water that is the same all around it and not narrower beside it than the island is wide (ours).
// A wider one parts waters: between it and an isobath there is a slope, not a way.
std::vector<char> islandsOf(const Mesh &mesh)
{
  std::map<int, Extent> waters;
  for (std::size_t f = 0; f < mesh.part.size(); ++f)
  {
    const Triangle &t = mesh.base.ct.mesh.triangles[f];
    for (const int v : {t.a, t.b, t.c})
    {
      waters[mesh.part[f]].add(mesh.dcel.vertices[idx(v)]);
    }
  }
  std::set<int> islands;
  const std::set<int> washed = washedAllAround(mesh);
  for (const auto &[coast, around] : surroundingsOf(mesh))
  {
    if (washed.count(coast) != 0 && around.waters.size() == 1 && around.extent.width() <= around.widest &&
        waters[*around.waters.begin()].surrounds(around.extent))
    {
      islands.insert(coast);
    }
  }
  std::vector<char> out(mesh.rank.size(), 0);
  for (std::size_t v = 0; v < out.size(); ++v)
  {
    out[v] = mesh.rank[v] == kShore && islands.count(mesh.bank[v]) != 0 ? 1 : 0;
  }
  return out;
}

Mesh meshOf(const SparseChart &chart, const TinField &base, const std::vector<char> &offLand, double most)
{
  Mesh out{base, buildDcel(base.ct), ranksOf(base), {}, {}, {}, {}, {}, {}, {}};
  const std::vector<char> water = surveyedWater(chart, base, out.dcel, offLand);
  out.meets = closedByCoast(base, out.rank, most);
  out.support = supportsOf(chart, out.dcel);
  out.bank = banksAt(base, out.rank);
  out.whole = partsOf(out.dcel, offLand);
  out.part = partsOf(out.dcel, water);
  out.frame = frameOf(out.dcel, out.whole, water);
  out.island = islandsOf(out);
  return out;
}

// Order in which places are reached from the outlets: the deepest pass first, then the shortest way.
struct Reach
{
  double pass = kShore;
  double way = std::numeric_limits<double>::infinity();
  int node = -1;
  bool operator>(const Reach &o) const { return std::tie(o.pass, way, node) > std::tie(pass, o.way, o.node); }
};

using Queue = std::priority_queue<Reach, std::vector<Reach>, std::greater<>>;

// A charted depth is not shallower than that (S-57 CATZOC A1).
double surely(double depth) { return std::isinf(depth) ? depth : depth - (0.5 + 0.01 * std::abs(depth)); }

double passOf(const DrainNode &node) { return node.width > 0.0 ? kShore : node.depth; }

Reach reachOf(const FlatDrain &drain, int node)
{
  const DrainNode &at = drain.nodes[idx(node)];
  return {at.pass, at.way, std::isinf(at.way) ? -1 : node};
}

void spread(FlatDrain &drain, Queue &queue, const WetBetween &descends)
{
  while (!queue.empty())
  {
    const Reach here = queue.top();
    queue.pop();
    const Reach known = reachOf(drain, here.node);
    if (known > here || here > known)
    {
      continue;
    }
    for (const int to : drain.links[idx(here.node)])
    {
      DrainNode &next = drain.nodes[idx(to)];
      const Reach there{std::min(here.pass, passOf(next)), here.way + dist(drain.nodes[idx(here.node)].at, next.at),
                        to};
      if (!next.ends && reachOf(drain, to) > there && descends(next, drain.nodes[idx(here.node)]))
      {
        next.pass = there.pass;
        next.way = there.way;
        next.next = here.node;
        queue.push(there);
      }
    }
  }
}

// Whether more depths are charted below the level than above it: then an island there stands in deeper water.
bool liesBelow(const Mesh &mesh, const std::vector<int> &faces, double level)
{
  std::set<int> corners;
  for (const int f : faces)
  {
    const Triangle &t = mesh.base.ct.mesh.triangles[idx(f)];
    corners.insert({t.a, t.b, t.c});
  }
  std::ptrdiff_t below = 0;
  for (const int v : corners)
  {
    const bool told = mesh.rank[idx(v)] != kShore && mesh.support[idx(v)] == 0;
    const double depth = mesh.base.depth[idx(v)];
    below += told && depth > level ? 1 : 0;
    below -= told && depth < level ? 1 : 0;
  }
  return below > 0;
}

// One part of the water between banks of one rank.
class LevelDrain
{
public:
  // `least`: of the lines whose corners are heads here, the level itself or that of the coast.
  LevelDrain(const Mesh &mesh, const std::vector<int> &faces, std::pair<double, double> leastAndRank,
             const DrainRules &rules)
      : mesh_(mesh), faces_(faces), least_(leastAndRank.first), rank_(leastAndRank.second),
        below_(liesBelow(mesh, faces, rank_)), rules_(rules)
  {
  }

  FlatDrain build()
  {
    std::for_each(faces_.begin(), faces_.end(), [&](int f) { addFace(f); });
    if (out_.heads.empty())
    {
      return {};
    }
    out_.level = rank_;
    out_.least = rules_.least;
    cutLinks();
    const std::vector<char> banked = besideBanks();
    for (std::size_t i = 0; i < out_.nodes.size(); ++i)
    {
      const bool open = vertex_[i] >= 0 && (out_.nodes[i].ends || banked[i] == 0);
      const std::optional<double> rest = rules_.outlet(out_.nodes[i]);
      if (rest || open)
      {
        start(static_cast<int>(i), rest.value_or(0.0));
      }
    }
    spread(out_, queue_, rules_.descends);
    drainPools();
    return std::move(out_);
  }

private:
  // An island is a bank of the water around it, however deep that is.
  [[nodiscard]] bool isBank(int v) const
  {
    return mesh_.rank[idx(v)] == rank_ || mesh_.meets.count({v, rank_}) != 0 || (below_ && mesh_.island[idx(v)] != 0);
  }

  [[nodiscard]] bool isDeeper(int v) const
  {
    const double line = mesh_.rank[idx(v)];
    return mesh_.support[idx(v)] == 0 && line > rank_ && (line != kNoBank || mesh_.base.depth[idx(v)] > rank_);
  }

  // A way ends on a deeper isobath and where the chart ends, it does not go along them. A bridge that hangs on the edge
  // of the chart shows only where the line was cut.
  [[nodiscard]] bool ends(int vertex, const std::array<int, 2> &span) const
  {
    return vertex >= 0 ? mesh_.rank[idx(vertex)] != kNoBank || isCut(vertex) : isCut(span[0]) || isCut(span[1]);
  }

  [[nodiscard]] bool isCut(int v) const { return mesh_.frame.count({v, mesh_.whole[idx(faces_.front())]}) != 0; }

  [[nodiscard]] double bankOf(int v) const
  {
    if (v < 0)
    {
      return rank_;
    }
    const double depth = mesh_.base.depth[idx(v)];
    return mesh_.rank[idx(v)] != kNoBank ? mesh_.rank[idx(v)] : std::max(rank_, surely(depth));
  }

  int nodeAt(std::map<int, int> &ids, int key, int vertex, const std::array<int, 2> &span)
  {
    const auto [it, fresh] = ids.emplace(key, static_cast<int>(out_.nodes.size()));
    if (fresh)
    {
      DrainNode node;
      node.a = mesh_.dcel.vertices[idx(span[0])];
      node.b = mesh_.dcel.vertices[idx(span[1])];
      node.at = {(node.a.x + node.b.x) / 2, (node.a.y + node.b.y) / 2};
      node.width = dist(node.a, node.b);
      node.depth = vertex < 0 ? std::numeric_limits<double>::quiet_NaN() : mesh_.base.depth[idx(vertex)];
      node.banks = vertex < 0 ? std::array{mesh_.bank[idx(span[0])], mesh_.bank[idx(span[1])]} : node.banks;
      node.told = vertex < 0 ? rank_ : node.depth;
      node.bank = bankOf(vertex);
      node.ends = ends(vertex, span);
      out_.nodes.push_back(node);
      vertex_.push_back(vertex);
      out_.links.emplace_back();
    }
    return it->second;
  }

  // Land smaller than a triangle does not take its whole face away.
  void cutLinks()
  {
    for (std::size_t a = 0; a < out_.links.size(); ++a)
    {
      const auto cut = [&](int b) { return a < idx(b) && !rules_.wet(out_.nodes[a], out_.nodes[idx(b)]); };
      std::vector<int> gone;
      std::copy_if(out_.links[a].begin(), out_.links[a].end(), std::back_inserter(gone), cut);
      for (const int b : gone)
      {
        remove(out_.links[a], b);
        remove(out_.links[idx(b)], static_cast<int>(a));
      }
    }
  }

  static void remove(std::vector<int> &from, int what)
  {
    from.erase(std::remove(from.begin(), from.end(), what), from.end());
  }

  void link(int a, int b)
  {
    out_.links[idx(a)].push_back(b);
    out_.links[idx(b)].push_back(a);
  }

  // Bridges and deeper corners of a face are joined; in a triangle with three bridges at the longest one.
  void addFace(int f)
  {
    std::vector<int> bridges;
    std::vector<int> deeper;
    int corner = -1; // between two sides on the line
    int banks = 0;
    for (int he = 3 * f; he < 3 * f + 3; ++he)
    {
      const HalfEdge &side = mesh_.dcel.halfEdges[idx(he)];
      const int to = halfEdgeDest(mesh_.dcel, he);
      banks += isBank(side.origin) ? 1 : 0;
      if (isDeeper(side.origin))
      {
        deeper.push_back(nodeAt(corners_, side.origin, side.origin, {side.origin, side.origin}));
      }
      if (isBank(side.origin) && isBank(to) && !side.constrained && side.twin >= 0)
      {
        bridges.push_back(nodeAt(sides_, sideOf(mesh_.dcel, he), -1, {side.origin, to}));
        corner = apexOf(mesh_.dcel, he);
      }
    }
    if (banks == 3 && bridges.size() == 1 && isHead(f) && !isCut(corner) && mesh_.rank[idx(corner)] >= least_)
    {
      out_.heads.push_back({mesh_.dcel.vertices[idx(corner)], bridges.front()});
    }
    joinAll(bridges, deeper);
  }

  [[nodiscard]] bool isHead(int f) const
  {
    int charted = 0;
    for (int he = 3 * f; he < 3 * f + 3; ++he)
    {
      charted += mesh_.dcel.halfEdges[idx(he)].constrained ? 1 : 0;
    }
    return charted == 2;
  }

  void joinAll(const std::vector<int> &bridges, const std::vector<int> &deeper)
  {
    const auto longest = std::max_element(bridges.begin(), bridges.end(), [&](int a, int b)
                                          { return out_.nodes[idx(a)].width < out_.nodes[idx(b)].width; });
    for (auto it = bridges.begin(); it != bridges.end(); ++it)
    {
      if (it != longest)
      {
        link(*it, *longest);
      }
      std::for_each(deeper.begin(), deeper.end(), [&](int d) { link(*it, d); });
    }
    for (std::size_t i = 1; i < deeper.size(); ++i)
    {
      link(deeper[i - 1], deeper[i]);
    }
    if (deeper.size() == 3)
    {
      link(deeper[0], deeper[2]);
    }
  }

  // Per node: a triangle joins the vertex to a bank, or to a depth that is not deeper than the banks.
  [[nodiscard]] std::vector<char> besideBanks() const
  {
    std::vector<char> out(out_.nodes.size(), 0);
    for (const int f : faces_)
    {
      const Triangle &t = mesh_.base.ct.mesh.triangles[idx(f)];
      const std::array<int, 3> v{t.a, t.b, t.c};
      if (std::all_of(v.begin(), v.end(), [&](int i) { return isDeeper(i); }))
      {
        continue;
      }
      for (const int i : v)
      {
        const auto it = corners_.find(i);
        if (it != corners_.end())
        {
          out[idx(it->second)] = 1;
        }
      }
    }
    return out;
  }

  void start(int node, double rest)
  {
    DrainNode &at = out_.nodes[idx(node)];
    at.pass = passOf(at);
    at.way = rest;
    queue_.push({at.pass, rest, node});
  }

  [[nodiscard]] bool reached(int node) const { return !std::isinf(out_.nodes[idx(node)].way); }

  // Water that no outlet drains runs to its own deepest sounding.
  void drainPools()
  {
    std::vector<int> left;
    for (std::size_t i = 0; i < out_.nodes.size(); ++i)
    {
      if (!reached(static_cast<int>(i)) && vertex_[i] >= 0)
      {
        left.push_back(static_cast<int>(i));
      }
    }
    std::sort(
        left.begin(), left.end(), [&](int a, int b)
        { return std::make_tuple(-passOf(out_.nodes[idx(a)]), a) < std::make_tuple(-passOf(out_.nodes[idx(b)]), b); });
    for (const int node : left)
    {
      if (!reached(node))
      {
        start(node, 0.0);
        spread(out_, queue_, rules_.descends);
      }
    }
    // Heads that see no depth at all have no way down.
    std::vector<DrainHead> &heads = out_.heads;
    heads.erase(std::remove_if(heads.begin(), heads.end(), [&](const DrainHead &h) { return !reached(h.node); }),
                heads.end());
  }

  const Mesh &mesh_;
  const std::vector<int> &faces_;
  double least_;
  double rank_;
  bool below_; // the water lies on the deeper side of the line
  const DrainRules &rules_;
  FlatDrain out_;
  std::vector<int> vertex_; // per node: the mesh vertex, -1 on a bridge
  std::map<int, int> corners_;
  std::map<int, int> sides_;
  Queue queue_;
};

// The levels that bank this water.
std::set<double> banksOf(const Mesh &mesh, const std::vector<int> &faces)
{
  std::set<double> out;
  for (const int f : faces)
  {
    const Triangle &t = mesh.base.ct.mesh.triangles[idx(f)];
    const double rank = mesh.rank[idx(t.a)];
    if (rank != kNoBank && rank == mesh.rank[idx(t.b)] && rank == mesh.rank[idx(t.c)])
    {
      out.insert(rank);
    }
  }
  return out;
}

bool hasOnlyIslands(const Mesh &mesh, const std::vector<int> &faces)
{
  return std::all_of(faces.begin(), faces.end(),
                     [&](int f)
                     {
                       const Triangle &t = mesh.base.ct.mesh.triangles[idx(f)];
                       const std::array<int, 3> v{t.a, t.b, t.c};
                       return std::all_of(v.begin(), v.end(), [&](int i)
                                          { return mesh.rank[idx(i)] != kShore || mesh.island[idx(i)] != 0; });
                     });
}

std::vector<std::vector<int>> facesByPart(const Mesh &mesh)
{
  std::vector<std::vector<int>> parts;
  for (std::size_t f = 0; f < mesh.part.size(); ++f)
  {
    if (mesh.part[f] >= 0)
    {
      parts.resize(std::max(parts.size(), idx(mesh.part[f]) + 1));
      parts[idx(mesh.part[f])].push_back(static_cast<int>(f));
    }
  }
  return parts;
}

} // namespace

void FlatDrain::leadTo(const std::vector<int> &line, const WetBetween &descends)
{
  Queue queue;
  for (const int n : line)
  {
    nodes[idx(n)].way = 0.0;
    queue.push({nodes[idx(n)].pass, 0.0, n});
  }
  spread(*this, queue, descends);
}

std::vector<FlatDrain> flatDrains(const SparseChart &chart, const TinField &base, const std::vector<char> &offLand,
                                  const DrainRules &rules)
{
  const Mesh mesh = meshOf(chart, base, offLand, rules.least);
  std::vector<FlatDrain> out;
  for (const std::vector<int> &faces : facesByPart(mesh))
  {
    const std::set<double> banks = banksOf(mesh, faces);
    // Islands alone are banks of the first isobath: the same water does not drain twice.
    const bool joined = banks.size() > 1 && *banks.begin() == kShore && hasOnlyIslands(mesh, faces) &&
                        liesBelow(mesh, faces, *std::next(banks.begin()));
    const double first = joined ? *std::next(banks.begin()) : kNoBank;
    for (const double rank : banks)
    {
      if (rank == kShore && first != kNoBank)
      {
        continue;
      }
      FlatDrain drain = LevelDrain(mesh, faces, {rank == first ? kShore : rank, rank}, rules).build();
      if (!drain.heads.empty())
      {
        out.push_back(std::move(drain));
      }
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const FlatDrain &a, const FlatDrain &b) { return a.level < b.level; });
  return out;
}

} // namespace leadline
