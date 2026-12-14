#include "geomorph/merge_tree.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <utility>

#include "dcel_ops.h"

namespace leadline
{

namespace
{

// Process value: the sweep always processes in DESCENDING process value, so Deep floods deepest-first and
// Shallow (negated) floods shallowest-first. Persistence is a difference of process values = a depth range.
double processValue(double v, FloodPolarity p) { return p == FloodPolarity::Deep ? v : -v; }

// Union-find over faces (path-halving find). A face is a valid representative only once processed and still
// its own parent; per-branch metadata below is indexed by that representative face.
struct UnionFind
{
  std::vector<int> parent;
  int find(int x)
  {
    while (parent[static_cast<std::size_t>(x)] != x)
    {
      parent[static_cast<std::size_t>(x)] = parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
      x = parent[static_cast<std::size_t>(x)];
    }
    return x;
  }
};

// State of one active branch, kept at its union-find representative face.
struct Branch
{
  int seedFace = -1;
  double birth = 0.0;   // scalar at seedFace
  double birthPv = 0.0; // process value at seedFace = branch age (larger survives a merge)
  int deathFace = -1;   // current least-extreme member (defines the root branch's death)
  double minPv = 0.0;   // process value at deathFace
  std::vector<int> members;
};

// Faces sorted by (process value DESC, index ASC) — total order, so the sweep is deterministic.
std::vector<int> sweepOrder(const std::vector<double> &faceValue, FloodPolarity polarity)
{
  std::vector<int> order(faceValue.size());
  std::iota(order.begin(), order.end(), 0);
  std::sort(order.begin(), order.end(),
            [&](int a, int b)
            {
              const double pa = processValue(faceValue[static_cast<std::size_t>(a)], polarity);
              const double pb = processValue(faceValue[static_cast<std::size_t>(b)], polarity);
              return pa != pb ? pa > pb : a < b;
            });
  return order;
}

// Distinct union-find roots of the already-processed neighbours of face f (>=0 means real neighbour;
// walls/hull return -1, so a branch never crosses them). At most three, so linear de-dup is fine.
std::vector<int> neighborRoots(const Dcel &dcel, UnionFind &uf, const std::vector<bool> &processed, int f)
{
  std::vector<int> roots;
  for (int k = 0; k < 3; ++k)
  {
    const int g = neighborFace(dcel, 3 * f + k);
    if (g < 0 || !processed[static_cast<std::size_t>(g)])
    {
      continue;
    }
    const int r = uf.find(g);
    if (std::find(roots.begin(), roots.end(), r) == roots.end())
    {
      roots.push_back(r);
    }
  }
  return roots;
}

// Add face f (process value pv) to a branch; track the least-extreme member for the root branch's death.
void addMember(Branch &b, int f, double pv)
{
  b.members.push_back(f);
  if (pv < b.minPv)
  {
    b.minPv = pv;
    b.deathFace = f;
  }
}

// Oldest branch among roots survives the merge: max birthPv, ties by smaller seedFace (deterministic).
int pickSurvivor(const std::vector<Branch> &branch, const std::vector<int> &roots)
{
  int best = roots.front();
  for (const int r : roots)
  {
    const Branch &br = branch[static_cast<std::size_t>(r)];
    const Branch &bb = branch[static_cast<std::size_t>(best)];
    if (br.birthPv > bb.birthPv || (br.birthPv == bb.birthPv && br.seedFace < bb.seedFace))
    {
      best = r;
    }
  }
  return best;
}

// Emit a branch as a FloodFeature (moving out its members). saddleV/saddlePv define the death for a dying
// branch (the merge saddle); for the surviving root they are its own deathFace scalar / minPv.
FloodFeature makeFeature(Branch &b, double saddleV, double saddlePv, bool root)
{
  FloodFeature out;
  out.seedFace = b.seedFace;
  out.birth = b.birth;
  out.death = saddleV;
  out.persistence = b.birthPv - saddlePv;
  out.root = root;
  out.faces = std::move(b.members);
  return out;
}

// Sweep state, threaded through the per-face processing so the driver stays small.
struct SweepState
{
  UnionFind uf;
  std::vector<bool> processed;
  std::vector<Branch> branch;
  std::vector<FloodFeature> out;
};

void initState(SweepState &s, int n)
{
  s.uf.parent.resize(static_cast<std::size_t>(n));
  std::iota(s.uf.parent.begin(), s.uf.parent.end(), 0);
  s.processed.assign(static_cast<std::size_t>(n), false);
  s.branch.assign(static_cast<std::size_t>(n), Branch{});
}

// Flood one face f (scalar v, process value pv): start a branch, extend one, or merge several at a saddle.
void processFace(SweepState &s, const Dcel &dcel, int f, double v, double pv)
{
  s.processed[static_cast<std::size_t>(f)] = true;
  const std::vector<int> roots = neighborRoots(dcel, s.uf, s.processed, f);
  if (roots.empty())
  {
    s.branch[static_cast<std::size_t>(f)] = Branch{f, v, pv, f, pv, {f}};
    return;
  }
  const int survivor = pickSurvivor(s.branch, roots);
  for (const int r : roots)
  {
    if (r != survivor)
    {
      s.out.push_back(makeFeature(s.branch[static_cast<std::size_t>(r)], v, pv, false));
      s.uf.parent[static_cast<std::size_t>(r)] = survivor;
    }
  }
  s.uf.parent[static_cast<std::size_t>(f)] = survivor;
  addMember(s.branch[static_cast<std::size_t>(survivor)], f, pv);
}

// After the sweep, each union-find root that is still its own parent is a surviving (root) branch.
void emitRoots(SweepState &s, const std::vector<double> &faceValue)
{
  for (int f = 0; f < static_cast<int>(faceValue.size()); ++f)
  {
    if (s.processed[static_cast<std::size_t>(f)] && s.uf.find(f) == f)
    {
      Branch &b = s.branch[static_cast<std::size_t>(f)];
      s.out.push_back(makeFeature(b, faceValue[static_cast<std::size_t>(b.deathFace)], b.minPv, true));
    }
  }
}

} // namespace

std::vector<FloodFeature> floodMergeTree(const std::vector<double> &faceValue, const Dcel &dcel, FloodPolarity polarity)
{
  SweepState s;
  initState(s, static_cast<int>(faceValue.size()));
  for (const int f : sweepOrder(faceValue, polarity))
  {
    const double v = faceValue[static_cast<std::size_t>(f)];
    processFace(s, dcel, f, v, processValue(v, polarity));
  }
  emitRoots(s, faceValue);
  return std::move(s.out);
}

} // namespace leadline
