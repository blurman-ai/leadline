#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "cdt_input.h"
#include "interpolate/refine.h"
#include "stage4_mesh.h"
#include "tin_field.h"
#include "validate/geometry_snapshot.h"

namespace leadline
{

// Same refine() parameters as the viewer's silent upscale phase (main.cpp upscalePhasesToProbe) --
// single source of the numbers so "audit" and "viewer" are provably the SAME run, not a lookalike
// (#103 observability contract).
[[nodiscard]] RefineParams upscaleRefineParams();

// CdtInput of mesh.chart with depths ALIGNED to mesh.tin (wall nodes carry resolved depth, not the
// stub 0 that cdtInputFromChart alone leaves — see runUpscaleAudit's comment). Single source for
// every consumer that appends Steiner nodes to a chart-pure mesh (audit itself, 117 lab).
[[nodiscard]] CdtInput alignedChartInput(const Stage4Mesh &mesh);

// One inserted Steiner point, WORLD coordinates + depth (for steiner.csv / the gate PNG).
struct SteinerPoint
{
  double wx = 0.0;
  double wy = 0.0;
  double z = 0.0;
};

// Result of running the instrumented upscale/refine step once: counters (a) straight from the real
// refine() call, before->after snapshot diff (b), and the inserted points + refined mesh pieces
// needed to write (c)/(d) artifacts.
struct UpscaleAuditReport
{
  RefineStats stats;                 // (a): inserted/rejected/bracketViolations, from the step itself
  MeshDiff diff;                     // (b): movedSourceVertices/createdVertices/maxZDelta
  LocalityBox box;                   // (b): bbox of the ORIGINAL mesh -- Steiner points must stay inside it
  std::vector<SteinerPoint> steiner; // world Steiner points, parallel to diff.createdVertices
  CdtInput afterInput;               // refined CdtInput (original nodes + Steiner nodes appended)
  TinField afterTin;                 // refined TIN (rebuilt from afterInput by refine() itself)
};

// Run the SAME refine flow as upscalePhasesToProbe on mesh, instrumented with a before/after
// geometry_snapshot diff. Deterministic (same as refine() itself: same mesh+params -> same result).
[[nodiscard]] UpscaleAuditReport runUpscaleAudit(const Stage4Mesh &mesh);

// Same instrumented flow with caller-chosen refine params (117 lab sweeps: vary point budget);
// keeps the wall-node depth fix in ONE place instead of every experiment re-deriving it.
// PRECONDITION (117 trap): mesh must be CHART-PURE — its TIN nodes exactly cdtInputFromChart(chart)'s
// (buildMeshFromChart/buildStage4Mesh output). A mesh already carrying Steiner nodes has MORE tin
// nodes than the chart rebuild yields; depths then misalign silently and the refined TIN is garbage.
// For refining an already-refined mesh call refine(mesh.tin, itsOwnCdtInput, params) directly.
[[nodiscard]] UpscaleAuditReport runUpscaleAudit(const Stage4Mesh &mesh, const RefineParams &params);

// Print (a) counters and (b) the snapshot diff to out (stdout in the CLI, a string stream in tests).
// Reuses geometry_snapshot's own writeMeshDiff for the diff -- single print path.
void printUpscaleAuditReport(std::FILE *out, const UpscaleAuditReport &report);

// (c)/(d) artifacts under outDir: before/{faces,sections}.csv, after/{faces,sections}.csv (mesh.chart
// unchanged, only mesh resolution differs -- so before/after are directly comparable), steiner.csv
// (inserted points, world coords), summary.txt (key,value counters for tools/render_probe.py).
// after/faces.csv is built from a REAL re-triangulation of afterInput via buildMeshFromCdtInput (no
// hand-rolled TIN). Returns true if after-sections came out byte-identical to before-sections (see
// upscale_audit.cpp for why that is the expected, honest result today).
[[nodiscard]] bool writeUpscaleAuditArtifacts(const std::string &outDir, const Stage4Mesh &mesh,
                                              const UpscaleAuditReport &report);

} // namespace leadline
