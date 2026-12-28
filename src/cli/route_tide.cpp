#include "cli/route_tide.h"

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "routing/tide_window.h"
#include "tin_face.h"

namespace leadline::cli
{
namespace
{

using routing::RouteAcceptance;
using routing::RouteReach;

const char *reachName(RouteReach reach)
{
  switch (reach)
  {
  case RouteReach::Connected:
    return "connected";
  case RouteReach::EndpointNotOnWater:
    return "endpoint_not_usable";
  case RouteReach::Separated:
    return "separated";
  }
  return "unknown";
}

std::string quoted(const std::string &text)
{
  std::string out = "\"";
  for (const char c : text)
  {
    if (c == '"' || c == '\\')
      out.push_back('\\');
    out.push_back(static_cast<unsigned char>(c) < 0x20 ? ' ' : c);
  }
  return out + '"';
}

void writeWindow(std::ostream &out, const routing::TideWindow &w)
{
  out << "{\"open\":\"" << routing::formatUtc(w.openUtcS) << "\",\"close\":\"" << routing::formatUtc(w.closeUtcS)
      << "\",\"peak\":\"" << routing::formatUtc(w.peakUtcS) << "\",\"peak_height_m\":" << num(w.peakHeightM)
      << ",\"least_clearance_at_peak_m\":" << num(w.clearanceAtPeakM)
      << ",\"cut_at_start\":" << (w.cutAtStart ? "true" : "false")
      << ",\"cut_at_end\":" << (w.cutAtEnd ? "true" : "false") << '}';
}

struct WindowTable
{
  routing::DeepestRoute route;
  std::vector<routing::TideWindow> windows;
};

WindowTable windowTable(const routing::PassabilityField &field, const routing::TideCurve &tide,
                        const RouteOptions &options, RouteAcceptance acceptance)
{
  WindowTable t;
  t.route = routing::deepestRoute(field, {options.fromX, options.fromY, options.toX, options.toY}, acceptance);
  if (t.route.reach == RouteReach::Connected)
    t.windows = routing::tideWindows(tide, t.route.levelNeededM);
  return t;
}

// Where the deepest route is shallowest: x, y in chart metres, depth at chart datum, confidence.
void writeShallowest(std::ostream &out, const routing::PassabilityField &field, int face)
{
  if (face < 0)
  {
    out << "null";
    return;
  }
  const Point c = centroid(faceTriangle(field.tin, face));
  const routing::FacePassability &f = field.faces[static_cast<std::size_t>(face)];
  out << '[' << num(field.quant.toWorldX(c.x)) << ',' << num(field.quant.toWorldY(c.y)) << ',' << num(f.effectiveDepthM)
      << ',' << num(f.confidence) << ']';
}

void writeTable(std::ostream &out, const routing::PassabilityField &field, const WindowTable &t)
{
  const bool connected = t.route.reach == RouteReach::Connected;
  out << "{\"reach\":\"" << reachName(t.route.reach)
      << "\",\"level_needed_m\":" << (connected ? num(t.route.levelNeededM) : "null") << ",\"shallowest\":";
  writeShallowest(out, field, t.route.shallowestFace);
  out << ",\"windows\":[";
  for (std::size_t i = 0; i < t.windows.size(); ++i)
  {
    out << (i ? ",\n  " : "\n  ");
    writeWindow(out, t.windows[i]);
  }
  out << "]}";
}

void printTable(const char *mode, const char *faces, const WindowTable &t)
{
  if (t.route.reach != RouteReach::Connected)
  {
    std::printf("tide: %-8s %-13s no route at any level: %s\n", mode, faces, reachName(t.route.reach));
    return;
  }
  std::int64_t openS = 0;
  for (const routing::TideWindow &w : t.windows)
    openS += w.closeUtcS - w.openUtcS;
  std::printf("tide: %-8s %-13s needs %+.2f m, %zu window(s), %.1f h in all\n", mode, faces, t.route.levelNeededM,
              t.windows.size(), static_cast<double>(openS) / 3600.0);
}

void writeHeader(std::ostream &out, const routing::TideCurve &tide, const RouteOptions &options)
{
  out << "{\n\"advisory_disclaimer\":\"" << routing::kAdvisoryCaveat << "\",\n\"tide\":{\"kind\":\""
      << routing::tideKindName(tide.kind) << "\",\"station\":" << quoted(tide.station)
      << ",\"source\":" << quoted(tide.source) << ",\"datum\":" << quoted(tide.datum) << ",\"from\":\""
      << routing::formatUtc(tide.samples.front().utcS) << "\",\"to\":\"" << routing::formatUtc(tide.samples.back().utcS)
      << "\"},\n\"chart_datum\":" << quoted(options.chartDatum)
      << ",\n\"params\":{\"draft_m\":" << num(options.passability.draftM)
      << ",\"ukc_margin_m\":" << num(options.passability.ukcMarginM)
      << ",\"low_confidence_cutoff\":" << num(options.passability.lowConfCutoff) << "},\n\"modes\":{";
}

} // namespace

const char *modeName(routing::AppraisalMode mode)
{
  constexpr const char *kModeNames[] = {"raw", "naive", "advisory"};
  return kModeNames[static_cast<int>(mode)];
}

std::string num(double v, int precision)
{
  std::ostringstream s;
  s << std::fixed << std::setprecision(precision) << (v == 0.0 ? 0.0 : v);
  return s.str();
}

routing::TideCurve loadTide(const RouteOptions &options)
{
  std::ifstream in(options.tidePath);
  if (!in)
    throw std::invalid_argument("tide curve: cannot open " + options.tidePath);
  routing::TideCurve tide = routing::readTideCurve(in);
  if (tide.datum != options.chartDatum)
    throw std::invalid_argument("tide curve: heights are above " + tide.datum + ", the chart datum is " +
                                options.chartDatum);
  return tide;
}

bool writeTideWindows(const std::string &path, const routing::TideCurve &tide, const RouteOptions &options,
                      const std::array<routing::PassabilityField, 3> &fields)
{
  std::ofstream out(path);
  if (!out)
    return false;
  writeHeader(out, tide, options);
  std::printf("tide: %s, %s above %s, chart datum %s\n", tide.station.c_str(), routing::tideKindName(tide.kind),
              tide.datum.c_str(), options.chartDatum.c_str());
  for (std::size_t m = 0; m < fields.size(); ++m)
  {
    const char *mode = modeName(fields[m].mode);
    const WindowTable go = windowTable(fields[m], tide, options, RouteAcceptance::GoOnly);
    const WindowTable caution = windowTable(fields[m], tide, options, RouteAcceptance::GoOrCaution);
    out << (m ? ",\n" : "\n") << '"' << mode << "\":{\"go_only\":";
    writeTable(out, fields[m], go);
    out << ",\"go_or_caution\":";
    writeTable(out, fields[m], caution);
    out << '}';
    printTable(mode, "go", go);
    printTable(mode, "go-or-caution", caution);
  }
  out << "}\n}\n";
  return static_cast<bool>(out);
}

} // namespace leadline::cli
