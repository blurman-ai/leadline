// product_perf_gate (#241): whole-chart product pipeline timing and peak-RSS gate.
//
// Runs readChart -> base CDT -> tension surface -> slice + confidence -> channel axes -> output
// writers on each chart and prints one deterministic TSV row of phase milliseconds plus the Linux
// peak RSS (VmHWM). The 5 s / 200 MB budgets are product requirements, not research knobs.
//
// usage: product_perf_gate <chart> [<chart> ...] [--max-seconds S] [--max-rss-mb M]

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "densify.h"
#include "geomorph/channel_axes_chart.h"
#include "params/param_schema.h"
#include "tin_build.h"

namespace leadline
{
[[nodiscard]] SparseChart readChart(const std::string &path);
} // namespace leadline

namespace
{

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point start)
{
  return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Peak resident set of this process in MiB from /proc/self/status VmHWM; 0 when unavailable.
double peakRssMb()
{
  std::ifstream in("/proc/self/status");
  std::string line;
  while (std::getline(in, line))
  {
    if (line.rfind("VmHWM:", 0) != 0)
      continue;
    return std::atof(line.c_str() + 6) / 1024.0;
  }
  return 0.0;
}

struct Args
{
  std::vector<std::string> charts;
  double maxSeconds = 5.0;
  double maxRssMb = 200.0;
};

bool parseArgs(int argc, char **argv, Args &args)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string a = argv[i];
    if (a == "--max-seconds" && i + 1 < argc)
      args.maxSeconds = std::atof(argv[++i]);
    else if (a == "--max-rss-mb" && i + 1 < argc)
      args.maxRssMb = std::atof(argv[++i]);
    else if (!a.empty() && a[0] == '-')
    {
      std::fprintf(stderr, "product_perf_gate: unknown option %s\n", a.c_str());
      return false;
    }
    else
      args.charts.push_back(a);
  }
  if (args.charts.empty())
  {
    std::fprintf(stderr, "usage: product_perf_gate <chart> [<chart> ...] [--max-seconds S] [--max-rss-mb M]\n");
    return false;
  }
  return true;
}

struct PhaseMs
{
  double readChart = 0.0;
  double baseCdt = 0.0;
  double tensionSurface = 0.0;
  double sliceConfidence = 0.0;
  double channelAxes = 0.0;
  double writeOutputs = 0.0;
  double total = 0.0;
};

// One whole-chart run of the default product path, split at the public phase boundaries.
bool runChart(const std::string &path, PhaseMs &phase)
{
  const auto t0 = Clock::now();
  const leadline::SparseChart chart = leadline::readChart(path);
  const auto t1 = Clock::now();

  leadline::CdtInput baseIn = leadline::cdtInputFromChart(chart);
  leadline::ConstrainedTriangulation baseCt = leadline::delaunayConstrained(baseIn.nodes, baseIn.constraints);
  const leadline::TinField baseTin = leadline::buildTinField(std::move(baseCt), baseIn.depth);
  const auto t2 = Clock::now();

  // Same order as buildTensionEntry (#241): the detector only needs the base TIN and is the
  // memory peak, so it runs before the surface solve.
  const std::vector<leadline::channels::ChannelAxis> axes = leadline::detectChartChannelAxes(baseTin, chart);
  const auto t3 = Clock::now();

  leadline::SurfaceParams params;
  leadline::TensionSurfaceResult tension = leadline::buildTensionSurface(baseTin, baseIn, chart, params.tension);
  const auto t4 = Clock::now();

  leadline::SurfaceBuild surface;
  // Moved, as in buildTensionEntry: a copy would add a second TIN to the measured VmHWM.
  surface.originalNodeCount = tension.stats.originalNodes;
  surface.input = std::move(tension.input);
  surface.tin = std::move(tension.tin);
  surface.isobaths =
      leadline::sliceChartSurface(surface.tin, chart, params.densify, params.densify.adaptive, &surface.landMask);
  leadline::attachIsoConfidence(surface, chart);
  const auto t5 = Clock::now();

  const leadline::OutputProvenance provenance =
      leadline::params::makeOutputProvenance(leadline::surface::kDefaultSurfaceMethod, params);
  std::ofstream iso("/dev/null");
  leadline::writeIsoV2(iso, surface.isobaths, chart, &provenance);
  std::ofstream channels("/dev/null");
  leadline::writeChannelAxes(channels, axes);
  const auto t6 = Clock::now();

  phase.readChart = std::chrono::duration<double, std::milli>(t1 - t0).count();
  phase.baseCdt = std::chrono::duration<double, std::milli>(t2 - t1).count();
  phase.channelAxes = std::chrono::duration<double, std::milli>(t3 - t2).count();
  phase.tensionSurface = std::chrono::duration<double, std::milli>(t4 - t3).count();
  phase.sliceConfidence = std::chrono::duration<double, std::milli>(t5 - t4).count();
  phase.writeOutputs = std::chrono::duration<double, std::milli>(t6 - t5).count();
  phase.total = msSince(t0);

  std::printf("%s\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\n", path.c_str(), phase.readChart, phase.baseCdt,
              phase.channelAxes, phase.tensionSurface, phase.sliceConfidence, phase.writeOutputs, phase.total);
  return true;
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
    return 2;
  std::printf("chart\tread_chart_ms\tbase_cdt_ms\tchannel_axes_ms\ttension_surface_ms\tslice_conf_ms\t"
              "write_ms\ttotal_ms\n");
  bool pass = true;
  for (const std::string &chart : args.charts)
  {
    PhaseMs phase;
    if (!runChart(chart, phase))
    {
      pass = false;
      continue;
    }
    const double rssMb = peakRssMb();
    const bool chartPass = phase.total <= args.maxSeconds * 1000.0 && (rssMb <= 0.0 || rssMb <= args.maxRssMb);
    pass = pass && chartPass;
    std::printf("# %s rss_mb=%.0f max_s=%.1f max_rss_mb=%.0f %s\n", chart.c_str(), rssMb, args.maxSeconds,
                args.maxRssMb, chartPass ? "PASS" : "FAIL");
  }
  return pass ? 0 : 1;
}
