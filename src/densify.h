#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "chart.h"
#include "contour_tin.h"
#include "geomorph/chart_forms.h"
#include "geomorph/thalweg_line.h"
#include "interpolate/c1_surface.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "interpolate/tension_surface.h"
#include "params/provenance.h"
#include "stage4_mesh.h"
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
  bool adaptive = true; // density-adaptive level thinning; false = uniform slicing
  // EXPERIMENTAL opt-in (#231): draw positive-level source isobaths as curves through their original
  // vertices before building the surface (chart_curve.h). Suspect it first if an artefact appears near a
  // source isobath in a run with it on.
  bool curvedSourceIsobaths = false;
  // EXPERIMENTAL opt-in (#229 plateau fix): extend the P1 symbolic contour from exact-level TIN faces
  // to N face-edge rings around them in contourLevelC1, so a non-exact face sharing P1-tied edges does
  // not mix P1 edge roots with interior cubic roots. 0 keeps the frozen C1 behaviour.
  int c1ExactHaloDepth = 0;
};

// Product surface methods reachable through one registry. The default is the method the last #161
// promotion named: `Tension` with its #159 defaults, promoted on the #170 hold-out gate (DECISIONS
// 2026-12-14, #172). It is a default, not a restriction: every method stays reachable by name. The
// product enum lives in `surface` because the Stage-4 estimator already owns leadline::SurfaceMethod.
namespace surface
{

enum class SurfaceMethod : std::uint8_t
{
  Naive = 0,
  Canonical = 1,
  Strip = 2,
  Tension = 3,
  CloughTocher = 4
};

constexpr SurfaceMethod kDefaultSurfaceMethod = SurfaceMethod::Tension;

} // namespace surface

// Parameters shared by every surface build. Method-specific knobs live in the method's own params
// struct so the registry entry point stays one signature and the parameter schema can address them.
struct SurfaceParams
{
  DensifyParams densify;
  SchedulerParams scheduler;
  TensionSurfaceParams tension;
  C1Params c1;
};

// One built product surface and the isobaths sliced from it. `detail` is the CLI summary tail; an
// empty detail means the legacy terse naive summary. The land mask is the exact mask used by slicing.
// Canonical uses the scheduler only for insertion topology; its registered product heights are solved
// by the derivative-aware tension spline on that same mesh.
struct SurfaceBuild
{
  TinField tin;
  CdtInput input;
  int originalNodeCount = 0;
  std::vector<IsoLevel> isobaths;
  std::vector<bool> landMask;
  std::string detail;
  TensionSurfaceStats tensionStats;         // zero for non-tension methods
  std::vector<std::uint8_t> heightEvidence; // height_evidence bits where the method audits them
  std::vector<char> bedNode;                // 1 where the bed of a channel was inserted (#258), or empty
  std::shared_ptr<const C1Surface> c1;      // #229 crease-aware C1 surface when applicable
  ChartForms forms;                         // #289 the forms of the chart (tension, canonical, clough-tocher)
  std::vector<ThalwegLine> thalwegs;        // #118 channels, bays and side valleys (tension surface)
};

// Worst per-axis displacement of the chart's original nodes in a built surface. Every product method
// must preserve them exactly, so all three values are zero on a valid build (AGENTS.md, BRIEF §1).
struct OriginalsDrift
{
  double maxX = 0.0;
  double maxY = 0.0;
  double maxZ = 0.0;
};

[[nodiscard]] OriginalsDrift originalNodeDrift(const SurfaceBuild &surface, const SparseChart &chart);

using SurfaceBuildFn = SurfaceBuild (*)(const SparseChart &, const SurfaceParams &);

struct SurfaceMethodInfo
{
  surface::SurfaceMethod method;
  const char *name;
  const char *summaryPrefix;
  SurfaceBuildFn build;
};

// The surface-method registry: naive, canonical, strip, tension. Lookup by enum or CLI name is
// deterministic and contains no method branches at call sites.
[[nodiscard]] const std::array<SurfaceMethodInfo, 5> &surfaceMethodRegistry();
[[nodiscard]] const SurfaceMethodInfo &surfaceMethodInfo(surface::SurfaceMethod method);
[[nodiscard]] const SurfaceMethodInfo *findSurfaceMethod(const std::string &name);

// Single surface-build entry point: build the registered method surface, slice it with the shared
// densify tail, and carry provenance/summary metadata back to the caller.
// Diagnostic topology control used by measurement tools: the canonical scheduler mesh before the
// registered product height solve. Depending on scheduler parameters its coarse heights may be P1 or
// sounding-calibrated strip-profile heights, so it is a control surface, not a P1/product method.
// It is deliberately outside the product registry and must not be exposed as a user-selectable surface.
[[nodiscard]] SurfaceBuild buildCanonicalTopologyControlSurface(const SparseChart &chart, const SurfaceParams &params);

[[nodiscard]] SurfaceBuild buildSurface(const SparseChart &chart, surface::SurfaceMethod method,
                                        const SurfaceParams &params);

// Base levels STRICTLY between adjacent chart source levels (step interval), and below the deepest of
// them whole multiples of the interval down to the deepest sounding (#266),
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

// Below the deepest charted contour nothing holds the surface from below but the soundings. An isobath stays there only
// round a hollow that the chart knows (#266): two soundings deeper than the level lie in it, or one and a bed laid
// along its channel (`bedNode`, by vertex; may be empty). One sounding is a depth without a shape: rings round it would
// show the mesh or the spline. The rule reads no inserted vertex but those of a bed. A shoal keeps its ring.
void dropUnchartedHollows(const TinField &tin, const SparseChart &chart, const std::vector<char> &bedNode,
                          std::vector<IsoLevel> &isos);

// The isobaths and the land mask of a built surface, with all it knows of itself: beds and curved patches.
void sliceBuiltSurface(SurfaceBuild &out, const SparseChart &chart, const SurfaceParams &params);

// Shared tail of every densify mode: slice a built surface exactly like the naive product (levels
// between the chart's own, density-adaptive or uniform, land cut identically). `maskOut`, when given,
// receives the land mask the slicing used, so checkIsobathInvariants need not build it again.
std::vector<IsoLevel> sliceChartSurface(const TinField &tin, const SparseChart &chart, const DensifyParams &p,
                                        bool adaptive, std::vector<bool> *maskOut = nullptr);

// The .iso byte contract, written with fixed precision and in deterministic level/segment order. Tests
// compare these bytes directly; file opening stays at the CLI edge.
void writeIso(std::ostream &out, const std::vector<IsoLevel> &isos, const SparseChart &chart,
              const OutputProvenance *provenance = nullptr);

// ISO v2 product writer: same level/segment order plus per-segment mean/min confidence and, since #257, the evidence
// class as a seventh column (evidence_class.h: 0 assumed, 1 bounded, 2 measured). Readers take six or seven. Every
// segment must carry attached confidence; missing confidence is an error, never silently written as 1.
void writeIsoV2(std::ostream &out, const std::vector<IsoLevel> &isos, const SparseChart &chart,
                const OutputProvenance *provenance = nullptr);

// Attach product confidence to every extracted isobath segment of a registry-built surface.
void attachIsoConfidence(SurfaceBuild &surface, const SparseChart &chart);

// The strip-densified product surface (#148): Stage-3 build -> #146 strip-aware refinement ->
// #147 sounding-aware relaxation of the Steiner depths. input keeps the append-only node order, so
// provenance is [0, originalNodeCount) = Original chart vertices, the tail = Inserted Steiner nodes.
// Slicing this tin with contourLevels/densifyAdaptive gives exactly what `densify --surface strip` writes.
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
  std::vector<std::uint8_t> heightEvidence;
  std::vector<AuditRow> audit;
};

// Build the canonical surface from a chart. Deterministic: identical input gives the same
// insertions and the same TIN.
[[nodiscard]] CanonicalSurface buildCanonicalSurface(const SparseChart &chart, const SchedulerParams &params = {});

// Solve the registered product heights on a scheduler-built canonical mesh. The scheduler owns only
// insertion topology; the returned tension result owns the shape-bearing heights and their evidence audit.
[[nodiscard]] TensionSurfaceResult solveCanonicalProductHeights(const CanonicalSurface &surface,
                                                                const TinField &baseTin, const SparseChart &chart,
                                                                const ChartForms &forms,
                                                                const TensionSurfaceParams &params = {});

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
