#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart.h"
#include "geomorph/segment_index.h"
#include "quantizer.h"

namespace leadline
{

// #198 — order-invariant isobath shape-quality measurer.
//
// Public methods:
// - Uniform arc-length chord turning angles: McMaster (1986), Arkin et al. (1991).
// - Inflection density (signed turning sign flips per km): Plazanet (1995).
// - Permutation/orientation invariance verified via metamorphic testing: Chen et al. (2018).
//
// Invariants enforced by construction:
// 1. Segment order and individual segment orientation (a <-> b) do not change any output metric.
// 2. Filtering reports excluded segment count and excluded length in metres; an empty sample is FAIL.
// 3. Plot META distance claims of 0.0 on non-coincident lines (void initialized zeros) are flagged FAIL.
//
struct WorldPoint2
{
  double x = 0.0;
  double y = 0.0;
};

struct WorldSegment2
{
  double x1 = 0.0;
  double y1 = 0.0;
  double x2 = 0.0;
  double y2 = 0.0;
};

struct WorldBox2
{
  double x0 = 0.0;
  double y0 = 0.0;
  double x1 = 0.0;
  double y1 = 0.0;
  bool valid = false;
};

// #199 — "near a source-isobath break", derived from the chart's own density (BRIEF §0.1).
//
// A BREAK is a direction change above kIsoBreakDeg on a stitched polyline resampled at kIsoBreakStepM
// — the same turn population the #198 gate already counts (spikes50 / maxTurn10).
//
// The NEAR radius of a source break p at rung i is the local strip width through p, measured into the
// strip that holds the measured line: the gap from p to the rung on the other side of that strip.
// Mechanism: an intermediate isobath interpolates between the two rungs that bracket it, so a corner of
// one of them can place the intermediate corner anywhere inside that strip — at most the local strip
// width from the source corner. Beyond one strip the intermediate line sits at a different place along
// the relief, and a corner's reach on the far side of the neighbouring rung is not evidence for it.
// The radius is therefore read off the chart per break; the former `2 x median contour link` was a
// chosen constant. A rung with no neighbour (single-rung chart) falls back to that rung's own median
// link, the chart's resolution scale.
//
// The EXCUSE FIELD of a measured line at level L is the two charted rungs bracketing L: only they are
// interpolated across the strip L lives in. Measured evidence (four crossband cells, DECISIONS
// 2026-12-14): a large share of charted intermediate breaks sit far from any bracketing-rung break
// (features drawn from soundings that no neighbouring isobath breaks) — recorded, not tuned away.
inline constexpr double kIsoBreakDeg = 50.0;   // a turn the #198 gate counts as a spike
inline constexpr double kIsoBreakStepM = 10.0; // the #198 measurer's arc-length sample step

// One chart rung's plan geometry in world metres (the measurer works chart-free, on segments).
struct IsoLevelSegments
{
  double level = 0.0;
  std::vector<WorldSegment2> segments;
};

// A break of a chart's own isobath with its derived near radius (world metres). The radius is stored
// per side: `nearShallowM` reaches to the next shallower rung, `nearDeepM` to the next deeper one, so a
// measured line in either adjoining strip uses the reach into ITS strip; `nearM` is the larger of the
// two, for callers that do not know which strip they are in.
struct IsoBreakSite
{
  WorldPoint2 at{};
  double level = 0.0;
  double turnDeg = 0.0;
  double nearShallowM = 0.0;
  double nearDeepM = 0.0;
  double nearM = 0.0;
};

// The two adjacent chart rungs a strip hangs on (indexes into IsoBreakField::contours()).
struct IsoStrip
{
  std::size_t shallow = 0;
  std::size_t deep = 0;
  [[nodiscard]] bool valid() const { return shallow < deep; }
};

// One measured break: the source break that excuses it (distanceM, nearM) or the nearest one (unexcused).
struct IsoBreakHit
{
  WorldPoint2 at{};
  double turnDeg = 0.0;
  double distanceM = 0.0;
  double nearM = 0.0;
};

struct IsoBreakReport
{
  std::size_t breaks = 0;
  std::size_t excused = 0;
  std::size_t unexcused = 0;
  bool emptySample = true; // no measured break at all — FAIL, never a silent pass (the measurer rule)
  bool emptySource = true; // no source break in the excuse field — every break is unexcused
  double maxUnexcusedTurnDeg = 0.0;
  std::vector<IsoBreakHit> worstExcused;   // |turnDeg| desc, worstMax entries
  std::vector<IsoBreakHit> worstUnexcused; // |turnDeg| desc, worstMax entries
};

// Break sites of a chart's own isobaths plus their derived near radii; also the excuse test for a
// measured line. Built once per chart. Deterministic (index-ordered traversal, no hash iteration).
class IsoBreakField
{
public:
  void build(const std::vector<IsoLevelSegments> &contours);

  [[nodiscard]] bool empty() const { return sites_.empty(); }
  [[nodiscard]] const std::vector<IsoBreakSite> &sites() const { return sites_; }
  [[nodiscard]] const std::vector<IsoLevelSegments> &contours() const { return contours_; }

  // The strip of the charted ladder that holds `level` (invalid when the level is outside the
  // charted ladder or the chart has fewer than two rungs).
  [[nodiscard]] IsoStrip bracketStrip(double level) const;

  // Grid-to-grid reach: distance from a point lying on rung `rung` to rung `other`. This is the
  // per-side primitive both the excuse test and `phi_allow` use; 0.0 when unavailable.
  [[nodiscard]] double reachM(std::size_t rung, std::size_t other, const WorldPoint2 &p) const;

  // The larger of the two reaches at a point on rung `rung` (0 when the rung has no neighbour and no
  // link length is available). For callers with no strip at hand.
  [[nodiscard]] double nearRadiusAt(std::size_t rung, const WorldPoint2 &p) const;

  // Excuse test: a measured break is excused when it lies within the reach of a source break of either
  // rung of `strip` into that same strip.
  [[nodiscard]] IsoBreakReport excuse(const std::vector<WorldSegment2> &measuredSegs, const IsoStrip &strip,
                                      std::size_t worstMax = 5) const;

private:
  // Break sites of one rung, with the reach into the strips either side of it.
  void appendRungSites(std::size_t rung);

  std::vector<IsoLevelSegments> contours_; // ascending level
  std::vector<SegmentIndex> index_;        // per rung, world metres
  std::vector<double> medianLinkM_;        // per rung, the fallback near radius
  std::vector<IsoBreakSite> sites_;
};

// Chart adapter: contour segments grouped by level, world metres (per-axis Quantizer honoured).
[[nodiscard]] std::vector<IsoLevelSegments> isoLevelSegmentsFromChart(const SparseChart &chart, const Quantizer &quant);

struct IsoQualityFilterReport
{
  std::size_t inputSegments = 0;
  std::size_t keptSegments = 0;
  std::size_t excludedSegments = 0;
  double inputLengthM = 0.0;
  double keptLengthM = 0.0;
  double excludedLengthM = 0.0;
};

struct IsoQualityMetrics
{
  std::size_t segmentCount = 0;
  std::size_t chainCount = 0;
  double maxTurn10 = 0.0;
  double p99Turn10 = 0.0;
  int spikes50 = 0;
  // #199: set only when the sample was scored against a source-break field; then the gate judges the
  // UNEXCUSED breaks and an excused break near a source break is not a defect.
  bool hasBreakField = false;
  int unexcusedSpikes50 = 0;
  double maxUnexcusedTurn10 = 0.0; // 0 when no unexcused break, or when no field was supplied
  double maxTurn25 = 0.0;
  double maxTurn3 = 0.0;
  double wiggleKm = 0.0;
  double bendEnergy = 0.0;
  double maxSegM = 0.0;
  double p95SegM = 0.0;
  double maxStickTurn = 0.0;
  double totalLengthM = 0.0;
  std::uint64_t sampleHash = 0;
};

struct IsoQualityGate
{
  double wiggleRatio = 1.0;
  double energyRatio = 1.0;
  bool fail = false;
  std::string reason = "PASS";
};

struct IsoQualityTurnHit
{
  std::string file;
  int chain = 0;
  WorldPoint2 at{};
  double turnDeg = 0.0;
  double segPrevM = 0.0;
  double segNextM = 0.0;
};

struct PlotMetaDistance
{
  bool hasReconMean = false;
  bool hasReconP95 = false;
  double reconMean = 0.0;
  double reconP95 = 0.0;
};

struct PlotDistanceStats
{
  std::size_t n = 0;
  double meanM = 0.0;
  double p95M = 0.0;
};

struct PlotFileData
{
  PlotMetaDistance meta;
  std::vector<std::pair<std::string, std::vector<WorldSegment2>>> groups;
};

[[nodiscard]] WorldBox2 bboxOfSegments(const std::vector<WorldSegment2> &segs, double padM = 0.0);

[[nodiscard]] std::vector<WorldSegment2> filterSegmentsByBox(const std::vector<WorldSegment2> &segs,
                                                             const WorldBox2 &box, IsoQualityFilterReport &report);

[[nodiscard]] IsoQualityMetrics analyzeIsoQuality(const std::vector<WorldSegment2> &segs);

// Same measurer with the #199 excuse rule: breaks within the derived near of a source break of
// `rungs` stop counting as spikes, and both populations are reported (DECISIONS 2026-12-14).
[[nodiscard]] IsoQualityMetrics analyzeIsoQuality(const std::vector<WorldSegment2> &segs, const IsoBreakField &field,
                                                  const IsoStrip &strip);

[[nodiscard]] IsoQualityGate evaluateIsoQualityGate(const IsoQualityMetrics &ref, const IsoQualityMetrics &rec,
                                                    const IsoQualityFilterReport *filterReport = nullptr,
                                                    bool voidZeroMeta = false);

void collectIsoQualityWorstTurns(const std::vector<WorldSegment2> &segs, const std::string &file,
                                 std::vector<IsoQualityTurnHit> &hits);

[[nodiscard]] std::optional<PlotDistanceStats>
measureSegmentMidpointDistances(const std::vector<WorldSegment2> &fromSegs, const std::vector<WorldSegment2> &toSegs);

[[nodiscard]] bool hasVoidZeroMetaDistance(const PlotMetaDistance &meta, const std::vector<WorldSegment2> &refSegs,
                                           const std::vector<WorldSegment2> &reconSegs);

[[nodiscard]] bool readIsoQualityPlot(const std::string &path, PlotFileData &out);

} // namespace leadline
