// INSERT LAB (#153): run the canonical adaptive insertion scheduler on a chart and print the
// candidate audit. The scheduler itself lives in src/ (interpolate/insert_scheduler); this tool only
// runs it, checks the invariants on the result and prints numbers.
//
// Usage:
//   insert_lab <chart> --budget N [--audit K] [--link F] [--width F] [--spacing-w F] [--guard T]
//   insert_lab --curvy --budget N [...]        (the #146 working set: curvy scene, 10 m rung held out)
//
//   --link / --width       resolution score h* = max(link x median contour link, width x local strip
//                          width); candidates rank by the isobath defect they remove first
//   --spacing-w            spacingWidthFactor (min spacing between inserted points, x strip width)
//   --guard                flat-ear sounding-guard theta (>= 1 disables the guard)
//
// stdout: PLAN STEINER rows (world metres; tools/plot_insertion_map.py reads them) and the AUDIT rows
//         of the first K steps. stderr: summary numbers only, no verdict strings.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "cdt_input.h"
#include "chart_reader.h"
#include "densify.h"
#include "interpolate/insert_generators.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "quantizer.h"
#include "tin_field.h"
#include "validate/geometry_check.h"
#include "validate/isobath_invariants.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string chartPath;
  bool curvy = false;
  int budget = 1000;
  int auditSteps = 0;
  SchedulerParams params;
};

void usage(const char *prog)
{
  std::fprintf(stderr,
               "usage: %s <chart> --budget N [--audit K] [--link F] [--width F] [--spacing-w F] [--guard T]\n"
               "  runs the #153 insertion scheduler; PLAN STEINER rows on stdout, summary on stderr\n",
               prog);
}

bool parseArgs(int argc, char **argv, Args &a)
{
  if (argc < 3)
  {
    return false;
  }
  a.chartPath = argv[1];
  if (a.chartPath == "--curvy")
  {
    a.curvy = true;
  }
  for (int i = 2; i < argc; ++i)
  {
    const std::string arg = argv[i];
    const bool hasValue = i + 1 < argc;
    if (arg == "--curvy")
    {
      a.curvy = true;
    }
    if (arg == "--budget" && hasValue)
    {
      a.params.budget = std::atoi(argv[++i]);
    }
    else if (arg == "--audit" && hasValue)
    {
      a.auditSteps = std::atoi(argv[++i]);
    }
    else if (arg == "--link" && hasValue)
    {
      a.params.targetLinkFactor = std::atof(argv[++i]);
    }
    else if (arg == "--width" && hasValue)
    {
      a.params.targetWidthFactor = std::atof(argv[++i]);
    }
    else if (arg == "--spacing-w" && hasValue)
    {
      a.params.spacingWidthFactor = std::atof(argv[++i]);
    }
    else if (arg == "--guard" && hasValue)
    {
      a.params.soundingGuardTheta = std::atof(argv[++i]);
    }
    else
    {
      return false;
    }
  }
  return a.params.budget >= 0;
}

double secondsSince(const std::chrono::steady_clock::time_point &t0)
{
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// Everything the summary prints, gathered after the run.
struct Report
{
  const Args *args;
  const SchedulerStats *sched;
  EvidenceStats evidence;
  CdtLegality legal;
  IsobathInvariantStats iso;
  int originalsMoved = 0;
  int facesBefore = 0;
  double buildSeconds = 0.0;
  double runSeconds = 0.0;
  double checkSeconds = 0.0;
  double linkM = 0.0;
  std::string levels;
  int initialCoarse = 0; // candidates each source owned before the first insertion
  int initialEars = 0;
};

// What the sources owned before the first insertion: their standing at the starting mesh.
void countInitial(const std::vector<AuditRow> &audit, Report &report)
{
  for (const AuditRow &r : audit)
  {
    if (r.step == 0 && r.event == AuditEvent::Generated)
    {
      report.initialCoarse += r.kind == InsertKind::CoarseFace ? 1 : 0;
      report.initialEars += r.kind == InsertKind::FlatEar ? 1 : 0;
    }
    if (r.step != 0)
    {
      break;
    }
  }
}

void emitSteiners(const CdtInput &input, int originalCount, const Quantizer &quant)
{
  for (std::size_t i = static_cast<std::size_t>(originalCount); i < input.nodes.size(); ++i)
  {
    const Point &p = input.nodes[i];
    std::printf("PLAN STEINER %.4f %.4f %.4f\n", quant.toWorldX(p.x), quant.toWorldY(p.y), input.depth[i]);
  }
}

// Candidate audit of the first K steps: every journal row, world metres.
void emitAudit(const std::vector<AuditRow> &audit, int steps, const Quantizer &quant)
{
  for (const AuditRow &r : audit)
  {
    if (r.step >= steps)
    {
      continue;
    }
    const char *reason = r.event == AuditEvent::Rejected ? rejectReasonName(r.reason) : "-";
    std::printf("AUDIT %d %llu %s %s f%d@%llu %.1f %.1f %.3f bracket=[%.3f,%.3f] benefit=%.3f ratio=%.3f edge=%.1f "
                "target=%.1f %s %llu\n",
                r.step, static_cast<unsigned long long>(r.serial), auditEventName(r.event), insertKindName(r.kind),
                r.owner, static_cast<unsigned long long>(r.ownerVersion),
                quant.toWorldX(static_cast<std::int64_t>(r.x)), quant.toWorldY(static_cast<std::int64_t>(r.y)), r.z,
                r.bracketLo, r.bracketHi, r.benefitM, r.priority, r.meanEdgeM, r.targetM, reason,
                static_cast<unsigned long long>(r.link));
  }
}

std::string levelList(const std::vector<double> &levels)
{
  std::string out;
  for (const double level : levels)
  {
    out += (out.empty() ? "" : ",") + std::to_string(level);
  }
  return out;
}

int countMovedOriginals(const CdtInput &before, const CdtInput &after)
{
  int moved = 0;
  for (std::size_t i = 0; i < before.nodes.size(); ++i)
  {
    moved += (before.nodes[i] != after.nodes[i] || before.depth[i] != after.depth[i]) ? 1 : 0;
  }
  return moved;
}

void printSummary(const Report &r, const std::string &chartPath)
{
  const SchedulerStats &s = *r.sched;
  std::fprintf(stderr,
               "SCHED chart=%s budget=%d inserted=%d coarse=%d ears=%d generated=%d regenerated=%d invalidated=%d "
               "group_dropped=%d pending=%d\n",
               chartPath.c_str(), r.args->params.budget, s.inserted, s.insertedCoarse, s.insertedEars, s.generated,
               s.regenerated, s.invalidated, s.groupDropped, s.pending);
  std::fprintf(stderr, "REJECT");
  for (std::size_t i = 1; i < kRejectReasonCount; ++i)
  {
    std::fprintf(stderr, " %s=%d", rejectReasonName(static_cast<RejectReason>(i)), s.rejected[i]);
  }
  std::fprintf(stderr, "\n");
  std::fprintf(stderr, "EVIDENCE bracket_violations=%d depare_clamped=%d depare_disjoint=%d\n",
               r.evidence.bracketViolations, r.evidence.depareClamped, r.evidence.depareDisjoint);
  std::fprintf(stderr, "INV originals_moved=%d inverted=%d bad_incidence=%d non_delaunay=%d missing_constraints=%d\n",
               r.originalsMoved, r.legal.inverted, r.legal.badIncidence, r.legal.nonDelaunay,
               r.legal.missingConstraints);
  std::fprintf(stderr, "INVISO levels=%ld segments=%ld dangling_interior_ends=%ld isobath_on_land=%ld\n", r.iso.levels,
               r.iso.segments, r.iso.danglingInteriorEnds, r.iso.isobathOnLand);
  std::fprintf(stderr, "SCALE median_link_m=%.1f chart_rungs=%s\n", r.linkM, r.levels.c_str());
  std::fprintf(stderr, "OWNED step0 coarse_face=%d flat_ear=%d\n", r.initialCoarse, r.initialEars);
  std::fprintf(stderr, "TIME build_s=%.3f run_s=%.3f check_s=%.3f faces=%d->%d\n", r.buildSeconds, r.runSeconds,
               r.checkSeconds, r.facesBefore, r.facesBefore + 2 * s.inserted);
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
  {
    usage(argv[0]);
    return 2;
  }
  std::optional<CurvyScene> scene;
  SparseChart chart;
  if (args.curvy)
  {
    scene = buildCurvyScene();
    chart = holdOutLevel(scene->chart, scene->holdoutLevel).chart;
  }
  else
  {
    chart = readChart(args.chartPath);
  }
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const auto t0 = std::chrono::steady_clock::now();
  const CdtInput in = cdtInputFromChart(chart);
  ChartEvidence evidence(chart, in, args.params);
  InsertScheduler sched(in, evidence.sources(), chart, args.params);
  Report report;
  report.args = &args;
  report.buildSeconds = secondsSince(t0);
  report.facesBefore = sched.mesh().faceCount();
  const CdtInput base = sched.input(); // typed chart input, nothing inserted yet
  const auto t1 = std::chrono::steady_clock::now();
  sched.run();
  report.runSeconds = secondsSince(t1);

  report.sched = &sched.stats();
  report.evidence = evidence.stats();
  const CdtInput out = sched.input();
  report.originalsMoved = countMovedOriginals(base, out);
  const TinField tin = sched.tin();
  report.legal = cdtLegality(tin.ct);
  std::vector<double> rungs = strip_detail::ladderLevels(chart);
  report.levels = levelList(rungs);
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  report.linkM = strip_detail::medianLinkM(in, quant);
  const std::vector<IsoLevel> isos =
      densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
  report.iso = checkIsobathInvariants(tin, chart, isos);
  report.checkSeconds = secondsSince(t1) - report.runSeconds;
  countInitial(sched.audit(), report);

  emitSteiners(out, sched.originalNodeCount(), quant);
  emitAudit(sched.audit(), args.auditSteps, quant);
  printSummary(report, args.chartPath);
  return 0;
}
