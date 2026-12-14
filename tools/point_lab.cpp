// POINT LAB (#122): insert ONE point into a ready surface with a chosen z-rule, look at a few
// numbers + (on demand, tools/plot_point_lab.py, commit 11) a small window PNG, judge whether the
// surface moved closer to truth. Commit 9 skeleton: --pick next only, --z p1|geo|hss|<value>;
// --at/--spot/--group + stdout plot data land in backlog #122 commit 10. stderr = the промер,
// <=25 lines (§4.3) — the tool NEVER prints a verdict, that is the agent's judgment (§6). On a
// HARD invariant breach (created!=1, movedSource!=0, bracket FAIL) the tool exits non-zero
// (escalation rule b) instead of scoring. Logic C++, deterministic; no plotting here.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "contour_extract.h"
#include "contour_tin.h"
#include "geomorph/feature_support.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "quantizer.h"
#include "stage4_sampler.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/iso_eye.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"

using namespace leadline;

namespace
{

void usage(const char *prog)
{
  std::fprintf(
      stderr,
      "usage: %s <v1|v2> [--pick next | --at WX WY] [--z p1|geo|hss|case1|<value>] [--window METERS] [--k N]\n"
      "          [--method mls|tangent|ct]  (geo surface variant: MlsC0 | tangent-plane blend | Clough-Tocher C1)\n"
      "          [--decluster]   (#123: cell-declustered MLS stencil weights on the BEFORE mesh)\n"
      "          [--score]       (opt-in: heavy window RMSE/wrinkle/iso; default = fast point check)\n"
      "  (--spot/--group land in backlog #122 commit 10)\n",
      prog);
}

struct Args
{
  std::string scene;
  std::string pickMode = "next";
  std::string zStr = "p1";
  double atX = 0.0; // --at world coords (pickMode == "at")
  double atY = 0.0;
  double windowM = -1.0; // <0 = §8 default: 4 x faceMeanEdge of the containing face
  int k = 4;
  bool decluster = false;     // #123 knob; the rebuilt AFTER-mesh keeps defaults (rmseGEO_after unaffected)
  bool score = false;         // opt-in heavy window RMSE/wrinkle/iso; default = fast point check only
  double hscale = -1.0;       // >0 overrides af.params.hScale (MLS bandwidth multiplier) — sweep knob
  int kring = -1;             // >=0 overrides af.params.kRing (stencil radius) — sweep knob
  std::string method = "mls"; // geo surface variant: mls (default) | tangent | ct — measure the gradient-primary paths
};

bool parseArgs(int argc, char **argv, Args &a)
{
  if (argc < 2 || (std::string(argv[1]) != "v1" && std::string(argv[1]) != "v2"))
  {
    return false;
  }
  a.scene = argv[1];
  for (int i = 2; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--pick" && i + 1 < argc)
    {
      a.pickMode = argv[++i];
    }
    else if (arg == "--at" && i + 2 < argc)
    {
      a.pickMode = "at";
      a.atX = std::atof(argv[++i]);
      a.atY = std::atof(argv[++i]);
    }
    else if (arg == "--z" && i + 1 < argc)
    {
      a.zStr = argv[++i];
    }
    else if (arg == "--window" && i + 1 < argc)
    {
      a.windowM = std::atof(argv[++i]);
    }
    else if (arg == "--k" && i + 1 < argc)
    {
      a.k = std::atoi(argv[++i]);
    }
    else if (arg == "--decluster")
    {
      a.decluster = true;
    }
    else if (arg == "--score")
    {
      a.score = true;
    }
    else if (arg == "--hscale" && i + 1 < argc)
    {
      a.hscale = std::atof(argv[++i]);
    }
    else if (arg == "--kring" && i + 1 < argc)
    {
      a.kring = std::atoi(argv[++i]);
    }
    else if (arg == "--method" && i + 1 < argc)
    {
      a.method = argv[++i];
      if (a.method != "mls" && a.method != "tangent" && a.method != "ct")
      {
        return false;
      }
    }
    else
    {
      return false;
    }
  }
  return true;
}

bool parseZRule(const std::string &s, ZRule &rule, double &explicitZ)
{
  static const std::array<std::pair<const char *, ZRule>, 4> kNamed = {
      {{"p1", ZRule::P1}, {"geo", ZRule::Geo}, {"hss", ZRule::Hss}, {"case1", ZRule::Case1}}};
  for (const auto &nr : kNamed)
  {
    if (s == nr.first)
    {
      rule = nr.second;
      return true;
    }
  }
  char *end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (end == s.c_str() || *end != '\0')
  {
    return false;
  }
  rule = ZRule::Explicit;
  explicitZ = v;
  return true;
}

const char *zRuleName(ZRule r)
{
  switch (r)
  {
  case ZRule::P1:
    return "p1";
  case ZRule::Geo:
    return "geo";
  case ZRule::Hss:
    return "hss";
  case ZRule::Case1:
    return "case1";
  case ZRule::Explicit:
    return "explicit";
  }
  return "?";
}

// upscale_lab.cpp's private printCornerTrace format (§4.3) + the h= column (#123: the bandwidth
// actually used is the number that explains window-vs-feature smearing); upscale_lab.cpp itself
// stays outside the action surface (backlog #122 §10), so this is a fresh copy, not a call.
void printCornerTrace(const CornerTrace &c, double naive, double scale)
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
  std::fprintf(stderr,
               "  corner v=%-5d w=%.2f coh=%.2f ring=%-3d h=%-4.0f range=[%6.2f,%6.2f] fit=%7.2f%s -> wants %+6.2f, "
               "adds %+6.3f\n",
               c.vertex, c.baryW, c.coh, c.ringNodes, c.h / scale, c.ringLo, c.ringHi, c.mlsRaw,
               cut ? " CLAMPED" : "        ", c.mlsClamped - naive, c.contribution);
}

// Truth's own mid-isobath at midLevel, clipped to the window: context only (the truth surface
// doesn't change before/after, so this is not part of LocalScore's before/after pair) — a one-off
// CLI computation over already-public functions (extractLevel, isoStats), keeping point_probe
// itself untouched in this commit (backlog #122 §10 action surface).
IsoStats truthIsoStats(const TruthField &truth, const Quantizer &quant, Point centerQ, double sideGrid, double midLevel)
{
  std::vector<Segment> segs;
  for (const Segment &s : extractLevel(truth, midLevel, quant, {}))
  {
    const Point mid{(s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2};
    if (std::fabs(static_cast<double>(mid.x - centerQ.x)) <= sideGrid &&
        std::fabs(static_cast<double>(mid.y - centerQ.y)) <= sideGrid)
    {
      segs.push_back(s);
    }
  }
  return isoStatsPerAxis(segs, quant.scaleX(), quant.scaleY());
}

// stdout plot data for tools/plot_point_lab.py (window only — cropping is C++'s job, §4.3): a
// diff grid (geomorph(after) - truth), the naive mid-isobath BEFORE (NB) and AFTER (NA), the truth
// mid-isobath (T), and the inserted point (PT). All world meters.
void emitWindowIso(const char *tag, const TinField &tin, const Quantizer &q, double midLevel, Point centerQ,
                   double sideGrid)
{
  for (const Segment &s : toSegments(contourLevel(tin, midLevel)))
  {
    const Point mid{(s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2};
    if (std::fabs(static_cast<double>(mid.x - centerQ.x)) <= sideGrid &&
        std::fabs(static_cast<double>(mid.y - centerQ.y)) <= sideGrid)
    {
      std::printf("%s %.2f %.2f %.2f %.2f\n", tag, q.toWorldX(s.a.x), q.toWorldY(s.a.y), q.toWorldX(s.b.x),
                  q.toWorldY(s.b.y));
    }
  }
}

void emitPlot(const Stage4Mesh &before, const InsertOutcome &out, const WallField &afterWf, const TruthField &truth,
              Point centerQ, double sideGrid, double midLevel, double z)
{
  const Quantizer &q = before.quant;
  constexpr int kN = 60;
  // Outer square covering the whole grid-space window on either axis (diagnostic plot only).
  const double half = sideGrid / std::min(q.scaleX(), q.scaleY());
  const double cx = q.toWorldX(centerQ.x);
  const double cy = q.toWorldY(centerQ.y);
  const double step = 2.0 * half / (kN - 1);
  std::printf("GRID %d %d\n", kN, kN);
  int hint = 0;
  for (int j = 0; j < kN; ++j)
  {
    for (int i = 0; i < kN; ++i)
    {
      const double wx = cx - half + i * step;
      const double wy = cy - half + j * step;
      const Point gp = q.toGrid(wx, wy);
      const int f = locateFace(out.after.dcel, gp, hint);
      double diff = 0.0;
      if (f >= 0)
      {
        hint = f;
        const int ti =
            std::clamp(static_cast<int>(std::lround((wx - truth.worldX(0)) / truth.dx())), 0, truth.nx() - 1);
        const int tj =
            std::clamp(static_cast<int>(std::lround((wy - truth.worldY(0)) / truth.dy())), 0, truth.ny() - 1);
        diff = geomorphDepthAt(out.after, afterWf, f, gp) - truth.at(ti, tj);
      }
      std::printf("%.2f %.2f %.4f\n", wx, wy, diff);
    }
  }
  emitWindowIso("NB", before.tin, q, midLevel, centerQ, sideGrid);
  emitWindowIso("NA", out.after.tin, q, midLevel, centerQ, sideGrid);
  for (const Segment &s : extractLevel(truth, midLevel, q, {}))
  {
    const Point mid{(s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2};
    if (std::fabs(static_cast<double>(mid.x - centerQ.x)) <= sideGrid &&
        std::fabs(static_cast<double>(mid.y - centerQ.y)) <= sideGrid)
    {
      std::printf("T %.2f %.2f %.2f %.2f\n", q.toWorldX(s.a.x), q.toWorldY(s.a.y), q.toWorldX(s.b.x),
                  q.toWorldY(s.b.y));
    }
  }
  std::printf("PT %.2f %.2f %.3f\n", cx, cy, z);
}

// Independently recomputed metre distances to the two HSS rungs. production Hormann keeps grid-space
// distances (its own numeric contract); this readout interprets the same nearest-point geometry per axis.
std::pair<double, double> hssDistancesM(const LevelLines &ll, Point q, double zRef, const Quantizer &quant)
{
  const int i = rungPairAt(ll, zRef);
  const std::array<double, 2> p{static_cast<double>(q.x), static_cast<double>(q.y)};
  std::array<double, 2> q1{}, q2{};
  if (i < 0 || !ll.nearestOnRung(i, p, q1) || !ll.nearestOnRung(i + 1, p, q2))
  {
    return {0.0, 0.0};
  }
  return {strip_detail::worldLen(quant, q1[0] - p[0], q1[1] - p[1]),
          strip_detail::worldLen(quant, q2[0] - p[0], q2[1] - p[1])};
}

// MANDATORY line (agent-operable canon, §4.3): a green промер proves only what was actually
// measured — name this run's actual blind spots, not a placeholder.
void printUnverified(const ProbeContext &ctx, const LocalScore &before, const LocalScore &after)
{
  std::vector<std::string> notes;
  if (ctx.wallPath)
  {
    notes.push_back("wall face: ctx trace below is the aniso view, production actually reads wallBaryDepth");
  }
  if (!ctx.hss.ok)
  {
    notes.push_back("HSS strip unbounded here (not between two ladder rungs) -> falls back to P1");
  }
  if (!ctx.hLocalFromEstimator)
  {
    notes.push_back("hLocal shown is correspondence spacing, NOT the estimator's base (af.hLocal empty -> "
                    "trace used meanIncidentLen)");
  }
  if (after.measuredEdges < after.windowFreeEdges)
  {
    notes.push_back("wrinkle scope: only " + std::to_string(after.measuredEdges) + "/" +
                    std::to_string(after.windowFreeEdges) + " window free edges measurable (rest sliver-blind)");
  }
  if (before.n < 30 || after.n < 30)
  {
    notes.push_back("window n<30: rmse is noisy");
  }
  if (notes.empty())
  {
    notes.push_back("nothing flagged: wall/HSS/window-n all nominal for this window");
  }
  std::fprintf(stderr, "unverified: ");
  for (std::size_t i = 0; i < notes.size(); ++i)
  {
    std::fprintf(stderr, "%s%s", i > 0 ? "; " : "", notes[i].c_str());
  }
  std::fprintf(stderr, "\n");
}

} // namespace

int main(int argc, char **argv)
{
  Args a;
  if (!parseArgs(argc, argv, a))
  {
    usage(argv[0]);
    return 2;
  }
  if (a.pickMode != "next" && a.pickMode != "at")
  {
    std::fprintf(stderr, "point_lab: --pick %s not yet supported (backlog #122 commit 10: --spot/--group)\n",
                 a.pickMode.c_str());
    return 2;
  }
  ZRule rule = ZRule::P1;
  double explicitZ = 0.0;
  if (!parseZRule(a.zStr, rule, explicitZ))
  {
    std::fprintf(stderr, "point_lab: bad --z '%s' (expected p1|geo|hss|case1|<value>)\n", a.zStr.c_str());
    return 2;
  }

  LabScene sc = buildLabScene(a.scene);
  sc.mesh.af.params.declusterStencil = a.decluster; // fit-time knob only, precomputation untouched
  if (a.hscale > 0.0)
  {
    sc.mesh.af.params.hScale = a.hscale; // sweep: shrink/grow the MLS bandwidth
  }
  if (a.kring >= 0)
  {
    sc.mesh.af.params.kRing = a.kring; // sweep: stencil radius
  }
  if (a.method == "tangent")
  {
    sc.mesh.af.params.method = SurfaceMethod::TangentBlend; // gradient-primary: blend of vertex tangent planes
  }
  else if (a.method == "ct")
  {
    sc.mesh.af.params.method = SurfaceMethod::CloughTocher; // gradient-primary: C1 over per-vertex gradients
  }
  const Stage4Mesh &mesh = sc.mesh;
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const LevelLines ll = buildLevelLines(mesh.chart);

  const PointPick pick = a.pickMode == "at" ? pickAtWorld(mesh, a.atX, a.atY) : pickNextProduction(mesh);
  if (pick.face < 0)
  {
    std::fprintf(stderr, "point_lab: pick failed (%s)\n",
                 a.pickMode == "at" ? "point outside hull / on a node / not strictly inside a face"
                                    : "production refine step inserted nothing");
    return 1;
  }

  // 137: face/window lengths are world metres per axis. A world-sized square maps to a grid ellipse;
  // the finer axis gives the conservative grid side that never under-covers the requested window.
  const double gridPerM = std::max(mesh.quant.scaleX(), mesh.quant.scaleY());
  const double windowM =
      a.windowM > 0.0 ? a.windowM : 4.0 * strip_detail::faceMeanEdgeM(mesh.tin, pick.face, mesh.quant);
  const double sideGrid = 0.5 * windowM * gridPerM;

  const ProbeEnv env{mesh, wf, ll, sc.truth};
  const ProbeContext ctx = probeContext(env, pick.face, pick.q);
  const double wx = mesh.quant.toWorldX(pick.q.x);
  const double wy = mesh.quant.toWorldY(pick.q.y);
  std::fprintf(stderr, "=== step: scene=%s pick=%s rule=%s point (%.1f,%.1f) face=%d window=%.0fm\n", a.scene.c_str(),
               a.pickMode.c_str(), zRuleName(rule), wx, wy, pick.face, windowM);
  std::fprintf(stderr,
               "ctx: flat=%s wall=%s | naive=%.2f geo=%.2f hss=%.2f(%s) TRUTH=%.2f | grad=(%.3f,%.3f) hLocal=%.0fm\n",
               ctx.flat ? "yes" : "no", ctx.wallPath ? "yes" : "no", ctx.trace.naive,
               geomorphDepthAt(mesh, wf, pick.face, pick.q), ctx.hss.c1, ctx.hss.ok ? "ok" : "n/a", ctx.zTruth,
               ctx.grad[0], ctx.grad[1], ctx.hLocalMean / gridPerM);
  if (ctx.hss.ok)
  {
    const std::pair<double, double> dm = hssDistancesM(ll, pick.q, ctx.trace.naive, mesh.quant);
    std::fprintf(
        stderr,
        "hss inputs: strip[%.1f,%.1f] d1=%.0fm(->l1 shallow) d2=%.0fm(->l2 deep) frac=%.2f | lin=%.2f c1=%.2f\n",
        ctx.hss.l1, ctx.hss.l2, dm.first, dm.second, ctx.hss.d1 / (ctx.hss.d1 + ctx.hss.d2), ctx.hss.lin, ctx.hss.c1);
  }
  if (a.decluster)
  {
    std::fprintf(stderr, "mode: decluster=on (#123; AFTER-mesh field stays default)\n");
  }
  if (rule == ZRule::Case1)
  {
    const Case1Route c1 = case1Route(env, pick.face, pick.q);
    const char *why = c1.flat || c1.wall ? "naive (flat/wall silence)"
                      : !c1.hssOk        ? "naive (strip refused)"
                      : c1.shoalAnchored ? "naive (shoal sounding anchors)"
                      : c1.bridged       ? "naive (face escapes strip: bridge triangle)"
                                         : "hss";
    std::fprintf(stderr, "case1: flat=%s wall=%s hssOk=%s shoalAnchored=%s bridged=%s shoalNodes=%d -> %s\n",
                 c1.flat ? "yes" : "no", c1.wall ? "yes" : "no", c1.hssOk ? "yes" : "no",
                 c1.shoalAnchored ? "yes" : "no", c1.bridged ? "yes" : "no", c1.shoalNodes, why);
  }
  for (const CornerTrace &c : ctx.trace.corner)
  {
    printCornerTrace(c, ctx.trace.naive, gridPerM);
  }

  const InsertOutcome out = insertProbe(env, pick, rule, explicitZ, sideGrid);
  const std::array<double, 3> fd = faceDepths(mesh.tin, pick.face);
  const double lo = std::min({fd[0], fd[1], fd[2]});
  const double hi = std::max({fd[0], fd[1], fd[2]});
  // OK/FAIL judges the CHART-interval envelope (HANDOFF §2 contract; #123) — the same pair
  // insertProbe's predicate used; the face-corner span stays printed as context.
  const std::pair<double, double> cb = chartIntervalBracket(ll, lo, hi);
  std::fprintf(stderr,
               "insert: z=%.3f rule=%s bracket chart[%.2f,%.2f] %s face[%.2f,%.2f] | created=%zu movedSource=%zu "
               "maxZDelta=%.3f locality %s\n",
               out.zInserted, zRuleName(rule), cb.first, cb.second, out.inBracket ? "OK" : "FAIL", lo, hi,
               out.diff.createdVertices.size(), out.diff.movedSourceVertices.size(), out.diff.maxZDelta,
               out.diff.outsideLocality ? "VIOLATION" : "OK");

  if (out.diff.createdVertices.size() != 1 || !out.diff.movedSourceVertices.empty() || !out.inBracket)
  {
    std::fprintf(stderr, "point_lab: INVARIANT BREACH -- stopping (escalation rule b, backlog #122 §6)\n");
    return 3;
  }

  std::fprintf(stderr, "point: z_ins=%.3f truth@q=%.3f err=%+.3f\n", out.zInserted, ctx.zTruth,
               out.zInserted - ctx.zTruth);

  // The check IS the point: z_ins vs truth AT the point (author 2026-07-12). The window RMSE below
  // averages the surface-vs-truth over ~thousands of truth nodes, but ONE insertion changes only the
  // handful of triangles it touches — so the window signal is diluted to noise AND its cost is ~1 s.
  // Slow + uninformative -> don't do it by default (opt-in via --score for the affected-area look).
  if (!a.score)
  {
    return 0;
  }

  const WallField afterWf = buildWallField(out.after.dcel, out.after.tin);
  const double midLevel = midChartLevel(chartLevelsUnique(mesh.chart), out.zInserted);
  const ProbeEnv afterEnv{out.after, afterWf, ll, sc.truth};
  const LocalScore before = scoreWindow(env, pick.q, sideGrid, midLevel, a.k);
  const LocalScore after = scoreWindow(afterEnv, pick.q, sideGrid, midLevel, a.k);

  const double redP1 = before.rmseP1 > 0.0 ? (before.rmseP1 - after.rmseP1) / before.rmseP1 * 100.0 : 0.0;
  const double redGeo = before.rmseGeo > 0.0 ? (before.rmseGeo - after.rmseGeo) / before.rmseGeo * 100.0 : 0.0;
  std::fprintf(stderr, "window n=%d | rmse P1  %.4f -> %.4f (%+.1f%%) | rmse GEO %.4f -> %.4f (%+.1f%%)\n", before.n,
               before.rmseP1, after.rmseP1, redP1, before.rmseGeo, after.rmseGeo, redGeo);
  std::fprintf(stderr, "wrinkle(win): dihedral mean %.2f->%.2f worst %.1f->%.1f badFolds %d->%d\n",
               before.dihedralMeanDeg, after.dihedralMeanDeg, before.dihedralWorstDeg, after.dihedralWorstDeg,
               before.badFolds, after.badFolds);
  std::fprintf(stderr,
               "mid-iso L=%.2f(win): N comp %zu->%zu len %.0f->%.0fm turn %.1f->%.1fdeg | G comp %zu->%zu len "
               "%.0f->%.0fm turn %.1f->%.1fdeg\n",
               midLevel, before.isoN.components, after.isoN.components, before.isoN.lengthM, after.isoN.lengthM,
               before.isoN.meanTurnDeg, after.isoN.meanTurnDeg, before.isoG.components, after.isoG.components,
               before.isoG.lengthM, after.isoG.lengthM, before.isoG.meanTurnDeg, after.isoG.meanTurnDeg);

  const IsoStats truthIso = truthIsoStats(sc.truth, mesh.quant, pick.q, sideGrid, midLevel);
  std::fprintf(stderr, "truth iso: T comp %zu len %.0fm turn %.1fdeg\n", truthIso.components, truthIso.lengthM,
               truthIso.meanTurnDeg);

  printUnverified(ctx, before, after);
  emitPlot(mesh, out, afterWf, sc.truth, pick.q, sideGrid, midLevel, out.zInserted);
  return 0;
}
