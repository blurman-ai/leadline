#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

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
