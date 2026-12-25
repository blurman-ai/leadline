#include "densify.h"

#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "geomorph/channel_axes_chart.h"
#include "geomorph/expected_thalweg.h"
#include "params/param_schema.h"
#include "validate/isobath_invariants.h"

namespace leadline::cli
{
namespace
{

void writeIso(const std::string &path, const std::vector<leadline::IsoLevel> &isos, const leadline::SparseChart &chart,
              const leadline::OutputProvenance &provenance)
{
  std::ofstream out(path);
  if (!out)
  {
    throw std::runtime_error("cannot open output " + path);
  }
  leadline::writeIsoV2(out, isos, chart, &provenance);
}

// CLI state of one densify invocation. `method` starts at the promoted product default;
// --surface selects another registered method by name.
struct DensifyCli
{
  leadline::SurfaceParams params;
  leadline::surface::SurfaceMethod method = leadline::surface::kDefaultSurfaceMethod;
  std::string error;
};

struct DensifyParseState
{
  DensifyCli cli;
  int positional = 0;
};

bool parseDensifySwitch(const std::string &arg, DensifyParseState &st)
{
  if (arg != "--uniform")
    return false;
  st.cli.params.densify.adaptive = false;
  return true;
}

bool parseSchemaParamArg(int &i, int argc, char **argv, DensifyParseState &st)
{
  std::string nextValue;
  const std::string *next = nullptr;
  if (i + 1 < argc)
  {
    nextValue = argv[i + 1];
    next = &nextValue;
  }
  const leadline::params::CliParamResult r = leadline::params::applySurfaceCliParam(st.cli.params, argv[i], next);
  if (!r.matched)
    return false;
  if (r.consumedValue && next != nullptr)
    ++i;
  if (!r.ok)
    st.cli.error = r.error;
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
  if (st.positional > 1)
  {
    st.cli.error = "unexpected positional argument: " + arg;
    return false;
  }
  const char *key = st.positional == 0 ? "interval" : "maxDepth";
  if (!leadline::params::applyParamText(st.cli.params, leadline::params::ParamGroup::Densify, key, arg, st.cli.error))
    return false;
  ++st.positional;
  return true;
}

bool parseC1VariantFlag(int &i, int argc, char **argv, DensifyParseState &st)
{
  const std::string arg = argv[i];
  if (arg == "--c1-variant" && i + 1 < argc)
  {
    st.cli.params.c1.variant = std::atoi(argv[++i]);
    return true;
  }
  if (arg == "--c1-exact-opposite-cubic")
  {
    st.cli.params.c1.exactOppositeCubic = true;
    return true;
  }
  if (arg == "--c1-micro-pair-fix")
  {
    st.cli.params.c1.microPairFix = true;
    return true;
  }
  if (arg == "--c1-bridge-constrained")
  {
    st.cli.params.c1.bridgeConstrained = true;
    return true;
  }
  return false;
}

bool parseDensifyArg(int &i, int argc, char **argv, DensifyParseState &st)
{
  const std::string arg = argv[i];
  if (parseDensifySwitch(arg, st) || parseSchemaParamArg(i, argc, argv, st))
    return st.cli.error.empty();
  if (arg == "--surface")
    return parseSurfaceOption(i, argc, argv, st);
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
                       "[--surface naive|canonical|strip|tension|clough-tocher] [--uniform] [schema flags]\n"
                       "  default: tension (#159 defaults, promoted 2026-12-14 by #170)\n"
                       "  parameter flags and ranges: leadline params --json\n");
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
  leadline::OutputProvenance provenance;
  leadline::SurfaceBuild surface;
};

void printDensifyInvariants(const DensifyRun &run, const std::vector<leadline::IsoLevel> &isos)
{
  const leadline::IsobathInvariantStats st =
      leadline::checkIsobathInvariants(run.surface.tin, *run.chart, isos, run.surface.landMask);
  std::printf("densify invariants: dangling_interior_ends=%ld isobath_on_land=%ld (levels=%ld segments=%ld)\n",
              st.danglingInteriorEnds, st.isobathOnLand, st.levels, st.segments);
}

// The lines that the surface goes with, each kind in a file beside the .iso.
void writeLines(const DensifyRun &run)
{
  if (!run.surface.channelAxes.empty())
  {
    std::ofstream ch(std::string(run.outPath) + ".channels");
    leadline::writeChannelAxes(ch, run.surface.channelAxes);
  }
  if (!run.surface.thalwegs.empty())
  {
    std::ofstream lines(std::string(run.outPath) + ".thalwegs");
    leadline::writeThalwegs(lines, *run.chart, run.surface.thalwegs);
  }
}

// Write the .iso and print the run summary. The naive line stays byte-identical to pre-#148; a mode
// with a surface appends its node counts and the isobath invariants.
void writeDensifyOutput(const DensifyRun &run, const std::vector<leadline::IsoLevel> &levels)
{
  const std::string mode = std::string(run.modePrefix) + (run.adaptive ? "adaptive" : "uniform");
  writeIso(run.outPath, levels, *run.chart, run.provenance);
  writeLines(run);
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

DensifyRun makeDensifyRun(const DensifyCli &cli, leadline::SurfaceParams &params, const char *outPath,
                          const leadline::SparseChart &chart)
{
  DensifyRun run;
  run.p = &params.densify;
  run.adaptive = params.densify.adaptive;
  run.outPath = outPath;
  run.modePrefix = leadline::surfaceMethodInfo(cli.method).summaryPrefix;
  run.chart = &chart;
  run.provenance = leadline::params::makeOutputProvenance(cli.method, params);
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

} // namespace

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
  leadline::SurfaceParams params = cli.params;
  DensifyRun run = makeDensifyRun(cli, params, argv[3], chart);
  return executeDensify(run, chart, params, cli.method);
}

} // namespace leadline::cli
