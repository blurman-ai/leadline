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

// One closed stitched component of a measured isobath — an island of the measured line, located so a
// caller can ask whether a closed ring exists around a given chart point (#204).
struct IsoClosedLoop
{
  WorldPoint2 centroid{};  // mean of the ring's vertices
  double perimeterM = 0.0; // stitched chain length
  double areaM2 = 0.0;     // absolute shoelace area
  WorldBox2 bbox{};        // tight box of the ring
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

// Closed components (islands) of a stitched segment set, in the measurer's deterministic chain order.
[[nodiscard]] std::vector<IsoClosedLoop> closedLoops(const std::vector<WorldSegment2> &segs);

[[nodiscard]] std::optional<PlotDistanceStats>
measureSegmentMidpointDistances(const std::vector<WorldSegment2> &fromSegs, const std::vector<WorldSegment2> &toSegs);

[[nodiscard]] bool hasVoidZeroMetaDistance(const PlotMetaDistance &meta, const std::vector<WorldSegment2> &refSegs,
                                           const std::vector<WorldSegment2> &reconSegs);

[[nodiscard]] bool readIsoQualityPlot(const std::string &path, PlotFileData &out);

// ---- #207: whole-file x-ray of a product `.iso` ---------------------------------------------
//
// The #198/#199 measurer judges ONE level of one `.plot`. A product `.iso` carries every intermediate
// level at once, and the headline gate renders 8 x 8 km, so small inadequate places hide. This audit
// reads the whole file and reports, per level, both defect populations the level can show:
// - unsupported breaks (the #199 excuse field), and
// - closed rings, classified against the chart inside them.
//
// A closed ring at level L is charted terrain only if the chart says something inside it:
// a measured sounding that differs from L, or an original contour (the chart records relief there).
// A ring enclosing no chart data is fabricated by the surface; a ring enclosing only marks that sit ON
// L is the interpolation overshooting a pinned mark. Both are counted as unsupported (false) rings.
//
// Units: metres and chart levels. Determinism: ring/node/segment order, no hash iteration on output.

// S-57 depths are written to 0.1 m, so a chart mark closer than that to the audited level IS that
// level — it cannot be evidence of terrain past it, and a loop drawn round it is interpolation overshoot.
inline constexpr double kRingLevelMatchDepthM = 0.1;
// Endpoint snap of the ring assembler. Product contour vertices interpolated on the same TIN edge are
// bitwise equal; the tolerance only absorbs the writer's decimal round-trip.
inline constexpr double kRingJoinTolM = 0.05;

// A product `.iso` as written by `leadline densify`: ISO (four-column) or ISO2 (#171, six columns).
// Coordinates stay in the chart's integer grid (doubles: contour vertices interpolate along edges), so
// the caller converts them with the chart's own per-axis Quantizer rather than the header's one scale.
struct IsoGridSegment
{
  double ax = 0.0;
  double ay = 0.0;
  double bx = 0.0;
  double by = 0.0;
};

struct IsoGridLevel
{
  double level = 0.0;
  std::vector<IsoGridSegment> segments;
};

struct IsoFileData
{
  std::string version; // "ISO" | "ISO2"
  std::string meta;    // the payload after the META keyword (method=..., params_hash=...)
  double scale = 1.0;  // the header's single scale: grid units per metre on x (y has no column)
  double originX = 0.0;
  double originY = 0.0;
  std::vector<IsoGridLevel> levels; // file order (the writer emits ascending levels)
};

// Parse ISO/ISO2. False on an unreadable file or a row that does not match its header version.
[[nodiscard]] bool readIsoFile(const std::string &path, IsoFileData &out);

// The isotropic quantizer the header alone implies: an `.iso` META carries one scale, so a caller with
// no chart in hand reads y with it too (0.02% off on the measured crossband cells, task 133).
[[nodiscard]] Quantizer isoFileQuantizer(const IsoFileData &file);

// Grid -> world metres for every level, with the quantizer the caller chose.
[[nodiscard]] std::vector<IsoLevelSegments> isoWorldLevels(const IsoFileData &file, const Quantizer &quant);

// One closed component of a level, walked into an ordered ring (closing vertex not repeated).
struct IsoRing
{
  double level = 0.0;
  double perimeterM = 0.0;
  double areaM2 = 0.0;
  WorldBox2 box{};
  std::vector<WorldPoint2> vertices;
};

// Ring assembly of one level. Components that are not simple cycles are counted, never dropped
// silently: `openComponents` have degree-1 ends (a break), `pinchedComponents` have no degree-1 end
// but are not 2-regular (figure-eights from a self-touching contour).
struct IsoRingSet
{
  std::vector<IsoRing> rings;
  std::size_t openComponents = 0;
  std::size_t pinchedComponents = 0;
  std::size_t degenerateSegments = 0; // both endpoints inside one snap cell
};

[[nodiscard]] IsoRingSet isoClosedRings(const std::vector<WorldSegment2> &segs, double level,
                                        double joinTolM = kRingJoinTolM);

// What the chart says inside a ring, and the verdict it implies.
enum class RingSupport : std::uint8_t
{
  None,     // no chart data inside: the ring is the surface's own invention
  Sounding, // a chart mark inside differs from the level by more than the chart's depth step
  Contour   // an original contour inside: the chart records relief inside this ring
};

struct IsoRingEvidence
{
  RingSupport support = RingSupport::None;
  std::size_t soundingsInside = 0;
  std::size_t contourSegmentsInside = 0;
  double minDepthInside = 0.0; // depth range of the chart marks inside (valid when soundingsInside > 0)
  double maxDepthInside = 0.0;
  double minLevelDeltaM = 0.0; // smallest |z - level| inside: the overshoot gauge
  double maxLevelDeltaM = 0.0; // largest; below kRingLevelMatchDepthM every mark IS the level
  bool levelMarkOnly = false;  // marks inside, and every one of them sits on the level
};

// The chart in world metres with a uniform-bucket index, so ring classification does not scan the
// whole cell per ring (43 levels x 700 rings x 400k segments would).
class ChartWorldEvidence
{
public:
  void build(const SparseChart &chart, const Quantizer &quant, double cellM = 500.0);

  [[nodiscard]] bool empty() const { return contour_.empty() && soundings_.empty(); }
  [[nodiscard]] IsoRingEvidence classify(const IsoRing &ring) const;

private:
  struct ContourItem
  {
    double level = 0.0;
    WorldSegment2 seg{};
  };

  struct SoundingItem
  {
    double x = 0.0;
    double y = 0.0;
    double depth = 0.0;
  };

  void loadContours(const SparseChart &chart, const Quantizer &quant, std::vector<WorldBox2> &boxes, WorldBox2 &box);
  void loadSoundings(const SparseChart &chart, const Quantizer &quant, std::vector<WorldBox2> &boxes, WorldBox2 &box);
  [[nodiscard]] WorldBox2 loadChart(const SparseChart &chart, const Quantizer &quant,
                                    std::vector<WorldBox2> &contourBoxes, std::vector<WorldBox2> &soundingBoxes);
  void allocGrid(const WorldBox2 &box);
  [[nodiscard]] int cellX(double x) const;
  [[nodiscard]] int cellY(double y) const;
  void indexCells(std::size_t count, const std::vector<WorldBox2> &boxes, std::vector<std::vector<std::size_t>> &cells);
  void gather(const std::vector<std::vector<std::size_t>> &cells, const WorldBox2 &query,
              std::vector<std::size_t> &out) const;
  void collectSoundings(const IsoRing &ring, IsoRingEvidence &ev) const;
  void collectContours(const IsoRing &ring, IsoRingEvidence &ev) const;

  static constexpr double kCellM = 500.0;
  double cellM_ = kCellM;
  double x0_ = 0.0;
  double y0_ = 0.0;
  int nx_ = 0;
  int ny_ = 0;
  std::vector<ContourItem> contour_;
  std::vector<SoundingItem> soundings_;
  std::vector<std::vector<std::size_t>> contourCells_;
  std::vector<std::vector<std::size_t>> soundingCells_;
};

// One level's row of the x-ray: the #199 break verdict plus the closed-ring census.
struct IsoLevelAudit
{
  double level = 0.0;
  std::size_t segments = 0;
  bool bracketed = false; // the chart ladder brackets this level, so the excuse field can speak
  bool emptySource = false;
  std::size_t breaks = 0;
  std::size_t excused = 0;
  std::size_t unexcused = 0;
  double maxUnexcusedTurnDeg = 0.0;
  std::size_t closedLoops = 0;
  std::size_t unsupportedLoops = 0;
  std::size_t levelMarkLoops = 0;
  std::size_t loopsUnder100M = 0;
  std::size_t loopsUnder300M = 0;
  std::size_t loopsUnder1000M = 0;
  std::size_t unsupportedUnder100M = 0;
  std::size_t unsupportedUnder300M = 0;
  std::size_t unsupportedUnder1000M = 0;
  std::size_t openComponents = 0;
  std::size_t pinchedComponents = 0;
  std::size_t degenerateSegments = 0;
};

// A ring kept for the report/gallery: the ring itself plus what the chart said inside it.
struct IsoRingDefect
{
  IsoRing ring;
  IsoRingEvidence evidence;
};

// An unsupported break with the level it was measured on.
struct IsoLevelBreakHit
{
  double level = 0.0;
  IsoBreakHit hit{};
};

struct IsoAuditOptions
{
  std::size_t worstN = 5;
  double joinTolM = kRingJoinTolM;
};

struct IsoAuditReport
{
  std::size_t levels = 0;
  std::size_t segments = 0;
  std::size_t breaks = 0;
  std::size_t excused = 0;
  std::size_t unexcused = 0;
  double maxUnexcusedTurnDeg = 0.0;
  std::size_t closedLoops = 0;
  std::size_t unsupportedLoops = 0;
  std::size_t levelMarkLoops = 0;
  std::size_t loopsUnder100M = 0;
  std::size_t loopsUnder300M = 0;
  std::size_t loopsUnder1000M = 0;
  std::size_t unsupportedUnder100M = 0;
  std::size_t unsupportedUnder300M = 0;
  std::size_t unsupportedUnder1000M = 0;
  std::size_t openComponents = 0;
  std::size_t pinchedComponents = 0;
  std::size_t degenerateSegments = 0; // both endpoints inside one snap cell: contracted, never dropped
  std::vector<IsoLevelAudit> perLevel;
  // Ranked for the report: worst unexcused breaks by |turn| desc, worst unsupported rings by perimeter
  // asc (a 5.9 m loop is the ugliest), and the smallest closed loops whatever their support.
  std::vector<IsoLevelBreakHit> worstUnexcused;
  std::vector<IsoRingDefect> worstUnsupported;
  std::vector<IsoRingDefect> smallestLoops;
};

[[nodiscard]] IsoAuditReport auditProductIso(const IsoFileData &file, const SparseChart &chart, const Quantizer &quant,
                                             const IsoAuditOptions &opts = {});

} // namespace leadline
