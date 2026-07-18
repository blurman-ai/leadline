#include "validate/point_probe.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <utility>

#include "cdt_input.h"
#include "contour_tin.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/flat_correct.h"
#include "interpolate/refine.h"
#include "interpolate/sample.h"
#include "tin_field.h"
#include "validate/surface_diag.h"
#include "validate/upscale_audit.h"

namespace leadline
{

namespace
{

// Mirrors tools/upscale_lab.cpp's private faceOnWallPath (and the inline wall check inside
// stage4.cpp's geomorphDepthAt). Neither is exported, and upscale_lab.cpp/stage4.cpp are both
// outside this task's action surface (backlog #122 §10 — frozen/read-only), so this stays a
// third small copy of the same 3-line predicate until that freeze lifts.
bool faceOnWallPath(const Stage4Mesh &mesh, const WallField &wf, int face)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  return wf.ref[static_cast<std::size_t>(t.a)] >= 0 || wf.ref[static_cast<std::size_t>(t.b)] >= 0 ||
         wf.ref[static_cast<std::size_t>(t.c)] >= 0;
}

// Nearest dense-truth grid node to a world point (clamped to the grid — #122 CLI picks may probe
// near the domain edge, unlike the lab's own interior-only fixtures). The inverse of the field's
// worldX(i)=x0+i*dx map MUST subtract the origin (masked while buildLabScene fixes x0=y0=0, wrong
// on any georeferenced real-DTM crop); clamp in 64-bit BEFORE narrowing so a far-outside probe
// can't wrap modulo-2^32 past the clamp.
double truthAtNearest(const TruthField &truth, double wx, double wy)
{
  const long li = std::lround((wx - truth.worldX(0)) / truth.dx());
  const long lj = std::lround((wy - truth.worldY(0)) / truth.dy());
  const int i = static_cast<int>(std::clamp<long>(li, 0, truth.nx() - 1));
  const int j = static_cast<int>(std::clamp<long>(lj, 0, truth.ny() - 1));
  return truth.at(i, j);
}

// Square scoring window [center ± sideGrid] (grid units, sideGrid = half-width). Shared by the
// truth-node walk, the free-edge wrinkle walk, and the iso-segment clip.
struct Window
{
  Point center;
  double sideGrid;
};

bool inWindow(const Point &p, const Window &win)
{
  return std::fabs(static_cast<double>(p.x - win.center.x)) <= win.sideGrid &&
         std::fabs(static_cast<double>(p.y - win.center.y)) <= win.sideGrid;
}

Point edgeMidpoint(const Stage4Mesh &mesh, int he)
{
  const HalfEdge &e = mesh.dcel.halfEdges[static_cast<std::size_t>(he)];
  const int dst = halfEdgeDest(mesh.dcel, he);
  const Point &a = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(e.origin)];
  const Point &b = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(dst)];
  return Point{(a.x + b.x) / 2, (a.y + b.y) / 2};
}

constexpr double kWrinkleMinAngleDeg = 5.0; // needle threshold, matches surfaceDiagnostics' own default use
constexpr double kWrinkleFoldEpsM = 0.05;   // C0 jump threshold, matches surfaceDiagnostics' own default use

struct RmseAcc
{
  double sumP1 = 0.0;
  double sumGeo = 0.0;
  int hint = 0;
};

void addRmseSample(const ProbeEnv &env, const Point &q, double zt, RmseAcc &acc, LocalScore &sc)
{
  const int f = locateFace(env.mesh.dcel, q, acc.hint);
  if (f < 0)
  {
    return;
  }
  acc.hint = f;
  const double eP1 = baryDepth(env.mesh.tin, f, q) - zt;
  const double eGeo = geomorphDepthAt(env.mesh, env.wf, f, q) - zt;
  acc.sumP1 += eP1 * eP1;
  acc.sumGeo += eGeo * eGeo;
  ++sc.n;
}

void accumulateRmse(const ProbeEnv &env, const Window &win, LocalScore &sc)
{
  RmseAcc acc;
  for (int j = 0; j < env.truth.ny(); ++j) // deterministic index-order walk, not hash-order
  {
    for (int i = 0; i < env.truth.nx(); ++i)
    {
      const Point q = env.mesh.quant.toGrid(env.truth.worldX(i), env.truth.worldY(j));
      if (inWindow(q, win))
      {
        addRmseSample(env, q, env.truth.at(i, j), acc, sc);
      }
    }
  }
  sc.rmseP1 = sc.n > 0 ? std::sqrt(acc.sumP1 / sc.n) : 0.0;
  sc.rmseGeo = sc.n > 0 ? std::sqrt(acc.sumGeo / sc.n) : 0.0;
}

// The C0 jump of the geomorph field across a free edge at its midpoint (the fold surface_diag
// counts globally, restricted here to one edge).
double geoJumpAcross(const ProbeEnv &env, const HalfEdge &e, const Point &mid)
{
  const int f2 = env.mesh.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
  return std::fabs(geomorphDepthAt(env.mesh, env.wf, e.face, mid) - geomorphDepthAt(env.mesh, env.wf, f2, mid));
}

void accumulateWrinkle(const ProbeEnv &env, const Window &win, LocalScore &sc)
{
  double dihSum = 0.0;
  int dihN = 0;
  for (int h = 0; h < static_cast<int>(env.mesh.dcel.halfEdges.size()); ++h)
  {
    const HalfEdge &e = env.mesh.dcel.halfEdges[static_cast<std::size_t>(h)];
    if (e.twin < 0 || e.origin > halfEdgeDest(env.mesh.dcel, h) || e.constrained || e.wall)
    {
      continue; // free interior edge, count once (mirrors surface_diag's accumulateFreeDihedrals)
    }
    const Point mid = edgeMidpoint(env.mesh, h);
    if (!inWindow(mid, win))
    {
      continue;
    }
    ++sc.windowFreeEdges;
    const std::optional<std::pair<double, double>> dih = edgeDihedral(env.mesh, env.wf, h, kWrinkleMinAngleDeg);
    if (!dih)
    {
      continue; // sliver-adjacent: edgeDihedral abstains, this edge's fold is unmeasured (scope gap)
    }
    ++sc.measuredEdges;
    dihSum += dih->first;
    sc.dihedralWorstDeg = std::max(sc.dihedralWorstDeg, dih->first);
    ++dihN;
    sc.badFolds += geoJumpAcross(env, e, mid) > kWrinkleFoldEpsM ? 1 : 0;
  }
  sc.dihedralMeanDeg = dihN > 0 ? dihSum / dihN : 0.0;
}

// Segments clipped to the window by MIDPOINT (mirrors upscale_audit.cpp's writeAuditSections
// window filter and isobath_gate's own per-tool convention).
std::vector<Segment> clipToWindow(const std::vector<Segment> &segs, const Window &win)
{
  std::vector<Segment> out;
  for (const Segment &s : segs)
  {
    if (inWindow(Point{(s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2}, win))
    {
      out.push_back(s);
    }
  }
  return out;
}

// Faces whose centroid falls in the window (index order — deterministic), the face subset
// sampledSubTin needs to march the G family over the window only.
std::vector<int> facesInWindow(const TinField &tin, const Window &win)
{
  std::vector<int> out;
  for (int f = 0; f < static_cast<int>(tin.ct.mesh.triangles.size()); ++f)
  {
    if (inWindow(faceCentroid(tin, f), win))
    {
      out.push_back(f);
    }
  }
  return out;
}

void accumulateMidIso(const ProbeEnv &env, const Window &win, double midLevel, int k, LocalScore &sc)
{
  const std::vector<Segment> nSegs = clipToWindow(toSegments(contourLevel(env.mesh.tin, midLevel)), win);
  sc.isoN = isoStats(nSegs, env.mesh.chart.scaleX);

  const std::vector<int> faces = facesInWindow(env.mesh.tin, win);
  const TinField subTin = sampledSubTin(SubTinSpec{env.mesh, env.wf, nullptr}, k, &faces);
  const std::vector<Segment> gSegs = clipToWindow(toSegments(contourLevel(subTin, midLevel)), win);
  sc.isoG = isoStats(gSegs, env.mesh.chart.scaleX);
}

// Grid positions of the chart's CARTOGRAPHIC soundings (the anchors HSS is blind to by
// construction — HSS knows only the two bracketing contours). Fairway/coastline provenance is
// carried by role; only cartographic depth marks vote as shoal anchors.
std::set<std::pair<std::int64_t, std::int64_t>> cartographicSoundingSet(const SparseChart &chart)
{
  std::set<std::pair<std::int64_t, std::int64_t>> s;
  for (const Sounding &snd : chart.soundings)
  {
    if (snd.role == SoundingRole::Cartographic)
    {
      s.insert({snd.pos.x, snd.pos.y});
    }
  }
  return s;
}

// #123 shoal anchor: does q's k-ring (the estimator's own k=2 stencil) carry a cartographic
// sounding SHALLOWER than the between-contour HSS prior by a margin — a shoal the two bracketing
// contours cannot express (the v2 bank crest is 2 m above its 10 m ring)? Then naive, which
// carries that sounding node, wins — the wiki's "soundings stay first-class anchors". Deep
// soundings do NOT vote here: a fairway sounding poking BELOW the strip is handled instead by the
// face-escapes-strip gate (case1Route), which is robust to the coarse-TIN bridge triangles a
// sounding test is not. Returns {anchored, howManySuchNodes}.
std::pair<bool, int> shoalAnchorProbe(const ProbeEnv &env, int face, double hssEst)
{
  constexpr double kShoalMargin = 0.5; // m: sounding must be meaningfully shallower than the prior
  const std::set<std::pair<std::int64_t, std::int64_t>> snd = cartographicSoundingSet(env.mesh.chart);
  const Triangle &t = env.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> seeds = {t.a, t.b, t.c};
  const std::vector<int> nodes =
      kRingNodes(env.mesh.af, env.mesh.dcel, seeds, env.mesh.af.params.kRing, /*blockWalls=*/true);
  std::pair<bool, int> r{false, 0};
  for (const int v : nodes)
  {
    const Point &vp = env.mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
    const double vz = env.mesh.tin.depth[static_cast<std::size_t>(v)];
    if (vz < hssEst - kShoalMargin && snd.count({vp.x, vp.y}) > 0)
    {
      r.first = true;
      ++r.second;
    }
  }
  return r;
}

// #123 face-escapes-strip: HSS interpolates strictly BETWEEN the two bracketing rungs [l1,l2], so
// its premise holds only where the face itself lies within that strip. A coarse-TIN bridge
// triangle spanning the shore (0 m) to the dredged channel (12 m) has a corner far OUTSIDE [l1,l2]
// — HSS on it is garbage (the v2 channel-wall/mouth tail the field eye exposed). The Dean slope
// faces, by contrast, lie inside their strip (span <= one interval), so they keep HSS. Margin
// absorbs the contour-snap tolerance at a legitimate rung corner.
bool faceEscapesStrip(const ProbeEnv &env, int face, double naive)
{
  constexpr double kEscapeMarginM = 1.0;
  const std::array<double, 3> d = faceDepths(env.mesh.tin, face);
  const std::pair<double, double> strip = chartIntervalBracket(env.ll, naive, naive);
  const double faceLo = std::min({d[0], d[1], d[2]});
  const double faceHi = std::max({d[0], d[1], d[2]});
  return faceLo < strip.first - kEscapeMarginM || faceHi > strip.second + kEscapeMarginM;
}

} // namespace

double zByRule(const ProbeEnv &env, ZRule rule, int face, Point q, double explicitZ)
{
  switch (rule)
  {
  case ZRule::P1:
    return baryDepth(env.mesh.tin, face, q);
  case ZRule::Geo:
    return geomorphDepthAt(env.mesh, env.wf, face, q);
  case ZRule::Hss:
  {
    const double zNaive = baryDepth(env.mesh.tin, face, q);
    const HormannSample hs = hormannAtDepth(env.ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, zNaive);
    return hs.ok ? hs.c1 : zNaive;
  }
  case ZRule::Case1:
    return case1Route(env, face, q).z;
  case ZRule::Explicit:
    return explicitZ;
  }
  return explicitZ;
}

Case1Route case1Route(const ProbeEnv &env, int face, Point q)
{
  Case1Route r;
  r.z = baryDepth(env.mesh.tin, face, q);
  r.flat = isFlatFace(env.mesh.tin, face);
  r.wall = faceOnWallPath(env.mesh, env.wf, face);
  if (r.flat || r.wall)
  {
    return r; // case-2 / wall territory: the composite is silent
  }
  const HormannSample hs = hormannAtDepth(env.ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, r.z);
  r.hssOk = hs.ok;
  // Anchor to naive ONLY where naive is itself SHALLOWER than the HSS prior — i.e. the cartographic
  // soundings pull the local surface up to a shoal the between-contour prior misses. On a bank FLANK
  // naive is DEEPER than hss (hss pulls up toward the true shallowing), so a shallow crest sounding in
  // the k-ring must NOT veto that legitimate pull (#123 shoal-anchor over-reach, measured 2026-07-12).
  constexpr double kShoalNaiveMarginM = 0.1;
  const std::pair<bool, int> anchor = r.hssOk ? shoalAnchorProbe(env, face, hs.c1) : std::pair<bool, int>{false, 0};
  r.shoalAnchored = anchor.first && r.z < hs.c1 - kShoalNaiveMarginM;
  r.shoalNodes = anchor.second;
  r.bridged = r.hssOk && faceEscapesStrip(env, face, r.z);
  if (r.hssOk && !r.shoalAnchored && !r.bridged)
  {
    r.z = hs.c1;
  }
  return r;
}

std::pair<double, double> chartIntervalBracket(const LevelLines &ll, double faceLo, double faceHi)
{
  double lo = faceLo;
  double hi = faceHi;
  bool haveLo = false;
  bool haveHi = false;
  for (const double lv : ll.levels)
  {
    const bool betterLo = lv <= faceLo && (!haveLo || lv > lo);
    const bool betterHi = lv >= faceHi && (!haveHi || lv < hi);
    lo = betterLo ? lv : lo;
    hi = betterHi ? lv : hi;
    haveLo = haveLo || betterLo;
    haveHi = haveHi || betterHi;
  }
  return {lo, hi};
}

// #123 widened the breach envelope from refine.cpp's face-corner span to the CHART-INTERVAL bracket
// (HANDOFF §2: "between bracketing isobath levels, never the face-corner span") — an HSS value may
// legally sit shallower than a sounding corner while staying inside its strip.
bool zInChartBracket(const ProbeEnv &env, int face, double z)
{
  const std::array<double, 3> d = faceDepths(env.mesh.tin, face);
  const std::pair<double, double> b =
      chartIntervalBracket(env.ll, std::min({d[0], d[1], d[2]}), std::max({d[0], d[1], d[2]}));
  return z >= b.first && z <= b.second;
}

InsertOutcome insertProbe(const ProbeEnv &env, const PointPick &pick, ZRule rule, double explicitZ, double sideGrid)
{
  if (pick.face < 0) // rejected pick (PointPick contract): never index triangles[(size_t)-1]
  {
    return InsertOutcome{env.mesh, 0.0, false, MeshDiff{}}; // empty diff -> caller sees created!=1 breach
  }
  const double zInserted = zByRule(env, rule, pick.face, pick.q, explicitZ);
  const bool inBracket = zInChartBracket(env, pick.face, zInserted);

  const MeshSnapshot before = captureSnapshot(env.mesh.tin);
  CdtInput in = alignedChartInput(env.mesh);
  in.nodes.push_back(pick.q);
  in.depth.push_back(zInserted);
  in.wallNode.push_back(false);
  Stage4Mesh after = buildMeshFromCdtInput(std::move(in), env.mesh.quant, env.mesh.chart);

  const MeshSnapshot afterSnap = captureSnapshot(after.tin);
  const LocalityBox box{static_cast<double>(pick.q.x) - sideGrid, static_cast<double>(pick.q.y) - sideGrid,
                        static_cast<double>(pick.q.x) + sideGrid, static_cast<double>(pick.q.y) + sideGrid};
  const MeshDiff diff = diffSnapshots(before, afterSnap, &box);
  return InsertOutcome{std::move(after), zInserted, inBracket, diff};
}

PointPick pickAtWorld(const Stage4Mesh &mesh, double wx, double wy)
{
  const Point q = mesh.quant.toGrid(wx, wy);
  const int f = locateFace(mesh.dcel, q, 0);
  if (f < 0 || !strictlyInsideFace(mesh.tin, f, q))
  {
    return PointPick{-1, q};
  }
  for (const Point &v : mesh.tin.ct.mesh.vertices) // dedup by exact coordinate, mirrors refine.cpp
  {
    if (v == q)
    {
      return PointPick{-1, q};
    }
  }
  return PointPick{f, q};
}

PointPick pickNextProduction(const Stage4Mesh &mesh)
{
  RefineParams rp = upscaleRefineParams();
  rp.maxIterations = 1;
  const UpscaleAuditReport report = runUpscaleAudit(mesh, rp);
  if (report.diff.createdVertices.empty())
  {
    return PointPick{-1, Point{}};
  }
  const Point q = report.afterTin.ct.mesh.vertices[static_cast<std::size_t>(report.diff.createdVertices.front())];
  return PointPick{locateFace(mesh.dcel, q, 0), q};
}

ProbeContext probeContext(const ProbeEnv &env, int face, Point q)
{
  ProbeContext ctx;
  ctx.trace = anisoEstimateTrace(env.mesh.tin, env.mesh.dcel, env.mesh.af, face, q);
  ctx.flat = isFlatFace(env.mesh.tin, face);
  ctx.wallPath = faceOnWallPath(env.mesh, env.wf, face);
  ctx.hss = hormannAtDepth(env.ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, ctx.trace.naive);
  // faceSlope (geomorph/slope.cpp) returns depth-per-GRID-UNIT; world (per-meter) gradient is per-axis
  // (135) — dz/dx by scaleX, dz/dy by scaleY — the same as surface_diag.cpp's faceGradWorld.
  const FaceSlope &fs = env.mesh.af.grads[static_cast<std::size_t>(face)];
  ctx.grad = {fs.dzdx * env.mesh.quant.scaleX(), fs.dzdy * env.mesh.quant.scaleY()};

  // Mean correspondence spacing over the face's corners, skipping the 0.0 sentinel
  // hLocalFromCorrespondence returns for corners with no contour correspondence (soundings,
  // coastline, generalized-away vertices) — averaging 0 as a real width understates it up to 3x.
  // NB this is the correspondence spacing, NOT the estimator's actual bandwidth base: af.hLocal is
  // empty on the default buildLabScene path, so anisoEstimateTrace fell back to meanIncidentLen.
  const std::vector<double> hLoc = hLocalFromCorrespondence(env.mesh.chart, env.mesh.dcel);
  const Triangle &t = env.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  double hSum = 0.0;
  int hN = 0;
  for (const int v : {t.a, t.b, t.c})
  {
    if (hLoc[static_cast<std::size_t>(v)] > 0.0)
    {
      hSum += hLoc[static_cast<std::size_t>(v)];
      ++hN;
    }
  }
  ctx.hLocalMean = hN > 0 ? hSum / hN : 0.0;
  ctx.hLocalFromEstimator = !env.mesh.af.hLocal.empty();

  ctx.zTruth = truthAtNearest(env.truth, env.mesh.quant.toWorldX(q.x), env.mesh.quant.toWorldY(q.y));
  return ctx;
}

LocalScore scoreWindow(const ProbeEnv &env, Point centerQ, double sideGrid, double midLevel, int k)
{
  LocalScore sc;
  const Window win{centerQ, sideGrid};
  accumulateRmse(env, win, sc);
  accumulateWrinkle(env, win, sc);
  accumulateMidIso(env, win, midLevel, k, sc);
  return sc;
}

double midChartLevel(const std::vector<double> &levels, double z)
{
  double lo = 0.0; // datum: nothing shallower than chart zero (mirrors upscale_lab's chartBracket)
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
  return 0.5 * (lo + hi);
}

namespace
{

constexpr double kFieldWorseMarginM = 0.25; // "visibly worse than naive" threshold for the field eye

// Bucket index of a Case1 route decision: 0=hss, 1=naive(shoal/bridge/strip-refuse), 2=flat, 3=wall.
int routeBucket(const Case1Route &r)
{
  if (r.wall)
  {
    return 3;
  }
  if (r.flat)
  {
    return 2;
  }
  return r.shoalAnchored || r.bridged || !r.hssOk ? 1 : 0;
}

void accumulateFieldNode(const ProbeEnv &env, int face, Point q, double zt, std::array<FieldAuditRow, 4> &rows)
{
  const Case1Route r = case1Route(env, face, q);
  const double naive = baryDepth(env.mesh.tin, face, q);
  const double eNaive = std::fabs(naive - zt);
  const double eGeo = std::fabs(geomorphDepthAt(env.mesh, env.wf, face, q) - zt);
  const double eCase1 = std::fabs(r.z - zt);
  FieldAuditRow &row = rows[static_cast<std::size_t>(routeBucket(r))];
  ++row.n;
  row.sumAbsNaive += eNaive;
  row.sumAbsGeo += eGeo;
  row.sumAbsCase1 += eCase1;
  row.maxAbsCase1 = std::max(row.maxAbsCase1, eCase1);
  if (eCase1 - eNaive > row.worstRegr) // track the worst REGRESSION vs naive, not the worst absolute
  {
    row.worstRegr = eCase1 - eNaive;
    row.worstX = env.mesh.quant.toWorldX(q.x);
    row.worstY = env.mesh.quant.toWorldY(q.y);
    row.worstTruth = zt;
    row.worstNaive = naive;
    row.worstCase1 = r.z;
  }
  row.worseThanNaive += eCase1 - eNaive > kFieldWorseMarginM ? 1 : 0;
}

} // namespace

void forEachInHullTruthNode(const Stage4Mesh &mesh, const TruthField &truth, int stride,
                            const std::function<void(int, Point, int, int)> &fn)
{
  const int step = std::max(1, stride);
  int hint = 0;
  for (int j = 0; j < truth.ny(); j += step) // deterministic index-order walk, not hash-order
  {
    for (int i = 0; i < truth.nx(); i += step)
    {
      const Point q = mesh.quant.toGrid(truth.worldX(i), truth.worldY(j));
      const int f = locateFace(mesh.dcel, q, hint);
      if (f < 0)
      {
        continue; // outside the hull
      }
      hint = f;
      fn(f, q, i, j);
    }
  }
}

std::array<FieldAuditRow, 4> fieldAudit(const ProbeEnv &env, int stride)
{
  std::array<FieldAuditRow, 4> rows{};
  forEachInHullTruthNode(env.mesh, env.truth, stride, [&](int f, Point q, int i, int j)
                         { accumulateFieldNode(env, f, q, env.truth.at(i, j), rows); });
  return rows;
}

namespace
{

// Winning-node bookkeeping the argmax pass needs but CellWorst does not expose to callers: the
// (face, grid-point) of the current per-cell max, so the second pass (#125 §2 pseudocode) can call
// zByRule directly instead of re-locating.
struct CellWinner
{
  int face = -1;
  Point q;
};

// One truth-grid node's raw readings, bundled so accumulateWorstNode stays under CLAUDE.md's
// params-<=4 threshold.
struct NodeSample
{
  double wx = 0.0, wy = 0.0, zt = 0.0, naive = 0.0;
  int face = -1;
  Point q;
};

int cellIndex(double coord, double origin, double cellSize, int cells)
{
  const int c = cellSize > 0.0 ? static_cast<int>(std::floor((coord - origin) / cellSize)) : 0;
  return std::clamp(c, 0, cells - 1);
}

// Cell dimensions bundled with the truth field's own extent (CLAUDE.md params-<=4: walkArgmax
// would otherwise need cellsX, cellsY, x0, y0, cellW, cellH as six separate arguments).
struct CellGrid
{
  int cellsX = 0, cellsY = 0;
  double x0 = 0.0, y0 = 0.0, cellW = 0.0, cellH = 0.0;
};

CellGrid makeCellGrid(const TruthField &truth, int cellsX, int cellsY)
{
  CellGrid g;
  g.cellsX = cellsX;
  g.cellsY = cellsY;
  g.x0 = truth.worldX(0);
  g.y0 = truth.worldY(0);
  g.cellW = (truth.worldX(truth.nx() - 1) - g.x0) / cellsX;
  g.cellH = (truth.worldY(truth.ny() - 1) - g.y0) / cellsY;
  return g;
}

std::vector<CellWorst> initCellGrid(int cellsX, int cellsY)
{
  std::vector<CellWorst> cells(static_cast<std::size_t>(cellsX) * static_cast<std::size_t>(cellsY));
  for (int row = 0; row < cellsY; ++row)
  {
    for (int col = 0; col < cellsX; ++col)
    {
      CellWorst &c = cells[static_cast<std::size_t>(row) * cellsX + col];
      c.col = col;
      c.row = row;
    }
  }
  return cells;
}

// Bump the cell's node count; replace the cell's argmax winner if this node's naive error is the
// new per-cell maximum (the first in-hull node in a cell always seeds it).
void accumulateWorstNode(std::size_t idx, const NodeSample &s, std::vector<CellWorst> &cells,
                         std::vector<CellWinner> &winners)
{
  CellWorst &c = cells[idx];
  ++c.n;
  const double err = std::fabs(s.naive - s.zt);
  if (c.n == 1 || err > c.absNaiveErr)
  {
    c.absNaiveErr = err;
    c.x = s.wx;
    c.y = s.wy;
    c.truth = s.zt;
    c.naive = s.naive;
    winners[idx] = CellWinner{s.face, s.q};
  }
}

// Second pass (#125 §2 pseudocode): at each cell's winning node, read geo/hss/case1 by calling
// zByRule directly on the stored (face, q) — cells with no in-hull node (n==0) stay all-zero.
void fillWinnerEstimators(const ProbeEnv &env, const std::vector<CellWinner> &winners, std::vector<CellWorst> &cells)
{
  for (std::size_t idx = 0; idx < cells.size(); ++idx)
  {
    if (winners[idx].face < 0)
    {
      continue;
    }
    CellWorst &c = cells[idx];
    const CellWinner &w = winners[idx];
    c.geo = zByRule(env, ZRule::Geo, w.face, w.q);
    c.hss = zByRule(env, ZRule::Hss, w.face, w.q);
    c.case1 = zByRule(env, ZRule::Case1, w.face, w.q);
  }
}

// First pass (#125 §2 pseudocode): deterministic index-order walk over the truth grid, same shape
// as fieldAudit's own walk (warm locateFace hint), feeding each in-hull node's naive error into
// its cell's argmax.
void walkArgmax(const ProbeEnv &env, const CellGrid &g, std::vector<CellWorst> &cells, std::vector<CellWinner> &winners)
{
  int hint = 0;
  for (int j = 0; j < env.truth.ny(); ++j)
  {
    for (int i = 0; i < env.truth.nx(); ++i)
    {
      const double wx = env.truth.worldX(i);
      const double wy = env.truth.worldY(j);
      const Point q = env.mesh.quant.toGrid(wx, wy);
      const int f = locateFace(env.mesh.dcel, q, hint);
      if (f < 0)
      {
        continue; // outside the hull
      }
      hint = f;
      const int col = cellIndex(wx, g.x0, g.cellW, g.cellsX);
      const int row = cellIndex(wy, g.y0, g.cellH, g.cellsY);
      const std::size_t idx = static_cast<std::size_t>(row) * g.cellsX + col;
      accumulateWorstNode(idx, NodeSample{wx, wy, env.truth.at(i, j), baryDepth(env.mesh.tin, f, q), f, q}, cells,
                          winners);
    }
  }
}

} // namespace

std::vector<CellWorst> worstVsNaivePerCell(const ProbeEnv &env, int cellsX, int cellsY)
{
  std::vector<CellWorst> cells = initCellGrid(cellsX, cellsY);
  std::vector<CellWinner> winners(cells.size());
  walkArgmax(env, makeCellGrid(env.truth, cellsX, cellsY), cells, winners);
  fillWinnerEstimators(env, winners, cells);
  return cells;
}

} // namespace leadline
