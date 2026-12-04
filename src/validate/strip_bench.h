#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "densify.h"
#include "geomorph/contour_graph.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "quantizer.h"
#include "stage4.h"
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

// Bracketed hidden-line evaluation for ANY line geometry (constructed morph line or extracted surface
// contour). The bracket filter is the same one runStripBenchmark applies: nearest points on l1/l2,
// projection inside q1->q2, and the strip-width reach. The coverage fields are fractions of the
// bracketed REFERENCE samples whose nearest line point is within 100/250/500 m; they make absence
// visible instead of letting a sparse-but-well-placed line win on forward deviation alone.
struct BracketedLineEval
{
  double bracketReachM = -1.0; // < 0 means no width cap, projection still required
  StripDevStats lineBracketed;
  StripDevStats lineUnbounded;
  StripDevStats refBracketed;
  StripDevStats refUnbounded;
  double refCover100 = 0.0;
  double refCover250 = 0.0;
  double refCover500 = 0.0;
};

// Densification applied to the thinned chart before reconstruction. Naive keeps the #145 baseline
// (production P1 mesh, default); StripRefine densifies it with #146 strip-aware profile-z Steiner
// points; StripRelax (#147) additionally relaxes the Steiner depths toward interior soundings;
// Scheduler is the canonical surface (#153) — the one `leadline densify` builds by default.
enum class StripDensify
{
  Naive,
  StripRefine,
  StripRelax,
  Scheduler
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
  double bracketReachM = 0.0;            // 0 -> auto = 2 x median bracketed strip width
  int oracleBudget = 0;                  // 0 -> off; N hidden-rung soundings (bench-only ceiling probe)
  double oracleDepthOffsetFrac = 0.0001; // bracket-depth fraction added to holdoutLevel (tie avoidance)
  bool exactLevelEdges = false;          // #156 probe: emit exact-exact mesh edges in the reconstruction
  StripDensify densify = StripDensify::Naive;
  StripRefineParams stripParams;   // used when densify != StripDensify::Naive
  StripRelaxParams relaxParams;    // iterations/alpha for densify == StripDensify::StripRelax
  SchedulerParams schedulerParams; // budget/guard/link for densify == StripDensify::Scheduler
};

struct StripBenchResult
{
  double holdoutLevel = 0.0;
  double l1 = 0.0;
  double l2 = 0.0;
  bool haveStrip = false;
  double bracketReachM = 0.0; // < 0 -> unbounded (no width filter)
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

// Input bundle for arbitrary hidden-rung line evaluation. `chart` supplies only the l1/l2 rung geometry
// (it may be the full chart). `bracketReachM > 0` fixes one common reach for method comparisons, `0`
// repeats the bench's auto reach (2 x median strip width estimated from the evaluated line), and `< 0`
// disables the width cap. References are borrowed for the duration of the call.
struct BracketedLineQuery
{
  const SparseChart &chart;
  const std::vector<Segment> &line;
  const std::vector<Segment> &reference;
  const Quantizer &quant;
  double l1 = 0.0;
  double l2 = 0.0;
  double sampleStepM = 10.0;
  double bracketReachM = 0.0;
};

// Evaluate arbitrary hidden-rung line segments against the held-out reference on the #145 bracketed
// population. This is the line-level counterpart of runStripBenchmark's reconstruction measurement.
[[nodiscard]] BracketedLineEval bracketedLineDeviation(const BracketedLineQuery &query);

} // namespace leadline
