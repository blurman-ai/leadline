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

namespace
{

using leadline::IsoQualityFilterReport;
using leadline::IsoQualityGate;
using leadline::IsoQualityMetrics;
using leadline::IsoQualityTurnHit;
using leadline::PlotFileData;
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

std::string headerLine()
{
  char buf[512];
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

bool analyzeFile(const std::string &path, const CliArgs &args, std::vector<std::string> &lines, int &failures,
                 std::vector<IsoQualityTurnHit> *worstHits)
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
    refMetrics = leadline::analyzeIsoQuality(*refSegs);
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
    const IsoQualityMetrics m = leadline::analyzeIsoQuality(filtered);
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
    else if (a == "--worst" && i + 1 < argc)
    {
      args.worstN = static_cast<std::size_t>(std::max(0L, std::strtol(argv[++i], nullptr, 10)));
    }
    else
    {
      args.files.push_back(a);
    }
  }
  return !args.files.empty();
}

} // namespace

int main(int argc, char **argv)
{
  CliArgs args;
  if (!parseArgs(argc, argv, args))
  {
    std::cerr << "usage: iso_quality [--out report.txt] [--worst N] [--ref-bbox | --bbox x0,y0,x1,y1] "
                 "[--all-groups] file.plot ...\n";
    return 1;
  }
  std::vector<std::string> lines;
  std::vector<IsoQualityTurnHit> worstHits;
  lines.push_back("iso_quality: ds=10 m, arm=25 m, stitch tol=1e-3 m, stick=100 m (canonical order-invariant)");
  lines.push_back(headerLine());
  int failures = 0;
  int analyzed = 0;
  for (const std::string &f : args.files)
  {
    if (analyzeFile(f, args, lines, failures, args.worstN > 0 ? &worstHits : nullptr))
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
