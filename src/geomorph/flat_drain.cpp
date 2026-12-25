#include "geomorph/flat_drain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
  std::vector<double> rank;            // of the line on which a vertex lies; kNoBank for a sounding
  std::vector<char> support;           // a depth that nobody measured
  std::vector<int> bank;               // per vertex: charted line on which it lies, the same number all along it
  std::vector<int> whole;              // of every face: the same with the water on the edge of the chart
  std::set<std::pair<int, int>> frame; // vertex and `whole` of the water that the edge of the chart cuts there
  std::vector<int> part;               // of every face: water that no line of the chart divides, or -1 off the water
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

Mesh meshOf(const SparseChart &chart, const TinField &base, const std::vector<char> &offLand)
{
  Mesh out{base, buildDcel(base.ct), ranksOf(base), {}, {}, {}, {}, {}};
  const std::vector<char> water = surveyedWater(chart, base, out.dcel, offLand);
  out.support = supportsOf(chart, out.dcel);
  out.bank = banksAt(base, out.rank);
  out.whole = partsOf(out.dcel, offLand);
  out.part = partsOf(out.dcel, water);
  out.frame = frameOf(out.dcel, out.whole, water);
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
double surely(double depth) { return depth - (0.5 + 0.01 * std::abs(depth)); }

double passOf(const DrainNode &node) { return node.width > 0.0 ? kShore : node.depth; }

Reach reachOf(const FlatDrain &drain, int node)
{
  const DrainNode &at = drain.nodes[idx(node)];
  return {at.pass, at.way, std::isinf(at.way) ? -1 : node};
}

void spread(FlatDrain &drain, Queue &queue)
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
      if (!next.ends && reachOf(drain, to) > there)
      {
        next.pass = there.pass;
        next.way = there.way;
        next.next = here.node;
        queue.push(there);
      }
    }
  }
}

// One part of the water between banks of one rank.
class LevelDrain
{
public:
  LevelDrain(const Mesh &mesh, const std::vector<int> &faces, double rank, const DrainRules &rules)
      : mesh_(mesh), faces_(faces), rank_(rank), rules_(rules)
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
    const std::vector<char> banked = besideBanks();
    for (std::size_t i = 0; i < out_.nodes.size(); ++i)
    {
      const bool open = vertex_[i] >= 0 && (out_.nodes[i].ends || banked[i] == 0);
      const std::optional<double> rest = rules_.outlet(out_.nodes[i].at, out_.nodes[i].bank);
      if (rest || open)
      {
        start(static_cast<int>(i), rest.value_or(0.0));
      }
    }
    spread(out_, queue_);
    drainPools();
    return std::move(out_);
  }

private:
  [[nodiscard]] bool isBank(int v) const { return mesh_.rank[idx(v)] == rank_; }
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
      node.bank = bankOf(vertex);
      node.ends = ends(vertex, span);
      out_.nodes.push_back(node);
      vertex_.push_back(vertex);
      out_.links.emplace_back();
    }
    return it->second;
  }

  // Land smaller than a triangle does not take its whole face away.
  void link(int a, int b)
  {
    if (!rules_.wet(out_.nodes[idx(a)].at, out_.nodes[idx(b)].at))
    {
      return;
    }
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
    if (banks == 3 && bridges.size() == 1 && isHead(f) && !isCut(corner))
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
        spread(out_, queue_);
      }
    }
    // Heads that see no depth at all have no way down.
    std::vector<DrainHead> &heads = out_.heads;
    heads.erase(std::remove_if(heads.begin(), heads.end(), [&](const DrainHead &h) { return !reached(h.node); }),
                heads.end());
  }

  const Mesh &mesh_;
  const std::vector<int> &faces_;
  double rank_;
  const DrainRules &rules_;
  FlatDrain out_;
  std::vector<int> vertex_; // per node: the mesh vertex, -1 on a bridge
  std::map<int, int> corners_;
  std::map<int, int> sides_;
  Queue queue_;
};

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

} // namespace

void FlatDrain::leadTo(const std::vector<int> &line)
{
  Queue queue;
  for (const int n : line)
  {
    nodes[idx(n)].way = 0.0;
    queue.push({nodes[idx(n)].pass, 0.0, n});
  }
  spread(*this, queue);
}

std::vector<FlatDrain> flatDrains(const SparseChart &chart, const TinField &base, const std::vector<char> &offLand,
                                  const DrainRules &rules)
{
  const Mesh mesh = meshOf(chart, base, offLand);
  std::vector<std::vector<int>> parts;
  for (std::size_t f = 0; f < mesh.part.size(); ++f)
  {
    if (mesh.part[f] >= 0)
    {
      parts.resize(std::max(parts.size(), idx(mesh.part[f]) + 1));
      parts[idx(mesh.part[f])].push_back(static_cast<int>(f));
    }
  }
  std::vector<FlatDrain> out;
  for (const std::vector<int> &faces : parts)
  {
    for (const double rank : banksOf(mesh, faces))
    {
      FlatDrain drain = LevelDrain(mesh, faces, rank, rules).build();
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
