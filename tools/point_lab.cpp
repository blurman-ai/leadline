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
#include <vector>

#include "contour_extract.h"
#include "contour_tin.h"
#include "geomorph/feature_support.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "stage4.h"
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
  std::fprintf(stderr,
               "usage: %s <v1|v2> [--pick next] [--z p1|geo|hss|<value>] [--window METERS] [--k N]\n"
               "  (--at/--spot/--group land in backlog #122 commit 10)\n",
               prog);
}

struct Args
{
  std::string scene;
  std::string pickMode = "next";
  std::string zStr = "p1";
  double windowM = -1.0; // <0 = §8 default: 4 x faceMeanEdge of the containing face
  int k = 4;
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
    else
    {
      return false;
    }
  }
  return true;
}

bool parseZRule(const std::string &s, ZRule &rule, double &explicitZ)
{
  if (s == "p1")
  {
    rule = ZRule::P1;
    return true;
  }
  if (s == "geo")
  {
    rule = ZRule::Geo;
    return true;
  }
  if (s == "hss")
  {
    rule = ZRule::Hss;
    return true;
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
  case ZRule::Explicit:
    return "explicit";
  }
  return "?";
}

// Matches upscale_lab.cpp's private printCornerTrace format exactly (§4.3 mandates this stderr
// shape); upscale_lab.cpp itself is outside this task's action surface (backlog #122 §10, frozen
// промер), so this is a fresh copy in the new CLI file, not a call into the frozen one.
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

// Truth's own mid-isobath at midLevel, clipped to the window: context only (the truth surface
// doesn't change before/after, so this is not part of LocalScore's before/after pair) — a one-off
// CLI computation over already-public functions (extractLevel, isoStats), keeping point_probe
// itself untouched in this commit (backlog #122 §10 action surface).
IsoStats truthIsoStats(const TruthField &truth, const Quantizer &quant, Point centerQ, double sideGrid, double midLevel,
                       double scale)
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
  return isoStats(segs, scale);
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
  const double half = sideGrid / q.scale();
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
  if (a.pickMode != "next")
  {
    std::fprintf(stderr, "point_lab: --pick %s not yet supported (backlog #122 commit 10)\n", a.pickMode.c_str());
    return 2;
  }
  ZRule rule = ZRule::P1;
  double explicitZ = 0.0;
  if (!parseZRule(a.zStr, rule, explicitZ))
  {
    std::fprintf(stderr, "point_lab: bad --z '%s' (expected p1|geo|hss|<value>)\n", a.zStr.c_str());
    return 2;
  }

  const LabScene sc = buildLabScene(a.scene);
  const Stage4Mesh &mesh = sc.mesh;
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const LevelLines ll = buildLevelLines(mesh.chart);

  const PointPick pick = pickNextProduction(mesh);
  if (pick.face < 0)
  {
    std::fprintf(stderr, "point_lab: pick failed (production refine step inserted nothing)\n");
    return 1;
  }

  const double windowM = a.windowM > 0.0 ? a.windowM : 4.0 * faceMeanEdge(mesh.tin, pick.face) / mesh.quant.scale();
  const double sideGrid = 0.5 * windowM * mesh.quant.scale();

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
               ctx.grad[0], ctx.grad[1], ctx.hLocalMean / mesh.quant.scale());
  for (const CornerTrace &c : ctx.trace.corner)
  {
    printCornerTrace(c, ctx.trace.naive);
  }

  const InsertOutcome out = insertProbe(env, pick, rule, explicitZ, sideGrid);
  const std::array<double, 3> fd = faceDepths(mesh.tin, pick.face);
  const double lo = std::min({fd[0], fd[1], fd[2]});
  const double hi = std::max({fd[0], fd[1], fd[2]});
  std::fprintf(
      stderr, "insert: z=%.3f rule=%s bracket[%.2f,%.2f] %s | created=%zu movedSource=%zu maxZDelta=%.3f locality %s\n",
      out.zInserted, zRuleName(rule), lo, hi, out.inBracket ? "OK" : "FAIL", out.diff.createdVertices.size(),
      out.diff.movedSourceVertices.size(), out.diff.maxZDelta, out.diff.outsideLocality ? "VIOLATION" : "OK");

  if (out.diff.createdVertices.size() != 1 || !out.diff.movedSourceVertices.empty() || !out.inBracket)
  {
    std::fprintf(stderr, "point_lab: INVARIANT BREACH -- stopping (escalation rule b, backlog #122 §6)\n");
    return 3;
  }

  std::fprintf(stderr, "point: z_ins=%.3f truth@q=%.3f err=%+.3f\n", out.zInserted, ctx.zTruth,
               out.zInserted - ctx.zTruth);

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

  const IsoStats truthIso = truthIsoStats(sc.truth, mesh.quant, pick.q, sideGrid, midLevel, mesh.chart.scale);
  std::fprintf(stderr, "truth iso: T comp %zu len %.0fm turn %.1fdeg\n", truthIso.components, truthIso.lengthM,
               truthIso.meanTurnDeg);

  printUnverified(ctx, before, after);
  emitPlot(mesh, out, afterWf, sc.truth, pick.q, sideGrid, midLevel, out.zInserted);
  return 0;
}
