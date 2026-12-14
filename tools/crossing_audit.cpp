// 129: WHO makes crossing constraints on a real ENC chart. Reads a .chart (already-ingested
// SparseChart) and reports every PROPERLY crossing pair among the constraint set the CDT is fed
// (DEPCNT isobath segments + walls), with provenance, grid AND world coords, and the crossing point.
// Ingest-only: no mesh, no pipeline — so a sweep over data/enc/*.chart is cheap (chart_audit's full
// pipeline timed out at 2 min/chart).
//   crossing_audit <chart>...          per-chart detail (first kDetail pairs) + provenance matrix
//   crossing_audit --brief <chart>...  one line per chart: population number
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "chart_audit.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "depare_contour.h"
#include "predicates.h"

using namespace leadline;

namespace
{

constexpr int kDetail = 8; // crossing pairs printed in full per chart

// One constraint segment as the CDT sees it, plus where it came from.
struct TaggedSeg
{
  Segment seg;
  std::string prov;
};

std::string levelTag(double level)
{
  char buf[32];
  std::snprintf(buf, sizeof(buf), "DEPCNT@%g", level);
  return buf;
}

// Constraint set of cdtInputFromChart: isobaths (DEPCNT, or DEPARE-derived when DEPCNT absent) + walls.
std::vector<TaggedSeg> constraintSegs(const SparseChart &chart)
{
  std::vector<TaggedSeg> out;
  std::vector<Contour> fromDepare;
  if (chart.contours.empty())
  {
    fromDepare = contoursFromDepare(chart.depare);
  }
  const std::vector<Contour> &contours = chart.contours.empty() ? fromDepare : chart.contours;
  const std::string depareTag = chart.contours.empty() ? "(from DEPARE)" : "";
  for (const Contour &c : contours)
  {
    for (const Segment &s : c.segments)
    {
      out.push_back(TaggedSeg{s, levelTag(c.level) + depareTag});
    }
  }
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      out.push_back(TaggedSeg{Segment{w.line[i], w.line[i + 1]}, "WALL"});
    }
  }
  return out;
}

std::int64_t minX(const Segment &s) { return std::min(s.a.x, s.b.x); }
std::int64_t maxX(const Segment &s) { return std::max(s.a.x, s.b.x); }

// Crossing point of two properly-crossing segments, in world coords (advisory: for the eye only,
// never fed back into geometry — v1 constructs no intersection points).
void crossWorld(const Segment &p, const Segment &q, const Quantizer &quant, double &wx, double &wy)
{
  const double x1 = static_cast<double>(p.a.x), y1 = static_cast<double>(p.a.y);
  const double x2 = static_cast<double>(p.b.x), y2 = static_cast<double>(p.b.y);
  const double x3 = static_cast<double>(q.a.x), y3 = static_cast<double>(q.a.y);
  const double x4 = static_cast<double>(q.b.x), y4 = static_cast<double>(q.b.y);
  const double den = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4);
  const double t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / den;
  wx = quant.toWorldX(static_cast<std::int64_t>(x1 + t * (x2 - x1)));
  wy = quant.toWorldY(static_cast<std::int64_t>(y1 + t * (y2 - y1)));
}

void printPair(const TaggedSeg &p, const TaggedSeg &q, const Quantizer &quant)
{
  double wx = 0.0, wy = 0.0;
  crossWorld(p.seg, q.seg, quant, wx, wy);
  std::printf("  %-18s (%lld,%lld)-(%lld,%lld)\n", p.prov.c_str(), static_cast<long long>(p.seg.a.x),
              static_cast<long long>(p.seg.a.y), static_cast<long long>(p.seg.b.x), static_cast<long long>(p.seg.b.y));
  std::printf("  %-18s (%lld,%lld)-(%lld,%lld)\n", q.prov.c_str(), static_cast<long long>(q.seg.a.x),
              static_cast<long long>(q.seg.a.y), static_cast<long long>(q.seg.b.x), static_cast<long long>(q.seg.b.y));
  std::printf("    cross at world (%.6f, %.6f)\n", wx, wy);
}

using ProvCount = std::map<std::pair<std::string, std::string>, int>;

// Segments still overlapping x = lo stay active; the rest can never cross what comes later.
void dropPassed(std::vector<int> &active, const std::vector<TaggedSeg> &segs, std::int64_t lo)
{
  active.erase(std::remove_if(active.begin(), active.end(),
                              [&](int j) { return maxX(segs[static_cast<std::size_t>(j)].seg) < lo; }),
               active.end());
}

// x-sweep over segment bboxes: only pairs whose x-ranges overlap are tested. O(n log n + overlaps).
ProvCount findCrossings(std::vector<TaggedSeg> &segs, const Quantizer &quant, bool detail, int &printed)
{
  ProvCount counts;
  std::sort(segs.begin(), segs.end(), [](const TaggedSeg &a, const TaggedSeg &b) { return minX(a.seg) < minX(b.seg); });
  std::vector<int> active;
  for (int i = 0; i < static_cast<int>(segs.size()); ++i)
  {
    const TaggedSeg &a = segs[static_cast<std::size_t>(i)];
    dropPassed(active, segs, minX(a.seg));
    for (const int j : active)
    {
      const TaggedSeg &b = segs[static_cast<std::size_t>(j)];
      if (!segProperlyCross(a.seg.a, a.seg.b, b.seg.a, b.seg.b))
      {
        continue;
      }
      counts[std::minmax(a.prov, b.prov)]++;
      if (detail && printed < kDetail)
      {
        printPair(a, b, quant);
        ++printed;
      }
    }
    active.push_back(i);
  }
  return counts;
}

using PointKey = std::pair<std::int64_t, std::int64_t>;

void printCause(const char *name, SharedFeature kind, const ChartIngestAudit &audit)
{
  std::set<PointKey> vertices;
  const ContourDepthConflict *sample = nullptr;
  for (const ContourDepthConflict &c : audit.conflicts)
  {
    if (c.shared != kind)
    {
      continue;
    }
    vertices.emplace(c.pos.x, c.pos.y);
    sample = sample == nullptr ? &c : sample;
  }
  if (sample == nullptr)
  {
    std::printf("    allowed %-28s %5zu vertices\n", name, vertices.size());
    return;
  }
  std::printf("    allowed %-28s %5zu vertices (e.g. contour %g at node %g, (%lld,%lld))\n", name, vertices.size(),
              sample->contourLevel, sample->nodeDepth, static_cast<long long>(sample->pos.x),
              static_cast<long long>(sample->pos.y));
}

void printIngestAudit(const SparseChart &chart)
{
  const ChartIngestAudit audit = auditChartIngest(chart);
  std::printf("  charted contour segments: %d (constraints committed %d, degenerate dropped %d, uncommitted %d)\n",
              audit.contourSegments, audit.contourConstraints, audit.degenerateSegments, audit.uncommittedSegments);
  if (audit.mixedDepthSegments == 0)
  {
    std::printf("  mixed-depth contour segments: 0\n");
    return;
  }
  std::printf("  mixed-depth contour segments: %d — ALLOWED: shared vertex carries a shallower feature depth\n",
              audit.mixedDepthSegments);
  std::printf("    the constraint is present; intermediate isobaths meet this charted edge at the junction\n");
  printCause("shared contour-level junction", SharedFeature::ContourLevel, audit);
  printCause("shared sounding", SharedFeature::Sounding, audit);
  printCause("shared wall/coastline", SharedFeature::Wall, audit);
}

int auditChart(const std::string &path, bool brief)
{
  const SparseChart chart = readChart(path);
  const Quantizer quant = quantizerFromChart(chart);
  std::vector<TaggedSeg> segs = constraintSegs(chart);
  int printed = 0;
  if (!brief)
  {
    std::printf("== %s  (%zu constraint segments)\n", path.c_str(), segs.size());
  }
  const ProvCount counts = findCrossings(segs, quant, !brief, printed);
  int total = 0;
  for (const auto &kv : counts)
  {
    total += kv.second;
  }
  if (brief)
  {
    std::printf("%-40s %6d\n", path.c_str(), total);
    return total;
  }
  std::printf("  crossing pairs: %d\n", total);
  for (const auto &kv : counts)
  {
    std::printf("    %-22s x %-22s %6d\n", kv.first.first.c_str(), kv.first.second.c_str(), kv.second);
  }
  printIngestAudit(chart);
  return total;
}

} // namespace

int main(int argc, char **argv)
{
  bool brief = false;
  std::vector<std::string> paths;
  for (int i = 1; i < argc; ++i)
  {
    const std::string a = argv[i];
    (a == "--brief") ? (void)(brief = true) : (void)paths.push_back(a);
  }
  if (paths.empty())
  {
    std::fprintf(stderr, "usage: crossing_audit [--brief] <chart>...\n");
    return 2;
  }
  int charts = 0;
  for (const std::string &p : paths)
  {
    charts += (auditChart(p, brief) > 0) ? 1 : 0;
  }
  if (brief)
  {
    std::printf("charts with crossings: %d / %zu\n", charts, paths.size());
  }
  return 0;
}
