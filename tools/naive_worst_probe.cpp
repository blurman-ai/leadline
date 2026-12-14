// #157 probe — per-sample emission of the naive hidden-isobath measurement. Pure measurement, no
// product logic: run the standard strip benchmark (naive P1 surface), explode both directions into
// per-sample rows carrying the deviation and the situational features of the sample location, and
// write them as space-separated text for tools/analyze_naive_worst.py. Row format:
//   SAMPLE dir D br B x X y Y dev M cross M along M width M u U snd M bend D wig D end M brsh N brdp N refcomp C
// plus a few META/PLAN rows so the analysis script can verify assignments independently.

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "contour_generalize.h"
#include "geomorph/contour_morph.h"
#include "geomorph/sounding_constraint.h"
#include "interpolate/hormann_profile.h"
#include "quantizer.h"
#include "validate/iso_eye.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string chart;
  std::string out;
  double holdout = 0.0;
  double stepM = 10.0;
  bool skipFused = false;
  bool schedProfile = false;
  bool tension = false;
  int schedBudget = 4096;
  TensionSurfaceParams tensionParams;
  bool help = false;
};

bool parseTensionFlag(int &i, int argc, char **argv, TensionSurfaceParams &p)
{
  const std::string s = argv[i];
  if (s == "--tension-scale" && i + 1 < argc)
  {
    p.tensionScale = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-density" && i + 1 < argc)
  {
    p.densityFactor = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-max-free" && i + 1 < argc)
  {
    p.maxFreeNodes = std::atoi(argv[++i]);
    return true;
  }
  if (s == "--tension-odt" && i + 1 < argc)
  {
    p.odtIters = std::atoi(argv[++i]);
    return true;
  }
  if (s == "--tension-pcg" && i + 1 < argc)
  {
    p.pcgIters = std::atoi(argv[++i]);
    return true;
  }
  if (s == "--tension-warm" && i + 1 < argc)
  {
    p.harmonicWarmIters = std::atoi(argv[++i]);
    return true;
  }
  if (s == "--tension-no-depare")
  {
    p.depareClamp = false;
    return true;
  }
  if (s == "--tension-navier-contours")
  {
    p.navierContours = true;
    return true;
  }
  if (s == "--tension-amle" && i + 1 < argc)
  {
    p.amleIters = std::atoi(argv[++i]);
    return true;
  }
  if (s == "--tension-power" && i + 1 < argc)
  {
    p.depthPower = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-adaptive-power")
  {
    p.adaptiveDepthPower = true;
    return true;
  }
  if (s == "--tension-fc-normal" && i + 1 < argc)
  {
    p.fcNormalWeight = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-curv-gain" && i + 1 < argc)
  {
    p.planCurvGain = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-aniso" && i + 1 < argc)
  {
    p.anisoGain = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-bank" && i + 1 < argc)
  {
    p.bankWeight = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-thalweg" && i + 1 < argc)
  {
    p.thalwegWeight = std::atof(argv[++i]);
    return true;
  }
  if (s == "--tension-thalweg-max-width" && i + 1 < argc)
  {
    p.thalwegMaxCorridorM = std::atof(argv[++i]);
    return true;
  }
  return false;
}

Args parse(int argc, char **argv)
{
  Args a;
  for (int i = 1; i < argc; ++i)
  {
    const std::string s = argv[i];
    if (s == "--out" && i + 1 < argc)
      a.out = argv[++i];
    else if (s == "--level" && i + 1 < argc)
      a.holdout = std::atof(argv[++i]);
    else if (s == "--step" && i + 1 < argc)
      a.stepM = std::atof(argv[++i]);
    else if (s == "--no-fused")
      a.skipFused = true;
    else if (s == "--sched-profile")
      a.schedProfile = true;
    else if (s == "--tension")
      a.tension = true;
    else if (s == "--sched-budget" && i + 1 < argc)
      a.schedBudget = std::atoi(argv[++i]);
    else if (parseTensionFlag(i, argc, argv, a.tensionParams))
    {
    }
    else if (s == "--help")
      a.help = true;
    else if (!s.empty() && s[0] != '-')
      a.chart = s;
  }
  return a;
}

void writeSample(std::ofstream &f, const StripProbeSample &s)
{
  f << "SAMPLE dir " << s.direction << " br " << (s.bracketed ? 1 : 0) << " x " << s.x << " y " << s.y << " dev "
    << s.devM << " cross " << s.crossM << " along " << s.alongM << " width " << s.widthM << " u " << s.u << " snd "
    << s.sndDistM << " bend " << s.bendDeg << " wig " << s.wigDeg << " end " << s.endDistM << " brsh "
    << s.branchShallow << " brdp " << s.branchDeep << " refcomp " << s.refComp << '\n';
}

void writePlanSegs(std::ofstream &f, const char *tag, const std::vector<Segment> &segs, const Quantizer &q)
{
  for (const Segment &s : segs)
  {
    f << "PLAN " << tag << ' ' << q.toWorldX(s.a.x) << ' ' << q.toWorldY(s.a.y) << ' ' << q.toWorldX(s.b.x) << ' '
      << q.toWorldY(s.b.y) << '\n';
  }
}

// Iso-eye row for Q2: fragmentation (components, tiny noise islands, total length) and jaggedness
// (mean |turning| per interior vertex, plus the interior-vertex count so total turning per
// kilometre can normalize across different vertex densities — isoStats' mean alone is
// density-confounded when comparing mesh-scale reconstruction against generalized chart lines).
void writeIsoEye(std::ofstream &f, const char *name, const std::vector<Segment> &segs, double scale)
{
  const IsoStats st = isoStats(segs, scale);
  int interiorVerts = 0;
  for (const std::vector<Point> &poly : stitchSegments(segs))
  {
    interiorVerts += static_cast<int>(poly.size()) > 2 ? static_cast<int>(poly.size()) - 2 : 0;
  }
  const double turnPerKm = st.lengthM > 0.0 ? st.meanTurnDeg * interiorVerts / (st.lengthM / 1000.0) : 0.0;
  f << "ISOEYE " << name << " comps " << st.components << " tiny " << st.tiny << " length_m " << st.lengthM
    << " mean_turn_deg " << st.meanTurnDeg << " interior_verts " << interiorVerts << " turn_deg_per_km " << turnPerKm
    << '\n';
}

void writeSoundingProfile(std::ofstream &f, const SparseChart &chart, const StripFrame &frame, double l1, double l2)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const LevelLines ll = buildLevelLines(chart);
  const double gap = l2 - l1;
  if (gap <= 0.0)
  {
    return;
  }
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic || s.depth <= l1 || s.depth >= l2)
    {
      continue;
    }
    const std::array<double, 2> pw{q.toWorldX(s.pos.x), q.toWorldY(s.pos.y)};
    const StripGeometry g = stripGeometryAt(frame, pw);
    if (!g.ok || !g.inside)
    {
      continue;
    }
    const HormannSample hs = hormannAt(ll, {static_cast<double>(s.pos.x), static_cast<double>(s.pos.y)}, l1, l2);
    const double tSnd = (s.depth - l1) / gap;
    const double tC1 = hs.ok ? (hs.c1 - l1) / gap : g.u;
    f << "SND_PROFILE x " << pw[0] << " y " << pw[1] << " z " << s.depth << " u " << g.u << " t " << tSnd << " tc1 "
      << tC1 << " width " << g.widthM << '\n';
  }
}

void writeRefLines(std::ofstream &f, const std::vector<ContourLine> &lines, const Quantizer &q)
{
  for (std::size_t li = 0; li < lines.size(); ++li)
  {
    const ContourLine &line = lines[li];
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t k = 0; k < nseg; ++k)
    {
      const Point &a = line.pts[k];
      const Point &b = line.pts[(k + 1) % line.pts.size()];
      f << "PLAN REF" << li << ' ' << q.toWorldX(a.x) << ' ' << q.toWorldY(a.y) << ' ' << q.toWorldX(b.x) << ' '
        << q.toWorldY(b.y) << '\n';
    }
  }
}

} // namespace

int main(int argc, char **argv)
{
  const Args args = parse(argc, argv);
  if (args.help || args.chart.empty() || args.out.empty())
  {
    std::fprintf(stderr, "usage: naive_worst_probe CHART --out FILE [--level H] [--step M]\n");
    return args.help ? 0 : 1;
  }
  const SparseChart chart = readChart(args.chart);
  StripBenchOptions benchOpts;
  benchOpts.holdoutLevel = args.holdout;
  benchOpts.sampleStepM = args.stepM;
  if (args.tension)
  {
    benchOpts.densify = StripDensify::Tension;
    benchOpts.tensionParams = args.tensionParams;
  }
  else if (args.schedProfile)
  {
    benchOpts.densify = StripDensify::Scheduler;
    benchOpts.schedulerParams.budget = args.schedBudget;
    benchOpts.schedulerParams.profileSpanning = true;
  }
  const StripBenchResult bench = runStripBenchmark(chart, benchOpts);
  if (!bench.mesh.has_value() || !bench.haveStrip)
  {
    std::fprintf(stderr, "no strip for holdout %.6g — nothing to probe\n", args.holdout);
    return 1;
  }
  const std::vector<StripProbeSample> samples = probeStripSamples(bench, args.stepM);

  std::ofstream f(args.out);
  if (!f)
  {
    std::fprintf(stderr, "cannot write %s\n", args.out.c_str());
    return 1;
  }
  f.precision(12);
  f << "META chart " << args.chart << " holdout " << bench.holdoutLevel << " l1 " << bench.l1 << " l2 " << bench.l2
    << " step_m " << args.stepM << " bracket_reach_m " << bench.bracketReachM << " recon_br_n "
    << bench.reconBracketed.n << " recon_br_mean " << bench.reconBracketed.mean << " recon_br_p95 "
    << bench.reconBracketed.p95 << " ref_br_n " << bench.refBracketed.n << " ref_br_mean " << bench.refBracketed.mean
    << " ref_br_p95 " << bench.refBracketed.p95 << '\n';
  for (const StripProbeSample &s : samples)
  {
    writeSample(f, s);
  }
  // Q2: the fused construction exactly as lines_first_lab builds it from master's pieces
  // (nearest morph backbone + normalized-distance fallback away from the backbone + the
  // sounding-constraint deformation of sounding_constraint.cpp, merged in #156 phase 2).
  const double l2frac = (bench.holdoutLevel - bench.l1) / (bench.l2 - bench.l1);
  const StripFrame frame = buildStripFrame(chart, bench.l1, bench.l2);
  const HoldoutChart held = holdOutLevel(chart, bench.holdoutLevel);
  writeSoundingProfile(f, held.chart, frame, bench.l1, bench.l2);
  const double scale = bench.mesh->quant.scaleX();
  writeIsoEye(f, "naive", bench.reconstruction, scale);
  writeIsoEye(f, "ref", bench.referenceSegments, scale);
  writePlanSegs(f, "NAIVE", bench.reconstruction, bench.mesh->quant);
  writePlanSegs(f, "REF", bench.referenceSegments, bench.mesh->quant);
  if (!args.skipFused)
  {
    const MorphResult nearest = buildMorphLines(chart, bench.l1, bench.l2, l2frac, CorrMethod::Nearest);
    const std::vector<MorphLine> normalized =
        normalizedDistanceLines(bench.mesh->tin, frame, bench.mesh->quant, l2frac);
    std::vector<MorphLine> fusedInput = nearest.lines;
    const std::vector<MorphLine> fallback = fallbackAwayFromBackbone(normalized, nearest.lines, 250.0);
    fusedInput.insert(fusedInput.end(), fallback.begin(), fallback.end());
    SoundingConstraintParams constraintParams;
    constraintParams.zStar = bench.holdoutLevel;
    const SoundingConstraintResult fused = deformBySoundings(fusedInput, held.chart, frame, constraintParams);
    MorphResult fusedMorph;
    fusedMorph.lines = fused.lines;
    const std::vector<Segment> fusedSegs = morphSegments(fusedMorph, bench.mesh->quant);
    writeIsoEye(f, "fused", fusedSegs, scale);
    writePlanSegs(f, "FUSED", fusedSegs, bench.mesh->quant);
  }
  writeRefLines(f, bench.referenceLines, bench.mesh->quant);
  std::printf("wrote %s: %zu samples (holdout %.6g, bracket %.6g..%.6g)\n", args.out.c_str(), samples.size(),
              bench.holdoutLevel, bench.l1, bench.l2);
  return 0;
}
