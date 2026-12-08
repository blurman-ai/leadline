#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iomanip>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "debug/insert_probe_sink.h"
#include "densify.h"
#include "export/classifier_scene.h"
#include "export/gallery_export.h"
#include "export/probe_json.h"
#include "export/viewer_json.h"
#include "export/vtk_export.h"
#include "geomorph/confidence.h"
#include "geomorph/sliver.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/ddt.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/refine.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "point.h"
#include "preprocess/contour_collapse.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/error_metrics.h"
#include "validate/isobath_invariants.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"
#include "validate/upscale_audit.h"

namespace
{

constexpr const char *kVersion = "leadline 0.0.0 (scaffold)";

void printHelp()
{
  std::printf("%s\n", kVersion);
  std::printf("usage:\n");
  std::printf("  leadline --version\n");
  std::printf("  leadline gen-seabed <out.grid>          generate the analytic truth seabed\n");
  std::printf("  leadline stage1 <outdir>                analytic Stage 1: truth.grid + sparse.chart\n");
  std::printf("  leadline stage1-grid <in.grid> <out>    Stage 1 on a real DTM grid -> out chart\n");
  std::printf("  leadline triangulate <chart> <out.tin>  Delaunay TIN over chart soundings\n");
  std::printf("  leadline cdt <chart> <out.tin>          constrained Delaunay TIN (contours+walls)\n");
  std::printf("  leadline densify <chart> <out.iso> [step] [maxDepth] [--surface naive|canonical|strip|tension] "
              "[--uniform]  dense isobaths (Stage 3; default: canonical surface)\n");
  std::printf("  leadline stage4 <outdir>                naive/geomorph/confidence grids + RMSE (Stage 4)\n");
  std::printf("  leadline vtk-export <outdir>            ParaView .vtk bundle (surface/edges/truth/sparse)\n");
  std::printf("  leadline viewer-export <outdir>         three.js viewer_data.js + section golden\n");
  std::printf("  leadline gallery-export <outdir> <chart...>  per-chart gallery scenes + manifest (106)\n");
  std::printf("  leadline upscale-audit <outdir> [--chart <file>]  instrumented Steiner-insertion audit (103)\n");
}

// Text TIN: vertices with depth + triangles + constrained-edges (wall=0/1). Depth and flags are for
// gate render; geometry is integers (exact), depth is render-only.
void writeTin(const std::string &path, const leadline::Triangulation &tin, const std::vector<double> &depth,
              const std::vector<leadline::ConstraintSegment> &constrained, const leadline::SparseChart &chart)
{
  std::ofstream out(path);
  out << "TIN " << chart.scaleX << ' ' << chart.originX << ' ' << chart.originY << '\n';
  out << "V " << tin.vertices.size() << '\n';
  for (std::size_t i = 0; i < tin.vertices.size(); ++i)
  {
    out << tin.vertices[i].x << ' ' << tin.vertices[i].y << ' ' << depth[i] << '\n';
  }
  out << "T " << tin.triangles.size() << '\n';
  for (const leadline::Triangle &t : tin.triangles)
  {
    out << t.a << ' ' << t.b << ' ' << t.c << '\n';
  }
  out << "E " << constrained.size() << '\n';
  for (const leadline::ConstraintSegment &c : constrained)
  {
    out << c.u << ' ' << c.v << ' ' << (c.wall ? 1 : 0) << '\n';
  }
}

int cmdTriangulate(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "triangulate: usage: triangulate <chart> <out.tin>\n");
    return 2;
  }
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  std::vector<leadline::Point> nodes;
  std::vector<double> depth;
  for (const leadline::Sounding &s : chart.soundings)
  {
    nodes.push_back(s.pos);
    depth.push_back(s.depth);
  }
  const leadline::Triangulation tin = leadline::delaunay(nodes);
  writeTin(argv[3], tin, depth, {}, chart);
  std::printf("triangulate: %zu nodes -> %zu triangles, wrote %s\n", tin.vertices.size(), tin.triangles.size(),
              argv[3]);
  return 0;
}

int cmdCdt(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "cdt: usage: cdt <chart> <out.tin>\n");
    return 2;
  }
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  const leadline::CdtInput in = leadline::cdtInputFromChart(chart);
  try
  {
    const leadline::ConstrainedTriangulation ct = leadline::delaunayConstrained(in.nodes, in.constraints);
    writeTin(argv[3], ct.mesh, in.depth, ct.constrained, chart);
    std::printf("cdt: %zu nodes, %zu constraints -> %zu triangles, %zu constrained edges, wrote %s\n", in.nodes.size(),
                in.constraints.size(), ct.mesh.triangles.size(), ct.constrained.size(), argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "cdt: %s\n", e.what());
    return 3;
  }
  return 0;
}

void writeIso(const std::string &path, const std::vector<leadline::IsoLevel> &isos, const leadline::SparseChart &chart)
{
  std::ofstream out(path);
  if (!out)
  {
    throw std::runtime_error("cannot open output " + path);
  }
  leadline::writeIso(out, isos, chart);
}

// CLI state of one densify invocation. `method` starts at the frozen product default; --naive/--strip
// are deprecated aliases for `--surface naive|strip`, kept for one release.
struct DensifyCli
{
  leadline::DensifyParams densify;
  leadline::TensionSurfaceParams tension;
  leadline::surface::SurfaceMethod method = leadline::surface::kDefaultSurfaceMethod;
  bool uniform = false;
  std::string error;
};

struct DensifyParseState
{
  DensifyCli cli;
  int positional = 0;
};

struct TensionValueFlag
{
  const char *name;
  double leadline::TensionSurfaceParams::*asDouble;
  int leadline::TensionSurfaceParams::*asInt;
};

constexpr TensionValueFlag kTensionValueFlags[] = {
    {"--tension-scale", &leadline::TensionSurfaceParams::tensionScale, nullptr},
    {"--tension-density", &leadline::TensionSurfaceParams::densityFactor, nullptr},
    {"--tension-power", &leadline::TensionSurfaceParams::depthPower, nullptr},
    {"--tension-fc-normal", &leadline::TensionSurfaceParams::fcNormalWeight, nullptr},
    {"--tension-curv-gain", &leadline::TensionSurfaceParams::planCurvGain, nullptr},
    {"--tension-aniso", &leadline::TensionSurfaceParams::anisoGain, nullptr},
    {"--tension-bank", &leadline::TensionSurfaceParams::bankWeight, nullptr},
    {"--tension-thalweg", &leadline::TensionSurfaceParams::thalwegWeight, nullptr},
    {"--tension-max-free", nullptr, &leadline::TensionSurfaceParams::maxFreeNodes},
    {"--tension-odt", nullptr, &leadline::TensionSurfaceParams::odtIters},
    {"--tension-pcg", nullptr, &leadline::TensionSurfaceParams::pcgIters},
    {"--tension-warm", nullptr, &leadline::TensionSurfaceParams::harmonicWarmIters},
};

const TensionValueFlag *findTensionValueFlag(const std::string &arg)
{
  for (const TensionValueFlag &flag : kTensionValueFlags)
  {
    if (arg == flag.name)
    {
      return &flag;
    }
  }
  return nullptr;
}

void applyTensionValueFlag(const TensionValueFlag &flag, const char *value, leadline::TensionSurfaceParams &p)
{
  if (flag.asDouble != nullptr)
  {
    p.*(flag.asDouble) = std::atof(value);
  }
  else
  {
    p.*(flag.asInt) = std::atoi(value);
  }
}

bool parseTensionSwitchFlag(const std::string &arg, leadline::TensionSurfaceParams &p)
{
  if (arg == "--tension-no-depare")
    p.depareClamp = false;
  else if (arg == "--tension-navier-contours")
    p.navierContours = true;
  else if (arg == "--no-tension-navier-contours")
    p.navierContours = false;
  else if (arg == "--tension-adaptive-power")
    p.adaptiveDepthPower = true;
  else if (arg == "--no-tension-adaptive-power")
    p.adaptiveDepthPower = false;
  else
    return false;
  return true;
}

bool parseDensifySwitch(const std::string &arg, DensifyParseState &st)
{
  if (arg == "--uniform")
    st.cli.uniform = true;
  else if (arg == "--naive")
    st.cli.method = leadline::surface::SurfaceMethod::Naive;
  else if (arg == "--strip")
    st.cli.method = leadline::surface::SurfaceMethod::Strip;
  else
    return false;
  return true;
}

bool parseSurfaceOption(int &i, int argc, char **argv, DensifyParseState &st)
{
  if (i + 1 >= argc)
  {
    st.cli.error = "--surface requires a method name";
    return false;
  }
  const std::string name = argv[++i];
  const leadline::SurfaceMethodInfo *info = leadline::findSurfaceMethod(name);
  if (info == nullptr)
  {
    st.cli.error = "unknown surface method: " + name;
    return false;
  }
  st.cli.method = info->method;
  return true;
}

bool parseDensifyPositional(const std::string &arg, DensifyParseState &st)
{
  if (st.positional == 0)
    st.cli.densify.interval = std::atof(arg.c_str());
  else if (st.positional == 1)
    st.cli.densify.maxDepth = std::atof(arg.c_str());
  else
  {
    st.cli.error = "unexpected positional argument: " + arg;
    return false;
  }
  ++st.positional;
  return true;
}

bool parseDensifyArg(int &i, int argc, char **argv, DensifyParseState &st)
{
  const std::string arg = argv[i];
  if (parseDensifySwitch(arg, st))
    return true;
  if (arg == "--surface")
    return parseSurfaceOption(i, argc, argv, st);
  if (const TensionValueFlag *flag = findTensionValueFlag(arg))
  {
    if (i + 1 >= argc)
    {
      st.cli.error = arg + " requires a value";
      return false;
    }
    applyTensionValueFlag(*flag, argv[++i], st.cli.tension);
    return true;
  }
  if (parseTensionSwitchFlag(arg, st.cli.tension))
    return true;
  if (arg.rfind("--", 0) == 0)
  {
    st.cli.error = "unknown densify flag: " + arg;
    return false;
  }
  return parseDensifyPositional(arg, st);
}

DensifyCli parseDensifyCli(int argc, char **argv)
{
  DensifyParseState st;
  for (int i = 4; i < argc; ++i)
  {
    if (!parseDensifyArg(i, argc, argv, st))
    {
      break;
    }
  }
  return st.cli;
}

void printDensifyUsage()
{
  std::fprintf(stderr, "densify: usage: densify <chart> <out.iso> [interval] [maxDepth] "
                       "[--surface naive|canonical|strip|tension] [--uniform] [tension flags]\n"
                       "  default: canonical (frozen until a hold-out gate promotion); --naive/--strip are "
                       "deprecated aliases\n"
                       "  tension flags: --tension-scale N --tension-density N --tension-max-free N --tension-odt N "
                       "--tension-pcg N --tension-warm N --tension-power X --tension-fc-normal X --tension-aniso X "
                       "--tension-curv-gain X --tension-bank X --tension-thalweg X --tension-no-depare "
                       "--[no-]tension-navier-contours --[no-]tension-adaptive-power\n");
}

// Context of one `densify` run. The run owns the registry-built surface it sliced, so the summary
// and the invariant check read exactly the object that produced the .iso.
struct DensifyRun
{
  const leadline::DensifyParams *p = nullptr;
  bool adaptive = false;
  const char *outPath = nullptr;
  const char *modePrefix = nullptr;
  const leadline::SparseChart *chart = nullptr;
  leadline::SurfaceBuild surface;
};

void printDensifyInvariants(const DensifyRun &run, const std::vector<leadline::IsoLevel> &isos)
{
  const leadline::IsobathInvariantStats st =
      leadline::checkIsobathInvariants(run.surface.tin, *run.chart, isos, run.surface.landMask);
  std::printf("densify invariants: dangling_interior_ends=%ld isobath_on_land=%ld (levels=%ld segments=%ld)\n",
              st.danglingInteriorEnds, st.isobathOnLand, st.levels, st.segments);
}

// Write the .iso and print the run summary. The naive line stays byte-identical to pre-#148; a mode
// with a surface appends its node counts and the isobath invariants.
void writeDensifyOutput(const DensifyRun &run, const std::vector<leadline::IsoLevel> &levels)
{
  const std::string mode = std::string(run.modePrefix) + (run.adaptive ? "adaptive" : "uniform");
  writeIso(run.outPath, levels, *run.chart);
  if (run.surface.detail.empty())
  {
    std::printf("densify: %zu levels (step %.3g, cap %.3g, %s) -> wrote %s\n", levels.size(), run.p->interval,
                run.p->maxDepth, mode.c_str(), run.outPath);
    return;
  }
  std::size_t segs = 0;
  for (const leadline::IsoLevel &lv : levels)
  {
    segs += lv.segs.size();
  }
  const int finalNodes = static_cast<int>(run.surface.input.nodes.size());
  std::printf("densify: %zu levels (step %.3g, cap %.3g, %s) -> %zu segments, nodes %d->%d (%s), wrote %s\n",
              levels.size(), run.p->interval, run.p->maxDepth, mode.c_str(), segs, run.surface.originalNodeCount,
              finalNodes, run.surface.detail.c_str(), run.outPath);
  printDensifyInvariants(run, levels);
}

leadline::SurfaceParams densifyParamsFromCli(const DensifyCli &cli)
{
  leadline::SurfaceParams params;
  params.densify = cli.densify;
  params.adaptive = !cli.uniform;
  params.tension = cli.tension;
  return params;
}

DensifyRun makeDensifyRun(const DensifyCli &cli, leadline::SurfaceParams &params, const char *outPath,
                          const leadline::SparseChart &chart)
{
  DensifyRun run;
  run.p = &params.densify;
  run.adaptive = params.adaptive;
  run.outPath = outPath;
  run.modePrefix = leadline::surfaceMethodInfo(cli.method).summaryPrefix;
  run.chart = &chart;
  return run;
}

int executeDensify(DensifyRun &run, const leadline::SparseChart &chart, const leadline::SurfaceParams &params,
                   leadline::surface::SurfaceMethod method)
{
  try
  {
    run.surface = leadline::buildSurface(chart, method, params);
    writeDensifyOutput(run, run.surface.isobaths);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "densify: %s\n", e.what());
    return 3;
  }
  return 0;
}

int cmdDensify(int argc, char **argv)
{
  if (argc < 4)
  {
    printDensifyUsage();
    return 2;
  }
  const DensifyCli cli = parseDensifyCli(argc, argv);
  if (!cli.error.empty())
  {
    std::fprintf(stderr, "densify: %s\n", cli.error.c_str());
    printDensifyUsage();
    return 2;
  }
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  leadline::SurfaceParams params = densifyParamsFromCli(cli);
  DensifyRun run = makeDensifyRun(cli, params, argv[3], chart);
  return executeDensify(run, chart, params, cli.method);
}

using leadline::buildStage4Mesh;
using leadline::Stage4Mesh;

// Sample naive (P1), geomorph (aniso), and confidence at each truth node (fields on same grid).
void sampleStage4Fields(const Stage4Mesh &m, const leadline::TruthField &truth, leadline::TruthField &naive,
                        leadline::TruthField &geo, leadline::TruthField &conf)
{
  const double dRef = leadline::referenceScale(m.tin);
  const leadline::WallField wf = leadline::buildWallField(m.dcel, m.tin);
  int hint = 0;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      const leadline::Point q = m.quant.toGrid(truth.worldX(i), truth.worldY(j));
      const int f = leadline::locateFace(m.dcel, q, hint);
      if (f < 0)
      {
        naive.set(i, j, truth.at(i, j));
        geo.set(i, j, truth.at(i, j));
        conf.set(i, j, 0.0);
        continue;
      }
      hint = f;
      naive.set(i, j, leadline::baryDepth(m.tin, f, q));
      geo.set(i, j, leadline::geomorphDepthAt(m, wf, f, q));
      conf.set(i, j, leadline::confidenceAt(m.tin, f, q, dRef));
    }
  }
}

const char *regionTag(leadline::Region r)
{
  switch (r)
  {
  case leadline::Region::Channel:
    return "channel";
  case leadline::Region::Bank:
    return "bank";
  case leadline::Region::Slope:
    return "slope";
  default:
    return "wall";
  }
}

void writeStage4Metrics(const std::string &path, const std::vector<leadline::RegionReport> &reps)
{
  std::ofstream out(path);
  out << std::setprecision(6);
  out << "# region n rmse_naive rmse_geomorph reduction_pct\n";
  for (const leadline::RegionReport &r : reps)
  {
    out << regionTag(r.region) << ' ' << r.naive.n << ' ' << r.naive.rmse << ' ' << r.geomorph.rmse << ' '
        << r.reductionPct << '\n';
  }
}

// Display/export surface = Clough-Tocher (product choice: C1 + least-squares gradients + tension
// against ringing, see DECISIONS 2026-06-21). Default mesh (MlsC0) left for self-test 057.
Stage4Mesh buildDisplayMesh(const leadline::TruthField &truth, double targetScaleDenom = 0.0)
{
  Stage4Mesh m = buildStage4Mesh(truth, targetScaleDenom); // contours simplified at source -> into naive/CDT
  leadline::AnisoParams p;
  p.method = leadline::SurfaceMethod::CloughTocher;
  m.af = leadline::buildAnisoField(m.tin, m.dcel, p);
  return m;
}

// DDT variant of display mesh (084): orient diagonals along features (ABN-swap, default mg=0.01),
// rebuild DCEL and surface. For baseline↔DDT toggle in viewer—shows how surface and synthetic
// isobaths change on channel/near quay. unitsPerMeter = map scale.
[[maybe_unused]] Stage4Mesh buildDdtMesh(const Stage4Mesh &base)
{
  leadline::DdtResult r = leadline::ddtSwap(base.tin, base.chart.scaleX);
  leadline::Dcel dcel = leadline::buildDcel(r.tin.ct);
  leadline::AnisoParams p;
  p.method = leadline::SurfaceMethod::CloughTocher;
  leadline::AnisoField af = leadline::buildAnisoField(r.tin, dcel, p);
  return Stage4Mesh{std::move(r.tin), std::move(dcel), std::move(af), base.quant, base.chart};
}

void runStage4(const std::string &out, const leadline::GridSpec &spec, const leadline::TruthField &truth)
{
  const Stage4Mesh m = buildDisplayMesh(truth);
  leadline::TruthField naive(spec);
  leadline::TruthField geo(spec);
  leadline::TruthField conf(spec);
  sampleStage4Fields(m, truth, naive, geo, conf);
  truth.writeText(out + "/truth.grid");
  naive.writeText(out + "/naive.grid");
  geo.writeText(out + "/geomorph.grid");
  conf.writeText(out + "/confidence.grid");
  const leadline::SeabedParams params{};
  const leadline::ValidationInput vi{m.tin, m.dcel, m.af, truth, m.quant, params};
  writeStage4Metrics(out + "/metrics.txt", leadline::regionReports(vi));
}

int cmdStage4(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "stage4: usage: stage4 <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    runStage4(argv[2], spec, truth);
    std::printf("stage4: wrote truth/naive/geomorph/confidence grids + metrics.txt to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "stage4: %s\n", e.what());
    return 3;
  }
  return 0;
}

int cmdVtkExport(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "vtk-export: usage: vtk-export <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    const Stage4Mesh mesh = buildDisplayMesh(truth);
    const leadline::ViewerData data = leadline::buildViewerData(mesh, truth, {4, 2});
    leadline::writeVtkBundle(data, argv[2]);
    std::printf("vtk-export: wrote tin_surface/tin_edges/truth/sparse .vtk to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "vtk-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

// 040/085: run real Steiner-point insert operators through ProbeInsertSink hook—each draws ITS inserted
// points as its own layer. Operator doesn't know about probe (all instrumentation in sink choice, zero copy-paste).
// Currently one phase (refine, 040); carve/sliver added the same way—one sink-creation line + operator call, no edits.
void upscalePhasesToProbe(const Stage4Mesh &mesh, leadline::SceneProbe &probe)
{
  const leadline::StageScope stage = probe.stage("geomorph");
  leadline::CdtInput in = leadline::cdtInputFromChart(mesh.chart);
  leadline::ProbeInsertSink sink(in, mesh.quant, probe, "upscale/refine (Steiner)", "#ff8a3d");
  // Same params as `leadline upscale-audit` (validate/upscale_audit.h) -- single source, so the
  // viewer's silent phase and the audit's instrumented run are provably the same flow (#103).
  (void)leadline::refine(mesh.tin, leadline::upscaleRefineParams(), sink);
}

// Overlays on top of the base viewer scene: raw-contour underlay (086), the upscale/geomorph phase +
// its Steiner points, and the 092 correspondence layers.
void emitViewerOverlays(const Stage4Mesh &mesh, const leadline::TruthField &truth, leadline::SceneProbe &probe)
{
  leadline::emitRawContours(probe, buildStage4Mesh(truth, 0.0));
  leadline::emitUpscaleScene(mesh, truth, probe);
  upscalePhasesToProbe(mesh, probe);
  leadline::emitCorrespondence(probe, mesh);
  leadline::emitSlopeLines(probe, mesh);
  leadline::emitThalweg(probe, mesh);
}

// #148: build the strip surface of `chart` and emit its viewer layers (true N_orig+N_ins TIN,
// strip-densified isobaths, provenance-guarded extrema soundings) into `probe`.
leadline::StripSurface emitChartStripScene(const leadline::SparseChart &chart, const leadline::Quantizer &quant,
                                           leadline::SceneProbe &probe)
{
  const leadline::StripSurface strip = leadline::buildStripSurface(chart);
  const leadline::Stage4Mesh stripMesh = leadline::buildMeshFromCdtInput(strip.input, quant, chart);
  leadline::emitStripScene(probe, stripMesh, strip.originalNodeCount, leadline::densifiedLevels(chart, {}));
  return strip;
}

int cmdViewerExport(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export: usage: viewer-export <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    // Thinning contours AT SOURCE (simplification 086) -> goes into CDT/naive, not just display.
    // denom=3125 -> ε≈0.3mm×3125≈0.94 m (half the softening of 6250: DP was eating shape on bends).
    const Stage4Mesh mesh = buildDisplayMesh(truth, 3125.0);
    leadline::SceneProbe probe;
    leadline::ViewerOptions opts;
    opts.truthStride = 3;
    // #148: strip layers alongside naive; extrema soundings re-emitted provenance-guarded from the
    // strip TIN, so the base must not double-emit them.
    opts.extremaSoundings = false;
    // Base (DEM+contours+naive) + UPSCALING PHASE: geomorph/thalweg surface (naive↔geomorph toggle) and
    // inserted points (Steiner) as separate layer "upscale/refine (Steiner)"—otherwise only naive in viewer.
    const leadline::ViewerData data = leadline::buildViewerData(mesh, truth, opts, probe);
    emitChartStripScene(mesh.chart, mesh.quant, probe);
    // 086 raw-contour underlay, upscale/geomorph phase + Steiner, and 092 correspondence layers.
    emitViewerOverlays(mesh, truth, probe);
    leadline::writeSectionGolden(mesh, data, {11.0, 12.0, 13.0, 14.0}, std::string(argv[2]) + "/section_golden.txt");
    leadline::writeProbeJs(probe.scene(), std::string(argv[2]) + "/probe_scene.js");
    std::printf("viewer-export: wrote probe_scene.js (base+upscale: geomorph/thalweg+Steiner) to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

// Viewer export from REAL chart (chart_audit recipe). Truth layer is empty (real map has no
// ground-truth—collectTruth with empty grid writes nothing, bbox taken from mesh).
// Chart -> Stage4Mesh (CDT + walls + anisotropy CloughTocher). Same manual pipeline as chart_audit.
leadline::Stage4Mesh buildChartMesh(const leadline::SparseChart &chart)
{
  using namespace leadline;
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af),
                    Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart};
}

// gallery-export <outdir> <chart...> : per-chart probe scene (source+TIN+classifier) +
// golden profile in outdir/gallery/, common outdir/manifest.js. Empty/failed charts skipped.
int cmdGalleryExport(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "gallery-export: usage: gallery-export <outdir> <chart> [chart...]\n");
    return 2;
  }
  std::vector<std::string> charts;
  for (int i = 3; i < argc; ++i)
  {
    charts.emplace_back(argv[i]);
  }
  return leadline::exportGallery(charts, argv[2], 50) > 0 ? 0 : 3;
}

std::string parseChartArg(int argc, char **argv)
{
  for (int i = 3; i < argc; ++i)
  {
    if (std::string(argv[i]) == "--chart" && i + 1 < argc)
    {
      return argv[i + 1];
    }
  }
  return "";
}

// Honesty caveat either way (see validate/upscale_audit.cpp doc): Steiner depth is an EXACT P1
// interpolation of its face, so insertion densifies mesh resolution without moving the surface --
// insertion does not feed new geomorphology yet (063/085 gap).
void printSectionsCaveat(bool sectionsIdentical)
{
  std::printf(sectionsIdentical
                  ? "note: before/after sections.csv are byte-identical (no Steiner points landed in the "
                    "insertion region) -- insertion does not feed new geomorphology yet (063/085 gap).\n"
                  : "note: before/after sections.csv differ in segment count/order only (finer mesh through the "
                    "SAME isobath location, spot-checked) -- insertion does not feed new geomorphology yet "
                    "(063/085 gap).\n");
}

// upscale-audit <outdir> [--chart <file>] : run the SAME refine flow as upscalePhasesToProbe,
// instrumented (#103 observability contract): counters, before/after geometry_snapshot diff,
// before/after faces.csv + sections.csv, steiner.csv -- so the Steiner-insertion step SPEAKS.
int cmdUpscaleAudit(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "upscale-audit: usage: upscale-audit <outdir> [--chart <file>]\n");
    return 2;
  }
  const std::string chartPath = parseChartArg(argc, argv);
  using namespace leadline;
  try
  {
    const Stage4Mesh mesh = chartPath.empty()
                                ? buildStage4Mesh(sampleSeabed(SeabedParams{}, GridSpec{201, 201, 0.0, 0.0, 5.0, 5.0}))
                                : buildMeshFromChart(readChart(chartPath));
    const UpscaleAuditReport report = runUpscaleAudit(mesh);
    printUpscaleAuditReport(stdout, report);
    printSectionsCaveat(writeUpscaleAuditArtifacts(argv[2], mesh, report));
    std::printf("upscale-audit: wrote before/, after/, steiner.csv, summary.txt to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "upscale-audit: %s\n", e.what());
    return 3;
  }
  return 0;
}

// Scene body of viewer-export-chart (#148): naive base + strip layers alongside it.
int runViewerExportChart(const leadline::SparseChart &chart, const char *outDir)
{
  try
  {
    const leadline::Stage4Mesh mesh = buildChartMesh(chart);
    leadline::SceneProbe probe;
    // Base (DEM+contours+naive). Extrema soundings come from the strip TIN instead
    // (provenance-guarded, #148), so the base must not double-emit them.
    leadline::ViewerOptions opts;
    opts.extremaSoundings = false;
    const leadline::ViewerData data =
        leadline::buildViewerData(mesh, leadline::TruthField{leadline::GridSpec{}}, opts, probe);
    leadline::writeSectionGolden(mesh, data, {5.0, 10.0, 15.0, 20.0}, std::string(outDir) + "/section_golden.txt");
    const leadline::StripSurface strip = emitChartStripScene(chart, mesh.quant, probe);
    leadline::writeProbeJs(probe.scene(), std::string(outDir) + "/probe_scene.js");
    std::printf("viewer-export-chart: wrote probe_scene.js + section_golden.txt to %s (strip: %d->%d nodes, refined "
                "%d, relaxed %d)\n",
                outDir, strip.originalNodeCount, static_cast<int>(strip.input.nodes.size()), strip.refine.inserted,
                strip.relax.relaxed);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export-chart: %s\n", e.what());
    return 3;
  }
  return 0;
}

int cmdViewerExportChart(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "viewer-export-chart: usage: viewer-export-chart <chart> <outdir>\n");
    return 2;
  }
  return runViewerExportChart(leadline::readChart(argv[2]), argv[3]);
}

// --- insert-demo: three layers for viewer (TIN before insert / inserted points / TIN after) ---
std::array<double, 6> bboxOf(const std::vector<leadline::Point> &v, const std::vector<double> &depth,
                             const leadline::Quantizer &q)
{
  std::array<double, 6> b = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    const double x = q.toWorldX(v[i].x);
    const double y = q.toWorldY(v[i].y);
    b[0] = std::min(b[0], x);
    b[1] = std::max(b[1], x);
    b[2] = std::min(b[2], y);
    b[3] = std::max(b[3], y);
    b[4] = std::min(b[4], depth[i]);
    b[5] = std::max(b[5], depth[i]);
  }
  return b;
}

// TIN as {nodes:[[x,y,z]], edges:[[i,j]]} (edges deduplicated). Pure serialization for viewer.
void emitTinJson(std::ofstream &o, const char *key, const leadline::ConstrainedTriangulation &ct,
                 const std::vector<double> &depth, const leadline::Quantizer &q)
{
  o << '"' << key << "\":{\"nodes\":[";
  const std::vector<leadline::Point> &v = ct.mesh.vertices;
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    o << (i ? "," : "") << '[' << q.toWorldX(v[i].x) << ',' << q.toWorldY(v[i].y) << ',' << depth[i] << ']';
  }
  o << "],\"edges\":[";
  std::set<std::pair<int, int>> seen;
  bool first = true;
  for (const leadline::Triangle &t : ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      const std::pair<int, int> k{std::min(e[0], e[1]), std::max(e[0], e[1])};
      if (seen.insert(k).second)
      {
        o << (first ? "" : ",") << '[' << k.first << ',' << k.second << ']';
        first = false;
      }
    }
  }
  o << "]}";
}

constexpr double kInsertSliverDeg = 10.0;

// Minimum face angle (degrees) via atan2(|cross|,dot)—for marking remaining slivers.
double triMinAngleDeg(const leadline::Point &a, const leadline::Point &b, const leadline::Point &c)
{
  const auto ang = [](const leadline::Point &p, const leadline::Point &q, const leadline::Point &r)
  {
    const double ux = static_cast<double>(q.x - p.x), uy = static_cast<double>(q.y - p.y);
    const double vx = static_cast<double>(r.x - p.x), vy = static_cast<double>(r.y - p.y);
    return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / 3.14159265358979323846;
  };
  return std::min({ang(a, b, c), ang(b, c, a), ang(c, a, b)});
}

constexpr double kFlatEps = 1e-3; // depth span < this = FLAT face (all vertices at same level)

// Sliver faces (min-angle < threshold) as [a,b,c,kind]. kind: 0 = FLAT (all 3 points at same level =
// honest invalid-flat, separate issue), 1 = with SPAN (isobath→isobath / isobath→sounding—target).
std::vector<std::array<int, 4>> collectSliverTris(const leadline::Triangulation &m, const std::vector<double> &depth)
{
  std::vector<std::array<int, 4>> out;
  for (const leadline::Triangle &t : m.triangles)
  {
    const std::size_t a = static_cast<std::size_t>(t.a), b = static_cast<std::size_t>(t.b);
    const std::size_t c = static_cast<std::size_t>(t.c);
    if (triMinAngleDeg(m.vertices[a], m.vertices[b], m.vertices[c]) >= kInsertSliverDeg)
    {
      continue;
    }
    const double span = std::max({depth[a], depth[b], depth[c]}) - std::min({depth[a], depth[b], depth[c]});
    out.push_back({t.a, t.b, t.c, span > kFlatEps ? 1 : 0});
  }
  return out;
}

// Count of depth-spanning slivers (kind==1) in collectSliverTris set—for headline before/after.
std::size_t spanCount(const std::vector<std::array<int, 4>> &v)
{
  return static_cast<std::size_t>(
      std::count_if(v.begin(), v.end(), [](const std::array<int, 4> &t) { return t[3] == 1; }));
}

// Layers of insert-demo: TIN before/after, augmented input, n0 original nodes, spanning slivers BEFORE, remaining
// slivers.
struct InsertDemo
{
  leadline::TinField before;
  leadline::TinField after;
  leadline::CdtInput aug;
  std::size_t n0;
  std::size_t spanBefore;
  std::vector<std::array<int, 4>> remaining; // [a,b,c,kind] kind 0=flat,1=with_span
};

// Chart → 079 collapse input needles → CDT (before) → 077 cluster-refinement (passes) → CDT (after).
InsertDemo buildInsertDemo(const leadline::SparseChart &chart, int passes)
{
  using namespace leadline;
  CdtInput in = collapseContourNeedles(cdtInputFromChart(chart)).input;
  ConstrainedTriangulation beforeCT = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(beforeCT), in);
  TinField before = buildTinField(beforeCT, in.depth);
  const std::size_t spanBefore = spanCount(collectSliverTris(before.ct.mesh, before.depth));
  const std::size_t n0 = in.nodes.size();
  CdtInput aug = refineSliverClustersIter(in, 10.0, 30.0, 0.05, passes);
  ConstrainedTriangulation afterCT = delaunayConstrained(aug.nodes, aug.constraints);
  resolveWallNodeDepth(buildDcel(afterCT), aug);
  TinField after = buildTinField(afterCT, aug.depth);
  std::vector<std::array<int, 4>> remaining = collectSliverTris(after.ct.mesh, after.depth);
  return InsertDemo{std::move(before), std::move(after), std::move(aug), n0, spanBefore, std::move(remaining)};
}

// Serializes three layers to insert_data.js: bbox, TIN before, inserted nodes [n0..], TIN after.
void writeInsertJs(const std::string &dir, const InsertDemo &d, const leadline::Quantizer &q)
{
  const std::array<double, 6> bb = bboxOf(d.after.ct.mesh.vertices, d.after.depth, q);
  std::ofstream o(dir + "/insert_data.js");
  o << "window.INSERT_DATA={\"bbox\":[";
  for (int i = 0; i < 6; ++i)
  {
    o << (i ? "," : "") << bb[static_cast<std::size_t>(i)];
  }
  o << "],";
  emitTinJson(o, "before", d.before.ct, d.before.depth, q);
  o << ",\"inserted\":[";
  for (std::size_t i = d.n0; i < d.aug.nodes.size(); ++i)
  {
    o << (i > d.n0 ? "," : "") << '[' << q.toWorldX(d.aug.nodes[i].x) << ',' << q.toWorldY(d.aug.nodes[i].y) << ','
      << d.aug.depth[i] << ']';
  }
  o << "],";
  emitTinJson(o, "after", d.after.ct, d.after.depth, q);
  o << ",\"remaining\":[";
  for (std::size_t i = 0; i < d.remaining.size(); ++i)
  {
    o << (i ? "," : "") << '[' << d.remaining[i][0] << ',' << d.remaining[i][1] << ',' << d.remaining[i][2] << ','
      << d.remaining[i][3] << ']';
  }
  o << "]}";
}

int cmdInsertDemo(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "insert-demo: usage: insert-demo <chart> <outdir> [passes=12]\n");
    return 2;
  }
  try
  {
    const int passes = (argc > 4) ? std::atoi(argv[4]) : 12;
    const leadline::SparseChart chart = leadline::readChart(argv[2]);
    const leadline::Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
    const InsertDemo d = buildInsertDemo(chart, passes);
    writeInsertJs(argv[3], d, q);
    std::printf("insert-demo: passes=%d nodes %zu→%zu spanning %zu→%zu (remaining %zu) -> %s\n", passes, d.n0,
                d.after.ct.mesh.vertices.size(), d.spanBefore, spanCount(d.remaining), d.remaining.size(), argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "insert-demo: %s\n", e.what());
    return 3;
  }
  return 0;
}

// --- viewer-export-insert: the microscope's ONE-point insertion in the main three.js viewer —
// naive surface BEFORE, naive surface AFTER inserting one point, the chart map, the TIN mesh
// before/after, and the inserted point as a marker (author request 2026-07-12). Writes the same
// probe_scene.js the /view server renders, so no viewer JS change.
leadline::Surface meshNaiveSurface(const leadline::Stage4Mesh &m, const std::string &name)
{
  leadline::Surface s;
  s.name = name;
  const std::vector<leadline::Point> &vs = m.tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < vs.size(); ++i)
  {
    s.verts.push_back({m.quant.toWorldX(vs[i].x), m.quant.toWorldY(vs[i].y)});
    s.z.push_back(m.tin.depth[i]);
  }
  for (const leadline::Triangle &t : m.tin.ct.mesh.triangles)
  {
    s.tris.push_back({t.a, t.b, t.c});
  }
  return s;
}

void emitMeshEdges(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m, const char *layer, const char *color)
{
  std::vector<leadline::Vec3> segs;
  const std::vector<leadline::Point> &vs = m.tin.ct.mesh.vertices;
  const auto w = [&](int i) -> leadline::Vec3
  {
    const std::size_t k = static_cast<std::size_t>(i);
    return {m.quant.toWorldX(vs[k].x), m.quant.toWorldY(vs[k].y), m.tin.depth[k]};
  };
  for (const leadline::Triangle &t : m.tin.ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      segs.push_back(w(e[0]));
      segs.push_back(w(e[1]));
    }
  }
  probe.addSegments(segs, leadline::Attr{layer, color, 0, ""});
}

void emitLandLayer(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m)
{
  std::vector<leadline::Vec3> land;
  for (const leadline::LandArea &a : m.chart.land)
  {
    for (const leadline::Segment &seg : a.boundary)
    {
      land.push_back({m.quant.toWorldX(seg.a.x), m.quant.toWorldY(seg.a.y), 0.0});
      land.push_back({m.quant.toWorldX(seg.b.x), m.quant.toWorldY(seg.b.y), 0.0});
    }
  }
  probe.addSegments(land, leadline::Attr{"map/land", "#c2a26b", 2, "coastline"});
}

void emitChartMap(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m)
{
  std::vector<leadline::Vec3> cs;
  for (const leadline::Contour &c : m.chart.contours)
  {
    for (const leadline::Segment &seg : c.segments)
    {
      cs.push_back({m.quant.toWorldX(seg.a.x), m.quant.toWorldY(seg.a.y), c.level});
      cs.push_back({m.quant.toWorldX(seg.b.x), m.quant.toWorldY(seg.b.y), c.level});
    }
  }
  probe.addSegments(cs, leadline::Attr{"map/contours", "#ff5bd0", 0, ""});
  std::vector<leadline::Vec3> snd;
  for (const leadline::Sounding &s : m.chart.soundings)
  {
    if (s.role == leadline::SoundingRole::Cartographic)
    {
      snd.push_back({m.quant.toWorldX(s.pos.x), m.quant.toWorldY(s.pos.y), s.depth});
    }
  }
  probe.addPoints(snd, leadline::Attr{"map/soundings", "#ffd23d", 4, ""});
  emitLandLayer(probe, m);
}

// Optional "--z p1|geo|hss|case1" flag: the depth the point is inserted WITH. Default P1 (= naive, so
// the surface does not move). geo/hss/case1 insert the estimator's depth so surface/after bends.
leadline::ZRule insertRuleFromArgv(int argc, char **argv)
{
  for (int i = 3; i + 1 < argc; ++i)
  {
    if (std::string(argv[i]) != "--z")
    {
      continue;
    }
    const std::string r = argv[i + 1];
    if (r == "geo")
    {
      return leadline::ZRule::Geo;
    }
    if (r == "hss")
    {
      return leadline::ZRule::Hss;
    }
    if (r == "case1")
    {
      return leadline::ZRule::Case1;
    }
  }
  return leadline::ZRule::P1;
}

leadline::Grid buildTruthDemGrid(const leadline::TruthField &truth, int stride)
{
  leadline::Grid dem;
  dem.name = "dem/truth";
  dem.x0 = truth.worldX(0);
  dem.y0 = truth.worldY(0);
  dem.dx = truth.dx() * stride;
  dem.dy = truth.dy() * stride;
  for (int i = 0; i < truth.nx(); i += stride)
  {
    ++dem.nx;
  }
  for (int j = 0; j < truth.ny(); j += stride)
  {
    ++dem.ny;
  }
  for (int j = 0; j < truth.ny(); j += stride)
  {
    for (int i = 0; i < truth.nx(); i += stride)
    {
      dem.z.push_back(truth.at(i, j));
    }
  }
  return dem;
}

// The insertion the scene compares: ONE point at the SAME pick, taken at two heights — the z-rule is
// the only difference between them (author 2026-07-17: "определить высоту и вставить одну точку").
// All three surfaces are TINs: before N nodes, each after N+1. The estimator's dense k=4 field is a
// DIFFERENT object and deliberately not drawn here — see docs/VIEWER.md "product vs field".
struct InsertPair
{
  const leadline::InsertOutcome &naive;  // TIN after inserting at z = naive (P1)
  const leadline::InsertOutcome &geo;    // TIN after inserting at z = geo
  const leadline::InsertOutcome &chosen; // the --z rule's own outcome: insert marker + TIN/after
};

// Assemble the viewer scene for one probe insertion: chart map, the before TIN and BOTH after TINs
// (naive-height vs geo-height, flat-tinted so the overlapping sheets are told apart — author
// 2026-07-17), TIN edges, the held-out truth DEM as its own grid layer (author 2026-07-12; reference
// only, never pipeline input — CLAUDE.md §2), and the inserted point + its landmark.
void emitInsertScene(leadline::SceneProbe &probe, const leadline::LabScene &sc, const InsertPair &outs,
                     leadline::Point q)
{
  using namespace leadline;
  emitChartMap(probe, sc.mesh);
  Surface before = meshNaiveSurface(sc.mesh, "surface/before");
  before.color = "#9aa7b0"; // gray: the source TIN, nothing inserted
  Surface afterNaive = meshNaiveSurface(outs.naive.after, "surface/after z=naive");
  afterNaive.color = "#5b8aa0"; // steel
  Surface afterGeo = meshNaiveSurface(outs.geo.after, "surface/after z=geo");
  afterGeo.color = "#ffa000"; // amber: matches the why/geo marker
  probe.addSurface(std::move(before));
  probe.addSurface(std::move(afterNaive));
  probe.addSurface(std::move(afterGeo));
  emitMeshEdges(probe, sc.mesh, "TIN/before", "#5b8aa0");
  emitMeshEdges(probe, outs.chosen.after, "TIN/after", "#ff8a3d");
  probe.addGrid(buildTruthDemGrid(sc.truth, 3));
  const double wx = sc.mesh.quant.toWorldX(q.x);
  const double wy = sc.mesh.quant.toWorldY(q.y);
  // The z MUST be on the marker: the rule is a CLI flag defaulting to p1, so the inserted point lands
  // on NAIVE unless --z says otherwise, and an unlabelled dot invites reading it as the geo one.
  char lblIns[48];
  std::snprintf(lblIns, sizeof(lblIns), "inserted %.2f (--z rule)", outs.chosen.zInserted);
  probe.addPoints(std::vector<Vec3>{{wx, wy, outs.chosen.zInserted}}, Attr{"insert/point", "#ff2020", 10, lblIns});
  probe.landmark("inserted", {wx, wy, outs.chosen.zInserted}, 120.0);
}

// The estimator's OWN support stencil at q, split by land/water (#130). Same kRingNodes call with the
// same params aniso_estimator.cpp's vertexCorrection makes — the drawn support IS the fitted support,
// not a lookalike. A node with depth <= 0 is land: it is above datum, and it has no business
// supporting a water fit.
void emitStencilSupport(leadline::SceneProbe &probe, const leadline::ProbeEnv &env, const leadline::AnisoTrace &tr)
{
  using namespace leadline;
  std::vector<Vec3> water;
  std::vector<Vec3> land;
  for (const CornerTrace &c : tr.corner)
  {
    if (c.vertex < 0)
    {
      continue; // corner contributed nothing (coh==0): the estimator never built a stencil for it
    }
    const std::array<int, 3> seeds = {c.vertex, c.vertex, c.vertex};
    for (const int v : kRingNodes(env.mesh.af, env.mesh.dcel, seeds, env.mesh.af.params.kRing, /*blockWalls=*/true))
    {
      const Point &p = env.mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
      const double z = env.mesh.tin.depth[static_cast<std::size_t>(v)];
      (z <= 0.0 ? land : water).push_back({env.mesh.quant.toWorldX(p.x), env.mesh.quant.toWorldY(p.y), z});
    }
  }
  probe.addPoints(water, Attr{"why/stencil water", "#3a9ad9", 5, ""});
  probe.addPoints(land, Attr{"why/stencil LAND", "#ff00ff", 11, "land node in a water fit (#130)"});
}

// WHY the geomorph read sits where it does (#125/#130): the three depths at q stacked at the same
// (x,y) — truth (what we want), naive (P1 baseline), geo (production Stage-4 read) — so the vertical
// gap between them IS the error, readable by eye; plus the support the estimator actually fitted.
// On v2's Dean nearshore the "stencil LAND" layer is non-empty and that is the #130 defect made
// visible; where it is empty, geo's error has some other cause and this view says so honestly.
void emitWhyGeo(leadline::SceneProbe &probe, const leadline::ProbeEnv &env, int face, leadline::Point q)
{
  using namespace leadline;
  const ProbeContext ctx = probeContext(env, face, q);
  const double geo = zByRule(env, ZRule::Geo, face, q);
  const double wx = env.mesh.quant.toWorldX(q.x);
  const double wy = env.mesh.quant.toWorldY(q.y);
  char lblNaive[64];
  char lblGeo[64];
  std::snprintf(lblNaive, sizeof(lblNaive), "naive %.2f (err %+.2f)", ctx.trace.naive, ctx.trace.naive - ctx.zTruth);
  std::snprintf(lblGeo, sizeof(lblGeo), "geo %.2f (err %+.2f)", geo, geo - ctx.zTruth);
  char lblTruth[48];
  std::snprintf(lblTruth, sizeof(lblTruth), "TRUTH %.2f", ctx.zTruth);
  probe.addPoints(std::vector<Vec3>{{wx, wy, ctx.zTruth}}, Attr{"why/truth", "#00e05a", 12, lblTruth});
  probe.addPoints(std::vector<Vec3>{{wx, wy, ctx.trace.naive}}, Attr{"why/naive (P1)", "#d0d0d0", 12, lblNaive});
  // Amber, NOT the red insert/point uses: with the default --z p1 the inserted marker sits at NAIVE,
  // and a second red dot there reads as "geo" when it is not (author caught this in the viewer).
  probe.addPoints(std::vector<Vec3>{{wx, wy, geo}}, Attr{"why/geo", "#ffa000", 12, lblGeo});
  emitStencilSupport(probe, env, ctx.trace);
}

// Pick from argv: explicit "<WX> <WY>" (argv[4],[5] not a flag) -> pickAtWorld, else the production
// worst-face pick. face<0 marks failure (outside hull / on a node / nothing inserted).
leadline::PointPick resolveInsertPick(const leadline::Stage4Mesh &mesh, int argc, char **argv)
{
  const bool haveXY = argc > 5 && argv[4][0] != '-';
  return haveXY ? leadline::pickAtWorld(mesh, std::atof(argv[4]), std::atof(argv[5]))
                : leadline::pickNextProduction(mesh);
}

int runViewerInsert(int argc, char **argv)
{
  using namespace leadline;
  const std::string scene = argc > 3 ? argv[3] : "v2";
  LabScene sc = buildLabScene(scene);
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  const PointPick pick = resolveInsertPick(sc.mesh, argc, argv);
  if (pick.face < 0)
  {
    std::fprintf(stderr, "viewer-export-insert: pick failed (outside hull / on a node)\n");
    return 3;
  }
  // The SAME pick inserted at both heights — that pair IS the comparison the scene exists for; --z
  // only selects which of them the marker/TIL-after call out (and lets hss/case1 have their own).
  const ZRule rule = insertRuleFromArgv(argc, argv);
  const InsertOutcome outNaive = insertProbe(env, pick, ZRule::P1, 0.0, 1e6);
  const InsertOutcome outGeo = insertProbe(env, pick, ZRule::Geo, 0.0, 1e6);
  const InsertOutcome outRule = insertProbe(env, pick, rule, 0.0, 1e6);
  SceneProbe probe;
  const StageScope s = probe.stage("insert");
  emitInsertScene(probe, sc, InsertPair{outNaive, outGeo, outRule}, pick.q);
  emitWhyGeo(probe, env, pick.face, pick.q);
  writeProbeJs(probe.scene(), std::string(argv[2]) + "/probe_scene.js");
  std::printf("viewer-export-insert: scene=%s inserted z=%.2f (naive %.2f, geo %.2f) nodes %zu->%zu -> %s\n",
              scene.c_str(), outRule.zInserted, outNaive.zInserted, outGeo.zInserted,
              sc.mesh.tin.ct.mesh.vertices.size(), outRule.after.tin.ct.mesh.vertices.size(), argv[2]);
  return 0;
}

int cmdViewerExportInsert(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export-insert: usage: viewer-export-insert <outdir> [v1|v2] [WX WY] [--z "
                         "p1|geo|hss|case1]\n");
    return 2;
  }
  try
  {
    return runViewerInsert(argc, argv);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export-insert: %s\n", e.what());
    return 3;
  }
}

// --- viewer-export-verif: the LabScene (v2 by default) with the PRODUCTION per-face classifier on
// top (#139 L2 opener, author request 2026-07-18: "покажи мне view с классификатором" — eyeball
// WHERE classifyAll sees the channel on the synthetic verification chart). Same probe_scene.js the
// /view server renders; no inserted point, no lab surfaces — chart map + naive TIN + truth DEM +
// classifier faces only.
void emitVerifScene(leadline::SceneProbe &probe, const leadline::LabScene &sc)
{
  using namespace leadline;
  emitChartMap(probe, sc.mesh);
  Surface naive = meshNaiveSurface(sc.mesh, "surface/naive");
  naive.color = "#9aa7b0";
  probe.addSurface(std::move(naive));
  emitMeshEdges(probe, sc.mesh, "TIN/edges", "#5b8aa0");
  probe.addGrid(buildTruthDemGrid(sc.truth, 3));
  emitClassifierScene(probe, sc.mesh);
}

int cmdViewerExportVerif(int argc, char **argv)
{
  using namespace leadline;
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export-verif: usage: viewer-export-verif <outdir> [v1|v2]\n");
    return 2;
  }
  try
  {
    const std::string scene = argc > 3 ? argv[3] : "v2";
    LabScene sc = buildLabScene(scene);
    SceneProbe probe;
    const StageScope s = probe.stage("geomorph");
    emitVerifScene(probe, sc);
    writeProbeJs(probe.scene(), std::string(argv[2]) + "/probe_scene.js");
    std::printf("viewer-export-verif: scene=%s nodes=%zu faces=%zu -> %s\n", scene.c_str(),
                sc.mesh.tin.ct.mesh.vertices.size(), sc.mesh.tin.ct.mesh.triangles.size(), argv[2]);
    return 0;
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export-verif: %s\n", e.what());
    return 3;
  }
}

// Points inserted in one pass [prevN..), as JSON [[x,y,z]].
void emitPassPts(std::ofstream &o, std::size_t prevN, const leadline::CdtInput &next, const leadline::Quantizer &q)
{
  o << '[';
  for (std::size_t i = prevN; i < next.nodes.size(); ++i)
  {
    o << (i > prevN ? "," : "") << '[' << q.toWorldX(next.nodes[i].x) << ',' << q.toWorldY(next.nodes[i].y) << ','
      << next.depth[i] << ']';
  }
  o << ']';
}

// 6 passes of cluster-refinement; each pass → {pts:[inserted], tin:{nodes,edges after insert}}.
// TIN after pass confirms: point settled into fan and split it. Closes object.
void emitStepPasses(std::ofstream &o, leadline::CdtInput cur, const leadline::Quantizer &q)
{
  using namespace leadline;
  o << ",\"passes\":[";
  for (int pass = 0; pass < 6; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    const CdtInput next = refineSliverClusters(cur, ct.mesh, 10.0, 30.0, 0.05);
    const ConstrainedTriangulation nct = delaunayConstrained(next.nodes, next.constraints);
    o << (pass ? ",{" : "{") << "\"pts\":";
    emitPassPts(o, cur.nodes.size(), next, q);
    o << ',';
    emitTinJson(o, "tin", nct, next.depth, q);
    o << '}';
    cur = next;
  }
  o << "]}";
}

// chart → collapse → base CDT → steps_data.js (bbox + base TIN + 6 passes of points).
void writeStepsJs(const std::string &dir, const leadline::SparseChart &chart, const leadline::Quantizer &q)
{
  using namespace leadline;
  CdtInput cur = collapseContourNeedles(cdtInputFromChart(chart)).input;
  ConstrainedTriangulation baseCT = delaunayConstrained(cur.nodes, cur.constraints);
  resolveWallNodeDepth(buildDcel(baseCT), cur);
  const TinField base = buildTinField(baseCT, cur.depth);
  const std::array<double, 6> bb = bboxOf(base.ct.mesh.vertices, base.depth, q);
  std::ofstream o(dir + "/steps_data.js");
  o << "window.STEPS_DATA={\"bbox\":[";
  for (int i = 0; i < 6; ++i)
  {
    o << (i ? "," : "") << bb[static_cast<std::size_t>(i)];
  }
  o << "],";
  emitTinJson(o, "base", base.ct, base.depth, q);
  emitStepPasses(o, cur, q);
}

// steps-demo: original TIN + points from each of 6 cluster-refinement passes (layers in tools/viewer/steps.html).
int cmdStepsDemo(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "steps-demo: usage: steps-demo <chart> <outdir>\n");
    return 2;
  }
  try
  {
    const leadline::SparseChart chart = leadline::readChart(argv[2]);
    const leadline::Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
    writeStepsJs(argv[3], chart, q);
    std::printf("steps-demo: 6 passes -> %s\n", argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "steps-demo: %s\n", e.what());
    return 3;
  }
  return 0;
}

int cmdGenSeabed(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "gen-seabed: missing <out.grid>\n");
    return 2;
  }
  const leadline::SeabedParams params;
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(params, spec);
  truth.writeText(argv[2]);
  std::printf("wrote truth field %dx%d to %s\n", truth.nx(), truth.ny(), argv[2]);
  return 0;
}

int cmdStage1(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "stage1: missing <outdir>\n");
    return 2;
  }
  const std::string outdir = argv[2];
  const leadline::SeabedParams params;
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(params, spec);
  truth.writeText(outdir + "/truth.grid");

  const leadline::Quantizer quant(1000.0, 0.0, 0.0); // mm-grid over domain 0..1000 m
  leadline::SparseChart chart = leadline::buildSparseChart(truth, quant, leadline::ChartBuildOptions{});
  chart.walls.push_back(leadline::buildWall(params, quant)); // analytic wall
  leadline::writeChart(chart, outdir + "/sparse.chart");

  std::printf("stage1: wrote %s/truth.grid and %s/sparse.chart\n", outdir.c_str(), outdir.c_str());
  return 0;
}

// Pick "round" isobath levels and DEPARE band from depth range of real field.
leadline::ChartBuildOptions deriveOptions(const leadline::TruthField &field)
{
  double mn = field.at(0, 0);
  double mx = field.at(0, 0);
  for (int j = 0; j < field.ny(); ++j)
  {
    for (int i = 0; i < field.nx(); ++i)
    {
      mn = std::min(mn, field.at(i, j));
      mx = std::max(mx, field.at(i, j));
    }
  }
  const double range = mx - mn;
  const double interval = (range > 150.0) ? 50.0 : (range > 60.0) ? 20.0 : 10.0;

  leadline::ChartBuildOptions opts;
  opts.levels.clear();
  for (double level = std::ceil(mn / interval) * interval; level < mx; level += interval)
  {
    opts.levels.push_back(level);
  }
  opts.soundingStep = std::max(1, std::min(field.nx(), field.ny()) / 14);
  if (opts.levels.size() >= 3)
  {
    opts.depareZmin = opts.levels[1];
    opts.depareZmax = opts.levels[opts.levels.size() - 2];
  }
  return opts;
}

int cmdStage1Grid(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "stage1-grid: usage: stage1-grid <in.grid> <out.chart>\n");
    return 2;
  }
  const leadline::TruthField truth = leadline::TruthField::readText(argv[2]);
  const leadline::Quantizer quant(100.0, 0.0, 0.0); // cm-grid
  const leadline::ChartBuildOptions opts = deriveOptions(truth);
  const leadline::SparseChart chart = leadline::buildSparseChart(truth, quant, opts);
  leadline::writeChart(chart, argv[3]);
  std::printf("stage1-grid: wrote %s (%zu isobath levels)\n", argv[3], opts.levels.size());
  return 0;
}

struct Command
{
  const char *name;
  int (*fn)(int, char **);
};

const std::array<Command, 16> kCommands = {{
    {"gen-seabed", cmdGenSeabed},
    {"stage1", cmdStage1},
    {"stage1-grid", cmdStage1Grid},
    {"triangulate", cmdTriangulate},
    {"cdt", cmdCdt},
    {"densify", cmdDensify},
    {"stage4", cmdStage4},
    {"vtk-export", cmdVtkExport},
    {"viewer-export", cmdViewerExport},
    {"viewer-export-chart", cmdViewerExportChart},
    {"viewer-export-insert", cmdViewerExportInsert},
    {"viewer-export-verif", cmdViewerExportVerif},
    {"gallery-export", cmdGalleryExport},
    {"insert-demo", cmdInsertDemo},
    {"steps-demo", cmdStepsDemo},
    {"upscale-audit", cmdUpscaleAudit},
}};

} // namespace

int main(int argc, char **argv)
{
  const std::string cmd = (argc > 1) ? argv[1] : "";

  if (cmd == "--version")
  {
    std::printf("%s\n", kVersion);
    return 0;
  }
  if (cmd == "--help" || cmd.empty())
  {
    printHelp();
    return 0;
  }
  for (const Command &c : kCommands)
  {
    if (cmd == c.name)
    {
      return c.fn(argc, argv);
    }
  }

  std::fprintf(stderr, "unknown argument: %s\n", cmd.c_str());
  return 2;
}
