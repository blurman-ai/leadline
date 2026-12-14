#include "validate/iso_quality.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "chart.h"
#include "chart_reader.h"
#include "geomorph/feature_support.h"
#include "quantizer.h"
#include "validate/strip_bench.h"

namespace
{

using leadline::chartLevelsUnique;
using leadline::HoldoutChart;
using leadline::holdOutLevel;
using leadline::IsoBreakField;
using leadline::IsoBreakHit;
using leadline::IsoBreakReport;
using leadline::IsoBreakSite;
using leadline::IsoQualityFilterReport;
using leadline::IsoQualityGate;
using leadline::IsoQualityMetrics;
using leadline::IsoQualityTurnHit;
using leadline::IsoStrip;
using leadline::PlotFileData;
using leadline::Quantizer;
using leadline::readChart;
using leadline::Segment;
using leadline::SparseChart;
using leadline::widestHoldoutLevel;
using leadline::WorldBox2;
using leadline::WorldSegment2;

struct CliArgs
{
  std::vector<std::string> files;
  std::string outPath;
  bool refBboxFilter = false;
  bool allGroups = false;
  WorldBox2 fixedBox;
  std::size_t worstN = 0;
  // #199 chart mode: the derived "near a source break" promер.
  std::string chartPath;
  std::string galleryPath;
  double holdout = 0.0;
  bool allRungs = false;
  // #207 whole-file x-ray mode.
  std::string isoPath;
  // #204 island census: print the closed components of every group in the box instead of the metrics row.
  bool loopsCensus = false;
};

std::string baseName(const std::string &path)
{
  const std::size_t pos = path.find_last_of("/\\");
  return pos == std::string::npos ? path : path.substr(pos + 1);
}

bool parseFixedBox(const std::string &spec, WorldBox2 &box)
{
  std::string norm = spec;
  std::replace(norm.begin(), norm.end(), ',', ' ');
  std::istringstream ss(norm);
  if (!(ss >> box.x0 >> box.y0 >> box.x1 >> box.y1))
  {
    return false;
  }
  box.valid = box.x0 <= box.x1 && box.y0 <= box.y1;
  return box.valid;
}

struct BreakContext
{
  IsoBreakField field;
  IsoStrip strip;
  double level = 0.0;
  bool valid = false;
};

BreakContext buildBreakContext(const CliArgs &args)
{
  BreakContext ctx;
  if (args.chartPath.empty())
  {
    return ctx;
  }
  const SparseChart chart = readChart(args.chartPath);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const double level = args.holdout > 0.0 ? args.holdout : widestHoldoutLevel(chart);
  if (level <= 0.0)
  {
    return ctx;
  }
  const HoldoutChart held = holdOutLevel(chart, level);
  ctx.field.build(isoLevelSegmentsFromChart(held.chart, quant));
  ctx.strip = ctx.field.bracketStrip(level);
  ctx.level = level;
  ctx.valid = ctx.strip.valid();
  return ctx;
}

IsoQualityMetrics analyzeWithContext(const std::vector<WorldSegment2> &segs, const BreakContext &ctx)
{
  return ctx.valid ? leadline::analyzeIsoQuality(segs, ctx.field, ctx.strip) : leadline::analyzeIsoQuality(segs);
}

std::string headerLine(bool withField)
{
  char buf[512];
  if (withField)
  {
    std::snprintf(buf, sizeof buf, "%-26s %-6s %7s %16s %9s %8s %7s %10s %9s %10s %12s %11s %11s %9s  %s", "file",
                  "label", "segs", "sampleHash", "maxTurn10", "spikes50", "unexc50", "maxUnexc10", "maxTurn25",
                  "wiggleKm", "bendEnergy", "wiggleRatio", "energyRatio", "exclM", "gate");
    return std::string(buf);
  }
  std::snprintf(buf, sizeof buf, "%-26s %-6s %7s %16s %9s %9s %8s %9s %9s %10s %12s %9s %9s %11s %11s %11s %9s  %s",
                "file", "label", "segs", "sampleHash", "maxTurn10", "p99Turn10", "spikes50", "maxTurn25", "maxTurn3",
                "wiggleKm", "bendEnergy", "maxSegM", "p95SegM", "maxStickTurn", "wiggleRatio", "energyRatio", "exclM",
                "gate");
  return std::string(buf);
}

std::string formatRow(const std::string &file, const std::string &label, const IsoQualityMetrics &m,
                      const IsoQualityGate &g, double excludedM, const std::string &gateText)
{
  char buf[512];
  if (m.hasBreakField)
  {
    std::snprintf(buf, sizeof buf,
                  "%-26s %-6s %7zu %016llx %9.2f %8d %7d %10.2f %9.2f %10.3f %12.4f %11.3f %11.3f %9.2f  %s",
                  file.c_str(), label.c_str(), m.segmentCount, static_cast<unsigned long long>(m.sampleHash),
                  m.maxTurn10, m.spikes50, m.unexcusedSpikes50, m.maxUnexcusedTurn10, m.maxTurn25, m.wiggleKm,
                  m.bendEnergy, g.wiggleRatio, g.energyRatio, excludedM, gateText.c_str());
    return std::string(buf);
  }
  std::snprintf(buf, sizeof buf,
                "%-26s %-6s %7zu %016llx %9.2f %9.2f %8d %9.2f %9.2f %10.3f %12.4f %9.2f %9.2f %11.2f %11.3f "
                "%11.3f %9.2f  %s",
                file.c_str(), label.c_str(), m.segmentCount, static_cast<unsigned long long>(m.sampleHash), m.maxTurn10,
                m.p99Turn10, m.spikes50, m.maxTurn25, m.maxTurn3, m.wiggleKm, m.bendEnergy, m.maxSegM, m.p95SegM,
                m.maxStickTurn, g.wiggleRatio, g.energyRatio, excludedM, gateText.c_str());
  return std::string(buf);
}

bool worstFirst(const IsoQualityTurnHit &a, const IsoQualityTurnHit &b)
{
  if (std::fabs(a.turnDeg) != std::fabs(b.turnDeg))
  {
    return std::fabs(a.turnDeg) > std::fabs(b.turnDeg);
  }
  if (a.file != b.file)
  {
    return a.file < b.file;
  }
  if (a.chain != b.chain)
  {
    return a.chain < b.chain;
  }
  return a.at.x < b.at.x || (a.at.x == b.at.x && a.at.y < b.at.y);
}

std::string formatWorst(const IsoQualityTurnHit &h)
{
  char buf[512];
  std::snprintf(buf, sizeof buf, "%-26s %6d %11.3f %11.3f %9.2f %9.2f %9.2f", h.file.c_str(), h.chain, h.at.x, h.at.y,
                std::fabs(h.turnDeg), h.segPrevM, h.segNextM);
  return std::string(buf);
}

const std::vector<WorldSegment2> *findGroup(const PlotFileData &data, const std::string &name)
{
  for (const auto &g : data.groups)
  {
    if (g.first == name)
    {
      return &g.second;
    }
  }
  return nullptr;
}

bool analyzeFile(const std::string &path, const CliArgs &args, const BreakContext &ctx, std::vector<std::string> &lines,
                 int &failures, std::vector<IsoQualityTurnHit> *worstHits)
{
  PlotFileData data;
  if (!leadline::readIsoQualityPlot(path, data))
  {
    std::cerr << "cannot open: " << path << "\n";
    return false;
  }
  const std::string file = baseName(path);
  const std::vector<WorldSegment2> *refSegs = findGroup(data, "REF");
  IsoQualityMetrics refMetrics;
  if (refSegs != nullptr)
  {
    refMetrics = analyzeWithContext(*refSegs, ctx);
    lines.push_back(formatRow(file, "REF", refMetrics, IsoQualityGate{}, 0.0,
                              refMetrics.segmentCount == 0 ? "FAIL(empty_ref)" : "REF"));
  }
  const WorldBox2 box =
      args.fixedBox.valid
          ? args.fixedBox
          : (args.refBboxFilter && refSegs != nullptr ? leadline::bboxOfSegments(*refSegs, 500.0) : WorldBox2{});
  bool sawRecon = false;
  for (const auto &g : data.groups)
  {
    if (g.first == "REF")
    {
      continue;
    }
    if (!args.allGroups && g.first != "RECON")
    {
      continue;
    }
    if (g.first == "RECON")
    {
      sawRecon = true;
    }
    IsoQualityFilterReport report;
    const std::vector<WorldSegment2> filtered =
        (g.first == "RECON" && box.valid) ? leadline::filterSegmentsByBox(g.second, box, report) : g.second;
    const IsoQualityMetrics m = analyzeWithContext(filtered, ctx);
    if (worstHits != nullptr && g.first == "RECON")
    {
      leadline::collectIsoQualityWorstTurns(filtered, file, *worstHits);
    }
    const bool voidZero =
        g.first == "RECON" && refSegs != nullptr && leadline::hasVoidZeroMetaDistance(data.meta, *refSegs, filtered);
    if (refSegs != nullptr)
    {
      const IsoQualityGate gate = leadline::evaluateIsoQualityGate(
          refMetrics, m, (g.first == "RECON" && box.valid) ? &report : nullptr, voidZero);
      if (gate.fail)
      {
        ++failures;
      }
      const std::string tag = gate.fail ? "FAIL(" + gate.reason + ")" : "PASS";
      lines.push_back(formatRow(file, g.first, m, gate, report.excludedLengthM, tag));
    }
    else
    {
      const bool empty = m.segmentCount == 0 || m.totalLengthM <= 1e-9;
      if (empty)
      {
        ++failures;
      }
      lines.push_back(
          formatRow(file, g.first, m, IsoQualityGate{}, report.excludedLengthM, empty ? "FAIL(empty_sample)" : "-"));
    }
  }
  if (!sawRecon)
  {
    const IsoQualityMetrics emptyM = leadline::analyzeIsoQuality({});
    const IsoQualityGate gate = refSegs != nullptr ? leadline::evaluateIsoQualityGate(refMetrics, emptyM)
                                                   : IsoQualityGate{1.0, 1.0, true, "empty_recon"};
    ++failures;
    lines.push_back(formatRow(file, "RECON", emptyM, gate, 0.0, "FAIL(" + gate.reason + ")"));
  }
  return true;
}

std::string formatLoop(const std::string &file, const std::string &group, const leadline::IsoClosedLoop &loop)
{
  char buf[512];
  std::snprintf(buf, sizeof buf, "%-26s %-6s %11.3f %11.3f %10.1f %12.1f %11.3f %11.3f %11.3f %11.3f", file.c_str(),
                group.c_str(), loop.centroid.x, loop.centroid.y, loop.perimeterM, loop.areaM2, loop.bbox.x0,
                loop.bbox.y0, loop.bbox.x1, loop.bbox.y1);
  return std::string(buf);
}

// Closed-component census of one plot file (#204: are there closed isobath rings, and where?).
int runLoopsCensus(const CliArgs &args, std::vector<std::string> &lines)
{
  lines.push_back(
      "file                       label        cx          cy      perim      area         x0          y0          "
      "x1          y1");
  int counted = 0;
  for (const std::string &f : args.files)
  {
    leadline::PlotFileData data;
    if (!leadline::readIsoQualityPlot(f, data))
    {
      std::cerr << "cannot open: " << f << "\n";
      return 1;
    }
    const std::string file = baseName(f);
    for (const auto &g : data.groups)
    {
      if (!args.allGroups && g.first != "RECON")
      {
        continue;
      }
      leadline::IsoQualityFilterReport report;
      const std::vector<leadline::WorldSegment2> segs =
          args.fixedBox.valid ? leadline::filterSegmentsByBox(g.second, args.fixedBox, report) : g.second;
      const std::vector<leadline::IsoClosedLoop> found = leadline::closedLoops(segs);
      for (const leadline::IsoClosedLoop &loop : found)
      {
        lines.push_back(formatLoop(file, g.first, loop));
      }
      char buf[128];
      std::snprintf(buf, sizeof buf, "%-26s %-6s loops=%zu", file.c_str(), g.first.c_str(), found.size());
      lines.push_back(buf);
      counted += static_cast<int>(found.size());
    }
  }
  std::fprintf(stderr, "LOOPS total=%d\n", counted);
  return 0;
}

bool parseArgs(int argc, char **argv, CliArgs &args)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string a = argv[i];
    if (a == "--ref-bbox")
    {
      args.refBboxFilter = true;
    }
    else if (a == "--all-groups")
    {
      args.allGroups = true;
    }
    else if (a == "--bbox" && i + 1 < argc)
    {
      if (!parseFixedBox(argv[++i], args.fixedBox))
      {
        std::cerr << "bad --bbox spec\n";
        return false;
      }
    }
    else if (a == "--out" && i + 1 < argc)
    {
      args.outPath = argv[++i];
    }
    else if (a == "--chart" && i + 1 < argc)
    {
      args.chartPath = argv[++i];
    }
    else if (a == "--holdout" && i + 1 < argc)
    {
      args.holdout = std::strtod(argv[++i], nullptr);
    }
    else if (a == "--iso" && i + 1 < argc)
    {
      args.isoPath = argv[++i];
    }
    else if (a == "--gallery" && i + 1 < argc)
    {
      args.galleryPath = argv[++i];
    }
    else if (a == "--all-rungs")
    {
      args.allRungs = true;
    }
    else if (a == "--worst" && i + 1 < argc)
    {
      args.worstN = static_cast<std::size_t>(std::max(0L, std::strtol(argv[++i], nullptr, 10)));
    }
    else if (a == "--loops")
    {
      args.loopsCensus = true;
    }
    else
    {
      args.files.push_back(a);
    }
  }
  return !args.files.empty() || !args.chartPath.empty() || !args.isoPath.empty();
}

// ---- #199 chart mode: per-rung breaks of the hidden reference isobath, excused vs unexcused -----

std::string levelTag(double level)
{
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", level);
  return std::string(buf);
}

std::vector<WorldSegment2> toWorldSegments(const std::vector<Segment> &segs, const Quantizer &quant)
{
  std::vector<WorldSegment2> out;
  out.reserve(segs.size());
  for (const Segment &s : segs)
  {
    out.push_back({quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x), quant.toWorldY(s.b.y)});
  }
  return out;
}

// Hits kept across the rungs of one chart: the worst-N by |turn|, with the rung that produced them.
struct RankedHit
{
  double hidden = 0.0;
  IsoBreakHit hit;
};

void keepWorstRanked(std::vector<RankedHit> &worst, std::size_t cap, const RankedHit &cand)
{
  if (worst.size() < cap)
  {
    worst.push_back(cand);
    return;
  }
  std::size_t bi = 0;
  for (std::size_t i = 1; i < worst.size(); ++i)
  {
    if (worst[i].hit.turnDeg < worst[bi].hit.turnDeg)
    {
      bi = i;
    }
  }
  if (worst[bi].hit.turnDeg < cand.hit.turnDeg)
  {
    worst[bi] = cand;
  }
}

std::vector<RankedHit> sortedRanked(const std::vector<RankedHit> &hits)
{
  std::vector<RankedHit> sorted = hits;
  std::sort(sorted.begin(), sorted.end(),
            [](const RankedHit &a, const RankedHit &b)
            {
              if (a.hit.turnDeg != b.hit.turnDeg)
              {
                return a.hit.turnDeg > b.hit.turnDeg;
              }
              return a.hidden < b.hidden;
            });
  return sorted;
}

void printRanked(const std::vector<RankedHit> &hits, std::vector<std::string> &lines)
{
  for (const RankedHit &r : sortedRanked(hits))
  {
    char buf[256];
    std::snprintf(buf, sizeof buf, "    hidden=%-6s turn=%6.1f deg  d=%8.1f m  near=%8.1f m  at=(%.1f, %.1f)",
                  levelTag(r.hidden).c_str(), r.hit.turnDeg, r.hit.distanceM, r.hit.nearM, r.hit.at.x, r.hit.at.y);
    lines.push_back(buf);
  }
}

// One gallery row per worst case: chart, hidden rung, bracket rungs, verdict, and the case numbers.
void appendGalleryRows(const std::vector<RankedHit> &hits, const char *verdict, const std::string &chartPath,
                       const std::vector<double> &levels, std::vector<std::string> &rows)
{
  for (const RankedHit &r : sortedRanked(hits))
  {
    double lo = 0.0;
    double hi = 0.0;
    for (const double level : levels)
    {
      if (level < r.hidden - 1e-9)
      {
        lo = level;
      }
      else if (level > r.hidden + 1e-9 && hi == 0.0)
      {
        hi = level;
      }
    }
    char buf[512];
    std::snprintf(buf, sizeof buf, "%s\t%g\t%g\t%g\t%s\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f", chartPath.c_str(), r.hidden, lo,
                  hi, verdict, r.hit.turnDeg, r.hit.distanceM, r.hit.nearM, r.hit.at.x, r.hit.at.y);
    rows.push_back(buf);
  }
}

int runChartMode(const CliArgs &args, std::vector<std::string> &lines)
{
  if (args.chartPath.empty())
  {
    std::cerr << "--iso needs --chart: the audit classifies rings against the chart inside them\n";
    return 1;
  }
  const SparseChart chart = readChart(args.chartPath);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const std::vector<double> levels = chartLevelsUnique(chart);
  if (levels.size() < 3)
  {
    std::cerr << "chart has fewer than 3 isobath rungs: " << args.chartPath << "\n";
    return 0;
  }
  std::vector<double> rungs;
  if (args.allRungs)
  {
    for (std::size_t i = 1; i + 1 < levels.size(); ++i)
    {
      rungs.push_back(levels[i]); // only a rung with both neighbours can be a reference
    }
  }
  else if (args.holdout > 0.0)
  {
    rungs.push_back(args.holdout);
  }
  else
  {
    rungs.push_back(widestHoldoutLevel(chart)); // the promotion bench's hidden rung
  }

  std::size_t totalBreaks = 0;
  std::size_t totalExcused = 0;
  std::size_t totalUnexcused = 0;
  std::vector<double> nearRadii;
  std::vector<RankedHit> worstExcused;
  std::vector<RankedHit> worstUnexcused;
  const std::size_t worstMax = args.worstN > 0 ? args.worstN : 5;
  lines.push_back("chart " + args.chartPath + "  rungs=" + std::to_string(levels.size()));
  for (const double level : rungs)
  {
    if (level <= 0.0)
    {
      continue;
    }
    const HoldoutChart held = holdOutLevel(chart, level);
    IsoBreakField field;
    field.build(isoLevelSegmentsFromChart(held.chart, quant));
    const IsoStrip strip = field.bracketStrip(level);
    for (const IsoBreakSite &site : field.sites())
    {
      if (strip.valid() && strip.shallow < field.contours().size() && strip.deep < field.contours().size())
      {
        if (field.contours()[strip.shallow].level == site.level)
        {
          nearRadii.push_back(site.nearDeepM);
        }
        else if (field.contours()[strip.deep].level == site.level)
        {
          nearRadii.push_back(site.nearShallowM);
        }
      }
    }
    const IsoBreakReport rep = field.excuse(toWorldSegments(held.referenceSegments, quant), strip, worstMax);
    totalBreaks += rep.breaks;
    totalExcused += rep.excused;
    totalUnexcused += rep.unexcused;
    std::string bracketTag;
    if (strip.valid() && strip.deep < field.contours().size())
    {
      bracketTag = levelTag(field.contours()[strip.shallow].level) + "/" + levelTag(field.contours()[strip.deep].level);
    }
    char buf[256];
    std::snprintf(buf, sizeof buf, "  hidden=%-6s brackets=%-9s refBreaks=%4zu  excused=%4zu  unexcused=%4zu%s",
                  levelTag(level).c_str(), bracketTag.empty() ? "-" : bracketTag.c_str(), rep.breaks, rep.excused,
                  rep.unexcused, rep.emptySource ? "  (no source break in the field)" : "");
    lines.push_back(buf);
    for (const IsoBreakHit &hit : rep.worstExcused)
    {
      keepWorstRanked(worstExcused, worstMax, RankedHit{level, hit});
    }
    for (const IsoBreakHit &hit : rep.worstUnexcused)
    {
      keepWorstRanked(worstUnexcused, worstMax, RankedHit{level, hit});
    }
  }
  char total[256];
  std::snprintf(
      total, sizeof total, "chart total: refBreaks=%zu excused=%zu (%d%%) unexcused=%zu", totalBreaks, totalExcused,
      totalBreaks > 0 ? static_cast<int>(100.0 * static_cast<double>(totalExcused) / static_cast<double>(totalBreaks))
                      : 0,
      totalUnexcused);
  lines.push_back(total);
  if (!nearRadii.empty())
  {
    std::sort(nearRadii.begin(), nearRadii.end());
    char buf[256];
    std::snprintf(buf, sizeof buf, "  derived near of the bracket-rung source breaks: p50=%.1f m p90=%.1f m max=%.1f m",
                  nearRadii[nearRadii.size() / 2], nearRadii[nearRadii.size() * 9 / 10], nearRadii.back());
    lines.push_back(buf);
  }
  lines.push_back("  worst excused (|turn| desc):");
  printRanked(worstExcused, lines);
  lines.push_back("  worst unexcused (|turn| desc):");
  printRanked(worstUnexcused, lines);
  if (!args.galleryPath.empty())
  {
    std::vector<std::string> rows;
    appendGalleryRows(worstExcused, "excused", args.chartPath, levels, rows);
    appendGalleryRows(worstUnexcused, "unexcused", args.chartPath, levels, rows);
    std::ofstream out(args.galleryPath);
    if (!out)
    {
      std::cerr << "cannot write: " << args.galleryPath << "\n";
      return 0;
    }
    for (const std::string &row : rows)
    {
      out << row << "\n";
    }
  }
  return static_cast<int>(totalBreaks > 0 ? 0 : 1);
}

// ---- #207 whole-file x-ray: every level of a product `.iso` against its chart ----------------

using leadline::IsoAuditReport;
using leadline::IsoRingDefect;
using leadline::IsoRingEvidence;
using leadline::readChart;
using leadline::readIsoFile;
using leadline::RingSupport;

constexpr double kAuditWindowM = 1000.0;

std::string supportTag(RingSupport support)
{
  if (support == RingSupport::Sounding)
  {
    return "sounding";
  }
  return support == RingSupport::Contour ? "contour" : "none";
}

double boxCentre(const leadline::WorldBox2 &box, bool yAxis)
{
  return yAxis ? 0.5 * (box.y0 + box.y1) : 0.5 * (box.x0 + box.x1);
}

void appendAuditSummary(const IsoAuditReport &rep, const std::string &isoPath, const std::string &chartPath,
                        std::vector<std::string> &lines)
{
  char buf[512];
  std::snprintf(buf, sizeof buf, "iso_quality #207 product x-ray: iso=%s chart=%s", isoPath.c_str(), chartPath.c_str());
  lines.push_back(buf);
  std::snprintf(buf, sizeof buf,
                "  levels=%zu segments=%zu breaks=%zu excused=%zu unexcused=%zu max_unexcused_turn=%.1f deg",
                rep.levels, rep.segments, rep.breaks, rep.excused, rep.unexcused, rep.maxUnexcusedTurnDeg);
  lines.push_back(buf);
  std::snprintf(buf, sizeof buf,
                "  closed_loops=%zu unsupported=%zu level_mark=%zu open=%zu pinched=%zu degenerate_segs=%zu",
                rep.closedLoops, rep.unsupportedLoops, rep.levelMarkLoops, rep.openComponents, rep.pinchedComponents,
                rep.degenerateSegments);
  lines.push_back(buf);
  std::snprintf(buf, sizeof buf, "  loops <100m=%zu <300m=%zu <1000m=%zu | unsupported <100m=%zu <300m=%zu <1000m=%zu",
                rep.loopsUnder100M, rep.loopsUnder300M, rep.loopsUnder1000M, rep.unsupportedUnder100M,
                rep.unsupportedUnder300M, rep.unsupportedUnder1000M);
  lines.push_back(buf);
  lines.push_back("level    segs  breaks unexc  uturn  loops unsup mark  <100  <300 <1000  u<100  u<300  strip");
  for (const leadline::IsoLevelAudit &a : rep.perLevel)
  {
    std::snprintf(buf, sizeof buf, "%-6s %6zu %7zu %5zu %6.1f %6zu %5zu %4zu %5zu %5zu %5zu %6zu %6zu  %s",
                  levelTag(a.level).c_str(), a.segments, a.breaks, a.unexcused, a.maxUnexcusedTurnDeg, a.closedLoops,
                  a.unsupportedLoops, a.levelMarkLoops, a.loopsUnder100M, a.loopsUnder300M, a.loopsUnder1000M,
                  a.unsupportedUnder100M, a.unsupportedUnder300M,
                  a.bracketed ? "ok" : (a.emptySource ? "no-source" : "-"));
    lines.push_back(buf);
  }
}

void appendWorstBreaks(const IsoAuditReport &rep, std::vector<std::string> &lines)
{
  char buf[256];
  lines.push_back("worst unexcused breaks (|turn| desc):");
  for (const leadline::IsoLevelBreakHit &b : rep.worstUnexcused)
  {
    std::snprintf(buf, sizeof buf, "  level=%-6s turn=%6.1f deg  d=%8.1f m  near=%8.1f m  at=(%.1f, %.1f)",
                  levelTag(b.level).c_str(), b.hit.turnDeg, b.hit.distanceM, b.hit.nearM, b.hit.at.x, b.hit.at.y);
    lines.push_back(buf);
  }
}

void appendRingLines(const std::vector<IsoRingDefect> &rings, const char *title, std::vector<std::string> &lines)
{
  char buf[320];
  lines.push_back(std::string(title) + ":");
  for (const IsoRingDefect &d : rings)
  {
    const IsoRingEvidence &e = d.evidence;
    std::snprintf(buf, sizeof buf,
                  "  level=%-6s per=%8.1f m area=%10.0f m2 at=(%.0f, %.0f) support=%s sndg=%zu cont=%zu dz=%s",
                  levelTag(d.ring.level).c_str(), d.ring.perimeterM, d.ring.areaM2, boxCentre(d.ring.box, false),
                  boxCentre(d.ring.box, true), supportTag(e.support).c_str(), e.soundingsInside,
                  e.contourSegmentsInside, e.soundingsInside > 0 ? levelTag(e.minLevelDeltaM).c_str() : "-");
    lines.push_back(buf);
  }
}

bool writeLevelTable(const std::string &path, const IsoAuditReport &rep)
{
  std::ofstream out(path);
  out << "level\tsegments\tbreaks\texcused\tunexcused\tmax_unexcused_turn\tclosed_loops\tunsupported\tlevel_mark"
         "\tunder100\tunder300\tunder1000\tunsup_under100\tunsup_under300\n";
  for (const leadline::IsoLevelAudit &a : rep.perLevel)
  {
    out << a.level << '\t' << a.segments << '\t' << a.breaks << '\t' << a.excused << '\t' << a.unexcused << '\t'
        << a.maxUnexcusedTurnDeg << '\t' << a.closedLoops << '\t' << a.unsupportedLoops << '\t' << a.levelMarkLoops
        << '\t' << a.loopsUnder100M << '\t' << a.loopsUnder300M << '\t' << a.loopsUnder1000M << '\t'
        << a.unsupportedUnder100M << '\t' << a.unsupportedUnder300M << '\n';
  }
  return !out.fail();
}

bool writeBreakCases(const std::string &path, const std::string &isoPath, const std::string &chartPath,
                     const IsoAuditReport &rep)
{
  std::ofstream out(path);
  out << "chart\tiso\tlevel\tx\ty\twindow_m\tturn_deg\tdistance_m\tnear_m\n";
  for (const leadline::IsoLevelBreakHit &b : rep.worstUnexcused)
  {
    out << chartPath << '\t' << isoPath << '\t' << b.level << '\t' << b.hit.at.x << '\t' << b.hit.at.y << '\t'
        << kAuditWindowM << '\t' << b.hit.turnDeg << '\t' << b.hit.distanceM << '\t' << b.hit.nearM << '\n';
  }
  return !out.fail();
}

void writeOneRingCase(std::ostream &out, const std::string &listTag, const std::string &isoPath,
                      const std::string &chartPath, const IsoRingDefect &d)
{
  const IsoRingEvidence &e = d.evidence;
  out << chartPath << '\t' << isoPath << '\t' << listTag << '\t' << d.ring.level << '\t' << boxCentre(d.ring.box, false)
      << '\t' << boxCentre(d.ring.box, true) << '\t' << kAuditWindowM << '\t' << supportTag(e.support) << '\t'
      << d.ring.perimeterM << '\t' << d.ring.areaM2 << '\t' << e.soundingsInside << '\t' << e.contourSegmentsInside
      << '\t' << e.minLevelDeltaM << '\t' << (e.levelMarkOnly ? 1 : 0) << '\t' << d.ring.vertices.size();
  for (const leadline::WorldPoint2 &p : d.ring.vertices)
  {
    out << ' ' << p.x << ' ' << p.y;
  }
  out << '\n';
}

bool writeRingCases(const std::string &path, const std::string &isoPath, const std::string &chartPath,
                    const IsoAuditReport &rep)
{
  std::ofstream out(path);
  out << "chart\tiso\tlist\tlevel\tx\ty\twindow_m\tsupport\tperimeter_m\tarea_m2\tsoundings\tcontours"
         "\tmin_level_delta_m\tlevel_mark\tvertices\n";
  for (const IsoRingDefect &d : rep.worstUnsupported)
  {
    writeOneRingCase(out, "unsupported", isoPath, chartPath, d);
  }
  for (const IsoRingDefect &d : rep.smallestLoops)
  {
    writeOneRingCase(out, "smallest", isoPath, chartPath, d);
  }
  return !out.fail();
}

int runIsoAuditMode(const CliArgs &args, std::vector<std::string> &lines)
{
  leadline::IsoFileData file;
  if (!readIsoFile(args.isoPath, file))
  {
    std::cerr << "cannot read .iso: " << args.isoPath << "\n";
    return 1;
  }
  if (args.chartPath.empty())
  {
    std::cerr << "--iso needs --chart: the audit classifies rings against the chart inside them\n";
    return 1;
  }
  if (args.chartPath.empty())
  {
    std::cerr << "--iso needs --chart: the audit classifies rings against the chart inside them\n";
    return 1;
  }
  const SparseChart chart = readChart(args.chartPath);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  leadline::IsoAuditOptions opts;
  opts.worstN = args.worstN > 0 ? args.worstN : 5;
  const IsoAuditReport rep = leadline::auditProductIso(file, chart, quant, opts);
  appendAuditSummary(rep, args.isoPath, args.chartPath, lines);
  appendWorstBreaks(rep, lines);
  appendRingLines(rep.worstUnsupported, "worst unsupported rings (perimeter asc)", lines);
  appendRingLines(rep.smallestLoops, "smallest closed loops, any support (perimeter asc)", lines);
  if (!args.galleryPath.empty())
  {
    const std::string base = baseName(args.chartPath);
    const std::string tag = base.substr(0, base.find_last_of('.'));
    const std::string dir = args.galleryPath;
    const bool wrote = writeLevelTable(dir + "/" + tag + "_levels.tsv", rep) &&
                       writeBreakCases(dir + "/" + tag + "_breaks.tsv", args.isoPath, args.chartPath, rep) &&
                       writeRingCases(dir + "/" + tag + "_rings.tsv", args.isoPath, args.chartPath, rep);
    if (!wrote)
    {
      std::cerr << "cannot write gallery data into: " << dir << " (does the directory exist?)\n";
      return 1;
    }
    lines.push_back("gallery data written to " + dir + " (" + tag + "_{levels,breaks,rings}.tsv)");
  }
  return rep.levels > 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
  CliArgs args;
  if (!parseArgs(argc, argv, args))
  {
    std::cerr
        << "usage: iso_quality [--out report.txt] [--worst N] [--ref-bbox | --bbox x0,y0,x1,y1] "
           "[--all-groups] [--loops] file.plot ...\n"
           "       iso_quality --chart chart.txt [--holdout L | --all-rungs] [--worst N] [--out report.txt]\n"
           "       iso_quality --iso out.iso --chart chart.txt [--worst N] [--gallery dir] [--out report.txt]\n"
           "       --loops: print the closed components (islands) of the measured groups instead of the metrics\n";
    return 1;
  }
  if (!args.isoPath.empty())
  {
    std::vector<std::string> auditLines;
    const int rc = runIsoAuditMode(args, auditLines);
    for (const std::string &line : auditLines)
    {
      std::cout << line << "\n";
    }
    if (rc != 0 || args.outPath.empty())
    {
      return rc;
    }
    std::ofstream out(args.outPath);
    if (!out)
    {
      std::cerr << "cannot write: " << args.outPath << "\n";
      return 1;
    }
    for (const std::string &line : auditLines)
    {
      out << line << "\n";
    }
    return rc;
  }
  if (!args.chartPath.empty() && args.files.empty())
  {
    std::vector<std::string> chartLines;
    chartLines.push_back("iso_quality chart breaks (#199): break = turn > 50 deg at 10 m resample; near = local strip "
                         "width at the source break; field = the two rungs bracketing the reference level");
    const int rc = runChartMode(args, chartLines);
    for (const std::string &line : chartLines)
    {
      std::cout << line << "\n";
    }
    if (!args.outPath.empty())
    {
      std::ofstream out(args.outPath);
      if (!out)
      {
        std::cerr << "cannot write: " << args.outPath << "\n";
        return 1;
      }
      for (const std::string &line : chartLines)
      {
        out << line << "\n";
      }
    }
    return rc;
  }
  const BreakContext breakCtx = buildBreakContext(args);
  std::vector<std::string> lines;
  std::vector<IsoQualityTurnHit> worstHits;
  if (args.loopsCensus)
  {
    const int rc = runLoopsCensus(args, lines);
    for (const std::string &line : lines)
    {
      std::cout << line << "\n";
    }
    return rc;
  }
  lines.push_back(
      breakCtx.valid ? "iso_quality: ds=10 m, arm=25 m, stitch tol=1e-3 m, stick=100 m (#199 source-break field active)"
                     : "iso_quality: ds=10 m, arm=25 m, stitch tol=1e-3 m, stick=100 m (canonical order-invariant)");
  lines.push_back(headerLine(breakCtx.valid));
  int failures = 0;
  int analyzed = 0;
  for (const std::string &f : args.files)
  {
    if (analyzeFile(f, args, breakCtx, lines, failures, args.worstN > 0 ? &worstHits : nullptr))
    {
      ++analyzed;
    }
  }
  lines.push_back("files=" + std::to_string(analyzed) + " failures=" + std::to_string(failures));
  if (args.worstN > 0)
  {
    std::sort(worstHits.begin(), worstHits.end(), worstFirst);
    const std::size_t shown = std::min(args.worstN, worstHits.size());
    lines.push_back("worst turn10 on RECON (|angle| > 40 deg), top " + std::to_string(shown) + " of " +
                    std::to_string(worstHits.size()) + ":");
    for (std::size_t i = 0; i < shown; ++i)
    {
      lines.push_back(formatWorst(worstHits[i]));
    }
  }
  for (const std::string &line : lines)
  {
    std::cout << line << "\n";
  }
  if (!args.outPath.empty())
  {
    std::ofstream out(args.outPath);
    if (!out)
    {
      std::cerr << "cannot write: " << args.outPath << "\n";
      return 1;
    }
    for (const std::string &line : lines)
    {
      out << line << "\n";
    }
  }
  return analyzed > 0 ? 0 : 1;
}
