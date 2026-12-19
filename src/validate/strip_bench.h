#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "chart.h"
#include "contour_types.h"
#include "densify.h"
#include "geomorph/contour_graph.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "interpolate/tension_surface.h"
#include "quantizer.h"
#include "stage4_mesh.h"
#include "truth_field.h"
#include "validate/iso_eye.h"

namespace leadline
{

// #145 — strip view + hidden-isobath bench. The bench is the MEASURING half: hold out one charted
// rung, reconstruct it through the production TIN (buildMeshFromChart + contourLevel), and measure
// plan-view deviation in WORLD METRES from the held-out truth. Reports the bracketed population
// (point lies between its nearest points on the two neighbouring rungs) separately from the
// unbounded remainder (extrapolation past the ladder). No pass/fail threshold lives here; the gate
// is the triptych (`tools/strip_lab.cpp` + `tools/plot_strip_lab.py`).
//
// Units: every public number is meters (or a chart level in meters); grid coordinates stay inside.
// Determinism: all walks are index order, sampling is fixed-step arc length — repeated runs produce
// byte-identical numbers.

// A synthetic curved-slope scene built FOR #145 (not the existing v1/v2): 1000 x 1000 m, a
// monotone slope bent by a bank and an embayment, charted rungs {5,10,15} with 10 held out as the
// hidden isobath, plus the chart's own cartographic soundings. It deliberately looks like a real
// chart's smooth generalized isobaths (targetScaleDenom > 0 + corner smoothing), not a raw DEM.
struct CurvyScene
{
  CurvyScene() : truth(GridSpec{1, 1, 0.0, 0.0, 1.0, 1.0}) {}

  TruthField truth;
  SparseChart chart; // FULL chart, INCLUDING the hidden rung
  double holdoutLevel = 10.0;
};

[[nodiscard]] CurvyScene buildCurvyScene();

// Thinned chart (the hidden rung's Contour removed) plus that level's stitched reference lines and
// raw segments. Soundings, other rungs, DEPARE and walls are untouched.
struct HoldoutChart
{
  SparseChart chart;
  std::vector<ContourLine> referenceLines;
  std::vector<Segment> referenceSegments;
  double level = 0.0;
};

[[nodiscard]] HoldoutChart holdOutLevel(const SparseChart &chart, double level);

// Middle rung of the chart's sorted unique levels (towards the deeper side for an even ladder).
// Returns 0.0 when the chart has fewer than 2 levels.
[[nodiscard]] double autoHoldoutLevel(const SparseChart &chart);

// The interior rung (both neighbours exist, and the lower one is not the zero datum) with the most
// drawn length. A hold-out measurement only says something where the hidden isobath is well represented:
// the middle rung of a 22-rung fjord ladder can be a 550 m line drawn once, and its "reconstruction"
// then measures spurious deep loops instead of shape (#154). A rung whose only lower neighbour is the
// 0 m datum is excluded too: the bench brackets against two rungs strictly inside the ladder, so a 0
// there would mean "no lower neighbour" and the measurement would report an empty bracketed population.
// Ties go to the shallower level; 0.0 when no such rung exists.
[[nodiscard]] double widestHoldoutLevel(const SparseChart &chart);

struct StripDevStats
{
  int n = 0;
  double mean = 0.0;
  double p95 = 0.0;
  double max = 0.0;
  double worstX = 0.0; // world metres at the maximum
  double worstY = 0.0;
};

// Densification applied to the thinned chart before reconstruction. Naive keeps the #145 baseline
// (production P1 mesh, default); StripRefine densifies it with #146 strip-aware profile-z Steiner
// points; StripRelax (#147) additionally relaxes the Steiner depths toward interior soundings;
// Scheduler is the registered canonical product: scheduler topology plus tension-spline heights.
// SchedulerTopology is a bench-only diagnostic control: the same scheduler topology before that height solve.
enum class StripDensify
{
  Naive,
  StripRefine,
  StripRelax,
  Scheduler,
  SchedulerTopology,
  Tension
};

// Oracle sample positions along the hidden rung before collision filtering. `spacingM` is the nominal
// spacing totalLengthM / budget in arc length; rounding to the integer grid can merge adjacent samples.
struct OracleSample
{
  std::vector<Point> points;
  double lengthM = 0.0;
  double spacingM = 0.0;
};

// Even-arc-length oracle positions over the stitched reference lines, in line order and vertex order.
// The budget is global across the rung's total drawn length; gaps between disconnected lines do not count.
[[nodiscard]] OracleSample sampleOraclePoints(const std::vector<ContourLine> &lines, const Quantizer &quant,
                                              int budget);

struct StripBenchOptions
{
  double holdoutLevel = 0.0;             // 0 -> autoHoldoutLevel()
  double sampleStepM = 10.0;             // arc-length spacing of plan-view deviation samples
  double bracketReachM = 0.0;            // 0 -> auto = 2 x median reference-bracketed strip width
  int oracleBudget = 0;                  // 0 -> off; N hidden-rung soundings (bench-only ceiling probe)
  double oracleDepthOffsetFrac = 0.0001; // bracket-depth fraction added to holdoutLevel (tie avoidance)
  bool exactLevelEdges = false;          // #156 probe: emit exact-exact mesh edges in the reconstruction
  StripDensify densify = StripDensify::Naive;
  StripRefineParams stripParams;      // used when densify != StripDensify::Naive
  StripRelaxParams relaxParams;       // iterations/alpha for densify == StripDensify::StripRelax
  SchedulerParams schedulerParams;    // budget/guard/link for densify == StripDensify::Scheduler
  TensionSurfaceParams tensionParams; // density/ODT/PCG params for densify == StripDensify::Tension
  bool curvedSourceIsobaths = false;  // #231 EXPERIMENTAL: curve the THINNED chart (DensifyParams flag)
  bool curveChordControl = false;     // #231 lab control: same new vertices, placed on the straight chord
  bool c1CloughTocher = false;        // #229 opt-in: crease-aware C1 surface contours on the scheduler mesh
  int c1ExactHaloDepth = 0;           // #229 plateau fix: exact-level P1 contour face-ring halo
  int c1Variant = 0;                  // #229 opt-in experimental C1 gradient/range variant
  bool c1ExactOppositeCubic = false;  // #229 opt-in cubic roots on edges opposite an exact-level vertex
  bool c1MicroPairFix = false;        // #229 opt-in emit the single chord when a micro patch has two boundary crossings
  bool c1BridgeConstrained = false;   // #229 opt-in C1 sectors across constrained edges with unequal endpoint depths
};

struct StripBenchResult
{
  double holdoutLevel = 0.0;
  double l1 = 0.0;
  double l2 = 0.0;
  bool haveStrip = false;
  double bracketReachM = 0.0;      // < 0 -> unbounded (no width filter)
  int refSampleCount = 0;          // scored reference sample rows (bracketed when haveStrip, else unbounded)
  std::uint64_t refSampleHash = 0; // FNV-1a 64-bit hash of the frozen scored reference sample + reach
  StripDevStats reconBracketed;
  StripDevStats reconUnbounded;
  StripDevStats refBracketed;
  StripDevStats refUnbounded;
  std::array<double, 2> worstAt{}; // bracketed worst if one exists, else overall worst
  bool worstBracketed = false;
  std::optional<Stage4Mesh> mesh;               // BEFORE mesh built on the thinned chart (unset if no holdout)
  SparseChart fullChart;                        // original chart (incl. hidden rung)
  std::vector<ContourLine> referenceLines;      // hidden rung, stitched
  std::vector<Segment> referenceSegments;       // hidden rung, raw marching segments
  std::vector<Segment> reconstruction;          // contourLevel(mesh.tin, holdout), integer-rounded
  std::optional<StripRefineStats> stripStats;   // set for StripRefine / StripRelax
  std::optional<StripRelaxStats> relaxStats;    // set when densify == StripDensify::StripRelax
  std::optional<SchedulerStats> schedulerStats; // set when densify == StripDensify::Scheduler
  std::vector<Point> steinerNodes;              // appended free Steiner vertices (tail of the input)
  std::vector<double> steinerDepth;             // profile-z of each Steiner vertex (parallel)
  int oracleRequested = 0;                      // requested oracle budget (0 = oracle off)
  int oracleCount = 0;                          // appended after integer-grid/existing-node dedup
  int oracleSkipped = 0;                        // requested samples lost to collisions/rounding duplicates
  double oracleSpacingM = 0.0;                  // nominal even arc spacing before rounding
  double oracleDepth = 0.0;                     // holdoutLevel plus the bench-only extraction offset
  std::vector<Sounding> oracleSoundings;        // the appended oracle soundings, in rung order
};

// Full benchmark: hold out, build the thinned mesh, reconstruct, sample both directions, classify
// each sample against the nearest points on l1/l2, and report bracketed/unbounded populations.
[[nodiscard]] StripBenchResult runStripBenchmark(const SparseChart &chart, const StripBenchOptions &opts = {});

// Convenience: buildCurvyScene() then runStripBenchmark(scene.chart, opts).
[[nodiscard]] StripBenchResult runCurvyBenchmark(const StripBenchOptions &opts = {});

// Low-level, unit-testable plan-view metric: walk `from` segments at ~stepM arc-length spacing and
// measure each sample's nearest distance to `to` (both in world metres via `quant`). Deterministic
// in segment order; duplicate samples at shared endpoints are harmless (zero distance for identical
// geometry). This is the primitive the bench uses for both directions.
[[nodiscard]] StripDevStats deviationStats(const std::vector<Segment> &from, const std::vector<Segment> &to,
                                           const Quantizer &quant, double stepM);

// Non-owning input of a one-direction bracketed line measurement. `reachM < 0` disables the width
// filter but keeps the projection/sum bracket test, matching the bench's no-width fallback.
struct BracketDeviationInput
{
  const std::vector<Segment> *from = nullptr;
  const std::vector<Segment> *to = nullptr;
  const std::vector<Segment> *shallow = nullptr;
  const std::vector<Segment> *deep = nullptr;
  const Quantizer *quant = nullptr;
  double stepM = 10.0;
  double reachM = -1.0;
};

struct BracketDeviation
{
  StripDevStats bracketed;
  StripDevStats unbounded;
};

// One direction of the #145 population split for an arbitrary segment set. The reach is caller-supplied
// so competing constructions are filtered by exactly the same bracket as the naive control.
[[nodiscard]] BracketDeviation directionalBracketedDeviation(const BracketDeviationInput &input);

struct CoverageMeasureInput
{
  const std::vector<ContourLine> *referenceLines = nullptr;
  const std::vector<Segment> *constructed = nullptr;
  const Quantizer *quant = nullptr;
  double stepM = 10.0;
  double radiusM = 100.0;
};

struct ComponentCoverage
{
  int component = -1;
  double lengthM = 0.0;
  double coveredM = 0.0;
  double fraction = 0.0;
};

// Midpoint-sampled arc-length coverage of each stitched reference component: the length fraction whose
// nearest point on the constructed segment set is within `radiusM`. No arc is invented across components.
[[nodiscard]] std::vector<ComponentCoverage> coverageByReferenceComponent(const CoverageMeasureInput &input);

// Per-sample diagnostic record of the hidden-isobath deviation measurement (#157 worst-case probe).
// Every position/distance is world metres. The features are measurable situational descriptors of the
// sample location so the deviation distribution can be decomposed by morphology instead of only
// summarized: WHERE the error lives, not just how large it is. `direction`: 0 = reconstruction walks
// toward the reference (placement), 1 = reference walks toward the reconstruction (coverage-included).
struct StripProbeSample
{
  int direction = 0;
  bool bracketed = false; // inside the same bracket population filter as the bench summary
  double x = 0.0;
  double y = 0.0;
  double devM = 0.0;     // nearest distance to the opposite line set
  double crossM = 0.0;   // deviation-vector component along the local shallow→deep direction (signed)
  double alongM = 0.0;   // deviation-vector component along the strip (signed; axis orientation arbitrary)
  double widthM = 0.0;   // local strip width: distance between the nearest points on the two rungs
  double u = 0.0;        // normalized cross-strip position d1/(d1+d2); 0 on shallow rung, 1 on deep
  double sndDistM = 0.0; // planar distance to the nearest strip sounding (cartographic, in-strip)
  double bendDeg = 0.0;  // |net heading change| of the nearest bracketing contour over ±250 m of arc (deg)
  double wigDeg = 0.0;   // total |turning| over the same window — small-scale contour roughness (deg)
  double endDistM = 0.0; // arc distance along that contour to its nearest endpoint; -1 on a closed line
  int branchShallow = 0; // distinct shallow-rung components within 500 m of the sample's shallow hit
  int branchDeep = 0;    // distinct deep-rung components within 500 m of the sample's deep hit
  int refComp = -1;      // reference component: own (dir 1) or of the nearest reference point (dir 0)
};

// The bench measurement exploded into per-sample rows. Population classification (bracket reach,
// step) is exactly the bench's own, so per-direction means over the bracketed rows reproduce the
// summary numbers of `bench`. Empty when the bench has no strip or no mesh.
[[nodiscard]] std::vector<StripProbeSample> probeStripSamples(const StripBenchResult &bench, double stepM);

} // namespace leadline
