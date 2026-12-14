#pragma once

#include "cdt_input.h"
#include "chart_ops.h"
#include "dcel.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "quantizer.h"
#include "tin_field.h"
#include "truth_field.h"

namespace leadline
{

// Assembled Stage-4 surface: CDT-TIN + DCEL + anisotropic field + quantizer + source
// sparse chart. Single source for CLI stage4 and viewer — so measured and displayed
// surfaces are the same (passive data carrier).
struct Stage4Mesh
{
  TinField tin;
  Dcel dcel;
  AnisoField af;
  Quantizer quant;
  SparseChart chart;
};

// Build Stage4Mesh from held-out truth (deterministically). Truth — only for extracting
// sparse chart (contours/soundings), not as surface input. targetScaleDenom>0 decimates
// synthetic contours to scale (086) so densify task doesn't degenerate; 0 = raw input.
[[nodiscard]] Stage4Mesh buildStage4Mesh(const TruthField &truth, double targetScaleDenom = 0.0);

// Same analytic-scene assembly (standard quay wall + its protect/break lines added internally,
// which overwrite opts.protectLines/breakLines), but with caller-supplied ChartBuildOptions —
// the knob for chart-density experiments (isobath ladder step, thinning on/off).
[[nodiscard]] Stage4Mesh buildStage4MeshWithOpts(const TruthField &truth, ChartBuildOptions opts);

// Build Stage4Mesh from ready sparse chart (real ENC or synthetic): typed chart input
// -> tin -> dcel -> aniso, quantizer from chart.scaleX/origin, chart's own walls. Single
// chart->mesh for CLI stage4, headline_real, and probe #103 for consistent measurement surface.
[[nodiscard]] Stage4Mesh buildMeshFromChart(const SparseChart &chart);

// Shared tail of buildMeshFromChart: typed input -> tin -> dcel -> aniso, for a CdtInput that is
// already assembled (e.g. cdtInputFromChart's output PLUS Steiner nodes appended by refine()).
// quant/chart are passed through unchanged (same chart, denser mesh) -- so a "before" and "after"
// mesh built this way are directly comparable (103 upscale-audit observability contract).
[[nodiscard]] Stage4Mesh buildMeshFromCdtInput(CdtInput in, const Quantizer &quant, const SparseChart &chart);

// Stage-4 geomorph depth at face in point q: for faces incident to wall, maintains depth to wall
// (vertical fault, 054 — sharp discontinuity is physical, seam = wall itself), else anisotropic estimate.
// Single sampler for grid export (CLI stage4) and viewer — displayed and measured surfaces match.
// wf = buildWallField(mesh.dcel, mesh.tin) (build once).
[[nodiscard]] double geomorphDepthAt(const Stage4Mesh &mesh, const WallField &wf, int face, Point q);

} // namespace leadline
