#include "geomorph/carve.h"

#include <algorithm>
#include <utility>

#include "cdt.h"
#include "dcel_ops.h"
#include "tin_build.h"

namespace leadline
{

namespace
{

// DEPARE bracket of source depth d by contour levels: [max level ≤ d, min level ≥ d].
// Returns upper bound (min level ≥ d) — ceiling, above which carved-target would leave
// bracket (12 m between 10/15 must not become > 15). If no level ≥ d — ceiling doesn't constrain.
double bracketCeil(double d, const std::vector<double> &sortedLevels)
{
  for (const double lv : sortedLevels)
  {
    if (lv >= d)
    {
      return lv;
    }
  }
  return d; // deeper than all contours: bracket open below, ceiling = depth itself
}

// Orient path source→outlet: source shallower (smaller depth), outlet deeper. Tie-break by
// vertex index for determinism (equal endpoint depths → smaller index = source).
std::vector<int> orientDescending(const std::vector<int> &verts, const std::vector<double> &depth)
{
  bool reverse = false;
  if (verts.size() >= 2)
  {
    const int a = verts.front();
    const int b = verts.back();
    const double za = depth[static_cast<std::size_t>(a)];
    const double zb = depth[static_cast<std::size_t>(b)];
    reverse = (zb < za) || (zb == za && b < a);
  }
  std::vector<int> out(verts.size());
  for (std::size_t i = 0; i < verts.size(); ++i)
  {
    out[i] = reverse ? verts[verts.size() - 1 - i] : verts[i];
  }
  return out;
}

// Is segment (u,v) already marked among constraints (in any endpoint order).
bool hasConstraint(const std::vector<ConstraintSegment> &cs, int u, int v)
{
  for (const ConstraintSegment &s : cs)
  {
    if ((s.u == u && s.v == v) || (s.u == v && s.v == u))
    {
      return true;
    }
  }
  return false;
}

// Does edge (u,v) exist in TIN as DCEL half-edge. Thalweg from traceNetwork goes along TIN edges,
// but check explicitly: mark constrained only real edge (non-adjacent endpoints would split CDT).
bool isTinEdge(const Dcel &dcel, int u, int v)
{
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(he)].origin == u && halfEdgeDest(dcel, he) == v)
    {
      return true;
    }
  }
  return false;
}

// Descending-chain profile of one line: running-max depth (source→outlet), clamp to bracket.
// Don't move source nodes — targetDepth informative (where Steiner insertion needed), origDepth exact.
CarvedChain buildChain(const std::vector<int> &ordered, const std::vector<double> &depth,
                       const std::vector<double> &sortedLevels, int &violations, int &bracketBad)
{
  CarvedChain chain;
  double runMax = -1e300; // monotone depth envelope (ANUDEM descending chain, §6.2)
  for (const int v : ordered)
  {
    const double d = depth[static_cast<std::size_t>(v)];
    double target = std::max(runMax, d); // monotone descent: target not shallower than previous
    const double ceil = bracketCeil(d, sortedLevels);
    if (target > ceil) // clamp to DEPARE-bracket: don't carry thalweg deeper than enclosing contour
    {
      target = ceil;
      ++bracketBad; // diagnostics: monotonicity bumped into bracket (target didn't reach runMax)
    }
    CarvePoint p;
    p.vertex = v;
    p.origDepth = d;
    p.targetDepth = target;
    p.violated = d < target; // source vertex shallower than envelope → false barrier (needs Steiner)
    if (p.violated)
    {
      ++violations;
    }
    runMax = std::max(runMax, target);
    chain.points.push_back(p);
  }
  return chain;
}

// Mark edges of ordered chain as constrained immutable break-edges (only real TIN edges,
// no duplicates). Don't introduce splitting of non-adjacent endpoints — protection from Steiner explosion (§6.7).
void markChainEdges(const Dcel &dcel, const std::vector<int> &ordered, CarveResult &res)
{
  for (std::size_t i = 0; i + 1 < ordered.size(); ++i)
  {
    const int u = ordered[i];
    const int v = ordered[i + 1];
    if (isTinEdge(dcel, u, v) && !hasConstraint(res.input.constraints, u, v))
    {
      res.input.constraints.push_back(ConstraintSegment{u, v, false});
      ++res.edgesMarked;
    }
  }
}

// Breach-around barrier NODE v: two Steiner points (s1 on edge prev→v, s2 on edge v→next)
// conduct descending chain prev→s1→s2→next, BYPASSING shallow node v (can't move it — ZERO dev).
// ANUDEM §6.4 steps 5–6: chain of inserted vertices, only it descends. On real (non-
// collinear) thalweg, segment s1–s2 doesn't touch v (checked via orient on bottom). Depth s1=s2=
// monotone envelope in bracket. midpoint integer (snap ≤1 cell, v2-relax DECISIONS).
struct BreachAround
{
  int prev = -1, bar = -1, next = -1; // thalweg nodes: source, barrier, outlet
  Point s1, s2;                       // Steiner on (prev,bar) and (bar,next)
  double depth = 0;                   // monotone descending-chain target in bracket (both Steiner)
};

// Barrier bypass plan: ordered channel chains + breach-around for their barriers, plus indices
// of inserted Steiner nodes (s1Id[k]/s2Id[k] for breaches[k]; -1 if breach skipped).
struct BreachPlan
{
  std::vector<std::vector<int>> orderedChains;
  std::vector<BreachAround> breaches;
  std::vector<int> s1Id, s2Id;
};

Point midpoint(const Point &a, const Point &b) { return Point{(a.x + b.x) / 2, (a.y + b.y) / 2}; }

// Collect breach-around for barrier NODES of chain (source vertex shallower than monotone envelope,
// clamp to bracket). Don't bypass chain endpoints (no prev/next). Deterministic (chain order).
void collectBreaches(const std::vector<int> &ordered, const std::vector<Point> &verts, const std::vector<double> &depth,
                     const std::vector<double> &sortedLevels, std::vector<BreachAround> &out)
{
  double runMax = -1e300;
  for (std::size_t i = 0; i < ordered.size(); ++i)
  {
    const int v = ordered[i];
    const double d = depth[static_cast<std::size_t>(v)];
    const double target = std::min(std::max(runMax, d), bracketCeil(d, sortedLevels));
    if (i > 0 && i + 1 < ordered.size() && d < target) // barrier at interior node → bypass
    {
      const std::size_t p = static_cast<std::size_t>(ordered[i - 1]);
      const std::size_t n = static_cast<std::size_t>(ordered[i + 1]);
      const std::size_t b = static_cast<std::size_t>(v);
      out.push_back(BreachAround{ordered[i - 1], v, ordered[i + 1], midpoint(verts[p], verts[b]),
                                 midpoint(verts[b], verts[n]), target});
    }
    runMax = std::max(runMax, target);
  }
}

// Add ONE breach-around (2 Steiner nodes + chain prev→s1→s2→next) to CdtInput in-place.
void pushBreach(CdtInput &io, const BreachAround &b, int &s1, int &s2)
{
  s1 = static_cast<int>(io.nodes.size());
  io.nodes.push_back(b.s1);
  io.depth.push_back(b.depth);
  io.wallNode.push_back(false);
  s2 = static_cast<int>(io.nodes.size());
  io.nodes.push_back(b.s2);
  io.depth.push_back(b.depth);
  io.wallNode.push_back(false);
  io.constraints.push_back(ConstraintSegment{b.prev, s1, false});
  io.constraints.push_back(ConstraintSegment{s1, s2, false});
  io.constraints.push_back(ConstraintSegment{s2, b.next, false});
}

// Apply breach-around incrementally: each breach added only if CDT rebuilds
// without crossing-constraint (s1–s2/chain doesn't cut contour or other thalweg). Otherwise breach
// SKIPPED — barrier remains (don't force over-carving, §6.7), plan.s1Id[k]=-1. Returns
// number of inserted Steiner vertices (2 per accepted breach).
int applyBreaches(const CdtInput &in, BreachPlan &plan, CdtInput &out)
{
  out = in;
  int inserted = 0;
  for (const BreachAround &b : plan.breaches)
  {
    CdtInput trial = out;
    int s1 = -1, s2 = -1;
    pushBreach(trial, b, s1, s2);
    bool ok = true;
    try
    {
      (void)delaunayConstrained(trial.nodes, trial.constraints);
    }
    catch (const std::exception &)
    {
      ok = false;
    }
    plan.s1Id.push_back(ok ? s1 : -1);
    plan.s2Id.push_back(ok ? s2 : -1);
    if (ok)
    {
      out = std::move(trial);
      inserted += 2;
    }
  }
  return inserted;
}

} // namespace

CarveResult carveThalwegs(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &network,
                          const CdtInput &in, const std::vector<double> &levels)
{
  CarveResult res;
  res.input = in;

  const std::vector<double> &depth = tin.depth; // depth-bearing TIN, aligned with vertices/nodes
  std::vector<double> sortedLevels = levels;
  std::sort(sortedLevels.begin(), sortedLevels.end());

  for (const SurfacePath &path : network)
  {
    if (!path.isChannel || path.vertices.size() < 2)
    {
      continue;
    }
    const std::vector<int> ordered = orientDescending(path.vertices, depth);
    res.chains.push_back(
        buildChain(ordered, depth, sortedLevels, res.monotonicityViolationsBefore, res.bracketViolations));
    markChainEdges(dcel, ordered, res);
  }

  // Don't move source nodes (ZERO tolerance) → monotonicity after == before. Honest accounting:
  // fixing violations requires Steiner insertion on thalweg (carveThalwegsSteiner below).
  res.monotonicityViolationsAfter = res.monotonicityViolationsBefore;
  return res;
}

namespace
{

// after-chain: barrier node bar replaced by bypass s1,s2 (matched by triple prev,bar,next).
// Skipped breach (s1Id==-1) leaves node bar in chain (barrier not eliminated, honestly).
std::vector<int> chainWithBreach(const std::vector<int> &ordered, const std::vector<BreachAround> &br,
                                 const std::vector<int> &s1Id, const std::vector<int> &s2Id)
{
  std::vector<int> out;
  for (std::size_t i = 0; i < ordered.size(); ++i)
  {
    int k = -1;
    for (std::size_t j = 0; j < br.size(); ++j)
    {
      if (br[j].bar == ordered[i] && i > 0 && i + 1 < ordered.size() && br[j].prev == ordered[i - 1] &&
          br[j].next == ordered[i + 1])
      {
        k = static_cast<int>(j);
      }
    }
    if (k >= 0 && s1Id[static_cast<std::size_t>(k)] >= 0)
    {
      out.push_back(s1Id[static_cast<std::size_t>(k)]);
      out.push_back(s2Id[static_cast<std::size_t>(k)]);
    }
    else
    {
      out.push_back(ordered[i]);
    }
  }
  return out;
}

// Orient network channels source→outlet and collect breach-around for their barrier nodes in plan.
void collectChainBreaches(const TinField &tin, const std::vector<SurfacePath> &network,
                          const std::vector<double> &sortedLevels, BreachPlan &plan)
{
  for (const SurfacePath &path : network)
  {
    if (!path.isChannel || path.vertices.size() < 2)
    {
      continue;
    }
    std::vector<int> ordered = orientDescending(path.vertices, tin.depth);
    collectBreaches(ordered, tin.ct.mesh.vertices, tin.depth, sortedLevels, plan.breaches);
    plan.orderedChains.push_back(std::move(ordered));
  }
}

// After pass: for each oriented chain, build profile with barrier bypass (s1,s2 instead of
// shallow node) and sum remaining monotonicity violations. Returns violationsAfter.
int buildAfterChains(const BreachPlan &plan, const std::vector<double> &depth, const std::vector<double> &sortedLevels,
                     std::vector<CarvedChain> &chainsAfter)
{
  int after = 0;
  int bracketBad = 0;
  for (const std::vector<int> &ordered : plan.orderedChains)
  {
    const std::vector<int> withB = chainWithBreach(ordered, plan.breaches, plan.s1Id, plan.s2Id);
    chainsAfter.push_back(buildChain(withB, depth, sortedLevels, after, bracketBad));
  }
  return after;
}

} // namespace

SteinerCarveResult carveThalwegsSteiner(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &network,
                                        const CdtInput &in, const std::vector<double> &levels)
{
  SteinerCarveResult res;
  std::vector<double> sortedLevels = levels;
  std::sort(sortedLevels.begin(), sortedLevels.end());

  const CarveResult diag = carveThalwegs(tin, dcel, network, in, levels);
  res.chainsBefore = diag.chains;
  res.violationsBefore = diag.monotonicityViolationsBefore;
  res.bracketViolations = diag.bracketViolations;

  // Surface depth is authoritative from tin.depth (before measures by it) — sync input
  // so after pass measures monotonicity by same source node depths (not in.depth).
  CdtInput synced = in;
  synced.depth = tin.depth;

  BreachPlan plan;
  collectChainBreaches(tin, network, sortedLevels, plan);

  // Rebuild TIN with breach-around nodes (public delaunayConstrained, don't touch core).
  // Breach giving crossing-constraint skipped (barrier remains — don't force over-carving).
  res.steinerInserted = applyBreaches(synced, plan, res.input);
  const ConstrainedTriangulation ct = delaunayConstrained(res.input.nodes, res.input.constraints);
  const TinField tin2 = buildTinField(ct, res.input.depth);
  res.input.nodes = tin2.ct.mesh.vertices; // snapshot of actual geometry (source nodes in place)

  res.violationsAfter = buildAfterChains(plan, res.input.depth, sortedLevels, res.chainsAfter);
  return res;
}

} // namespace leadline
