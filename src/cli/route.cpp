#include "cli/route.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "cli/cli_util.h"
#include "cli/commands.h"
#include "cli/route_tide.h"
#include "io_util.h"
#include "land_mask.h"
#include "params/param_schema.h"
#include "routing/passability.h"
#include "routing/route.h"
#include "tin_face.h"

namespace leadline::cli
{
namespace
{

struct WorldBox
{
  double minX = std::numeric_limits<double>::infinity();
  double minY = std::numeric_limits<double>::infinity();
  double maxX = -std::numeric_limits<double>::infinity();
  double maxY = -std::numeric_limits<double>::infinity();

  void add(const Quantizer &q, Point p)
  {
    const double x = q.toWorldX(p.x);
    const double y = q.toWorldY(p.y);
    minX = std::min(minX, x);
    minY = std::min(minY, y);
    maxX = std::max(maxX, x);
    maxY = std::max(maxY, y);
  }

  void addBoundary(const Quantizer &q, const std::vector<Segment> &segments)
  {
    for (const Segment &s : segments)
    {
      add(q, s.a);
      add(q, s.b);
    }
  }
};

WorldBox chartBox(const SparseChart &chart)
{
  WorldBox box;
  const Quantizer q = quantizerFromChart(chart);
  for (const Contour &c : chart.contours)
    box.addBoundary(q, c.segments);
  for (const Sounding &s : chart.soundings)
    box.add(q, s.pos);
  for (const DeparePolygon &d : chart.depare)
    box.addBoundary(q, d.boundary);
  for (const Wall &w : chart.walls)
    for (const Point &p : w.line)
      box.add(q, p);
  for (const LandArea &l : chart.land)
    box.addBoundary(q, l.boundary);
  if (box.minX > box.maxX)
    box.add(q, Point{0, 0});
  return box;
}

struct ModeSummary
{
  bool found = false;
  double totalCostM = 0.0;
  double lengthM = 0.0;
  double minClearanceM = 0.0;
  double minConfidence = 0.0;
  double cautionShare = 0.0;
};

ModeSummary summarize(const routing::PassabilityField &field, const routing::RouteResult &route)
{
  ModeSummary s;
  s.found = route.found;
  if (!route.found || route.faces.empty())
    return s;
  s.totalCostM = route.totalCost;
  s.minClearanceM = route.clearanceM.front();
  s.minConfidence = route.confidence.front();
  std::size_t caution = 0;
  for (std::size_t i = 0; i < route.faces.size(); ++i)
  {
    if (i > 0)
      s.lengthM +=
          std::hypot(route.pointsM[i][0] - route.pointsM[i - 1][0], route.pointsM[i][1] - route.pointsM[i - 1][1]);
    s.minClearanceM = std::min(s.minClearanceM, route.clearanceM[i]);
    s.minConfidence = std::min(s.minConfidence, route.confidence[i]);
    if (field.faces[static_cast<std::size_t>(route.faces[i])].status == routing::PassabilityStatus::Caution)
      ++caution;
  }
  s.cautionShare = static_cast<double>(caution) / static_cast<double>(route.faces.size());
  return s;
}

std::string jsonOrNull(bool found, double value) { return found ? num(value) : "null"; }

void writeWaypoints(std::ostream &out, const routing::PassabilityField &field, const routing::RouteResult &route)
{
  out << '[';
  for (std::size_t i = 0; i < route.faces.size(); ++i)
  {
    const routing::FacePassability &fp = field.faces[static_cast<std::size_t>(route.faces[i])];
    out << (i ? "," : "") << '[' << num(route.pointsM[i][0]) << ',' << num(route.pointsM[i][1]) << ','
        << num(fp.effectiveDepthM) << ',' << num(fp.clearanceM) << ',' << num(fp.confidence) << ','
        << static_cast<int>(fp.status) << ']';
  }
  out << ']';
}

void writeModeJson(std::ostream &out, const routing::PassabilityField &field, const routing::RouteResult &route)
{
  const ModeSummary s = summarize(field, route);
  out << "{\"found\":" << (s.found ? "true" : "false") << ",\"total_cost_m\":" << jsonOrNull(s.found, s.totalCostM)
      << ",\"length_m\":" << jsonOrNull(s.found, s.lengthM)
      << ",\"min_clearance_m\":" << jsonOrNull(s.found, s.minClearanceM)
      << ",\"min_confidence\":" << jsonOrNull(s.found, s.minConfidence)
      << ",\"caution_share\":" << jsonOrNull(s.found, s.cautionShare) << ",\"waypoints\":";
  writeWaypoints(out, field, route);
  out << '}';
}

void writeAxesJson(std::ostream &out, const std::vector<channels::ChannelAxis> &axes)
{
  out << '[';
  for (std::size_t i = 0; i < axes.size(); ++i)
  {
    const channels::ChannelAxis &axis = axes[i];
    std::size_t supported = 0;
    for (const channels::SectionEvidence &e : axis.evidence)
      supported += e.status == channels::SectionStatus::Supported ? 1 : 0;
    out << (i ? "," : "") << "{\"points\":[";
    for (std::size_t k = 0; k < axis.points.size(); ++k)
      out << (k ? "," : "") << '[' << num(axis.points[k][0]) << ',' << num(axis.points[k][1]) << ']';
    out << "],\"width_m\":[";
    for (std::size_t k = 0; k < axis.widthM.size(); ++k)
      out << (k ? "," : "") << num(axis.widthM[k]);
    out << "],\"supported_sections\":" << supported << ",\"total_sections\":" << axis.points.size() << '}';
  }
  out << ']';
}

void writeSummaryHeader(std::ostream &out, const SparseChart &chart, const RouteOptions &options)
{
  const WorldBox box = chartBox(chart);
  out << "{\n\"advisory_disclaimer\":\"" << routing::kAdvisoryCaveat << "\",\n";
  out << "\"params\":{\"from\":[" << num(options.fromX) << ',' << num(options.fromY) << "],\"to\":[" << num(options.toX)
      << ',' << num(options.toY) << "],\"draft_m\":" << num(options.passability.draftM)
      << ",\"ukc_margin_m\":" << num(options.passability.ukcMarginM)
      << ",\"water_level_m\":" << num(options.passability.waterLevelM)
      << ",\"low_confidence_cutoff\":" << num(options.passability.lowConfCutoff)
      << ",\"caution_penalty\":" << num(options.planner.cautionPenalty) << "},\n";
  out << "\"chart_bbox\":[" << num(box.minX) << ',' << num(box.minY) << ',' << num(box.maxX) << ',' << num(box.maxY)
      << "],\n";
  out << "\"status_legend\":{\"0\":\"NoGo\",\"1\":\"Caution\",\"2\":\"Go\"},\n";
}

void writeFacesCsv(std::ostream &out, const routing::PassabilityField &field)
{
  const Quantizer &q = field.quant;
  out << "face,x0,y0,x1,y1,x2,y2,effective_depth_m,clearance_m,confidence,status\n";
  out << std::fixed << std::setprecision(6);
  for (int f = 0; f < static_cast<int>(field.faces.size()); ++f)
  {
    const P1Triangle t = faceTriangle(field.tin, f);
    const routing::FacePassability &fp = field.faces[static_cast<std::size_t>(f)];
    out << f << ',' << q.toWorldX(t.a.x) << ',' << q.toWorldY(t.a.y) << ',' << q.toWorldX(t.b.x) << ','
        << q.toWorldY(t.b.y) << ',' << q.toWorldX(t.c.x) << ',' << q.toWorldY(t.c.y) << ',';
    if (unknownQuayFace(field.tin, f))
      out << ",,0,";
    else
      out << fp.effectiveDepthM << ',' << fp.clearanceM << ',' << fp.confidence << ',';
    out << static_cast<int>(fp.status) << '\n';
  }
}

bool writeFacesFile(const std::string &path, const routing::PassabilityField &field)
{
  std::ofstream out(path);
  if (!out)
    return false;
  writeFacesCsv(out, field);
  return static_cast<bool>(out);
}

bool writeSummaryFile(const std::string &path, const SparseChart &chart, const RouteOptions &options,
                      const std::array<routing::PassabilityField, 3> &fields,
                      const std::array<routing::RouteResult, 3> &routes)
{
  std::ofstream out(path);
  if (!out)
    return false;
  writeSummaryHeader(out, chart, options);
  out << "\"channel_axes\":";
  writeAxesJson(out, fields[static_cast<std::size_t>(routing::AppraisalMode::Advisory)].channelAxes);
  out << ",\n\"modes\":{";
  for (int m = 0; m < 3; ++m)
  {
    out << (m ? "," : "") << '"' << modeName(static_cast<routing::AppraisalMode>(m)) << "\":";
    writeModeJson(out, fields[static_cast<std::size_t>(m)], routes[static_cast<std::size_t>(m)]);
  }
  out << "}\n}\n";
  return static_cast<bool>(out);
}

bool parsePair(char **argv, int &i, double &a, double &b)
{
  if (!parseDouble(argv[i + 1], a) || !parseDouble(argv[i + 2], b))
    return false;
  i += 2;
  return true;
}

void printUsage()
{
  std::fprintf(stderr, "route: usage: route <chart> <outdir> --from <x0> <y0> --to <x1> <y1> [--draft 12.5] "
                       "[--ukc 1.0] [--low-conf 0.55]\n"
                       "       [--water-level 0.0] [--tide <curve> --chart-datum <name>]\n");
}

} // namespace

struct RouteFlags
{
  bool haveFrom = false;
  bool haveTo = false;
};

// One-value options; false when `arg` is none of them or its value is malformed.
bool parseValue(const std::string &arg, const char *value, RouteOptions &options)
{
  if (arg == "--draft")
    return parseDouble(value, options.passability.draftM);
  if (arg == "--ukc")
    return parseDouble(value, options.passability.ukcMarginM);
  if (arg == "--low-conf")
    return parseDouble(value, options.passability.lowConfCutoff);
  if (arg == "--water-level")
    return parseDouble(value, options.passability.waterLevelM);
  std::string *text = arg == "--tide" ? &options.tidePath : arg == "--chart-datum" ? &options.chartDatum : nullptr;
  if (text == nullptr)
    return false;
  *text = value;
  return !text->empty();
}

bool parseOption(int &i, int argc, char **argv, RouteOptions &options, RouteFlags &flags)
{
  const std::string arg = argv[i];
  if (arg == "--from" && i + 2 < argc)
    return flags.haveFrom = parsePair(argv, i, options.fromX, options.fromY);
  if (arg == "--to" && i + 2 < argc)
    return flags.haveTo = parsePair(argv, i, options.toX, options.toY);
  return i + 1 < argc && parseValue(arg, argv[++i], options);
}

bool routeOptionsValid(const RouteOptions &options, const RouteFlags &flags)
{
  const bool finite = std::isfinite(options.fromX) && std::isfinite(options.fromY) && std::isfinite(options.toX) &&
                      std::isfinite(options.toY);
  return flags.haveFrom && flags.haveTo && finite && params::routeParamsInRange(options.passability) &&
         options.tidePath.empty() == options.chartDatum.empty();
}

bool parseRouteArgs(int argc, char **argv, RouteOptions &options)
{
  RouteFlags flags;
  for (int i = 4; i < argc; ++i)
    if (!parseOption(i, argc, argv, options, flags))
      return false;
  return routeOptionsValid(options, flags);
}

int runRoute(const SparseChart &chart, const std::string &outDir, const RouteOptions &options,
             const routing::TideCurve *tide)
{
  makeDirs(outDir);
  const routing::RouteRequest request{options.fromX, options.fromY, options.toX, options.toY};
  std::array<routing::PassabilityField, 3> fields;
  std::array<routing::RouteResult, 3> routes;
  for (int m = 0; m < 3; ++m)
  {
    fields[static_cast<std::size_t>(m)] =
        routing::appraiseChart(chart, static_cast<routing::AppraisalMode>(m), options.passability, options.surface);
    routes[static_cast<std::size_t>(m)] =
        routing::planRoute(fields[static_cast<std::size_t>(m)], options.planner, request);
  }
  for (int m = 0; m < 3; ++m)
  {
    const std::string path = outDir + "/faces_" + modeName(static_cast<routing::AppraisalMode>(m)) + ".csv";
    if (!writeFacesFile(path, fields[static_cast<std::size_t>(m)]))
      return 3;
  }
  if (!writeSummaryFile(outDir + "/route_summary.json", chart, options, fields, routes))
    return 3;
  if (tide != nullptr && !writeTideWindows(outDir + "/tide_windows.json", *tide, options, fields))
    return 3;
  for (int m = 0; m < 3; ++m)
    std::printf("route: %s %s\n", modeName(static_cast<routing::AppraisalMode>(m)),
                routes[static_cast<std::size_t>(m)].found ? "found" : "not found");
  return 0;
}

int cmdRoute(int argc, char **argv)
{
  if (argc < 4)
  {
    printUsage();
    return 2;
  }
  RouteOptions options;
  if (!parseRouteArgs(argc, argv, options))
  {
    printUsage();
    return 2;
  }
  if (options.tidePath.empty())
    return runRoute(readChart(argv[2]), argv[3], options);
  try
  {
    const routing::TideCurve tide = loadTide(options);
    return runRoute(readChart(argv[2]), argv[3], options, &tide);
  }
  catch (const std::invalid_argument &refusal)
  {
    std::fprintf(stderr, "route: %s\n", refusal.what());
    return 2;
  }
}

} // namespace leadline::cli
