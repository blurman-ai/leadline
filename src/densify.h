#pragma once

#include <vector>

#include "chart.h"
#include "contour_tin.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "stage4.h"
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

// Shared tail of every densify mode: slice a built surface exactly like the naive product (levels
// between the chart's own, density-adaptive or uniform, land cut identically). `maskOut`, when given,
// receives the land mask the slicing used, so checkIsobathInvariants need not build it again.
std::vector<IsoLevel> sliceChartSurface(const TinField &tin, const SparseChart &chart, const DensifyParams &p,
                                        bool adaptive, std::vector<bool> *maskOut = nullptr);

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
// naive path (density-adaptive or uniform). surfaceOut carries the provenance/stats for callers;
// maskOut, when given, receives the land mask the slicing used.
std::vector<IsoLevel> densifyChartStrip(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                        StripSurface &surfaceOut, std::vector<bool> *maskOut = nullptr);

// The canonical surface (#153): the Stage-3 mesh with the insertion scheduler's points on it. Both
// evidence sources, ranked by the isobath defect an insertion removes; originals keep exact
// coordinates and depths. input keeps the append-only node order like StripSurface:
// [0, originalNodeCount) = chart vertices, the tail = inserted nodes.
struct CanonicalSurface
{
  TinField tin;
  CdtInput input;
  int originalNodeCount = 0;
  SchedulerStats stats;
};

// Build the canonical surface from a chart. Deterministic: identical input gives the same
// insertions and the same TIN.
[[nodiscard]] CanonicalSurface buildCanonicalSurface(const SparseChart &chart, const SchedulerParams &params = {});

// Full canonical-mode densify pipeline: build the canonical surface, then slice it exactly like the
// naive path. surfaceOut carries the provenance/stats for callers; maskOut, when given, receives the
// land mask the slicing used.
std::vector<IsoLevel> densifyChartCanonical(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                            CanonicalSurface &surfaceOut, std::vector<bool> *maskOut = nullptr);

// The canonical surface as a Stage-4 mesh for the probes that need dcel/aniso, not just the field.
// Carries the scheduler's OWN TIN, not a rebuild: a rebuild re-resolves wall-node depths against the
// densified mesh (JP34NC8G: 206 of 3862 Band-5 soundings, up to 9.1 m — DECISIONS 2026-12-03).
[[nodiscard]] Stage4Mesh canonicalMesh(const SparseChart &chart, const CanonicalSurface &surface);

} // namespace leadline
