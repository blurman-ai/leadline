#include "cli/report.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

#include "advisory.h"
#include "chart.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "cli/cli_util.h"
#include "cli/commands.h"
#include "dcel.h"
#include "geomorph/confidence.h"
#include "interpolate/sample.h"
#include "io_util.h"
#include "params/param_schema.h"
#include "truth_field.h"
#include "validate/error_metrics.h"
#include "validate/iso_eye.h"
#include "validate/isobath_invariants.h"

namespace leadline::cli
{
namespace
{

using Clock = std::chrono::steady_clock;

// BRIEF §0.5 / #171 default: below it confidence is never silently promoted.
constexpr double kLowConfidenceCutoff = 0.55;

// One surface's measured row. Quality metrics exist for both surfaces; invariants, confidence and
// channel axes are product-only (naive has no uncertainty model and no axis detector).
struct SurfaceRow
{
  double originalsMovedX = 0.0;
  double originalsMovedY = 0.0;
  double originalsMovedZ = 0.0;
  long danglingInteriorEnds = 0;
  long isobathOnLand = 0;
  long segments = 0;
  double lengthM = 0.0;
  long sharpTurns50 = 0;
  double turnDegPerKm = 0.0;
  double meanConfidence = 1.0;
  double p10Confidence = 1.0;
  double lowConfidenceShare = 0.0;
  long channelAxes = 0;
  double supportedAxisLengthM = 0.0;
  long origNodes = 0;
  long finalNodes = 0;
  double millis = 0.0;
};

struct ChartReport
{
  std::string name;
  SurfaceRow naive;
  SurfaceRow product;
  long truthN = 0;
  ErrorStats truthNaive;
  ErrorStats truthProduct;
  double truthRmseReductionPct = 0.0;
};

std::string chartName(const std::string &path)
{
  const std::size_t slash = path.find_last_of('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

double elapsedMs(Clock::time_point start)
{
  return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::string fixed(double v, int precision = 4)
{
  std::ostringstream s;
  s << std::fixed << std::setprecision(precision) << (v == 0.0 ? 0.0 : v);
  return s.str();
}

// Originals are [0, originalNodeCount): compare against the chart's own input and record the worst
// per-axis move. Any non-zero value is a hard failure (AGENTS.md, BRIEF §1).
void measureOriginals(const SurfaceBuild &built, const SparseChart &chart, SurfaceRow &row)
{
  const OriginalsDrift drift = originalNodeDrift(built, chart);
  row.originalsMovedX = drift.maxX;
  row.originalsMovedY = drift.maxY;
  row.originalsMovedZ = drift.maxZ;
  row.origNodes = built.originalNodeCount;
  row.finalNodes = static_cast<long>(built.input.nodes.size());
}

// Isobath shape census over every emitted level, aggregated exactly: per-level turn degrees are
// recovered from the per-km rate and summed before re-normalising over the total length.
void measureQuality(const SurfaceBuild &built, const SparseChart &chart, SurfaceRow &row)
{
  double turnDeg = 0.0;
  for (const IsoLevel &level : built.isobaths)
  {
    const std::vector<Segment> segs = toSegments(level);
    row.segments += static_cast<long>(segs.size());
    const IsoStats s = isoStatsPerAxis(segs, chart.scaleX, chart.scaleY);
    row.lengthM += s.lengthM;
    row.sharpTurns50 += s.sharpTurns50;
    turnDeg += s.turnDegPerKm * s.lengthM / 1000.0;
  }
  row.turnDegPerKm = row.lengthM > 0.0 ? turnDeg / (row.lengthM / 1000.0) : 0.0;
}

void measureInvariants(const SurfaceBuild &built, const SparseChart &chart, SurfaceRow &row)
{
  const IsobathInvariantStats stats = checkIsobathInvariants(built.tin, chart, built.isobaths, built.landMask);
  row.danglingInteriorEnds = stats.danglingInteriorEnds;
  row.isobathOnLand = stats.isobathOnLand;
}

// Segment confidence of the product isobaths: mean and 10th percentile of the per-segment means,
// plus the share of segments whose worst sample falls under the low-confidence cutoff.
void measureConfidence(const SurfaceBuild &built, const SparseChart &chart, SurfaceRow &row)
{
  const ConfidenceField field(chart, built.input, built.originalNodeCount);
  std::vector<double> means;
  long low = 0;
  for (const IsoLevel &level : built.isobaths)
  {
    for (const IsoSeg &seg : level.segs)
    {
      const IsoConfidence c = field.segment(built.tin, level, seg);
      means.push_back(c.mean);
      low += c.min < kLowConfidenceCutoff ? 1 : 0;
    }
  }
  if (means.empty())
    return;
  row.meanConfidence = std::accumulate(means.begin(), means.end(), 0.0) / static_cast<double>(means.size());
  std::sort(means.begin(), means.end());
  row.p10Confidence = means[static_cast<std::size_t>(0.1 * static_cast<double>(means.size() - 1))];
  row.lowConfidenceShare = static_cast<double>(low) / static_cast<double>(means.size());
}

// A section's length counts as supported when its own evidence is Supported.
void measureAxes(const SurfaceBuild &built, SurfaceRow &row)
{
  row.channelAxes = static_cast<long>(built.channelAxes.size());
  for (const channels::ChannelAxis &axis : built.channelAxes)
  {
    for (std::size_t k = 1; k < axis.points.size() && k < axis.evidence.size(); ++k)
    {
      if (axis.evidence[k].status != channels::SectionStatus::Supported)
        continue;
      row.supportedAxisLengthM +=
          std::hypot(axis.points[k][0] - axis.points[k - 1][0], axis.points[k][1] - axis.points[k - 1][1]);
    }
  }
}

SurfaceRow measureSurface(const SurfaceBuild &built, const SparseChart &chart, bool product)
{
  SurfaceRow row;
  measureOriginals(built, chart, row);
  measureQuality(built, chart, row);
  if (product)
  {
    measureInvariants(built, chart, row);
    measureConfidence(built, chart, row);
    measureAxes(built, row);
  }
  return row;
}

// Held-out depth guard: every truth node inside both hulls, sampled on the P1 read of each surface.
void measureTruth(const SurfaceBuild &naive, const SurfaceBuild &product, const SparseChart &chart,
                  const TruthField &truth, ChartReport &report)
{
  const Quantizer quant = quantizerFromChart(chart);
  const Dcel naiveDcel = buildDcel(naive.tin.ct);
  const Dcel productDcel = buildDcel(product.tin.ct);
  std::vector<HeldOutSample> samples;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      const Point q = quant.toGrid(truth.worldX(i), truth.worldY(j));
      const std::optional<double> zn = sampleDepth(naive.tin, naiveDcel, q);
      const std::optional<double> zp = sampleDepth(product.tin, productDcel, q);
      if (zn && zp)
        samples.push_back(HeldOutSample{truth.at(i, j), *zn, *zp});
    }
  }
  if (samples.empty())
    return;
  const HeldOutReport r = heldOutReport(samples);
  report.truthN = r.naive.n;
  report.truthNaive = r.naive;
  report.truthProduct = r.geomorph;
  report.truthRmseReductionPct = r.reductionPct;
}

ChartReport runOne(const std::string &path, const ReportOptions &options, const std::optional<TruthField> &truth)
{
  const SparseChart chart = readChart(path);
  ChartReport report;
  report.name = chartName(path);
  SurfaceParams params;
  params.densify.interval = options.interval;
  params.densify.maxDepth = options.maxDepth;

  Clock::time_point start = Clock::now();
  const SurfaceBuild naive = buildSurface(chart, surface::SurfaceMethod::Naive, params);
  const double naiveMs = elapsedMs(start);

  start = Clock::now();
  const SurfaceBuild product = buildSurface(chart, surface::kDefaultSurfaceMethod, params);
  const double productMs = elapsedMs(start);

  report.naive = measureSurface(naive, chart, false);
  report.naive.millis = naiveMs;
  report.product = measureSurface(product, chart, true);
  report.product.millis = productMs;
  if (truth)
    measureTruth(naive, product, chart, *truth, report);
  return report;
}

void writeCsvHeader(std::ostream &out)
{
  out << "chart,naive_segments,product_segments,naive_length_m,product_length_m,"
         "naive_sharp_turns_50,product_sharp_turns_50,naive_turn_deg_per_km,product_turn_deg_per_km,"
         "originals_moved_x,originals_moved_y,originals_moved_z,dangling_interior_ends,isobath_on_land,"
         "mean_confidence,p10_confidence,low_confidence_share,channel_axes,supported_axis_length_m,"
         "orig_nodes,naive_nodes,product_nodes,"
         "truth_n,truth_rmse_naive,truth_rmse_product,truth_mae_naive,truth_mae_product,"
         "truth_max_abs_naive,truth_max_abs_product,truth_rmse_reduction_pct\n";
}

void writeTruthCsv(std::ostream &out, const ChartReport &r)
{
  if (r.truthN == 0)
  {
    for (int k = 0; k < 8; ++k) // truth_n .. truth_rmse_reduction_pct: empty, never a fake zero
      out << ',';
    return;
  }
  out << ',' << r.truthN << ',' << fixed(r.truthNaive.rmse) << ',' << fixed(r.truthProduct.rmse) << ','
      << fixed(r.truthNaive.meanAbs) << ',' << fixed(r.truthProduct.meanAbs) << ',' << fixed(r.truthNaive.maxAbs) << ','
      << fixed(r.truthProduct.maxAbs) << ',' << fixed(r.truthRmseReductionPct);
}

void writeCsvRow(std::ostream &out, const ChartReport &r)
{
  out << r.name << ',' << r.naive.segments << ',' << r.product.segments << ',' << fixed(r.naive.lengthM) << ','
      << fixed(r.product.lengthM) << ',' << r.naive.sharpTurns50 << ',' << r.product.sharpTurns50 << ','
      << fixed(r.naive.turnDegPerKm) << ',' << fixed(r.product.turnDegPerKm) << ',' << fixed(r.product.originalsMovedX)
      << ',' << fixed(r.product.originalsMovedY) << ',' << fixed(r.product.originalsMovedZ) << ','
      << r.product.danglingInteriorEnds << ',' << r.product.isobathOnLand << ',' << fixed(r.product.meanConfidence)
      << ',' << fixed(r.product.p10Confidence) << ',' << fixed(r.product.lowConfidenceShare) << ','
      << r.product.channelAxes << ',' << fixed(r.product.supportedAxisLengthM) << ',' << r.product.origNodes << ','
      << r.naive.finalNodes << ',' << r.product.finalNodes;
  writeTruthCsv(out, r);
  out << '\n';
}

bool writeMetricsCsv(const std::string &path, const std::vector<ChartReport> &reports)
{
  std::ofstream out(path);
  if (!out)
    return false;
  writeCsvHeader(out);
  for (const ChartReport &r : reports)
    writeCsvRow(out, r);
  return static_cast<bool>(out);
}

void writeQualityTable(std::ostream &out, const std::vector<ChartReport> &reports)
{
  out << "## Isobath quality (naive → product)\n\n";
  out << "| chart | segments | length (m) | sharp turns > 50° | turns °/km |\n| --- | --- | --- | --- | --- |\n";
  for (const ChartReport &r : reports)
    out << "| " << r.name << " | " << r.naive.segments << " → " << r.product.segments << " | " << fixed(r.naive.lengthM)
        << " → " << fixed(r.product.lengthM) << " | " << r.naive.sharpTurns50 << " → " << r.product.sharpTurns50
        << " | " << fixed(r.naive.turnDegPerKm) << " → " << fixed(r.product.turnDegPerKm) << " |\n";
  out << '\n';
}

void writeInvariantTable(std::ostream &out, const std::vector<ChartReport> &reports)
{
  out << "## Hard invariants (product)\n\n";
  out << "| chart | originals moved x/y/z | dangling interior ends | isobath on land |\n| --- | --- | --- | --- |\n";
  for (const ChartReport &r : reports)
    out << "| " << r.name << " | " << fixed(r.product.originalsMovedX) << " / " << fixed(r.product.originalsMovedY)
        << " / " << fixed(r.product.originalsMovedZ) << " | " << r.product.danglingInteriorEnds << " | "
        << r.product.isobathOnLand << " |\n";
  out << '\n';
}

void writeConfidenceTable(std::ostream &out, const std::vector<ChartReport> &reports)
{
  out << "## Confidence, channels and mesh (product)\n\n";
  out << "| chart | mean conf | p10 conf | low-conf share | axes | supported axis length (m) | nodes orig → "
         "naive → product |\n| --- | --- | --- | --- | --- | --- | --- |\n";
  for (const ChartReport &r : reports)
    out << "| " << r.name << " | " << fixed(r.product.meanConfidence) << " | " << fixed(r.product.p10Confidence)
        << " | " << fixed(r.product.lowConfidenceShare) << " | " << r.product.channelAxes << " | "
        << fixed(r.product.supportedAxisLengthM) << " | " << r.product.origNodes << " → " << r.naive.finalNodes << " → "
        << r.product.finalNodes << " |\n";
  out << '\n';
}

void writeTruthTable(std::ostream &out, const std::vector<ChartReport> &reports)
{
  out << "## Held-out truth guard\n\n";
  const bool any = std::any_of(reports.begin(), reports.end(), [](const ChartReport &r) { return r.truthN > 0; });
  if (!any)
  {
    out << "No truth grid supplied.\n\n";
    return;
  }
  out << "| chart | n | RMSE naive | RMSE product | reduction % | MAE naive | MAE product | max abs naive | max abs "
         "product |\n| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
  for (const ChartReport &r : reports)
  {
    if (r.truthN == 0)
      continue;
    out << "| " << r.name << " | " << r.truthN << " | " << fixed(r.truthNaive.rmse) << " | "
        << fixed(r.truthProduct.rmse) << " | " << fixed(r.truthRmseReductionPct) << " | " << fixed(r.truthNaive.meanAbs)
        << " | " << fixed(r.truthProduct.meanAbs) << " | " << fixed(r.truthNaive.maxAbs) << " | "
        << fixed(r.truthProduct.maxAbs) << " |\n";
  }
  out << '\n';
}

bool writeMetricsMarkdown(const std::string &path, const std::vector<ChartReport> &reports,
                          const ReportOptions &options)
{
  std::ofstream out(path);
  if (!out)
    return false;
  out << "# Leadline validation report\n\n" << kAdvisoryDisclaimer << "\n\n";
  out << "Surfaces: `naive` vs `" << surfaceMethodInfo(surface::kDefaultSurfaceMethod).name
      << "` (promoted product default); interval " << options.interval << " m, max depth " << options.maxDepth
      << " m.\n\n";
  writeQualityTable(out, reports);
  writeInvariantTable(out, reports);
  writeConfidenceTable(out, reports);
  writeTruthTable(out, reports);
  return static_cast<bool>(out);
}

bool writeTimings(const std::string &path, const std::vector<ChartReport> &reports)
{
  std::ofstream out(path);
  if (!out)
    return false;
  out << "chart,surface,milliseconds\n" << std::fixed << std::setprecision(3);
  for (const ChartReport &r : reports)
    out << r.name << ",naive," << r.naive.millis << '\n' << r.name << ",product," << r.product.millis << '\n';
  return static_cast<bool>(out);
}

} // namespace

int runReport(const std::vector<std::string> &chartPaths, const std::string &outDir, const ReportOptions &options)
{
  makeDirs(outDir);
  std::optional<TruthField> truth;
  if (!options.truthGrid.empty())
    truth = TruthField::readText(options.truthGrid);
  std::vector<ChartReport> reports;
  reports.reserve(chartPaths.size());
  for (const std::string &path : chartPaths)
    reports.push_back(runOne(path, options, truth));
  if (!writeMetricsCsv(outDir + "/metrics.csv", reports))
    return 3;
  if (!writeMetricsMarkdown(outDir + "/metrics.md", reports, options))
    return 3;
  if (options.timings && !writeTimings(outDir + "/timings.csv", reports))
    return 3;
  std::printf("report: %zu chart(s) -> %s\n", reports.size(), outDir.c_str());
  return 0;
}

namespace
{

bool parseReportOption(int argc, char **argv, int &i, ReportOptions &options)
{
  const std::string arg = argv[i];
  if (arg == "--truth")
  {
    if (i + 1 >= argc)
      return false;
    options.truthGrid = argv[++i];
    return true;
  }
  if (arg != "--timings")
    return false;
  options.timings = true;
  return true;
}

void appendReportToken(const std::string &arg, int &positional, std::vector<std::string> &charts,
                       ReportOptions &options)
{
  if (positional == 0 && parseDouble(arg.c_str(), options.interval))
  {
    ++positional;
    return;
  }
  if (positional == 1 && parseDouble(arg.c_str(), options.maxDepth))
  {
    ++positional;
    return;
  }
  charts.push_back(arg);
}

bool parseReportArgs(int argc, char **argv, std::vector<std::string> &charts, ReportOptions &options)
{
  int positional = 0;
  for (int i = 3; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (!arg.empty() && arg[0] == '-')
    {
      if (!parseReportOption(argc, argv, i, options))
        return false;
    }
    else
    {
      appendReportToken(arg, positional, charts, options);
    }
  }
  return !charts.empty();
}

void printReportUsage()
{
  std::fprintf(stderr, "report: usage: report <outdir> <chart> [<chart>...] [--truth <chart.grid>] [interval] "
                       "[maxDepth] [--timings]\n");
}

} // namespace

int cmdReport(int argc, char **argv)
{
  if (argc < 4)
  {
    printReportUsage();
    return 2;
  }
  ReportOptions options;
  std::vector<std::string> charts;
  if (!parseReportArgs(argc, argv, charts, options))
  {
    printReportUsage();
    return 2;
  }
  return runReport(charts, argv[2], options);
}

} // namespace leadline::cli
