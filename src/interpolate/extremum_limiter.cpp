#include "interpolate/extremum_limiter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <queue>
#include <utility>
#include <vector>

namespace leadline
{

namespace
{

// Neighbours of every vertex, in one array.
struct Star
{
  std::vector<std::size_t> first;
  std::vector<int> to;
  std::vector<double> w;

  explicit Star(const LimiterMesh &mesh)
      : first(mesh.role.size() + 1, 0), to(2 * mesh.edges.size()), w(2 * mesh.edges.size())
  {
    for (const LimiterEdge &e : mesh.edges)
    {
      ++first[static_cast<std::size_t>(e.u) + 1];
      ++first[static_cast<std::size_t>(e.v) + 1];
    }
    std::partial_sum(first.begin(), first.end(), first.begin());
    std::vector<std::size_t> next(first.begin(), first.end() - 1);
    for (const LimiterEdge &e : mesh.edges)
    {
      put(next[static_cast<std::size_t>(e.u)]++, e.v, e.w);
      put(next[static_cast<std::size_t>(e.v)]++, e.u, e.w);
    }
  }

  template <class F> void around(int i, F f) const
  {
    for (std::size_t k = first[static_cast<std::size_t>(i)]; k < first[static_cast<std::size_t>(i) + 1]; ++k)
    {
      f(to[k], w[k]);
    }
  }

private:
  void put(std::size_t k, int v, double weight)
  {
    to[k] = v;
    w[k] = weight;
  }
};

bool isFree(const LimiterMesh &mesh, int i) { return mesh.role[static_cast<std::size_t>(i)] == LimiterRole::Free; }

// Parts of the surface past a falling level. A part is open while no charted vertex or bed is in it.
class LevelSweep
{
public:
  LevelSweep(const LimiterMesh &mesh, const Star &star, const std::vector<double> &depth, double sign)
      : mesh_(mesh), star_(star), depth_(depth), sign_(sign), parent_(depth.size(), -1), known_(depth.size(), 0),
        members_(depth.size())
  {
  }

  std::vector<UnchartedExtremum> run()
  {
    std::vector<int> order(depth_.size());
    std::iota(order.begin(), order.end(), 0);
    // At one level the free vertices come first, so a charted one there is the rim and not a part of the way round it.
    std::stable_sort(order.begin(), order.end(), [&](int a, int b)
                     { return at(a) > at(b) || (at(a) == at(b) && isFree(mesh_, a) && !isFree(mesh_, b)); });
    std::for_each(order.begin(), order.end(), [&](int i) { reach(i); });
    return std::move(found_);
  }

private:
  [[nodiscard]] double at(int i) const { return sign_ * depth_[static_cast<std::size_t>(i)]; }

  int rootOf(int i)
  {
    while (parent_[static_cast<std::size_t>(i)] != i)
    {
      int &up = parent_[static_cast<std::size_t>(i)];
      up = parent_[static_cast<std::size_t>(up)];
      i = up;
    }
    return i;
  }

  void reach(int i)
  {
    const auto n = static_cast<std::size_t>(i);
    parent_[n] = i;
    known_[n] = isFree(mesh_, i) ? 0 : 1;
    if (known_[n] == 0)
    {
      members_[n].push_back(i);
    }
    star_.around(i,
                 [&](int u, double)
                 {
                   if (parent_[static_cast<std::size_t>(u)] >= 0)
                   {
                     join(rootOf(u), rootOf(i), i);
                   }
                 });
  }

  void join(int a, int b, int rim)
  {
    if (a == b)
    {
      return;
    }
    if (known_[static_cast<std::size_t>(a)] != known_[static_cast<std::size_t>(b)])
    {
      close(known_[static_cast<std::size_t>(a)] == 0 ? a : b, rim);
    }
    if (members_[static_cast<std::size_t>(a)].size() > members_[static_cast<std::size_t>(b)].size())
    {
      std::swap(a, b);
    }
    std::vector<int> &from = members_[static_cast<std::size_t>(a)];
    std::vector<int> &into = members_[static_cast<std::size_t>(b)];
    into.insert(into.end(), from.begin(), from.end());
    std::vector<int>().swap(from);
    parent_[static_cast<std::size_t>(a)] = b;
    known_[static_cast<std::size_t>(b)] |= known_[static_cast<std::size_t>(a)];
  }

  void close(int root, int rim)
  {
    UnchartedExtremum out;
    std::vector<int> &all = members_[static_cast<std::size_t>(root)];
    std::copy_if(all.begin(), all.end(), std::back_inserter(out.members), [&](int i) { return at(i) > at(rim); });
    std::vector<int>().swap(all);
    known_[static_cast<std::size_t>(root)] = 1;
    if (out.members.empty())
    {
      return;
    }
    out.top = out.members.front(); // the sweep comes from the top, but joined parts are not in order
    for (const int i : out.members)
    {
      out.top = at(i) > at(out.top) ? i : out.top;
    }
    out.excess = at(out.top) - at(rim);
    out.sign = sign_;
    out.inLine = mesh_.role[static_cast<std::size_t>(rim)] == LimiterRole::Line;
    found_.push_back(std::move(out));
  }

  const LimiterMesh &mesh_;
  const Star &star_;
  const std::vector<double> &depth_;
  double sign_;
  std::vector<int> parent_;
  std::vector<char> known_;
  std::vector<std::vector<int>> members_;
  std::vector<UnchartedExtremum> found_;
};

// Extrema past the tolerance, each with only those of its vertices that are past it.
std::vector<UnchartedExtremum> toLimit(const LimiterMesh &mesh, const Star &star, const std::vector<double> &depth,
                                       double sign, double tolerance)
{
  std::vector<UnchartedExtremum> out = LevelSweep(mesh, star, depth, sign).run();
  out.erase(std::remove_if(out.begin(), out.end(),
                           [&](const UnchartedExtremum &e) { return e.inLine || e.excess <= tolerance; }),
            out.end());
  for (UnchartedExtremum &e : out)
  {
    const double rim = sign * depth[static_cast<std::size_t>(e.top)] - e.excess;
    const auto near = [&](int m) { return sign * depth[static_cast<std::size_t>(m)] - rim <= tolerance; };
    e.members.erase(std::remove_if(e.members.begin(), e.members.end(), near), e.members.end());
  }
  return out;
}

// Free vertices joined to one of `from` without passing a charted one.
std::vector<int> watersOf(const LimiterMesh &mesh, const Star &star, const std::vector<UnchartedExtremum> &from)
{
  std::vector<char> seen(mesh.role.size(), 0);
  std::vector<int> out;
  const auto take = [&](int i)
  {
    if (isFree(mesh, i) && seen[static_cast<std::size_t>(i)] == 0)
    {
      seen[static_cast<std::size_t>(i)] = 1;
      out.push_back(i);
    }
  };
  for (const UnchartedExtremum &e : from)
  {
    take(e.top);
  }
  for (std::size_t k = 0; k < out.size(); ++k)
  {
    star.around(out[k], [&](int u, double) { take(u); });
  }
  return out;
}

// The harmonic function on `free`, all other vertices held: conjugate gradients with the diagonal.
class Harmonic
{
public:
  Harmonic(const Star &star, const std::vector<int> &free, std::vector<double> &h)
      : star_(star), free_(free), h_(h), slot_(h.size(), -1)
  {
    for (std::size_t k = 0; k < free.size(); ++k)
    {
      slot_[static_cast<std::size_t>(free[k])] = static_cast<int>(k);
    }
  }

  void solve(double tolerance)
  {
    const std::size_t n = free_.size();
    std::vector<double> r = residual();
    std::vector<double> p(n), q(n);
    double before = 1.0; // p is nothing yet, so the first direction is the residual
    for (std::size_t it = 0; it < 10 * n && largestStep(r) >= tolerance; ++it)
    {
      double rz = 0.0;
      for (std::size_t k = 0; k < n; ++k)
      {
        rz += r[k] * r[k] / diagonal(k);
      }
      for (std::size_t k = 0; k < n; ++k)
      {
        p[k] = r[k] / diagonal(k) + rz / before * p[k];
      }
      const double step = rz / apply(p, q);
      for (std::size_t k = 0; k < n; ++k)
      {
        h_[static_cast<std::size_t>(free_[k])] += step * p[k];
        r[k] -= step * q[k];
      }
      before = rz;
    }
  }

private:
  [[nodiscard]] double largestStep(const std::vector<double> &r) const
  {
    double most = 0.0;
    for (std::size_t k = 0; k < r.size(); ++k)
    {
      most = std::max(most, std::abs(r[k]) / diagonal(k));
    }
    return most;
  }

  [[nodiscard]] std::vector<double> residual() const
  {
    std::vector<double> r(free_.size());
    for (std::size_t k = 0; k < free_.size(); ++k)
    {
      const double own = h_[static_cast<std::size_t>(free_[k])];
      star_.around(free_[k], [&](int u, double w) { r[k] += w * (h_[static_cast<std::size_t>(u)] - own); });
    }
    return r;
  }

  [[nodiscard]] double diagonal(std::size_t k) const
  {
    double sum = 0.0;
    star_.around(free_[k], [&](int, double w) { sum += w; });
    return sum;
  }

  double apply(const std::vector<double> &p, std::vector<double> &q) const
  {
    double pq = 0.0;
    for (std::size_t k = 0; k < free_.size(); ++k)
    {
      double sum = 0.0;
      star_.around(free_[k],
                   [&](int u, double w)
                   {
                     const int s = slot_[static_cast<std::size_t>(u)];
                     sum += w * (p[k] - (s >= 0 ? p[static_cast<std::size_t>(s)] : 0.0));
                   });
      q[k] = sum;
      pq += p[k] * sum;
    }
    return pq;
  }

  const Star &star_;
  const std::vector<int> &free_;
  std::vector<double> &h_;
  std::vector<int> slot_;
};

double distance(const LimiterMesh &mesh, int a, int b)
{
  const std::array<double, 2> &p = mesh.worldAt[static_cast<std::size_t>(a)];
  const std::array<double, 2> &q = mesh.worldAt[static_cast<std::size_t>(b)];
  return std::hypot(p[0] - q[0], p[1] - q[1]);
}

// Lowers the share to `target` on `core`; from there it rises back to one over `radius`. A charted vertex ends the way.
void spreadShare(const LimiterMesh &mesh, const Star &star, const std::vector<int> &core,
                 const std::array<double, 2> &targetAndRadius, std::vector<double> &share)
{
  const auto [target, radius] = targetAndRadius;
  using Entry = std::pair<double, int>;
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
  const auto offer = [&, target = target, radius = radius](int i, double d)
  {
    double &s = share[static_cast<std::size_t>(i)];
    const double wanted = d > 0.0 ? target + (1.0 - target) * d / radius : target;
    if (isFree(mesh, i) && wanted < s)
    {
      s = wanted;
      queue.emplace(d, i);
    }
  };
  std::for_each(core.begin(), core.end(), [&](int i) { offer(i, 0.0); });
  while (!queue.empty())
  {
    const auto [d, i] = queue.top();
    queue.pop();
    star.around(i, [&, d = d, i = i](int u, double) { offer(u, d + distance(mesh, i, u)); });
  }
}

// The vertices past the rim and the ring beside them.
std::vector<int> coreOf(const Star &star, const UnchartedExtremum &e)
{
  std::vector<int> core = e.members;
  for (const int i : e.members)
  {
    star.around(i, [&](int u, double) { core.push_back(u); });
  }
  return core;
}

// Halves the share of the spline in an extremum and in the ring of vertices beside it, down to nothing, and lets it
// rise back over a length equal to the radius of the extremum, so the surface gets no step. Every call lowers the
// share somewhere, so the rounds end, at the latest with the harmonic function. False where that is reached already.
bool lowerShare(const LimiterMesh &mesh, const Star &star, const UnchartedExtremum &e, std::vector<double> &share)
{
  constexpr double kLeast = 0.1;
  const std::vector<int> core = coreOf(star, e);
  double radius = 0.0;
  double most = 0.0;
  for (const int i : core)
  {
    radius = std::max(radius, distance(mesh, e.top, i));
    most = isFree(mesh, i) ? std::max(most, share[static_cast<std::size_t>(i)]) : most;
  }
  spreadShare(mesh, star, core, {most > kLeast ? 0.5 * most : 0.0, radius}, share);
  return most > 0.0;
}

// Hollows and humps together; the first call, before any round, also counts them.
std::vector<UnchartedExtremum> toLimitOnBothSides(const LimiterMesh &mesh, const Star &star,
                                                  const std::vector<double> &depth, double tolerance,
                                                  LimiterStats &stats)
{
  std::vector<UnchartedExtremum> out = toLimit(mesh, star, depth, 1.0, tolerance);
  std::vector<UnchartedExtremum> humps = toLimit(mesh, star, depth, -1.0, tolerance);
  if (stats.rounds == 0)
  {
    stats.hollows = static_cast<int>(out.size());
    stats.humps = static_cast<int>(humps.size());
  }
  out.insert(out.end(), std::make_move_iterator(humps.begin()), std::make_move_iterator(humps.end()));
  return out;
}

double &at(std::vector<double> &v, int i) { return v[static_cast<std::size_t>(i)]; }

double mixed(double harmonic, double spline, double share)
{
  return share < 1.0 ? harmonic + share * (spline - harmonic) : spline;
}

bool lowerShares(const LimiterMesh &mesh, const Star &star, const std::vector<UnchartedExtremum> &all,
                 std::vector<double> &share)
{
  return std::count_if(all.begin(), all.end(),
                       [&](const UnchartedExtremum &e) { return lowerShare(mesh, star, e, share); }) > 0;
}

// Lets the bounds go that push one of `all` the way of `sign`. False if there are none.
bool letGo(const std::vector<int> &all, double sign, const std::vector<double> &unbound, std::vector<double> &harmonic)
{
  bool changed = false;
  for (const int i : all)
  {
    const double wanted = unbound[static_cast<std::size_t>(i)];
    if (sign * (at(harmonic, i) - wanted) > 0.0)
    {
      at(harmonic, i) = wanted;
      changed = true;
    }
  }
  return changed;
}

// Where the harmonic function brought into the bounds still has an uncharted extremum, a bound makes it, and that one
// yields: one that pushes the extremum out, or else one that pushes the ring beside it back. False if there was none.
bool yield(const Star &star, const std::vector<UnchartedExtremum> &all, const std::vector<double> &unbound,
           std::vector<double> &harmonic)
{
  return std::count_if(all.begin(), all.end(),
                       [&](const UnchartedExtremum &e) {
                         return letGo(e.members, e.sign, unbound, harmonic) ||
                                letGo(coreOf(star, e), -e.sign, unbound, harmonic);
                       }) > 0;
}

// The last resort: in water that has the harmonic function whole only a bound can still make an extremum.
void takeHarmonic(const std::vector<int> &waters, const std::vector<double> &harmonic, std::vector<double> &share,
                  std::vector<double> &depth)
{
  for (const int i : waters)
  {
    share[static_cast<std::size_t>(i)] = 0.0;
    depth[static_cast<std::size_t>(i)] = harmonic[static_cast<std::size_t>(i)];
  }
}

struct RingPocketScan
{
  const LimiterMesh &mesh;
  const std::vector<double> &depth;
  double rimLevel = 0.0;
  std::vector<char> seen;
  std::vector<int> q;
  std::vector<int> ring;
  bool sawClosedLine = false;
};

bool seedClosedRingPocket(RingPocketScan &scan, const std::vector<int> &members)
{
  for (const int m : members)
  {
    const auto idx = static_cast<std::size_t>(m);
    if (!scan.mesh.onFrame.empty() && scan.mesh.onFrame[idx] != 0)
      return false;
    if (scan.seen[idx] == 0)
    {
      scan.seen[idx] = 1;
      scan.q.push_back(m);
    }
  }
  return true;
}

bool visitClosedRingNeighbour(RingPocketScan &scan, int u)
{
  const auto ui = static_cast<std::size_t>(u);
  if (isFree(scan.mesh, u))
  {
    if (!scan.mesh.onFrame.empty() && scan.mesh.onFrame[ui] != 0)
      return false;
    if (scan.seen[ui] == 0)
    {
      scan.seen[ui] = 1;
      scan.q.push_back(u);
    }
    return true;
  }
  if (scan.mesh.role[ui] != LimiterRole::Line || scan.mesh.closedLine[ui] == 0 ||
      std::abs(scan.depth[ui] - scan.rimLevel) > 1e-9)
    return false;
  if (scan.seen[ui] == 0)
  {
    scan.seen[ui] = 1;
    scan.ring.push_back(u);
  }
  scan.sawClosedLine = true;
  return true;
}

// Face-dual adjacency for exact 2-colouring of regions separated by level-L constrained edges.
struct FaceDual
{
  std::vector<std::array<std::pair<int, int>, 3>> adj; // (neighbourFace, isSameLevelEdge), neighbourFace=-1 if none

  FaceDual(const LimiterMesh &mesh, const std::vector<double> &depth) : adj(mesh.faces.size())
  {
    for (auto &row : adj)
      row.fill({-1, 0});
    std::vector<std::pair<std::pair<int, int>, int>> inc;
    inc.reserve(mesh.faces.size() * 3);
    for (int f = 0; f < static_cast<int>(mesh.faces.size()); ++f)
    {
      const auto &t = mesh.faces[static_cast<std::size_t>(f)];
      inc.push_back({std::minmax(t[0], t[1]), f});
      inc.push_back({std::minmax(t[1], t[2]), f});
      inc.push_back({std::minmax(t[2], t[0]), f});
    }
    std::sort(inc.begin(), inc.end());
    for (std::size_t i = 0; i + 1 < inc.size(); ++i)
    {
      if (inc[i].first != inc[i + 1].first)
        continue;
      const int f0 = inc[i].second;
      const int f1 = inc[i + 1].second;
      const bool isConstrained = std::binary_search(mesh.levelEdges.begin(), mesh.levelEdges.end(), inc[i].first);
      const int sameLvl = isConstrained && depth[static_cast<std::size_t>(inc[i].first.first)] ==
                                               depth[static_cast<std::size_t>(inc[i].first.second)]
                              ? 1
                              : 0;
      putEdge(f0, f1, sameLvl);
      putEdge(f1, f0, sameLvl);
    }
  }

  void putEdge(int f, int nbr, int isConstrained)
  {
    for (auto &slot : adj[static_cast<std::size_t>(f)])
    {
      if (slot.first < 0)
      {
        slot = {nbr, isConstrained};
        return;
      }
    }
  }
};

// Single-sided chart evidence on a face for level L: +1 deeper, -1 shallower, 0 none/mixed/exact.
int faceEvidenceForLevel(const LimiterMesh &mesh, const std::vector<double> &depth, int f, double level)
{
  bool deeper = false;
  bool shallower = false;
  for (const int v : mesh.faces[static_cast<std::size_t>(f)])
  {
    const auto vi = static_cast<std::size_t>(v);
    if (mesh.role[vi] != LimiterRole::Sounding && mesh.role[vi] != LimiterRole::Line)
      continue;
    if (depth[vi] > level + 1e-9)
      deeper = true;
    else if (depth[vi] < level - 1e-9)
      shallower = true;
  }
  return deeper == shallower ? 0 : (deeper ? 1 : -1);
}

// Check if edge e = (u, v) is a constrained edge at exact level `level`.
bool isFlipEdge(const LimiterMesh &mesh, const std::vector<double> &depth, int f0, int f1, double level)
{
  const auto &a = mesh.faces[static_cast<std::size_t>(f0)];
  const auto &b = mesh.faces[static_cast<std::size_t>(f1)];
  int shared[2]{-1, -1};
  int n = 0;
  for (const int va : a)
    for (const int vb : b)
      if (va == vb && n < 2)
        shared[n++] = va;
  if (n < 2)
    return false;
  const auto e = std::minmax(shared[0], shared[1]);
  return std::binary_search(mesh.levelEdges.begin(), mesh.levelEdges.end(), e) &&
         std::abs(depth[static_cast<std::size_t>(e.first)] - level) <= 1e-9 &&
         std::abs(depth[static_cast<std::size_t>(e.second)] - level) <= 1e-9;
}

void seedPocketFaces(const RingPocketScan &scan, std::vector<signed char> &color, std::vector<int> &q)
{
  auto inQ = [&](int v) { return isFree(scan.mesh, v) && scan.seen[static_cast<std::size_t>(v)] != 0; };
  for (int f = 0; f < static_cast<int>(scan.mesh.faces.size()); ++f)
  {
    const auto &t = scan.mesh.faces[static_cast<std::size_t>(f)];
    if (inQ(t[0]) || inQ(t[1]) || inQ(t[2]))
    {
      color[static_cast<std::size_t>(f)] = 1;
      q.push_back(f);
    }
  }
}

bool propagateFaceColor(const RingPocketScan &scan, const FaceDual &dual, int f, std::vector<signed char> &color,
                        std::vector<int> &q)
{
  const int c = color[static_cast<std::size_t>(f)];
  for (const auto &[nbr, sameLvl] : dual.adj[static_cast<std::size_t>(f)])
  {
    if (nbr < 0)
      continue;
    const int nc = (sameLvl != 0 && isFlipEdge(scan.mesh, scan.depth, f, nbr, scan.rimLevel)) ? -c : c;
    auto &col = color[static_cast<std::size_t>(nbr)];
    if (col == 0)
    {
      col = static_cast<signed char>(nc);
      q.push_back(nbr);
    }
    else if (col != nc)
      return false;
  }
  return true;
}

// Exact 2-colouring of the face dual for level L.
// Returns: +1 deep inside, -1 shoal inside, 0 no evidence, 2 contradiction/open merge.
int twoColorRingSide(const RingPocketScan &scan, const FaceDual &dual)
{
  std::vector<signed char> color(scan.mesh.faces.size(), 0);
  std::vector<int> q;
  seedPocketFaces(scan, color, q);
  bool sawDeep = false;
  bool sawShallow = false;
  for (std::size_t k = 0; k < q.size(); ++k)
  {
    const int f = q[k];
    if (const int ev = faceEvidenceForLevel(scan.mesh, scan.depth, f, scan.rimLevel); ev != 0)
    {
      (ev * color[static_cast<std::size_t>(f)] > 0 ? sawDeep : sawShallow) = true;
      continue; // stop at chart data; do not walk into unrelated parts of the chart
    }
    if (!propagateFaceColor(scan, dual, f, color, q))
      return 2;
  }
  return sawDeep && sawShallow ? 2 : (sawDeep ? 1 : (sawShallow ? -1 : 0));
}

int exteriorRingSide(const RingPocketScan &scan, const Star &star)
{
  bool sawShallower = false;
  bool sawDeeper = false;
  for (const int r : scan.ring)
  {
    star.around(r,
                [&](int u, double)
                {
                  if (scan.seen[static_cast<std::size_t>(u)] != 0)
                    return;
                  const double z = scan.depth[static_cast<std::size_t>(u)];
                  if (z < scan.rimLevel - 1e-9)
                    sawShallower = true;
                  else if (z > scan.rimLevel + 1e-9)
                    sawDeeper = true;
                });
  }
  return sawShallower == sawDeeper ? 0 : (sawShallower ? 1 : -1);
}

int ringSide(const RingPocketScan &scan, const Star &star, const FaceDual *dual)
{
  return dual != nullptr ? twoColorRingSide(scan, *dual) : exteriorRingSide(scan, star);
}

struct RampState
{
  double stepM = 0.1;
  std::vector<double> &depth;
  std::vector<double> &share;
  LimiterStats &stats;
};

// Multi-source Dijkstra from the ring vertices inward through the pocket's free vertices.
// Max distance falls on the discrete skeleton of the ring (Garbrecht & Martz 1997; Barnes et al. 2014).
double pocketRingDistances(const RingPocketScan &scan, const Star &star, std::vector<double> &dist)
{
  std::priority_queue<std::pair<double, int>, std::vector<std::pair<double, int>>, std::greater<>> pq;
  for (const int r : scan.ring)
    pq.emplace(dist[static_cast<std::size_t>(r)] = 0.0, r);
  double maxDist = 0.0;
  auto relax = [&](int i, double d, int u)
  {
    const auto ui = static_cast<std::size_t>(u);
    if (!isFree(scan.mesh, u) || scan.seen[ui] == 0)
      return;
    if (const double nd = d + distance(scan.mesh, i, u); nd < dist[ui])
    {
      maxDist = std::max(maxDist, dist[ui] = nd);
      pq.emplace(nd, u);
    }
  };
  while (!pq.empty())
  {
    const auto [d, i] = pq.top();
    pq.pop();
    if (d <= dist[static_cast<std::size_t>(i)])
      star.around(i, [&](int u, double) { relax(i, d, u); });
  }
  return maxDist;
}

// Largest chart contour depth strictly shallower than `level`, or -1 if none exists.
double nextShallowerChartLevel(const std::vector<double> &levels, double level)
{
  double best = -1.0;
  for (const double z : levels)
  {
    if (z < level - 1e-9)
      best = std::max(best, z);
  }
  return best;
}

int applyPocketRamp(const RingPocketScan &scan, const std::vector<double> &dist, double maxDist, RampState &ramp)
{
  int moved = 0;
  for (const int m : scan.q)
  {
    const auto idx = static_cast<std::size_t>(m);
    const double frac = maxDist > 0.0 ? std::min(1.0, dist[idx] / maxDist) : 0.0;
    const double target = scan.rimLevel + ramp.stepM * frac;
    if (ramp.depth[idx] > target || ramp.depth[idx] == scan.rimLevel)
    {
      ramp.depth[idx] = target;
      ramp.share[idx] = 0.0;
      ++moved;
    }
  }
  return moved;
}

int applyShoalRamp(const RingPocketScan &scan, const std::vector<double> &dist, double maxDist, double apexDepth,
                   RampState &ramp)
{
  int moved = 0;
  for (const int m : scan.q)
  {
    const auto idx = static_cast<std::size_t>(m);
    const double frac = maxDist > 0.0 ? std::min(1.0, dist[idx] / maxDist) : 0.0;
    ramp.depth[idx] = scan.rimLevel - (scan.rimLevel - apexDepth) * frac;
    ramp.share[idx] = 0.0;
    ++moved;
  }
  return moved;
}

bool collectClosedRingPocket(const LimiterMesh &mesh, const Star &star, const std::vector<double> &depth,
                             const UnchartedExtremum &e, RingPocketScan &scan)
{
  if (!e.inLine || mesh.closedLine.empty())
    return false;
  scan.rimLevel = depth[static_cast<std::size_t>(e.top)] - e.sign * e.excess;
  if (scan.rimLevel <= 0.0 || !seedClosedRingPocket(scan, e.members))
    return false;
  for (std::size_t k = 0; k < scan.q.size(); ++k)
  {
    bool ok = true;
    star.around(scan.q[k], [&](int u, double) { ok = ok && visitClosedRingNeighbour(scan, u); });
    if (!ok)
      return false;
  }
  return scan.sawClosedLine;
}

void rampDeepOrShoal(const RingPocketScan &scan, const Star &star, int side, RampState &ramp)
{
  std::vector<double> dist(ramp.depth.size(), std::numeric_limits<double>::infinity());
  const double maxDist = pocketRingDistances(scan, star, dist);
  if (side > 0)
  {
    if (const int moved = applyPocketRamp(scan, dist, maxDist, ramp); moved > 0)
    {
      ++ramp.stats.closedRingHollows;
      ramp.stats.closedRingNodes += moved;
    }
    return;
  }
  const double nextShallow = nextShallowerChartLevel(scan.mesh.chartLevels, scan.rimLevel);
  if (nextShallow < 0.0 || nextShallow + ramp.stepM >= scan.rimLevel - 1e-9)
  {
    ++ramp.stats.closedRingNoNextLevel;
    return;
  }
  if (const int moved = applyShoalRamp(scan, dist, maxDist, nextShallow + ramp.stepM, ramp); moved > 0)
  {
    ++ramp.stats.closedRingShoals;
    ramp.stats.closedRingShoalNodes += moved;
  }
}

void processOneClosedRing(const LimiterMesh &mesh, const Star &star, const FaceDual *dual, const UnchartedExtremum &e,
                          RampState &ramp)
{
  RingPocketScan scan{mesh, ramp.depth, 0.0, std::vector<char>(mesh.role.size(), 0), {}, {}, false};
  if (!collectClosedRingPocket(mesh, star, ramp.depth, e, scan))
    return;
  const int side = ringSide(scan, star, dual);
  if (side == 2 || side == 0)
  {
    ++(side == 2 ? ramp.stats.closedRingContradictions : ramp.stats.ambiguousClosedRings);
    return;
  }
  rampDeepOrShoal(scan, star, side, ramp);
}

// #270: inside the innermost closed isobath with no sounding, bed, or deeper/shallower contour:
// - deep ring (side > 0): ramp L -> L + 0.1 m toward its skeleton (S-57 UOC §5.3 SOMF=10)
// - shoal ring (side < 0): ramp L -> nextShallower + 0.1 m toward its skeleton (safe side)
// Side is determined by exact 2-colouring of the face dual when mesh.faces is provided.
void capClosedRingHollows(const LimiterMesh &mesh, const Star &star, RampState ramp)
{
  const std::optional<FaceDual> dual =
      !mesh.faces.empty() ? std::optional<FaceDual>(FaceDual(mesh, ramp.depth)) : std::nullopt;
  const FaceDual *dualPtr = dual ? &*dual : nullptr;
  for (const double sign : {1.0, -1.0})
  {
    for (const UnchartedExtremum &e : LevelSweep(mesh, star, ramp.depth, sign).run())
      processOneClosedRing(mesh, star, dualPtr, e, ramp);
  }
}

} // namespace

std::vector<UnchartedExtremum> unchartedExtrema(const LimiterMesh &mesh, const std::vector<double> &depth, double sign)
{
  return LevelSweep(mesh, Star(mesh), depth, sign).run();
}

LimiterStats limitUnchartedExtrema(const LimiterMesh &mesh, double tolerance, std::vector<double> &depth,
                                   const LimiterRun &run)
{
  const Star star(mesh);
  LimiterStats stats;
  std::vector<UnchartedExtremum> left = toLimitOnBothSides(mesh, star, depth, tolerance, stats);
  const std::vector<int> waters = watersOf(mesh, star, left);
  std::vector<double> spline = depth;
  std::vector<double> unbound = depth;
  Harmonic(star, waters, unbound).solve(0.01 * tolerance);
  std::vector<double> harmonic = unbound;
  if (run.bound)
    run.bound(harmonic);
  std::vector<double> share(depth.size(), 1.0);
  while (!left.empty() && stats.rounds < run.mostRounds &&
         (lowerShares(mesh, star, left, share) || yield(star, left, unbound, harmonic)))
  {
    ++stats.rounds;
    std::for_each(waters.begin(), waters.end(),
                  [&](int i) { at(depth, i) = mixed(at(harmonic, i), at(spline, i), at(share, i)); });
    left = toLimitOnBothSides(mesh, star, depth, tolerance, stats);
  }
  stats.outOfRounds = static_cast<int>(left.size());
  takeHarmonic(watersOf(mesh, star, left), harmonic, share, depth);
  if (run.limitClosedRingHollows)
    capClosedRingHollows(mesh, star, RampState{run.closedRingStepM, depth, share, stats});
  stats.movedNodes = static_cast<int>(std::count_if(share.begin(), share.end(), [](double v) { return v < 1.0; }));
  return stats;
}

} // namespace leadline
