// UPSCALE LAB (117): bake the Stage-4 geomorph surface INTO the TIN via the production Steiner
// placement (upscaleRefineParams — same points as the viewer's upscale phase), rewriting Steiner z
// from geomorphDepthAt, and measure per-region RMSE vs dense held-out truth for every variant PLUS
// the wrinkle eye (surfaceDiagnostics). Physical frame (author, 2026-07-06): the real seabed has NO
// wrinkles — a C0 jump across a FREE edge of the raw per-face aniso field is OUR artifact; folds are
// physical only at quay walls. A conforming P1 rebuild over baked Steiner z removes free-edge C0
// jumps BY CONSTRUCTION; this lab answers with numbers whether that smoothing pays, and where.
// Variants:
//   base  — original sparse mesh (sanity: table must reproduce tools/headline_gate);
//   p1    — +N Steiner, z = P1 baryDepth (production today: densify only, surface ~unchanged);
//   bake  — same N points, z = geomorphDepthAt of the ORIGINAL mesh (coarse field frozen in — cp1
//           finding: LOSES; kept as the negative control);
//   clamp — bake, clamped to the containing ORIGINAL face's corner bracket (chart-conservative);
//   bake2 — TWO-GENERATION, equal total budget: gen1 = N/2 Steiner z=P1 (densify → field improves),
//           gen2 = N/2 NEW points placed on the gen1 mesh, z = gen1 mesh's OWN field (clamped).
//           NOTE the cp2 identity trap: sampling a field AT ITS OWN NODES returns nodal z exactly
//           (consistency), so "rebase existing points from their own field" is a no-op — the field
//           must be sampled at points that are NOT yet nodes, hence the second generation.
// argv[1] — TOTAL Steiner point budget (default = production 600).
// stderr: human tables. Deterministic. Logic C++; no plotting here.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/feature_support.h"
#include "geomorph/flat_correct.h"
#include "geomorph/thalweg.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "seabed.h"
#include "stage4.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/error_metrics.h"
#include "validate/surface_diag.h"
#include "validate/upscale_audit.h"

using namespace leadline;

namespace
{

const char *kRegionName[4] = {"channel", "bank", "slope", "wall"};

// Global row from per-region final stats: recombine via sumSq = rmse^2 * n.
double globalRmse(const std::array<ErrorStats, 4> &s)
{
  double sumSq = 0.0;
  int n = 0;
  for (const ErrorStats &e : s)
  {
    sumSq += e.rmse * e.rmse * e.n;
    n += e.n;
  }
  return n > 0 ? std::sqrt(sumSq / n) : 0.0;
}

void printRow(const char *name, const ErrorStats &nv, const ErrorStats &gm)
{
  const double red = nv.rmse > 0.0 ? (nv.rmse - gm.rmse) / nv.rmse * 100.0 : 0.0;
  std::fprintf(stderr, "%-9s %7d %10.4f %10.4f %+10.2f\n", name, nv.n, nv.rmse, gm.rmse, red);
}

void printTable(const char *tag, const RegionalSurfaceError &e)
{
  std::fprintf(stderr, "[%s] %-7s %7s %10s %10s %10s\n", tag, "region", "n", "rmse_naive", "rmse_geo", "reduct%");
  for (std::size_t r = 0; r < 4; ++r)
  {
    printRow(kRegionName[r], e.naive[r], e.geomorph[r]);
  }
  int n = 0;
  for (const ErrorStats &s : e.naive)
  {
    n += s.n;
  }
  printRow("global", ErrorStats{globalRmse(e.naive), 0.0, 0.0, n}, ErrorStats{globalRmse(e.geomorph), 0.0, 0.0, n});
}

void printWrinkles(const char *tag, const SurfaceDiag &sd)
{
  std::fprintf(stderr,
               "[%s] wrinkles: geoBadFolds=%d (worst %.3f m) okFolds=%d wallFolds=%d (worst jump %.2f m) "
               "naiveBadFolds=%d measured=%d/%d edges\n",
               tag, sd.geomorphBadFolds, sd.worstGeomorphBadFold, sd.geomorphOkFolds, sd.wallFaultFolds,
               sd.worstWallJump, sd.naiveBadFolds, sd.measuredEdges, sd.interiorEdges);
  std::fprintf(stderr, "[%s] freeDihedral deg: geo mean/worst %.2f/%.2f  naive mean %.2f  slivers %d/%d faces\n", tag,
               sd.geomorphFreeDihedralMeanDeg, sd.geomorphFreeDihedralWorstDeg, sd.naiveFreeDihedralMeanDeg, sd.slivers,
               sd.faces);
}

// Eye upgrade (cp1 finding): on the sparse base mesh the wall z-double can be UNRESOLVED (no
// non-wall 1-ring neighbor on a side) — the stage-4 wall surface then silently equals naive and
// the 5 m fault is invisible to BOTH the RMSE table and the fold eye. Count it explicitly.
void printWallResolution(const char *tag, const Stage4Mesh &m, const WallField &w)
{
  std::vector<char> isWall(m.tin.ct.mesh.vertices.size(), 0);
  for (const HalfEdge &e : m.dcel.halfEdges)
  {
    if (e.wall)
    {
      isWall[static_cast<std::size_t>(e.origin)] = 1;
    }
  }
  int wallNodes = 0;
  int resolved = 0;
  double ampSum = 0.0;
  double ampMax = 0.0;
  for (std::size_t v = 0; v < isWall.size(); ++v)
  {
    wallNodes += isWall[v] ? 1 : 0;
    if (!isWall[v] || w.ref[v] < 0)
    {
      continue;
    }
    ++resolved;
    // Amplitude of the modeled fault at this node: resolved-but-degenerate (posZ≈negZ) means the
    // wall is formally two-sided yet flat — as invisible as unresolved (cp2 finding).
    const double amp =
        std::fabs(w.posZ[static_cast<std::size_t>(w.ref[v])] - w.negZ[static_cast<std::size_t>(w.ref[v])]);
    ampSum += amp;
    ampMax = std::max(ampMax, amp);
  }
  std::fprintf(stderr, "[%s] wall z-double: resolved %d/%d wall nodes, |posZ-negZ| mean %.2f max %.2f m\n", tag,
               resolved, wallNodes, resolved > 0 ? ampSum / resolved : 0.0, ampMax);
}

// Table + wrinkle eye + wall-resolution for one variant mesh (wf must belong to m).
void reportVariant(const char *tag, const Stage4Mesh &m, const WallField &w, const TruthField &truth)
{
  printTable(tag, regionalSurfaceError(m, w, truth, 1));
  printWrinkles(tag, surfaceDiagnostics(m, w, 5.0, 0.05));
  printWallResolution(tag, m, w);
  std::fprintf(stderr, "\n");
}

struct BakeStats
{
  int rebased = 0;          // Steiner nodes rewritten
  int faceBracketExits = 0; // z_geo outside the containing face's corner bracket
  double maxShift = 0.0;    // max |z_geo - z_before|, m
};

// Which Stage-4 field the Steiner z is sampled from, and whether to clamp to the containing
// face's corner bracket (conservative chart-consistency guard). nOrig = original node count —
// only appended nodes [nOrig..) are rewritten (originals-exact holds structurally).
struct BakeSpec
{
  const Stage4Mesh &sampleMesh;
  const WallField &wf;
  std::size_t nOrig;
  bool clampToFace;
};

CdtInput bakeSteinerZ(const BakeSpec &spec, CdtInput refined, BakeStats &bs)
{
  int hint = 0;
  for (std::size_t i = spec.nOrig; i < refined.nodes.size(); ++i)
  {
    const int f = locateFace(spec.sampleMesh.dcel, refined.nodes[i], hint);
    if (f < 0)
    {
      continue; // Steiner points are strictly inside the hull — not expected
    }
    hint = f;
    double z = geomorphDepthAt(spec.sampleMesh, spec.wf, f, refined.nodes[i]);
    const std::array<double, 3> d = faceDepths(spec.sampleMesh.tin, f);
    const double lo = std::min({d[0], d[1], d[2]});
    const double hi = std::max({d[0], d[1], d[2]});
    bs.faceBracketExits += (z < lo || z > hi) ? 1 : 0;
    z = spec.clampToFace ? std::clamp(z, lo, hi) : z;
    bs.maxShift = std::max(bs.maxShift, std::fabs(z - refined.depth[i]));
    refined.depth[i] = z;
    ++bs.rebased;
  }
  return refined;
}

// Mirrors refine.cpp's file-local strictlyInside (exact orient2d, CCW face) — candidate for
// exporting from refine.h if experiment B graduates from the lab.
bool strictlyInsideFace(const TinField &tin, int face, const Point &q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  return orient2d(a, b, q) > 0 && orient2d(b, c, q) > 0 && orient2d(c, a, q) > 0;
}

// Experiment B (117): Steiner points ALONG the persistent channel/ridge network (#108) instead of
// largest-face centroids — geomorph-principled placement: thalwegs/crests are exactly where P1
// between contours builds false terraces. z = P1 of the containing face (placement isolated from
// z policy). The network adds NO constrained edges (constraints stay chart features only). Points
// not strictly inside their container face are skipped (a node exactly ON a constrained contour
// edge would degrade the CDT); subsampling to budget is deterministic (fixed stride), and both
// skips and subsampling are LOGGED — no silent caps.
// baseIn + ALL usable network points appended (z = P1, no constraints added). baseIn must be the
// CdtInput ALIGNED with mesh.tin (chart-pure: alignedChartInput; refined mesh: its own refine
// output — see the precondition in upscale_audit.h). Logs path/skip counts — no silent caps.
CdtInput buildNetworkInput(const char *tag, const Stage4Mesh &mesh, const CdtInput &baseIn, double minPersistence,
                           int *insertedOut)
{
  const std::vector<SurfacePath> net = persistentNetwork(mesh.tin, mesh.dcel, minPersistence);
  const std::vector<SmoothPath> smooth = smoothNetwork(mesh.tin, mesh.dcel, net);
  CdtInput in = baseIn;
  std::set<std::pair<std::int64_t, std::int64_t>> taken;
  for (const Point &p : in.nodes)
  {
    taken.insert({p.x, p.y});
  }
  int inserted = 0;
  int skipped = 0;
  for (const SmoothPath &sp : smooth)
  {
    for (std::size_t k = 0; k < sp.pts.size(); ++k)
    {
      const Point q = sp.pts[k];
      if (taken.count({q.x, q.y}) != 0 || !strictlyInsideFace(mesh.tin, sp.face[k], q))
      {
        ++skipped;
        continue;
      }
      taken.insert({q.x, q.y});
      in.nodes.push_back(q);
      in.depth.push_back(baryDepth(mesh.tin, sp.face[k], q));
      ++inserted;
    }
  }
  std::fprintf(stderr, "[%s] paths=%zu inserted=%d skipped(dup/on-edge)=%d (minPers %.2f)\n", tag, net.size(), inserted,
               skipped, minPersistence);
  *insertedOut = inserted;
  return in;
}

// net    — network points only (however many the network yields; typically FAR below budget);
// net+p1 — network first, then the production greedy largest-face refine spends the REST of the
//          budget on the network-seeded mesh (geomorph-first, generic-fill hybrid).
void reportNetworkVariants(const Stage4Mesh &mesh, const TruthField &truth, int budget, double minPersistence)
{
  int fromNet = 0;
  const CdtInput netIn = buildNetworkInput("net", mesh, alignedChartInput(mesh), minPersistence, &fromNet);
  const Stage4Mesh netMesh = buildMeshFromCdtInput(netIn, mesh.quant, mesh.chart);
  const WallField netWf = buildWallField(netMesh.dcel, netMesh.tin);
  reportVariant("net", netMesh, netWf, truth);

  RefineParams rp = upscaleRefineParams();
  rp.maxIterations = budget > fromNet ? budget - fromNet : 0;
  const RefineResult fill = refine(netMesh.tin, netIn, rp);
  std::fprintf(stderr, "[net+p1] fill inserted=%d (network %d + fill = %d total)\n", fill.stats.inserted, fromNet,
               fromNet + fill.stats.inserted);
  const Stage4Mesh m = buildMeshFromCdtInput(fill.input, mesh.quant, mesh.chart);
  const WallField w = buildWallField(m.dcel, m.tin);
  reportVariant("net+p1", m, w, truth);
}

void reportBaked(const char *tag, const BakeSpec &spec, const CdtInput &refined, const Stage4Mesh &origMesh,
                 const TruthField &truth)
{
  BakeStats bs;
  const CdtInput baked = bakeSteinerZ(spec, refined, bs);
  std::fprintf(stderr, "[%s] bake: rebased=%d faceBracketExits=%d maxShift=%.3f m\n", tag, bs.rebased,
               bs.faceBracketExits, bs.maxShift);
  const Stage4Mesh m = buildMeshFromCdtInput(baked, origMesh.quant, origMesh.chart);
  const WallField w = buildWallField(m.dcel, m.tin);
  reportVariant(tag, m, w, truth);
}

// --- Single-point dig mode (117 part 2, author steer): why does ONE geomorph point not land on
// the source relief? For typed spots and (aggregated) for every truth node: z_p1 (plain P1),
// z_geo (what insertion would use), z_truth (the source DEM), gap = truth − p1, closure =
// (geo − p1)/gap, plus the formula internals from anisoEstimateTrace — which of the four
// suspects eats the correction: coherence≈0, k-ring clamp, failed/flat quadratic fit, or blend.

// Truth grid node nearest to (wx,wy); assumes x0=y0=0 (the lab's 401² spec).
struct GridIdx
{
  int i;
  int j;
};

GridIdx nearestNode(const TruthField &t, double wx, double wy)
{
  return GridIdx{static_cast<int>(std::lround(wx / t.dx())), static_cast<int>(std::lround(wy / t.dy()))};
}

bool faceOnWallPath(const Stage4Mesh &m, const WallField &w, int face)
{
  const Triangle &t = m.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  return w.ref[static_cast<std::size_t>(t.a)] >= 0 || w.ref[static_cast<std::size_t>(t.b)] >= 0 ||
         w.ref[static_cast<std::size_t>(t.c)] >= 0;
}

void printCornerTrace(const CornerTrace &c, double naive)
{
  if (c.coh == 0.0)
  {
    std::fprintf(stderr, "  corner v=%-5d w=%.2f coh=0        -> contributes NOTHING (no direction read)\n", c.vertex,
                 c.baryW);
    return;
  }
  if (!c.haveMls)
  {
    std::fprintf(stderr, "  corner v=%-5d w=%.2f coh=%.2f ring=%-3d -> fit FAILED (degenerate stencil)\n", c.vertex,
                 c.baryW, c.coh, c.ringNodes);
    return;
  }
  const bool cut = c.mlsRaw < c.ringLo || c.mlsRaw > c.ringHi;
  std::fprintf(
      stderr,
      "  corner v=%-5d w=%.2f coh=%.2f ring=%-3d range=[%6.2f,%6.2f] fit=%7.2f%s -> wants %+6.2f, adds %+6.3f\n",
      c.vertex, c.baryW, c.coh, c.ringNodes, c.ringLo, c.ringHi, c.mlsRaw, cut ? " CLAMPED" : "        ",
      c.mlsClamped - naive, c.contribution);
}

// The chart's own honest depth envelope around z (counterfactual clamp, 117 part 2): between two
// source isobath levels everything inside the interval is allowed; inside the deepest closed
// contour the chart itself guarantees depth < next standard level (a deeper isobath would have
// been drawn) — bounded headroom instead of the k-ring's hard ceiling, and no unbounded blowups.
// A small epsilon treats "sitting exactly on a level" as bordering BOTH neighbor intervals.
std::pair<double, double> chartBracket(const std::vector<double> &levels, double z)
{
  double lo = 0.0; // datum: nothing shallower than chart zero in this scene
  double hi = levels.empty()
                  ? z
                  : levels.back() + (levels.size() > 1 ? levels.back() - levels[levels.size() - 2] : levels.back());
  for (const double lv : levels) // levels sorted ascending (chartLevelsUnique)
  {
    if (lv <= z - 0.01)
    {
      lo = std::max(lo, lv);
    }
    if (lv >= z + 0.01)
    {
      hi = std::min(hi, lv);
    }
  }
  return {lo, hi};
}

// Replay the SAME per-corner corrections from a trace with a different clamp range — the
// counterfactual estimate without touching the production estimator. lo>hi disables clamping.
double replayWithClamp(const AnisoTrace &tr, double lo, double hi)
{
  double corr = 0.0;
  for (const CornerTrace &c : tr.corner)
  {
    if (c.coh == 0.0 || !c.haveMls)
    {
      continue;
    }
    const double clamped = lo <= hi ? std::min(hi, std::max(lo, c.mlsRaw)) : c.mlsRaw;
    corr += c.baryW * c.coh * (clamped - tr.naive);
  }
  return tr.naive + corr;
}

struct SpotDef
{
  const char *name;
  double wx;
  double wy;
};

// --- 091 spike: Hormann-Spinello-Schroeder 2003 shortest-distance profile interpolation
// (data/refs/Hormann-Spinello-Schroeder-2003_*.pdf, read 2026-07-11). For p in the strip [l1,l2]:
// d_i = Euclidean nearest distance to the bounding isobath (eq. 3); LINEAR height by eq. 2; C1 by
// the monotone rational Hermite of Gregory-Delbourgo (eq. 4) with contour slopes from eq. 5
// (average of one-sided linear slopes toward the NEXT rungs; one-sided at ladder ends). Interior
// slopes use the closest-point assignment, NOT the paper's Laplace refinement — this is an
// accuracy replay; Laplace fixes C0 cracks at medial axes, not strip-interior values.

struct LevelLines
{
  std::vector<double> levels; // ladder, ascending
  std::vector<std::vector<ContourLine>> byLevel;
};

LevelLines buildLevelLines(const SparseChart &chart)
{
  LevelLines out;
  const ContourGraph g = buildContourGraph(chart);
  out.levels = g.levels;
  out.byLevel.resize(g.levels.size());
  for (const ContourLine &l : g.lines)
  {
    for (std::size_t i = 0; i < g.levels.size(); ++i)
    {
      if (l.level == g.levels[i])
      {
        out.byLevel[i].push_back(l);
      }
    }
  }
  return out;
}

int levelIndex(const LevelLines &ll, double level)
{
  for (std::size_t i = 0; i < ll.levels.size(); ++i)
  {
    if (ll.levels[i] == level)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

bool distToRung(const LevelLines &ll, int i, const std::array<double, 2> &p, double &d, std::array<double, 2> &q)
{
  if (i < 0 || i >= static_cast<int>(ll.byLevel.size()) || ll.byLevel[static_cast<std::size_t>(i)].empty())
  {
    return false;
  }
  if (!nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i)], p, q))
  {
    return false;
  }
  d = std::hypot(q[0] - p[0], q[1] - p[1]);
  return true;
}

// Slope of the surface AT a bounding contour, evaluated at its nearest point q (eq. 5): the level
// gap between the NEXT rungs over the sum of distances to them; one-sided at ladder ends.
double contourSlope(const LevelLines &ll, int idx, const std::array<double, 2> &q)
{
  double dUp = 0.0;
  double dDn = 0.0;
  std::array<double, 2> tmp{};
  const bool haveUp = distToRung(ll, idx - 1, q, dUp, tmp);
  const bool haveDn = distToRung(ll, idx + 1, q, dDn, tmp);
  if (haveUp && haveDn && dUp + dDn > 0.0)
  {
    return (ll.levels[static_cast<std::size_t>(idx + 1)] - ll.levels[static_cast<std::size_t>(idx - 1)]) / (dUp + dDn);
  }
  if (haveDn && dDn > 0.0)
  {
    return (ll.levels[static_cast<std::size_t>(idx + 1)] - ll.levels[static_cast<std::size_t>(idx)]) / dDn;
  }
  if (haveUp && dUp > 0.0)
  {
    return (ll.levels[static_cast<std::size_t>(idx)] - ll.levels[static_cast<std::size_t>(idx - 1)]) / dUp;
  }
  return 0.0;
}

struct HormannSample
{
  bool ok = false;
  double lin = 0.0;
  double c1 = 0.0;
};

HormannSample hormannAt(const LevelLines &ll, const std::array<double, 2> &p, double l1, double l2)
{
  HormannSample out;
  const int i1 = levelIndex(ll, l1);
  const int i2 = levelIndex(ll, l2);
  double d1 = 0.0;
  double d2 = 0.0;
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  if (i1 < 0 || i2 < 0 || !distToRung(ll, i1, p, d1, q1) || !distToRung(ll, i2, p, d2, q2) || d1 + d2 <= 0.0)
  {
    return out; // strip not bounded by two ladder rungs (datum/headroom side) — case-2/edge, skip
  }
  out.lin = (l2 * d1 + d2 * l1) / (d1 + d2);
  const double t1 = contourSlope(ll, i1, q1) * (d1 + d2) / (l2 - l1);
  const double t2 = contourSlope(ll, i2, q2) * (d1 + d2) / (l2 - l1);
  const double u1 = d1 + t1 * d2;
  const double u2 = d2 + t2 * d1;
  const double den = d1 * u1 + u2 * d2;
  out.c1 = den > 0.0 ? (l2 * d1 * u1 + u2 * d2 * l1) / den : out.lin;
  out.ok = true;
  return out;
}

// Read-only bundle for the dig mode (keeps per-spot signatures within the arg budget).
struct DigCtx
{
  const Stage4Mesh &m;
  const WallField &w;
  const TruthField &t;
  const std::vector<double> &levels;
  const LevelLines &ll; // 091 profile replay
};

void printSpot(const SpotDef &s, const DigCtx &ctx, int &hint)
{
  const GridIdx g = nearestNode(ctx.t, s.wx, s.wy);
  const double wx = ctx.t.worldX(g.i);
  const double wy = ctx.t.worldY(g.j);
  const Point q = ctx.m.quant.toGrid(wx, wy);
  const int f = locateFace(ctx.m.dcel, q, hint);
  if (f < 0)
  {
    std::fprintf(stderr, "--- %s (%.1f,%.1f): OUTSIDE HULL\n", s.name, wx, wy);
    return;
  }
  hint = f;
  const double zTruth = ctx.t.at(g.i, g.j);
  const double zGeo = geomorphDepthAt(ctx.m, ctx.w, f, q);
  const AnisoTrace tr = anisoEstimateTrace(ctx.m.tin, ctx.m.dcel, ctx.m.af, f, q);
  const double gap = zTruth - tr.naive;
  const char *reg = kRegionName[static_cast<std::size_t>(regionOf(SeabedParams{}, wx, wy))];
  std::fprintf(stderr, "--- %s (%.1f,%.1f) region=%s%s\n", s.name, wx, wy, reg,
               faceOnWallPath(ctx.m, ctx.w, f) ? " [WALL PATH: wallBaryDepth, trace below is the aniso view]" : "");
  if (std::fabs(gap) > 0.05)
  {
    std::fprintf(stderr, "  plain=%.3f geomorph=%.3f TRUTH=%.3f | gap=%+.3f closure=%.1f%%\n", tr.naive, zGeo, zTruth,
                 gap, (zGeo - tr.naive) / gap * 100.0);
    const std::pair<double, double> br = chartBracket(ctx.levels, tr.naive);
    const double zChart = replayWithClamp(tr, br.first, br.second);
    const double zFree = replayWithClamp(tr, 1.0, 0.0);
    std::fprintf(stderr, "  replay: chart-bracket [%.1f,%.1f] -> %.3f (closure %.1f%%) | unclamped -> %.3f\n", br.first,
                 br.second, zChart, (zChart - tr.naive) / gap * 100.0, zFree);
  }
  else
  {
    std::fprintf(stderr, "  plain=%.3f geomorph=%.3f TRUTH=%.3f | gap=%+.3f closure=n/a (gap<5cm)\n", tr.naive, zGeo,
                 zTruth, gap);
  }
  for (const CornerTrace &c : tr.corner)
  {
    printCornerTrace(c, tr.naive);
  }
}

// Per-region aggregate over every 2nd truth node: where does the correction die? (117: "данных
// много — проверь"). closure median/shares + the four suspects' frequencies.
struct CloseAcc
{
  std::vector<double> closures;
  double sumAbsErr = 0.0; // |estimate − truth| accumulators: blowup detector for the no-clamp replay
  double maxAbsErr = 0.0;
  int clamped = 0;     // some corner's fit was cut by its k-ring range
  int lowCoh = 0;      // blended coherence < 0.1 (correction structurally ~zero)
  int unreachable = 0; // truth outside EVERY corner's k-ring range (clamp forbids landing)
  int wallPath = 0;    // face on wallBaryDepth path (not the aniso formula)
};

void accClosure(double naive, double estimate, double zTruth, CloseAcc &a)
{
  a.closures.push_back((estimate - naive) / (zTruth - naive));
  const double e = std::fabs(estimate - zTruth);
  a.sumAbsErr += e;
  a.maxAbsErr = std::max(a.maxAbsErr, e);
}

void accSuspects(const AnisoTrace &tr, double zTruth, CloseAcc &a)
{
  double cohW = 0.0;
  bool anyCut = false;
  bool reachable = false;
  for (const CornerTrace &c : tr.corner)
  {
    cohW += c.baryW * c.coh;
    anyCut = anyCut || (c.haveMls && (c.mlsRaw < c.ringLo || c.mlsRaw > c.ringHi));
    reachable = reachable || (c.haveMls && zTruth >= c.ringLo && zTruth <= c.ringHi);
  }
  a.clamped += anyCut ? 1 : 0;
  a.lowCoh += cohW < 0.1 ? 1 : 0;
  a.unreachable += reachable ? 0 : 1;
}

void printCloseStats(const char *variant, const char *name, CloseAcc &a, bool suspects)
{
  if (a.closures.empty())
  {
    return;
  }
  std::sort(a.closures.begin(), a.closures.end());
  const std::size_t n = a.closures.size();
  int wrong = 0;
  int tiny = 0;
  for (const double c : a.closures)
  {
    wrong += c < 0.0 ? 1 : 0;
    tiny += std::fabs(c) < 0.1 ? 1 : 0;
  }
  std::fprintf(stderr,
               "%-12s %-9s n=%-6zu medianClosure=%6.1f%% wrongDir=%4.1f%% under10%%=%4.1f%% mean|err|=%6.3f "
               "max|err|=%7.2f",
               variant, name, n, a.closures[n / 2] * 100.0, 100.0 * wrong / n, 100.0 * tiny / n, a.sumAbsErr / n,
               a.maxAbsErr);
  if (suspects)
  {
    std::fprintf(stderr, " | clampCut=%4.1f%% coh<0.1=%4.1f%% truthOutsideRings=%4.1f%% wallPathSkipped=%d",
                 100.0 * a.clamped / n, 100.0 * a.lowCoh / n, 100.0 * a.unreachable / n, a.wallPath);
  }
  std::fprintf(stderr, "\n");
}

// Flat faces are CASE-2 territory (author, 2026-07-06): relief there is built by the SEPARATE
// thalweg/channel stage; the spline must stay silent there (no correction — and the production
// placement already skips flat faces since 040, so no points either). Everything the spline does
// is CASE 1: slopes only.
struct FlatAcc
{
  int n = 0;           // flat nodes with meaningful gap
  double sumGap = 0.0; // sum |truth - plain|: the depth WAITING for the thalweg stage
  double maxGap = 0.0;
  double sumHarm = 0.0; // sum (|formula-truth| - |plain-truth|): >0 = today's spline HURTS flats
  double worstHarm = 0.0;
};

// Per-region digest of one digStats run — the row a chart-density sweep plots (--density).
struct DigSummary
{
  std::array<double, 4> medClosure{}; // production formula variant, % of gap
  std::array<int, 4> flatN{};
  std::array<double, 4> flatGap{}; // mean |gap| on flats (case-2 prize)
  std::array<double, 4> rmsePlain{};
  std::array<double, 4> rmseFormula{};
};

DigSummary fillSummary(const std::array<std::array<CloseAcc, 4>, 6> &acc, const std::array<FlatAcc, 4> &flat,
                       const std::array<std::array<double, 4>, 4> &sq, const std::array<int, 4> &nAll)
{
  DigSummary s;
  for (std::size_t r = 0; r < 4; ++r)
  {
    // printCloseStats has sorted the closure arrays by the time digStats returns.
    const std::vector<double> &cl = acc[0][r].closures;
    s.medClosure[r] = cl.empty() ? 0.0 : cl[cl.size() / 2] * 100.0;
    s.flatN[r] = flat[r].n;
    s.flatGap[r] = flat[r].n > 0 ? flat[r].sumGap / flat[r].n : 0.0;
    s.rmsePlain[r] = nAll[r] > 0 ? std::sqrt(sq[r][0] / nAll[r]) : 0.0;
    s.rmseFormula[r] = nAll[r] > 0 ? std::sqrt(sq[r][1] / nAll[r]) : 0.0;
  }
  return s;
}

// Aggregate dig over every 2nd truth node, SPLIT BY REGIME. Slopes (non-flat faces): closure per
// variant (production formula / chart-interval clamp / no clamp = blowup control). Flats: how much
// depth waits for the thalweg stage + whether today's spline harms them. Full RMSE table adds
// "case1" = chart bracket on slopes AND silence on flats (all nodes; wall-path faces read through
// the production wall surface identically in every variant).
DigSummary digStats(const DigCtx &ctx)
{
  const SeabedParams p;
  std::array<std::array<CloseAcc, 4>, 6> acc; // formula/chart-clamp/no-clamp/horm-lin/horm-C1/formula@horm-subset
  std::array<FlatAcc, 4> flat;
  std::array<int, 4> hormSkipped{};
  std::array<std::array<double, 4>, 4> sq{}; // [region][plain, formula, chartcl-everywhere, case1]
  std::array<int, 4> nAll{};
  int hint = 0;
  for (int j = 0; j < ctx.t.ny(); j += 2)
  {
    for (int i = 0; i < ctx.t.nx(); i += 2)
    {
      const Point q = ctx.m.quant.toGrid(ctx.t.worldX(i), ctx.t.worldY(j));
      const int f = locateFace(ctx.m.dcel, q, hint);
      if (f < 0)
      {
        continue;
      }
      hint = f;
      const std::size_t r = static_cast<std::size_t>(regionOf(p, ctx.t.worldX(i), ctx.t.worldY(j)));
      const double zTruth = ctx.t.at(i, j);
      ++nAll[r];
      if (faceOnWallPath(ctx.m, ctx.w, f))
      {
        const double en = baryDepth(ctx.m.tin, f, q) - zTruth;
        const double eg = geomorphDepthAt(ctx.m, ctx.w, f, q) - zTruth;
        sq[r][0] += en * en;
        sq[r][1] += eg * eg;
        sq[r][2] += eg * eg; // wall path identical in every variant — deltas stay honest
        sq[r][3] += eg * eg;
        ++acc[0][r].wallPath;
        continue;
      }
      const AnisoTrace tr = anisoEstimateTrace(ctx.m.tin, ctx.m.dcel, ctx.m.af, f, q);
      const std::pair<double, double> br = chartBracket(ctx.levels, tr.naive);
      const double zChart = replayWithClamp(tr, br.first, br.second);
      const bool flatHere = isFlatFace(ctx.m.tin, f);
      const double zCase1 = flatHere ? tr.naive : zChart; // silence on flats, bracket on slopes
      sq[r][0] += (tr.naive - zTruth) * (tr.naive - zTruth);
      sq[r][1] += (tr.estimate - zTruth) * (tr.estimate - zTruth);
      sq[r][2] += (zChart - zTruth) * (zChart - zTruth);
      sq[r][3] += (zCase1 - zTruth) * (zCase1 - zTruth);
      if (std::fabs(zTruth - tr.naive) < 0.3)
      {
        continue; // gap under 30 cm: closure ratio is noise, and there is nothing to recover
      }
      if (flatHere) // case 2: not the spline's business — measured separately, not in closures
      {
        FlatAcc &fa = flat[r];
        const double gap = std::fabs(zTruth - tr.naive);
        const double harm = std::fabs(tr.estimate - zTruth) - gap;
        ++fa.n;
        fa.sumGap += gap;
        fa.maxGap = std::max(fa.maxGap, gap);
        fa.sumHarm += harm;
        fa.worstHarm = std::max(fa.worstHarm, harm);
        continue;
      }
      accClosure(tr.naive, tr.estimate, zTruth, acc[0][r]);
      accSuspects(tr, zTruth, acc[0][r]);
      accClosure(tr.naive, zChart, zTruth, acc[1][r]);
      accClosure(tr.naive, replayWithClamp(tr, 1.0, 0.0), zTruth, acc[2][r]);
      const HormannSample hs =
          hormannAt(ctx.ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, br.first, br.second);
      if (hs.ok)
      {
        accClosure(tr.naive, hs.lin, zTruth, acc[3][r]);
        accClosure(tr.naive, hs.c1, zTruth, acc[4][r]);
        accClosure(tr.naive, tr.estimate, zTruth, acc[5][r]); // formula on the SAME subset — fair rows
      }
      else
      {
        ++hormSkipped[r];
      }
    }
  }
  std::fprintf(stderr, "\nSLOPES ONLY (case 1, non-flat faces; every 2nd truth node, |gap|>0.3 m):\n");
  const char *variantName[6] = {"formula", "chart-clamp", "no-clamp", "horm-lin", "horm-C1", "formula@sub"};
  for (std::size_t r = 0; r < 4; ++r)
  {
    for (std::size_t v = 0; v < 6; ++v)
    {
      printCloseStats(variantName[v], kRegionName[r], acc[v][r], v == 0);
    }
    if (hormSkipped[r] > 0)
    {
      std::fprintf(stderr, "%-12s %-9s skipped=%d (strip not bounded by two ladder rungs)\n", "horm-*", kRegionName[r],
                   hormSkipped[r]);
    }
  }
  std::fprintf(stderr, "\nFLATS (case 2 — thalweg-stage territory, spline must stay silent):\n");
  for (std::size_t r = 0; r < 4; ++r)
  {
    if (flat[r].n > 0)
    {
      std::fprintf(stderr,
                   "%-9s nFlat=%-6d mean|gap|=%6.3f max|gap|=%6.2f (waiting for thalweg stage) | today's spline "
                   "harm: mean %+.3f worst %+.3f m\n",
                   kRegionName[r], flat[r].n, flat[r].sumGap / flat[r].n, flat[r].maxGap, flat[r].sumHarm / flat[r].n,
                   flat[r].worstHarm);
    }
  }
  std::fprintf(stderr,
               "\nfull RMSE (all nodes): case1 = chart bracket on slopes + SILENCE on flats:\n%-9s %7s %10s "
               "%12s %12s %12s\n",
               "region", "n", "rmse_plain", "rmse_formula", "rmse_chartcl", "rmse_case1");
  for (std::size_t r = 0; r < 4; ++r)
  {
    if (nAll[r] > 0)
    {
      std::fprintf(stderr, "%-9s %7d %10.4f %12.4f %12.4f %12.4f\n", kRegionName[r], nAll[r],
                   std::sqrt(sq[r][0] / nAll[r]), std::sqrt(sq[r][1] / nAll[r]), std::sqrt(sq[r][2] / nAll[r]),
                   std::sqrt(sq[r][3] / nAll[r]));
    }
  }
  return fillSummary(acc, flat, sq, nAll);
}

// The author's "next insertion step": insert the SAME production 600 Steiner points, but with z
// from the chart-bracket-clamped estimate (the fixed formula) instead of P1 — then judge the
// materialized surface with the full eyes: regional table, wrinkles, wall resolution. The clamp
// makes the isobath-bracket invariant hold by construction; originals stay untouched (only
// appended nodes rebased).
void insertFixed(const DigCtx &ctx)
{
  const UpscaleAuditReport audit = runUpscaleAudit(ctx.m);
  CdtInput fixed = audit.afterInput;
  int hint = 0;
  int rebased = 0;
  double maxShift = 0.0;
  for (std::size_t i = ctx.m.tin.depth.size(); i < fixed.nodes.size(); ++i)
  {
    const int f = locateFace(ctx.m.dcel, fixed.nodes[i], hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    double z = 0.0;
    if (faceOnWallPath(ctx.m, ctx.w, f))
    {
      z = geomorphDepthAt(ctx.m, ctx.w, f, fixed.nodes[i]); // wall fault: side-aware production read
    }
    else if (isFlatFace(ctx.m.tin, f))
    {
      z = fixed.depth[i]; // case 2 (flat): the spline stays SILENT — keep the P1 level untouched
    }
    else
    {
      const AnisoTrace tr = anisoEstimateTrace(ctx.m.tin, ctx.m.dcel, ctx.m.af, f, fixed.nodes[i]);
      const std::pair<double, double> br = chartBracket(ctx.levels, tr.naive);
      z = replayWithClamp(tr, br.first, br.second);
    }
    maxShift = std::max(maxShift, std::fabs(z - fixed.depth[i]));
    fixed.depth[i] = z;
    ++rebased;
  }
  std::fprintf(stderr,
               "\n[insert-case1] rebased=%d of %d Steiner points, maxShift=%.3f m (slopes: chart bracket; flats: "
               "silent; wall: side-aware)\n",
               rebased, audit.stats.inserted, maxShift);
  const Stage4Mesh m = buildMeshFromCdtInput(fixed, ctx.m.quant, ctx.m.chart);
  const WallField w = buildWallField(m.dcel, m.tin);
  reportVariant("insert-case1", m, w, ctx.t);
}

int runSpots()
{
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const SeabedParams p;
  const auto chX = [&p](double y) { return p.channelX0 + p.channelAmp * std::sin(p.channelWave * y); };
  const SpotDef spots[] = {
      {"CHANNEL-y200", chX(200.0), 200.0},
      {"CHANNEL-y500", chX(500.0), 500.0},
      {"CHANNEL-y800", chX(800.0), 800.0},
      {"FLANK-y200-west", chX(200.0) - 50.0, 200.0},
      {"FLANK-y200-east", chX(200.0) + 50.0, 200.0},
      {"FLANK-y800-west", chX(800.0) - 50.0, 800.0},
      {"BANK-top", p.bankX, p.bankY},
      {"BANK-flank", p.bankX + p.bankSigma, p.bankY},
      {"SLOPE-1", 150.0, 300.0},
      {"SLOPE-2", 700.0, 900.0},
      {"NEAR-WALL", p.wallX - 10.0, 365.0},
      {"ARBITRARY-1", 100.0, 100.0},
      {"ARBITRARY-2", 900.0, 500.0},
  };
  std::fprintf(stderr, "(no pit in this analytic scene — deepest channel bend is the closest analog)\n");
  const std::vector<double> levels = chartLevelsUnique(mesh.chart);
  const LevelLines ll = buildLevelLines(mesh.chart);
  const DigCtx ctx{mesh, wf, truth, levels, ll};
  int hint = 0;
  for (const SpotDef &s : spots)
  {
    printSpot(s, ctx, hint);
  }

  digStats(ctx);
  insertFixed(ctx);
  return 0;
}

// --- Chart-density sweep (author 2026-07-10): is the synthetic chart TOO SPARSE for geomorphology
// to reach the grid? Same DEM, a family of charts (isobath ladder step x thinning); one digStats
// block per variant plus a final CURVE table of the closure medians. Chart information content is
// printed as numbers (contour segments, soundings, mesh nodes) — density is measured, not a label.
// Sanity anchor: the first variant (ladder 5.0, thinning off) is today's lab base chart and must
// reproduce the --spots digStats tables.

std::size_t contourSegmentCount(const SparseChart &chart)
{
  std::size_t n = 0;
  for (const Contour &c : chart.contours)
  {
    n += c.segments.size();
  }
  return n;
}

DigSummary densityVariant(const TruthField &truth, double step, double denom)
{
  ChartBuildOptions opts;
  opts.levels = ladderLevels(step, 20.0);
  opts.soundingStep = 10;
  opts.targetScaleDenom = denom;
  opts.smoothContourCorners = true;
  const Stage4Mesh mesh = buildStage4MeshWithOpts(truth, opts);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  std::fprintf(stderr, "\n=== ladder %.1f m x thinning %.0fk: levels=%zu contourSegs=%zu soundings=%zu meshNodes=%zu\n",
               step, denom / 1000.0, opts.levels.size(), contourSegmentCount(mesh.chart), mesh.chart.soundings.size(),
               mesh.tin.depth.size());
  const std::vector<double> levels = chartLevelsUnique(mesh.chart);
  const LevelLines ll = buildLevelLines(mesh.chart);
  return digStats(DigCtx{mesh, wf, truth, levels, ll});
}

int runDensity()
{
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const double steps[3] = {5.0, 2.5, 1.0};
  const double denoms[2] = {0.0, 50000.0};
  std::fprintf(stderr, "CURVE rows — medianClosure %% (production formula) | flats mean|gap| m | channel rmse:\n");
  for (const double step : steps)
  {
    for (const double denom : denoms)
    {
      // DP epsilon at 1:50k is 15 m; on the channel flanks a 1 m ladder spaces isobaths ~8 m, so
      // thinning makes neighbouring isobaths CROSS -> invalid chart (crossing constraints, v1).
      // Real cartography avoids exactly this by keeping the ladder sparse at small scales.
      if (denom > 0.0 && step < 2.5)
      {
        std::fprintf(stderr, "\nSKIP ladder %.1f x thinning %.0fk: DP epsilon exceeds isobath spacing on flanks\n",
                     step, denom / 1000.0);
        continue;
      }
      const DigSummary s = densityVariant(truth, step, denom);
      std::fprintf(stderr,
                   "CURVE ladder %3.1f thin=%-3s  ch %6.1f%% bank %6.1f%% slope %6.1f%% | flats ch %5.2f (n=%-5d) "
                   "slope %5.2f (n=%-5d) | rmse ch %6.4f->%6.4f\n",
                   step, denom > 0.0 ? "50k" : "off", s.medClosure[0], s.medClosure[1], s.medClosure[2], s.flatGap[0],
                   s.flatN[0], s.flatGap[2], s.flatN[2], s.rmsePlain[0], s.rmseFormula[0]);
    }
  }
  return 0;
}

// --- Tuning mode (117 part 3, "get slopes to 60%, understand the path to 80%"): sweep the
// estimator's locality knobs (kRing, hScale) over the base AND the densified mesh, and score each
// configuration by slope-only closure (chart bracket on slopes, flats/wall excluded — the case-1
// contract). One line per region per configuration; the operator (me) is the search loop.
void tuneConfig(const char *tag, const Stage4Mesh &mesh, const AnisoField &af, const WallField &w, const TruthField &t,
                const std::vector<double> &levels)
{
  const SeabedParams p;
  std::array<CloseAcc, 4> acc;
  int hint = 0;
  for (int j = 0; j < t.ny(); j += 2)
  {
    for (int i = 0; i < t.nx(); i += 2)
    {
      const Point q = mesh.quant.toGrid(t.worldX(i), t.worldY(j));
      const int f = locateFace(mesh.dcel, q, hint);
      if (f < 0)
      {
        continue;
      }
      hint = f;
      if (faceOnWallPath(mesh, w, f) || isFlatFace(mesh.tin, f))
      {
        continue; // wall and flats are other stages' territory (case-1 contract)
      }
      const double zTruth = t.at(i, j);
      const AnisoTrace tr = anisoEstimateTrace(mesh.tin, mesh.dcel, af, f, q);
      if (std::fabs(zTruth - tr.naive) < 0.3)
      {
        continue;
      }
      const std::pair<double, double> br = chartBracket(levels, tr.naive);
      const std::size_t r = static_cast<std::size_t>(regionOf(p, t.worldX(i), t.worldY(j)));
      accClosure(tr.naive, replayWithClamp(tr, br.first, br.second), zTruth, acc[r]);
    }
  }
  for (std::size_t r = 0; r < 3; ++r) // channel-flanks / bank-flanks / smooth slope; wall excluded
  {
    printCloseStats(tag, kRegionName[r], acc[r], false);
  }
  std::fprintf(stderr, "\n");
}

// Per-vertex LOCAL feature scale: Euclidean distance (grid units) to the nearest node of
// meaningfully different depth (|dz| > dzMin m), found by a breadth-first walk over mesh edges.
// This is the chart's information spacing at that vertex — the honest kernel bandwidth base
// (117 part 3: a single global bandwidth does not transfer across charts; this does, by
// construction). 0 where nothing differing is found within maxHops -> estimator falls back to
// its default bandwidth.
std::vector<double> localFeatureScale(const TinField &tin, const AnisoField &af, const Dcel &dcel, double dzMin)
{
  constexpr int kMaxHops = 8;
  const std::vector<Point> &vp = tin.ct.mesh.vertices;
  std::vector<double> out(vp.size(), 0.0);
  std::vector<int> mark(vp.size(), -1);
  for (std::size_t v = 0; v < vp.size(); ++v)
  {
    double best = 0.0;
    std::vector<int> frontier{static_cast<int>(v)};
    mark[v] = static_cast<int>(v);
    int hopsAfterHit = -1; // expand one extra hop after the first hit (a nearer node may sit one hop deeper)
    for (int hop = 0; hop < kMaxHops && !frontier.empty() && hopsAfterHit != 0; ++hop)
    {
      std::vector<int> next;
      for (const int u : frontier)
      {
        for (const int he : af.incident[static_cast<std::size_t>(u)])
        {
          const int w = halfEdgeDest(dcel, he);
          if (mark[static_cast<std::size_t>(w)] == static_cast<int>(v))
          {
            continue;
          }
          mark[static_cast<std::size_t>(w)] = static_cast<int>(v);
          next.push_back(w);
          if (std::fabs(tin.depth[static_cast<std::size_t>(w)] - tin.depth[v]) > dzMin)
          {
            const double d = dist(vp[v], vp[static_cast<std::size_t>(w)]);
            best = best <= 0.0 ? d : std::min(best, d);
          }
        }
      }
      frontier.swap(next);
      hopsAfterHit = best > 0.0 ? (hopsAfterHit < 0 ? 1 : hopsAfterHit - 1) : -1;
    }
    out[v] = best;
  }
  return out;
}

int runTune(double targetScaleDenom)
{
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  // denom > 0 = 086-thinned chart: contour-vertex density then matches a real generalized chart,
  // which changes which bandwidth BASE wins (raw contours make the mean incident edge tiny).
  const Stage4Mesh base = buildStage4Mesh(truth, targetScaleDenom);
  const WallField wfBase = buildWallField(base.dcel, base.tin);
  const std::vector<double> levels = chartLevelsUnique(base.chart);
  const UpscaleAuditReport audit = runUpscaleAudit(base);
  const Stage4Mesh p1 = buildMeshFromCdtInput(audit.afterInput, base.quant, base.chart);
  const WallField wfP1 = buildWallField(p1.dcel, p1.tin);

  struct Cfg
  {
    int k;
    double h;
    double a;     // aMax: along-structure stretch — narrow ACROSS the channel without starving the fit
    int adaptive; // 0 = global h, 1 = localFeatureScale (adaptive-v1, lost), 2 = correspondence spacing (hLocal v2)
  };
  // Round 1 (coarse, both meshes) found: base k2 h0.35 best (channel 49.5%); densified mesh
  // POISONS the fit (inserted P1-z nodes make the stencil self-referential -> closure ~0), so the
  // sweep continues on the base mesh only. Round 2: finer h around 0.35 x stronger anisotropy.
  // Round 3: ADAPTIVE bandwidth (hLocal = local feature scale, hScale = the fraction of it)
  // against the best global configs. Round-1/2 history: global optimum k2 h0.35 (channel 49.5%),
  // plateau 49-50 for h in [0.30,0.40]; aMax 8/12 no help; densified mesh poisons the fit.
  // Round 4 (hLocal v2, handoff §4): bandwidth base = correspondence spacing between adjacent
  // isobaths (adaptive=2). The промер: the optimum hScale over this base must CONVERGE across
  // charts (synthetic + the three real CV charts) — a global fraction of a local physical scale.
  const Cfg cfgs[] = {{2, 0.35, 4.0, 0}, {2, 0.75, 4.0, 1}, {2, 0.50, 4.0, 1}, {2, 0.35, 4.0, 1}, {2, 0.25, 4.0, 1},
                      {1, 0.50, 4.0, 1}, {2, 1.00, 4.0, 2}, {2, 0.75, 4.0, 2}, {2, 0.50, 4.0, 2}, {2, 0.35, 4.0, 2},
                      {2, 0.25, 4.0, 2}, {2, 0.20, 4.0, 2}, {2, 0.15, 4.0, 2}, {2, 0.10, 4.0, 2}};
  (void)p1;
  (void)wfP1;
  for (const Cfg &c : cfgs)
  {
    AnisoParams ap;
    ap.kRing = c.k;
    ap.hScale = c.h;
    ap.aMax = c.a;
    ap.tension = false; // vgrad/tension feed only the CT path; MlsC0 sweep does not use them
    AnisoField af = buildAnisoField(base.tin, base.dcel, ap);
    if (c.adaptive == 1)
    {
      af.hLocal = localFeatureScale(base.tin, af, base.dcel, 0.5);
    }
    else if (c.adaptive == 2)
    {
      af.hLocal = hLocalFromCorrespondence(base.chart, base.dcel);
    }
    char tag[48];
    const char *kind = c.adaptive == 2 ? "CORR" : (c.adaptive == 1 ? "ADAPT" : "global");
    std::snprintf(tag, sizeof(tag), "base k%d h%.2f %s", c.k, c.h, kind);
    tuneConfig(tag, base, af, wfBase, truth, levels);
  }
  return 0;
}

// --- Real-chart mode (117, "verify on real data"): no dense truth exists, so the eye is held-out
// CV (069 machinery: splitSoundingsFold + heldOutReport) measured on the SAME held-out soundings
// for the base mesh and for the densified one, plus the wrinkle eye (needs no truth at all).
HeldOutReport cvReport(const Stage4Mesh &m, const WallField &w, const std::vector<Sounding> &held)
{
  std::vector<HeldOutSample> s;
  int hint = 0;
  for (const Sounding &so : held)
  {
    const int f = locateFace(m.dcel, so.pos, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    s.push_back(HeldOutSample{so.depth, baryDepth(m.tin, f, so.pos), geomorphDepthAt(m, w, f, so.pos)});
  }
  return heldOutReport(s);
}

void printCv(const char *tag, const HeldOutReport &r)
{
  std::fprintf(stderr, "[%s] held-out CV: n=%d rmse_naive %.4f rmse_geo %.4f reduct %+.2f%%\n", tag, r.naive.n,
               r.naive.rmse, r.geomorph.rmse, r.reductionPct);
}

int runRealChart(const std::string &path, int budget)
{
  const SparseChart full = readChart(path);
  const SoundingSplit sp = splitSoundingsFold(full.soundings, 5);
  SparseChart reduced = full;
  reduced.soundings = sp.input;
  const Stage4Mesh base = buildMeshFromChart(reduced);
  const WallField wfB = buildWallField(base.dcel, base.tin);
  std::fprintf(stderr, "real chart %s: soundings %zu (held out %zu), faces %zu\n", path.c_str(), full.soundings.size(),
               sp.heldOut.size(), base.tin.ct.mesh.triangles.size());
  printCv("real-base", cvReport(base, wfB, sp.heldOut));
  printWrinkles("real-base", surfaceDiagnostics(base, wfB, 5.0, 0.05));

  // Tuned bandwidth (117 part 3: hScale 0.35 won the synthetic sweep) on REAL data — same mesh,
  // refitted estimator field only.
  AnisoParams tuned;
  tuned.hScale = 0.35;
  const Stage4Mesh tunedMesh{base.tin, base.dcel, buildAnisoField(base.tin, base.dcel, tuned), base.quant, base.chart};
  printCv("real-h035", cvReport(tunedMesh, wfB, sp.heldOut));

  // Adaptive bandwidth (117 part 3): hLocal = local feature scale, at half of it.
  AnisoParams adapt;
  adapt.hScale = 0.5;
  AnisoField afAdapt = buildAnisoField(base.tin, base.dcel, adapt);
  afAdapt.hLocal = localFeatureScale(base.tin, afAdapt, base.dcel, 0.5);
  const Stage4Mesh adaptMesh{base.tin, base.dcel, std::move(afAdapt), base.quant, base.chart};
  printCv("real-adapt", cvReport(adaptMesh, wfB, sp.heldOut));

  // 091 spike on real data: Hormann composite — profile estimate where the strip is bounded by two
  // ladder rungs, production geomorph elsewhere — scored on the same held-out soundings.
  {
    const LevelLines ll = buildLevelLines(base.chart);
    const std::vector<double> levels = chartLevelsUnique(base.chart);
    std::vector<HeldOutSample> hSamples;
    int hint = 0;
    int covered = 0;
    for (const Sounding &so : sp.heldOut)
    {
      const int f = locateFace(base.dcel, so.pos, hint);
      if (f < 0)
      {
        continue;
      }
      hint = f;
      const double zn = baryDepth(base.tin, f, so.pos);
      const std::pair<double, double> br = chartBracket(levels, zn);
      const HormannSample hs =
          hormannAt(ll, {static_cast<double>(so.pos.x), static_cast<double>(so.pos.y)}, br.first, br.second);
      covered += hs.ok ? 1 : 0;
      hSamples.push_back(HeldOutSample{so.depth, zn, hs.ok ? hs.c1 : geomorphDepthAt(base, wfB, f, so.pos)});
    }
    const HeldOutReport hr = heldOutReport(hSamples);
    std::fprintf(stderr, "[real-hormC1] held-out CV: n=%d covered=%d rmse_naive %.4f rmse_horm %.4f reduct %+.2f%%\n",
                 hr.naive.n, covered, hr.naive.rmse, hr.geomorph.rmse, hr.reductionPct);
  }

  // hLocal v2 (handoff §4): bandwidth base = correspondence spacing. The промер across charts is
  // CONVERGENCE of the optimal hScale over this base (kill if per-chart optima still diverge).
  const std::vector<double> hCorr = hLocalFromCorrespondence(base.chart, base.dcel);
  for (const double hs : {0.25, 0.35, 0.5, 0.75, 1.0})
  {
    AnisoParams ap;
    ap.hScale = hs;
    AnisoField af = buildAnisoField(base.tin, base.dcel, ap);
    af.hLocal = hCorr;
    const Stage4Mesh m{base.tin, base.dcel, std::move(af), base.quant, base.chart};
    char tag[32];
    std::snprintf(tag, sizeof(tag), "real-corr h%.2f", hs);
    printCv(tag, cvReport(m, wfB, sp.heldOut));
  }

  RefineParams rp = upscaleRefineParams();
  rp.maxIterations = budget;
  const UpscaleAuditReport audit = runUpscaleAudit(base, rp);
  std::fprintf(stderr, "refine: inserted=%d rejected=%d\n", audit.stats.inserted, audit.stats.rejected);
  const Stage4Mesh dense = buildMeshFromCdtInput(audit.afterInput, base.quant, base.chart);
  const WallField wfD = buildWallField(dense.dcel, dense.tin);
  printCv("real-p1", cvReport(dense, wfD, sp.heldOut));
  printWrinkles("real-p1", surfaceDiagnostics(dense, wfD, 5.0, 0.05));
  return 0;
}

} // namespace

int main(int argc, char **argv)
{
  if (argc > 1 && std::string(argv[1]) == "--spots")
  {
    return runSpots();
  }
  if (argc > 1 && std::string(argv[1]) == "--tune")
  {
    return runTune(argc > 2 ? std::atof(argv[2]) : 0.0);
  }
  if (argc > 1 && std::string(argv[1]) == "--density")
  {
    return runDensity();
  }
  if (argc > 2 && std::string(argv[1]) == "--real")
  {
    return runRealChart(argv[2], (argc > 3) ? std::atoi(argv[3]) : upscaleRefineParams().maxIterations);
  }
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  reportVariant("base", mesh, wf, truth);

  const int total = (argc > 1) ? std::atoi(argv[1]) : upscaleRefineParams().maxIterations;
  RefineParams rp = upscaleRefineParams();
  rp.maxIterations = total;
  const UpscaleAuditReport audit = runUpscaleAudit(mesh, rp);
  std::fprintf(stderr, "refine: inserted=%d rejected=%d iterations=%d (budget %d)\n\n", audit.stats.inserted,
               audit.stats.rejected, audit.stats.iterations, rp.maxIterations);
  const std::size_t nOrig = mesh.tin.depth.size();

  const Stage4Mesh p1Mesh = buildMeshFromCdtInput(audit.afterInput, mesh.quant, mesh.chart);
  const WallField wfP1 = buildWallField(p1Mesh.dcel, p1Mesh.tin);
  reportVariant("p1", p1Mesh, wfP1, truth);

  reportBaked("bake", BakeSpec{mesh, wf, nOrig, false}, audit.afterInput, mesh, truth);
  reportBaked("clamp", BakeSpec{mesh, wf, nOrig, true}, audit.afterInput, mesh, truth);

  // bake2: gen1 densify with HALF the budget (field improves), then gen2 = the other half placed
  // on the gen1 mesh with z sampled from its OWN field strictly inside faces. Equal total budget
  // to p1 — the fair "does baking the improved field beat pure densification" comparison.
  RefineParams rpHalf = upscaleRefineParams();
  rpHalf.maxIterations = total / 2;
  const UpscaleAuditReport gen1 = runUpscaleAudit(mesh, rpHalf);
  const Stage4Mesh gen1Mesh = buildMeshFromCdtInput(gen1.afterInput, mesh.quant, mesh.chart);
  const WallField wfGen1 = buildWallField(gen1Mesh.dcel, gen1Mesh.tin);
  // NOT runUpscaleAudit here: gen1Mesh is not chart-pure (see the precondition in upscale_audit.h) —
  // refine directly on gen1's own aligned CdtInput.
  const RefineResult gen2 = refine(gen1Mesh.tin, gen1.afterInput, rpHalf);
  std::fprintf(stderr, "bake2 generations: gen1 inserted=%d, gen2 inserted=%d\n", gen1.stats.inserted,
               gen2.stats.inserted);
  reportBaked("bake2", BakeSpec{gen1Mesh, wfGen1, gen1Mesh.tin.depth.size(), true}, gen2.input, mesh, truth);

  const double minPers = (argc > 2) ? std::atof(argv[2]) : 1.0;
  reportNetworkVariants(mesh, truth, total, minPers);

  // (B2) network of the DENSIFIED mesh: after gen-1 densification the TIN has enough structure for
  // the #108 network to yield real interior points — geomorph placement exactly where generic
  // greedy saturates (finding F4: p1 quality DEGRADES past ~600 points).
  int fromNet2 = 0;
  const CdtInput net2In = buildNetworkInput("p1+net2", p1Mesh, audit.afterInput, minPers, &fromNet2);
  const Stage4Mesh net2Mesh = buildMeshFromCdtInput(net2In, mesh.quant, mesh.chart);
  const WallField net2Wf = buildWallField(net2Mesh.dcel, net2Mesh.tin);
  reportVariant("p1+net2", net2Mesh, net2Wf, truth);
  return 0;
}
