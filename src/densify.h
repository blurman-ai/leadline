#pragma once

#include <vector>

#include "chart.h"
#include "contour_tin.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "tin_field.h"

namespace leadline
{

// Parameters for isobath densification (082). interval — base step between source levels;
// maxDepth — depth cap (DEFAULT 50 m, deeper not densified — sparse data, see DECISIONS);
// denseEdgeM/sparseEdgeM — density proxy thresholds (mean TIN edge length in world
// meters): where local face is coarser than sparseEdgeM, local step thins by ×maxStride.
struct DensifyParams
{
  double interval = 1.0;
  double maxDepth = 50.0;
  double denseEdgeM = 50.0;
  double sparseEdgeM = 500.0;
  int maxStride = 8;
};

// Base levels STRICTLY between adjacent chart source levels (step interval),
// filtered by depth cap (level > maxDepth not emitted). Source levels are not
// re-emitted. Global list is basis of grid for density-adaptive thinning.
std::vector<double> densifiedLevels(const SparseChart &chart, const DensifyParams &p);

// Local stride of face by density proxy (mean-edge in world meters via scale):
// 1 on dense faces, up to maxStride on sparse. Deterministic (integer from linear scale).
[[nodiscard]] int faceStride(const TinField &tin, int face, double scale, const DensifyParams &p);

// Density-adaptive densification: slices TIN by base levels, thinning WHOLE levels only — a level
// whose lattice ordinal is not divisible by the coarsest local stride found along it is dropped
// entirely. Never drops individual segments, so an emitted isobath stays 1-manifold (continuity
// invariant). skipFace masks land faces for L > 0 (see land_mask.h); empty = no mask. Deterministic.
std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels, const std::vector<bool> &skipFace = {});

// Uniform extraction with the LNDARE mask applied to underwater (L > 0) levels. Shared by the naive
// and strip products so land is cut identically; empty mask = no filtering.
std::vector<IsoLevel> contourLevelsMasked(const TinField &tin, const std::vector<double> &levels,
                                          const std::vector<bool> &landMask);

// The strip-densified product surface (#148): Stage-3 build -> #146 strip-aware refinement ->
// #147 sounding-aware relaxation of the Steiner depths. input keeps the append-only node order, so
// provenance is [0, originalNodeCount) = Original chart vertices, the tail = Inserted Steiner nodes.
// Slicing this tin with contourLevels/densifyAdaptive gives exactly what `densify --strip` writes.
struct StripSurface
{
  TinField tin;
  CdtInput input;
  int originalNodeCount = 0;
  StripRefineStats refine;
  StripRelaxStats relax;
};

// Build the strip surface from a chart. Deterministic; originals keep exact coordinates and depths.
[[nodiscard]] StripSurface buildStripSurface(const SparseChart &chart, const StripRefineParams &refineParams = {},
                                             const StripRelaxParams &relaxParams = {});

// Full strip-mode densify pipeline (#148): build the strip surface, then slice it exactly like the
// naive path (density-adaptive or uniform). surfaceOut carries the provenance/stats for callers.
std::vector<IsoLevel> densifyChartStrip(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                        StripSurface &surfaceOut);

} // namespace leadline
