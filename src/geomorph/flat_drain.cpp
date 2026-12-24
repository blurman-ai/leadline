#include "geomorph/flat_drain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <tuple>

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
  std::vector<double> rank;  // of the line on which a vertex lies; kNoBank for a sounding
  std::vector<char> support; // a depth that nobody measured
  std::vector<int> part;     // of every face: water that no line of the chart divides, or -1 off the water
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

Mesh meshOf(const SparseChart &chart, const TinField &base, const std::vector<char> &offLand)
{
  Mesh out{base, buildDcel(base.ct), ranksOf(base), {}, std::vector<int>(base.ct.mesh.triangles.size(), -1)};
  const std::vector<char> water = surveyedWater(chart, base, out.dcel, offLand);
  out.support = supportsOf(chart, out.dcel);
  int parts = 0;
  for (std::size_t f = 0; f < water.size(); ++f)
  {
    if (water[f] != 0 && out.part[f] < 0)
    {
      out.part[f] = parts++;
      spreadPart(out.dcel, water, static_cast<int>(f), out.part);
    }
  }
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
    reach_.assign(out_.nodes.size(), {});
    const std::vector<char> banked = besideBanks();
    for (std::size_t i = 0; i < out_.nodes.size(); ++i)
    {
      const int v = vertex_[i];
      const bool open = v >= 0 && (mesh_.rank[idx(v)] != kNoBank || banked[i] == 0);
      const std::optional<double> rest = rules_.outlet(out_.nodes[i].at);
      if (rest || open)
      {
        start(static_cast<int>(i), rest.value_or(0.0));
      }
    }
    spread();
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

  int nodeAt(std::map<int, int> &ids, int key, int vertex, const Segment &span)
  {
    const auto [it, fresh] = ids.emplace(key, static_cast<int>(out_.nodes.size()));
    if (fresh)
    {
      const Point middle{(span.a.x + span.b.x) / 2, (span.a.y + span.b.y) / 2};
      out_.nodes.push_back({middle, span.a, span.b, dist(span.a, span.b),
                            vertex < 0 ? std::numeric_limits<double>::quiet_NaN() : mesh_.base.depth[idx(vertex)], -1,
                            0.0});
      vertex_.push_back(vertex);
      links_.emplace_back();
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
    links_[idx(a)].push_back(b);
    links_[idx(b)].push_back(a);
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
      const Point a = mesh_.dcel.vertices[idx(side.origin)];
      const Point b = mesh_.dcel.vertices[idx(to)];
      banks += isBank(side.origin) ? 1 : 0;
      if (isDeeper(side.origin))
      {
        deeper.push_back(nodeAt(corners_, side.origin, side.origin, {a, a}));
      }
      if (isBank(side.origin) && isBank(to) && !side.constrained && side.twin >= 0)
      {
        bridges.push_back(nodeAt(sides_, sideOf(mesh_.dcel, he), -1, {a, b}));
        corner = apexOf(mesh_.dcel, he);
      }
    }
    if (banks == 3 && bridges.size() == 1 && isHead(f))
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

  [[nodiscard]] double depthOf(int node) const
  {
    const int v = vertex_[idx(node)];
    return v >= 0 ? mesh_.base.depth[idx(v)] : kShore;
  }

  void start(int node, double rest)
  {
    reach_[idx(node)] = {depthOf(node), rest, node};
    queue_.push(reach_[idx(node)]);
  }

  void spread()
  {
    while (!queue_.empty())
    {
      const Reach here = queue_.top();
      queue_.pop();
      if (reach_[idx(here.node)] > here || here > reach_[idx(here.node)])
      {
        continue;
      }
      out_.nodes[idx(here.node)].way = here.way;
      for (const int to : links_[idx(here.node)])
      {
        const Reach there{std::min(here.pass, depthOf(to)),
                          here.way + dist(out_.nodes[idx(here.node)].at, out_.nodes[idx(to)].at), to};
        if (reach_[idx(to)].node < 0 || reach_[idx(to)] > there)
        {
          reach_[idx(to)] = there;
          out_.nodes[idx(to)].next = here.node;
          queue_.push(there);
        }
      }
    }
  }

  // Water that no outlet drains runs to its own deepest sounding.
  void drainPools()
  {
    std::vector<int> left;
    for (std::size_t i = 0; i < out_.nodes.size(); ++i)
    {
      if (reach_[i].node < 0 && vertex_[i] >= 0)
      {
        left.push_back(static_cast<int>(i));
      }
    }
    std::sort(left.begin(), left.end(),
              [&](int a, int b) { return std::make_tuple(-depthOf(a), a) < std::make_tuple(-depthOf(b), b); });
    for (const int node : left)
    {
      if (reach_[idx(node)].node < 0)
      {
        start(node, 0.0);
        spread();
      }
    }
    // Heads that see no depth at all have no way down.
    std::vector<DrainHead> &heads = out_.heads;
    heads.erase(
        std::remove_if(heads.begin(), heads.end(), [&](const DrainHead &h) { return reach_[idx(h.node)].node < 0; }),
        heads.end());
  }

  const Mesh &mesh_;
  const std::vector<int> &faces_;
  double rank_;
  const DrainRules &rules_;
  FlatDrain out_;
  std::vector<int> vertex_; // per node: the mesh vertex, -1 on a bridge
  std::vector<std::vector<int>> links_;
  std::map<int, int> corners_;
  std::map<int, int> sides_;
  std::vector<Reach> reach_;
  std::priority_queue<Reach, std::vector<Reach>, std::greater<>> queue_;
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
