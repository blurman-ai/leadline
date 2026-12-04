#include "validate/upscale_audit.h"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <functional>
#include <sstream>

#include "contour_tin.h"
#include "geomorph/feature_label.h"
#include "geomorph/feature_support.h"
#include "io_util.h"
#include "quantizer.h"
#include "validate/faces_csv.h"

namespace leadline
{

namespace
{

LocalityBox boundingBox(const std::vector<Point> &pts)
{
  LocalityBox box;
  if (pts.empty())
  {
    return box;
  }
  box.minX = box.maxX = static_cast<double>(pts.front().x);
  box.minY = box.maxY = static_cast<double>(pts.front().y);
  for (const Point &p : pts)
  {
    box.minX = std::min(box.minX, static_cast<double>(p.x));
    box.maxX = std::max(box.maxX, static_cast<double>(p.x));
    box.minY = std::min(box.minY, static_cast<double>(p.y));
    box.maxY = std::max(box.maxY, static_cast<double>(p.y));
  }
  return box;
}

// Classify+support and dump one side (before/after) of the audit to <dir>/faces.csv -- same
// classifyAll/featureSupported single source of truth as tools/inspect_at --mapdump (feature_support.h).
void writeAuditFaces(const std::string &dir, const Stage4Mesh &mesh)
{
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  const std::vector<double> levels = chartLevelsUnique(mesh.chart);
  const Support sup = makeSupport(mesh, levels);
  std::vector<std::string> labelStrs;
  std::vector<bool> supportedFlags;
  labelStrs.reserve(labels.size());
  supportedFlags.reserve(labels.size());
  for (std::size_t i = 0; i < labels.size(); ++i)
  {
    labelStrs.push_back(featureName(labels[i]));
    supportedFlags.push_back(featureSupported(mesh, static_cast<int>(i), sup));
  }
  writeFacesCsv(dir, mesh, labelStrs, supportedFlags);
}

// Insertion-region window (grid units) around all Steiner points, +10% margin so section segments
// straddling the region edge aren't clipped. Falls back to the whole original-mesh bbox when there
// are <2 points (a single point gives a degenerate zero-size box).
struct Region
{
  double cx = 0.0, cy = 0.0, half = 0.0;
};

// One open/write/close pass over a diagnostic dump with the audit's silent-skip contract: a dump
// whose file cannot be opened writes nothing (the audit is diagnostic output; failing the whole
// audit run over an unwritable dump path would hide the numbers it exists to show). Shared by the
// three writers below — the open/null-check/close prologue used to be pasted into each.
void writeDump(const std::string &path, const std::function<void(std::FILE *)> &body)
{
  std::FILE *f = std::fopen(path.c_str(), "w");
  if (!f)
  {
    return;
  }
  body(f);
  std::fclose(f);
}

// Naive (P1) isobaths of tin at the chart's own levels, clipped to win (grid units). Only the P1
// field is compared before/after: geomorph/aniso sections would need a rebuilt AnisoField over the
// refined mesh, and even that field is a per-face ESTIMATE from the same P1 corners -- naive is the
// one surface both sides truly share.
void writeAuditSections(const std::string &path, const TinField &tin, const Quantizer &quant,
                        const std::vector<double> &levels, const Region &win)
{
  writeDump(path,
            [&](std::FILE *f)
            {
              std::fprintf(f, "level,ax,ay,bx,by\n");
              for (double lv : levels)
              {
                const IsoLevel iso = contourLevel(tin, lv);
                for (const IsoSeg &s : iso.segs)
                {
                  const double mx = 0.5 * (s.ax + s.bx), my = 0.5 * (s.ay + s.by);
                  if (std::fabs(mx - win.cx) > win.half || std::fabs(my - win.cy) > win.half)
                  {
                    continue;
                  }
                  std::fprintf(f, "%.3f,%.2f,%.2f,%.2f,%.2f\n", lv, quant.toWorldX(s.ax), quant.toWorldY(s.ay),
                               quant.toWorldX(s.bx), quant.toWorldY(s.by));
                }
              }
            });
}

void writeSteinerCsv(const std::string &path, const std::vector<SteinerPoint> &pts)
{
  writeDump(path,
            [&](std::FILE *f)
            {
              std::fprintf(f, "x,y,z\n");
              for (const SteinerPoint &p : pts)
              {
                std::fprintf(f, "%.2f,%.2f,%.3f\n", p.wx, p.wy, p.z);
              }
            });
}

std::string slurp(const std::string &path)
{
  std::ifstream in(path, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void writeSummary(const std::string &path, const UpscaleAuditReport &report, bool sectionsIdentical)
{
  std::FILE *f = std::fopen(path.c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "inserted,%d\n", report.stats.inserted);
  std::fprintf(f, "rejected,%d\n", report.stats.rejected);
  std::fprintf(f, "bracket_violations,%d\n", report.stats.bracketViolations);
  std::fprintf(f, "iterations,%d\n", report.stats.iterations);
  std::fprintf(f, "flat_before,%d\n", report.stats.flatBefore);
  std::fprintf(f, "flat_after,%d\n", report.stats.flatAfter);
  std::fprintf(f, "moved_source_vertices,%zu\n", report.diff.movedSourceVertices.size());
  std::fprintf(f, "created_vertices,%zu\n", report.diff.createdVertices.size());
  std::fprintf(f, "max_z_delta,%.6g\n", report.diff.maxZDelta);
  std::fprintf(f, "outside_locality,%d\n", report.diff.outsideLocality ? 1 : 0);
  std::fprintf(f, "sections_identical,%d\n", sectionsIdentical ? 1 : 0);
  std::fclose(f);
}

Region insertionRegion(const std::vector<Point> &steinerGrid, const LocalityBox &meshBox)
{
  const LocalityBox b = boundingBox(steinerGrid);
  const double span = std::max(b.maxX - b.minX, b.maxY - b.minY);
  if (steinerGrid.size() < 2 || span <= 0.0)
  {
    return Region{0.5 * (meshBox.minX + meshBox.maxX), 0.5 * (meshBox.minY + meshBox.maxY),
                  0.5 * std::max(meshBox.maxX - meshBox.minX, meshBox.maxY - meshBox.minY)};
  }
  return Region{0.5 * (b.minX + b.maxX), 0.5 * (b.minY + b.maxY), 0.55 * span};
}

} // namespace

RefineParams upscaleRefineParams()
{
  RefineParams rp;
  rp.greedyWorstFirst = true; // one insert -> rebuild -> next on new surface (no clustering)
  rp.maxMeanEdge = 9000.0;    // stop threshold = effective min-distance between inserts
  rp.maxIterations = 600;     // upper limit on number of inserted points
  return rp;
}

UpscaleAuditReport runUpscaleAudit(const Stage4Mesh &mesh) { return runUpscaleAudit(mesh, upscaleRefineParams()); }

CdtInput alignedChartInput(const Stage4Mesh &mesh)
{
  // cdtInputFromChart alone leaves wall nodes at their stub-0 depth (resolveWallNodeDepth is a
  // separate step, applied when mesh.tin itself was built -- see buildMeshFromCdtInput). Reuse
  // mesh.tin.depth (same order: both derive deterministically from the same chart) so the input
  // matches mesh.tin exactly; otherwise every rebuild pass after the first would silently
  // revert wall-node depth to 0 (found via this very diff -- see backlog #103).
  CdtInput in = cdtInputFromChart(mesh.chart);
  in.depth = mesh.tin.depth;
  return in;
}

UpscaleAuditReport runUpscaleAudit(const Stage4Mesh &mesh, const RefineParams &params)
{
  UpscaleAuditReport report;
  const MeshSnapshot before = captureSnapshot(mesh.tin);
  report.box = boundingBox(before.vertices);

  const RefineResult res = refine(mesh.tin, alignedChartInput(mesh), params);
  report.stats = res.stats;
  report.afterInput = res.input;
  report.afterTin = res.tin;

  const MeshSnapshot after = captureSnapshot(res.tin);
  report.diff = diffSnapshots(before, after, &report.box);

  report.steiner.reserve(report.diff.createdVertices.size());
  for (int idx : report.diff.createdVertices)
  {
    const Point &p = after.vertices[static_cast<std::size_t>(idx)];
    report.steiner.push_back(
        SteinerPoint{mesh.quant.toWorldX(p.x), mesh.quant.toWorldY(p.y), after.depths[static_cast<std::size_t>(idx)]});
  }
  return report;
}

void printUpscaleAuditReport(std::FILE *out, const UpscaleAuditReport &report)
{
  std::fprintf(out, "=== upscale/refine (Steiner) step counters ===\n");
  std::fprintf(out, "inserted=%d rejected=%d bracketViolations=%d (expect 0) iterations=%d flatFaces %d->%d\n",
               report.stats.inserted, report.stats.rejected, report.stats.bracketViolations, report.stats.iterations,
               report.stats.flatBefore, report.stats.flatAfter);
  std::fprintf(out, "=== snapshot diff (before -> after) ===\n");
  writeMeshDiff(out, report.diff);
  std::fprintf(out, "locality box (grid, bbox of ORIGINAL mesh vertices): [%.0f, %.0f] x [%.0f, %.0f]\n",
               report.box.minX, report.box.maxX, report.box.minY, report.box.maxY);
}

bool writeUpscaleAuditArtifacts(const std::string &outDir, const Stage4Mesh &mesh, const UpscaleAuditReport &report)
{
  makeDirs(outDir + "/before");
  makeDirs(outDir + "/after");
  writeAuditFaces(outDir + "/before", mesh);
  const Stage4Mesh afterMesh = buildMeshFromCdtInput(report.afterInput, mesh.quant, mesh.chart);
  writeAuditFaces(outDir + "/after", afterMesh);

  std::vector<Point> steinerGrid;
  steinerGrid.reserve(report.diff.createdVertices.size());
  for (int idx : report.diff.createdVertices)
  {
    steinerGrid.push_back(report.afterTin.ct.mesh.vertices[static_cast<std::size_t>(idx)]);
  }
  const Region region = insertionRegion(steinerGrid, report.box);
  const std::vector<double> levels = chartLevelsUnique(mesh.chart);
  writeAuditSections(outDir + "/before/sections.csv", mesh.tin, mesh.quant, levels, region);
  writeAuditSections(outDir + "/after/sections.csv", report.afterTin, mesh.quant, levels, region);
  writeSteinerCsv(outDir + "/steiner.csv", report.steiner);

  const bool identical = slurp(outDir + "/before/sections.csv") == slurp(outDir + "/after/sections.csv");
  writeSummary(outDir + "/summary.txt", report, identical);
  return identical;
}

} // namespace leadline
