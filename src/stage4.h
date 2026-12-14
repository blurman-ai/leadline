#pragma once

#include "cdt_input.h"
#include "chart_ops.h"
#include "stage4_mesh.h"

namespace leadline
{

class TruthField;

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

} // namespace leadline
