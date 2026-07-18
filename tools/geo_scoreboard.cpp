// GEO_SCOREBOARD (#131): the per-category fidelity + smoothness scoreboard — BRIEF §7 materialized.
// One deterministic run prints, for every geomorphological category (rows), each estimator's
// accuracy (n, mean|err|, worst signed err @world, bracket violations) and, per category, the
// isobath smoothness (IsoStats + free-edge dihedral) of each surface family vs truth. NUMBERS ONLY —
// the agent forms err = value − truth and the verdict (canon #100). Logic C++, deterministic; no plot.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "contour_extract.h"
#include "contour_tin.h"
#include "geomorph/feature_support.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/hormann_profile.h"
#include "seabed.h"
#include "seabed_verif.h"
#include "validate/iso_eye.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"
#include "validate/scoreboard.h"

using namespace leadline;

namespace
{

// One parsed --sweep NAME=LO:HI:STEP argument, before it is expanded into concrete values.
struct SweepArg
{
  bool present = false;
  SweepKnob knob = SweepKnob::AMax;
  std::string name;
  double lo = 0.0, hi = 0.0, step = 1.0;
};

struct Args
{
  std::string scene = "v2";
  int stride = 2;
  int k = 4;
  bool smooth = true;
  std::array<bool, kEstColCount> methods{true, true, true, true, true, true};
  SweepArg sweep;
  std::string sweepRaw; // set iff --sweep was seen at all, even if parseSweep rejected it
};

const std::array<const char *, kEstColCount> kEstNames{"naive", "mls", "tangent", "ct", "hss", "case1"};

const std::array<std::pair<const char *, SweepKnob>, 5> kSweepKnobNames{{{"aMax", SweepKnob::AMax},
                                                                         {"kRing", SweepKnob::KRing},
                                                                         {"hScale", SweepKnob::HScale},
                                                                         {"decluster", SweepKnob::Decluster},
                                                                         {"tension", SweepKnob::Tension}}};

// Parses "name=lo:hi:step" (§2/§3 of #132). Returns present=false (caller reports) on a bad shape
// or an unknown knob name — never guesses.
SweepArg parseSweep(const std::string &arg)
{
  SweepArg s;
  const std::size_t eq = arg.find('=');
  if (eq == std::string::npos)
  {
    return s;
  }
  s.name = arg.substr(0, eq);
  const std::string range = arg.substr(eq + 1);
  const std::size_t c1 = range.find(':');
  const std::size_t c2 = c1 == std::string::npos ? std::string::npos : range.find(':', c1 + 1);
  if (c1 == std::string::npos || c2 == std::string::npos)
  {
    return s;
  }
  for (const auto &[name, knob] : kSweepKnobNames)
  {
    if (s.name == name)
    {
      s.knob = knob;
      s.present = true;
    }
  }
  if (!s.present)
  {
    return s;
  }
  s.lo = std::atof(range.substr(0, c1).c_str());
  s.hi = std::atof(range.substr(c1 + 1, c2 - c1 - 1).c_str());
  s.step = std::atof(range.substr(c2 + 1).c_str());
  return s;
}

// lo, lo+step, ... up to hi inclusive (index-based to avoid float drift across many additions).
std::vector<double> sweepValues(const SweepArg &s)
{
  std::vector<double> values;
  if (s.step <= 0.0 || s.hi < s.lo)
  {
    return values;
  }
  const int count = static_cast<int>(std::round((s.hi - s.lo) / s.step)) + 1;
  values.reserve(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i)
  {
    values.push_back(s.lo + static_cast<double>(i) * s.step);
  }
  return values;
}

void parseMethods(const std::string &csv, std::array<bool, kEstColCount> &out)
{
  out.fill(false);
  std::size_t start = 0;
  while (start <= csv.size())
  {
    const std::size_t comma = csv.find(',', start);
    const std::string tok = csv.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
    for (int e = 0; e < kEstColCount; ++e)
    {
      out[static_cast<std::size_t>(e)] =
          out[static_cast<std::size_t>(e)] || tok == kEstNames[static_cast<std::size_t>(e)];
    }
    if (comma == std::string::npos)
    {
      break;
    }
    start = comma + 1;
  }
}

void applyPositional(int pos, const std::string &arg, Args &a)
{
  if (pos == 0)
  {
    a.scene = arg;
  }
  else if (pos == 1)
  {
    a.stride = std::atoi(arg.c_str());
  }
}

Args parseArgs(int argc, char **argv)
{
  Args a;
  int pos = 0;
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--methods" && i + 1 < argc)
    {
      parseMethods(argv[++i], a.methods);
    }
    else if (arg == "--k" && i + 1 < argc)
    {
      a.k = std::atoi(argv[++i]);
    }
    else if (arg == "--no-smooth")
    {
      a.smooth = false;
    }
    else if (arg == "--sweep" && i + 1 < argc)
    {
      a.sweepRaw = argv[++i];
      a.sweep = parseSweep(a.sweepRaw);
    }
    else
    {
      applyPositional(pos++, arg, a);
    }
  }
  return a;
}

NodeCategorizer worldCategorizer(const std::string &scene)
{
  if (scene == "v1")
  {
    return [p = SeabedParams{}](double wx, double wy) { return categorizeV1Node(p, wx, wy); };
  }
  return [p = VerifSeabedParams{}](double wx, double wy) { return categorizeV2Node(p, wx, wy); };
}

void printCatRow(int c, const std::array<std::array<CatEstStat, kEstColCount>, kGeoCatCount> &grid,
                 const std::array<bool, kEstColCount> &methods)
{
  const auto &row = grid[static_cast<std::size_t>(c)];
  int n = 0;
  for (int e = 0; e < kEstColCount; ++e)
  {
    n = std::max(n, row[static_cast<std::size_t>(e)].n);
  }
  std::printf("%-10s n=%6d", geoCatName(static_cast<GeoCat>(c)), n);
  for (int e = 0; e < kEstColCount; ++e)
  {
    if (!methods[static_cast<std::size_t>(e)])
    {
      continue;
    }
    const CatEstStat &s = row[static_cast<std::size_t>(e)];
    std::printf(" | %s %.3f %+.2f@(%.0f,%.0f) bv%d", kEstNames[static_cast<std::size_t>(e)],
                s.n > 0 ? s.sumAbs / s.n : 0.0, s.worstEst - s.worstTruth, s.worstX, s.worstY, s.bracketViol);
  }
  std::printf("\n");
}

void printErrorsBlock(const ScoreboardGrid &grid, const std::array<bool, kEstColCount> &methods)
{
  std::printf("=== errors: category n | per estimator: mean|err|  worst(signed)@(x,y)  bv=bracketViol ===\n");
  int firstEnabled = 0;
  while (firstEnabled < kEstColCount && !methods[static_cast<std::size_t>(firstEnabled)])
  {
    ++firstEnabled;
  }
  int sumN = 0;
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    printCatRow(c, grid, methods);
    sumN += grid[static_cast<std::size_t>(c)][static_cast<std::size_t>(firstEnabled)].n;
  }
  std::printf("TOTAL      n=%6d\n", sumN); // every node in exactly one category
}

void printDeltaCatRow(int c, const DeltaGrid &grid, const std::array<bool, kEstColCount> &methods)
{
  const auto &row = grid[static_cast<std::size_t>(c)];
  std::printf("%-10s", geoCatName(static_cast<GeoCat>(c)));
  for (int e = 0; e < kEstColCount; ++e)
  {
    if (!methods[static_cast<std::size_t>(e)])
    {
      continue;
    }
    const CatEstDelta &d = row[static_cast<std::size_t>(e)];
    std::printf(" | %s dM%+.3f dW%+.3f mv%d dbv%+d", kEstNames[static_cast<std::size_t>(e)], d.dMean, d.dWorst,
                d.worstMoved ? 1 : 0, d.dBracketViol);
  }
  std::printf("\n");
}

// One DELTA block (§3 of #132): swept-value grid minus baseline, per category × enabled estimator.
// mls/tangent/ct move with an AnisoParams knob; naive/hss/case1 print too (dM/dW/dbv == 0, mv0) —
// the control that proves the sweep is isolated to the geo estimator path (canon #100: values only).
void printSweepValueBlock(double v, const ScoreboardGrid &baseline, const ScoreboardGrid &swept,
                          const std::array<bool, kEstColCount> &methods)
{
  std::printf("--- v=%g ---\n", v);
  const DeltaGrid delta = sweepDelta(baseline, swept);
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    printDeltaCatRow(c, delta, methods);
  }
}

void runSweepMode(const ScoreCtx &ctx, const Args &a)
{
  SweepSpec spec;
  spec.knob = a.sweep.knob;
  spec.values = sweepValues(a.sweep);
  spec.board.stride = a.stride;
  spec.board.methods = a.methods;
  spec.board.categorize = worldCategorizer(a.scene);
  std::printf("=== sweep: knob=%s range=%g:%g:%g (%zu values) ===\n", a.sweep.name.c_str(), a.sweep.lo, a.sweep.hi,
              a.sweep.step, spec.values.size());
  const SweepResult result = runSweep(ctx, spec);
  std::printf("--- baseline (entry params) ---\n");
  printErrorsBlock(result.baseline, a.methods);
  for (std::size_t i = 0; i < spec.values.size(); ++i)
  {
    printSweepValueBlock(spec.values[i], result.baseline, result.perValue[i], a.methods);
  }
}

// Mean truth depth per category (deterministic walk) → each category's mid-ladder isobath level.
std::array<double, kGeoCatCount> categoryLevels(const LabScene &sc, const NodeCategorizer &cat, int stride)
{
  std::array<double, kGeoCatCount> sum{};
  std::array<int, kGeoCatCount> cnt{};
  forEachInHullTruthNode(sc.mesh, sc.truth, stride,
                         [&](int, Point, int i, int j)
                         {
                           const std::size_t c = static_cast<std::size_t>(cat(sc.truth.worldX(i), sc.truth.worldY(j)));
                           sum[c] += sc.truth.at(i, j);
                           ++cnt[c];
                         });
  const std::vector<double> levels = chartLevelsUnique(sc.mesh.chart);
  std::array<double, kGeoCatCount> out{};
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    out[static_cast<std::size_t>(c)] =
        cnt[static_cast<std::size_t>(c)] > 0
            ? midChartLevel(levels, sum[static_cast<std::size_t>(c)] / cnt[static_cast<std::size_t>(c)])
            : 0.0;
  }
  return out;
}

// Everything the per-family smoothness rows share (CLAUDE.md params≤4 → struct).
struct SmoothEnv
{
  const ScoreCtx &ctx;
  std::vector<GeoCat> faceCat;
  NodeCategorizer gridCat;
  int k;
};

void printIsoLine(const char *cat, double level, const char *fam, const IsoStats &s)
{
  std::printf("S %-9s @%.1f %-7s %zu/%d/%.1f/%.1f", cat, level, fam, s.components, s.tiny, s.meanTurnDeg, s.lengthM);
}

SurfaceMethod famMethod(SurfFamily fam)
{
  if (fam == SurfFamily::GeoTangent)
  {
    return SurfaceMethod::TangentBlend;
  }
  return fam == SurfFamily::GeoCt ? SurfaceMethod::CloughTocher : SurfaceMethod::MlsC0;
}

// One family's smoothness row for one category: iso stats, plus (for TIN families) the free-edge
// dihedral at that family's method — geo pair for a geomorph family, naive pair for the naive family.
void printFamilyRow(const SmoothEnv &se, GeoCat c, double level, SurfFamily fam, const char *famName)
{
  const double scale = se.ctx.sc.mesh.chart.scaleX;
  const TinField surf = familySurface(se.ctx, FamilySpec{fam, se.k});
  const IsoStats iso = isoStatsInCategory(toSegments(contourLevel(surf, level)), scale, c, se.gridCat);
  printIsoLine(geoCatName(c), level, famName, iso);
  if (fam != SurfFamily::Hss)
  {
    se.ctx.sc.mesh.af.params.method = famMethod(fam);
    const CatDihedral d = categoryDihedral(se.ctx, se.faceCat, c);
    const bool naiveFam = fam == SurfFamily::Naive;
    std::printf("  dih %.1f/%.1f %.1f E%d A%d", naiveFam ? d.naiveMeanDeg : d.geoMeanDeg,
                naiveFam ? d.naiveWorstDeg : d.geoWorstDeg, d.naiveMeanDeg, d.edges, d.abstained);
  }
  std::printf("\n");
}

void printCategorySmoothness(const SmoothEnv &se, GeoCat c, double level, const std::array<bool, kEstColCount> &methods)
{
  const double scale = se.ctx.sc.mesh.chart.scaleX;
  const IsoStats truthIso =
      isoStatsInCategory(extractLevel(se.ctx.sc.truth, level, se.ctx.sc.mesh.quant), scale, c, se.gridCat);
  printIsoLine(geoCatName(c), level, "truth", truthIso);
  std::printf("\n");
  printFamilyRow(se, c, level, SurfFamily::Naive, "naive");
  const SurfFamily geo[3] = {SurfFamily::GeoMls, SurfFamily::GeoTangent, SurfFamily::GeoCt};
  const char *geoName[3] = {"mls", "tangent", "ct"};
  for (int g = 0; g < 3; ++g)
  {
    if (methods[static_cast<std::size_t>(1 + g)])
    {
      printFamilyRow(se, c, level, geo[g], geoName[g]);
    }
  }
  if (methods[4])
  {
    printFamilyRow(se, c, level, SurfFamily::Hss, "hss");
  }
}

void printSmoothnessBlock(const ScoreCtx &ctx, const NodeCategorizer &worldCat, const Args &a)
{
  const Quantizer &q = ctx.sc.mesh.quant;
  const SmoothEnv se{ctx, faceCategories(ctx.sc.mesh, worldCat),
                     [&worldCat, &q](double gx, double gy) { return worldCat(q.toWorldX(gx), q.toWorldY(gy)); }, a.k};
  const std::array<double, kGeoCatCount> levels = categoryLevels(ctx.sc, worldCat, a.stride);
  std::printf(
      "=== smoothness: S category @level family comp/tiny/turnDeg/lenM [dih famMean/famWorst naiveMean E A] ===\n");
  for (int ci = 0; ci < kGeoCatCount; ++ci)
  {
    const double level = levels[static_cast<std::size_t>(ci)];
    if (level > 0.0) // skip empty categories / those with no bracketing rung
    {
      printCategorySmoothness(se, static_cast<GeoCat>(ci), level, a.methods);
    }
  }
}

} // namespace

int main(int argc, char **argv)
{
  const Args a = parseArgs(argc, argv);
  if (!a.sweepRaw.empty() && !a.sweep.present)
  {
    std::fprintf(stderr,
                 "geo_scoreboard: bad --sweep '%s' (want NAME=lo:hi:step, NAME in "
                 "aMax|kRing|hScale|decluster|tension)\n",
                 a.sweepRaw.c_str());
    return 1;
  }
  LabScene sc = buildLabScene(a.scene);
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreCtx ctx{sc, wf, ll};
  const NodeCategorizer worldCat = worldCategorizer(a.scene);

  if (a.sweep.present)
  {
    runSweepMode(ctx, a);
    return 0;
  }

  std::string methodList;
  for (int e = 0; e < kEstColCount; ++e)
  {
    if (a.methods[static_cast<std::size_t>(e)])
    {
      methodList += methodList.empty() ? "" : ",";
      methodList += kEstNames[static_cast<std::size_t>(e)];
    }
  }
  std::printf("=== geo_scoreboard: scene=%s stride=%d k=%d methods=%s ===\n", a.scene.c_str(), a.stride, a.k,
              methodList.c_str());

  ScoreboardSpec spec;
  spec.stride = a.stride;
  spec.methods = a.methods;
  spec.categorize = worldCat;
  printErrorsBlock(scoreboardAudit(ctx, spec), a.methods);

  if (a.smooth)
  {
    printSmoothnessBlock(ctx, worldCat, a);
  }
  return 0;
}
