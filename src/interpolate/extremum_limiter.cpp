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

double distance(const LimiterMesh &mesh, int a, int b)
{
  const std::array<double, 2> &p = mesh.worldAt[static_cast<std::size_t>(a)];
  const std::array<double, 2> &q = mesh.worldAt[static_cast<std::size_t>(b)];
  return std::hypot(p[0] - q[0], p[1] - q[1]);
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
  const std::pair<int, int> e = std::minmax(shared[0], shared[1]); // values: minmax returns references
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

constexpr char kLeftAlone = 1; // the chart does not say what is inside
constexpr char kSettled = 2;

struct RampState
{
  double stepM = 0.1;
  std::vector<double> &depth;
  std::vector<char> &told; // by vertex: 0, or kLeftAlone or kSettled for a pocket looked at, each counted once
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
    ramp.depth[idx] = scan.rimLevel + ramp.stepM * frac;
    ++moved;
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
    for (const int i : scan.q)
      ramp.told[static_cast<std::size_t>(i)] = kLeftAlone;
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
  if (ramp.told[static_cast<std::size_t>(e.top)] != 0)
    return;
  RingPocketScan scan{mesh, ramp.depth, 0.0, std::vector<char>(mesh.role.size(), 0), {}, {}, false};
  if (!collectClosedRingPocket(mesh, star, ramp.depth, e, scan))
  {
    // Which lines shut a water in does not depend on the computed depths, so the answer is for good.
    for (const int i : e.members)
      ramp.told[static_cast<std::size_t>(i)] = kLeftAlone;
    return;
  }
  const int side = ringSide(scan, star, dual);
  for (const int i : scan.q)
    ramp.told[static_cast<std::size_t>(i)] = side == 1 || side == -1 ? kSettled : kLeftAlone;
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
void capClosedRingHollows(const LimiterMesh &mesh, const Star &star, const FaceDual *dual, RampState ramp)
{
  for (const double sign : {1.0, -1.0})
  {
    for (const UnchartedExtremum &e : LevelSweep(mesh, star, ramp.depth, sign).run())
      processOneClosedRing(mesh, star, dual, e, ramp);
  }
}

double rimOf(const std::vector<double> &depth, const UnchartedExtremum &e)
{
  return depth[static_cast<std::size_t>(e.top)] - e.sign * e.excess;
}

class Limiter
{
public:
  Limiter(const LimiterMesh &mesh, double tolerance, const LimiterRun &run, std::vector<double> &depth)
      : mesh_(mesh), star_(mesh), tolerance_(tolerance), run_(run), depth_(depth), spline_(depth), bounds_(run.bounds),
        told_(depth.size(), 0), contested_(depth.size(), 0)
  {
    if (run.limitClosedRingHollows && !mesh.faces.empty())
    {
      dual_.emplace(mesh, depth);
    }
    constexpr double kNone = std::numeric_limits<double>::infinity();
    bounds_.least.resize(depth.size(), -kNone);
    bounds_.most.resize(depth.size(), kNone);
    for (std::size_t i = 0; i < depth.size(); ++i)
    {
      if (!isFree(mesh, static_cast<int>(i)))
      {
        bounds_.least[i] = bounds_.most[i] = depth[i];
      }
    }
  }

  LimiterStats run()
  {
    bool solved = solve();
    std::vector<UnchartedExtremum> left = find();
    for (const UnchartedExtremum &e : left)
    {
      ++(e.sign > 0.0 ? stats_.hollows : stats_.humps);
    }
    while (!left.empty() && solved && stats_.rounds < run_.mostRounds && bind(left))
    {
      ++stats_.rounds;
      solved = solve();
      left = solved ? find() : std::move(left);
    }
    stats_.outOfRounds = run_.solve ? static_cast<int>(left.size()) : 0;
    cut(std::move(left));
    tellDecided();
    return stats_;
  }

private:
  void tellDecided()
  {
    stats_.decided.assign(depth_.size(), 0);
    for (std::size_t i = 0; i < depth_.size(); ++i)
    {
      const bool moved = std::abs(depth_[i] - spline_[i]) > tolerance_;
      stats_.movedNodes += moved ? 1 : 0;
      stats_.decided[i] = moved || told_[i] == kSettled ? 1 : 0;
    }
  }

  bool solve()
  {
    const bool solved = run_.solve && run_.solve(bounds_, depth_);
    stats_.failedSolves += run_.solve && !solved ? 1 : 0;
    return solved;
  }

  // The pockets of #270 get their depths here, for good.
  std::vector<UnchartedExtremum> find()
  {
    if (run_.limitClosedRingHollows)
    {
      const std::vector<char> before = told_;
      capClosedRingHollows(mesh_, star_, dual_ ? &*dual_ : nullptr,
                           RampState{run_.closedRingStepM, depth_, told_, stats_});
      for (std::size_t i = 0; i < depth_.size(); ++i)
      {
        if (told_[i] == kSettled && before[i] != kSettled)
        {
          const double lo = bounds_.least[i];
          const double hi = std::max(lo, bounds_.most[i]);
          const double clamped = std::clamp(depth_[i], lo, hi);
          depth_[i] = clamped;
          bounds_.least[i] = bounds_.most[i] = clamped;
        }
      }
    }
    return pastCaps();
  }

  // Where vertex `m` of an extremum has to end: at the rim. Behind a charted line the chart says that the bottom goes
  // on, not how far or on which side, so there it is where the spline was, if that is past the rim: the bounds of one
  // place make the spline swing the other way in the next.
  [[nodiscard]] double capOf(const UnchartedExtremum &e, double rim, int m) const
  {
    const double was = spline_[static_cast<std::size_t>(m)];
    return e.inLine && e.sign * (was - rim) > 0.0 ? was : rim;
  }

  // Extrema on both sides, each with only those of its vertices that are past their caps by more than the tolerance.
  [[nodiscard]] std::vector<UnchartedExtremum> pastCaps()
  {
    std::vector<UnchartedExtremum> out;
    stats_.leftBehindLines = 0;
    for (const double sign : {1.0, -1.0})
    {
      for (UnchartedExtremum &e : LevelSweep(mesh_, star_, depth_, sign).run())
      {
        const bool contested = e.inLine && std::any_of(e.members.begin(), e.members.end(), [&](int m)
                                                       { return contested_[static_cast<std::size_t>(m)] != 0; });
        const double rim = rimOf(depth_, e);
        const auto fine = [&](int m)
        {
          const auto i = static_cast<std::size_t>(m);
          return told_[i] == kSettled || sign * (depth_[i] - capOf(e, rim, m)) <= tolerance_;
        };
        e.members.erase(std::remove_if(e.members.begin(), e.members.end(), fine), e.members.end());
        stats_.leftBehindLines += contested && !e.members.empty() ? 1 : 0;
        if (!contested && !e.members.empty())
        {
          out.push_back(std::move(e));
        }
      }
    }
    return out;
  }

  // Makes the caps bounds. False if they are that already.
  bool bind(const std::vector<UnchartedExtremum> &all)
  {
    bool changed = false;
    for (const UnchartedExtremum &e : all)
    {
      const double rim = rimOf(depth_, e);
      std::vector<double> &near = e.sign > 0.0 ? bounds_.most : bounds_.least;
      std::vector<double> &far = e.sign > 0.0 ? bounds_.least : bounds_.most;
      for (const int m : e.members)
      {
        const auto i = static_cast<std::size_t>(m);
        const double cap = capOf(e, rim, m);
        if (e.sign * (near[i] - cap) > 0.0)
        {
          near[i] = cap;
          changed = true;
        }
        if (e.sign * (far[i] - cap) > 0.0)
        {
          far[i] = cap; // yields no more than it has to
          contested_[i] = e.inLine ? contested_[i] : 1;
        }
      }
    }
    return changed;
  }

  // A cut hollow is level with its rim, so a cut makes no new extremum of its own; hollows and humps that lie in one
  // another take more than one.
  void cut(std::vector<UnchartedExtremum> left)
  {
    for (std::size_t k = 0; !left.empty() && k < depth_.size(); ++k)
    {
      for (const UnchartedExtremum &e : left)
      {
        const double rim = rimOf(depth_, e);
        for (const int m : e.members)
        {
          depth_[static_cast<std::size_t>(m)] = capOf(e, rim, m);
          contested_[static_cast<std::size_t>(m)] = 1;
        }
      }
      left = pastCaps();
    }
  }

  const LimiterMesh &mesh_;
  Star star_;
  double tolerance_;
  const LimiterRun &run_;
  std::vector<double> &depth_;
  std::vector<double> spline_;
  LimiterBounds bounds_;
  std::vector<char> told_;
  std::vector<char> contested_;  // the rim of an extremum in open water goes before the spline behind a line
  std::optional<FaceDual> dual_; // the depths of lines are all it reads
  LimiterStats stats_;
};

} // namespace

std::vector<UnchartedExtremum> unchartedExtrema(const LimiterMesh &mesh, const std::vector<double> &depth, double sign)
{
  return LevelSweep(mesh, Star(mesh), depth, sign).run();
}

LimiterStats limitUnchartedExtrema(const LimiterMesh &mesh, double tolerance, std::vector<double> &depth,
                                   const LimiterRun &run)
{
  return Limiter(mesh, tolerance, run, depth).run();
}

} // namespace leadline
