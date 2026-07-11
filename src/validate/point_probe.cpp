#include "validate/point_probe.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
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

// Same predicate as interpolate/refine.cpp's file-local inBracket (z within the containing
// face's corner-depth span) — refine.cpp does not export it, so this is a small mirror, not a
// call into a shared copy.
bool inBracketPredicate(const TinField &tin, int face, double z)
{
  const std::array<double, 3> d = faceDepths(tin, face);
  return z >= std::min({d[0], d[1], d[2]}) && z <= std::max({d[0], d[1], d[2]});
}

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
  sc.isoN = isoStats(nSegs, env.mesh.chart.scale);

  const std::vector<int> faces = facesInWindow(env.mesh.tin, win);
  const TinField subTin = sampledSubTin(SubTinSpec{env.mesh, env.wf, nullptr}, k, &faces);
  const std::vector<Segment> gSegs = clipToWindow(toSegments(contourLevel(subTin, midLevel)), win);
  sc.isoG = isoStats(gSegs, env.mesh.chart.scale);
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
  case ZRule::Explicit:
    return explicitZ;
  }
  return explicitZ;
}

InsertOutcome insertProbe(const ProbeEnv &env, const PointPick &pick, ZRule rule, double explicitZ, double sideGrid)
{
  if (pick.face < 0) // rejected pick (PointPick contract): never index triangles[(size_t)-1]
  {
    return InsertOutcome{env.mesh, 0.0, false, MeshDiff{}}; // empty diff -> caller sees created!=1 breach
  }
  const double zInserted = zByRule(env, rule, pick.face, pick.q, explicitZ);
  const bool inBracket = inBracketPredicate(env.mesh.tin, pick.face, zInserted);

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
  // faceSlope (geomorph/slope.cpp) returns depth-per-GRID-UNIT; world (per-meter) gradient needs
  // the same *scale as surface_diag.cpp's faceGradWorld.
  const FaceSlope &fs = env.mesh.af.grads[static_cast<std::size_t>(face)];
  const double scale = env.mesh.quant.scale();
  ctx.grad = {fs.dzdx * scale, fs.dzdy * scale};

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

} // namespace leadline
