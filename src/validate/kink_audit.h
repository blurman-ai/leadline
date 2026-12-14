#pragma once

#include <cstddef>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "quantizer.h"
#include "tin_field.h"
#include "validate/iso_quality.h"

namespace leadline
{

// 2D edge-kink audit (elastic-kinks night, backlog/glm/elastic_kinks): across an interior FREE edge
// e = (A, B) shared by two faces with plan depth gradients g1, g2 (WORLD metres, per-axis quant),
// every isobath crossing e bends by theta(e) = angle(g1, g2), and the measure of depth levels
// crossing e is |z_B - z_A|. The audit prices that bending:
//   tau(e) = |z_B - z_A| * max(0, phi(e) - phi_allow(e)) / d_e,
//   phi(e) = 1 - (g1 . g2) / (|g1| |g2| + eps^2)   (~ theta^2/2, the quadratic bending term;
//   summing theta^2/ds over the crossings approximates the isobath bending energy int kappa^2 ds),
// with phi_allow(e) = (1-cos) units of an ALLOWANCE: a chart whose own isobaths turn nearby may
// carry kinks there — allowanceDeg(e) = min(90, allowA * sumDeg(turn(v) * exp(-d(v, e)/allowR)))
// over the STITCHED source-contour vertices v (raw chart segments are unchained).
// Flat faces carry zero tension by construction (a plateau is free); callers watching for the
// plateau escape should count flat faces separately. DDT family (Dyn, Levin & Rippa 1990) with a
// new cost function; sliver/thin-along-feature caveats follow Rippa 1992 (see GLOSSARY.md).
struct KinkAuditParams
{
  double eps = 1e-6;         // flat guard in gradient units (m per m)
  double allowA = 0.0;       // allowance scale: allowed degrees per unit of local source turn
  double allowR = 0.0;       // allowance decay radius override, world m; 0 -> the #199 derived near
  double cornerM = 100.0;    // kinks farther than this from a >= 45 deg source corner are unjustified
  std::size_t worstMax = 16; // worst edges kept in the result, sorted by tau desc
};

// Per-level isobath kink counts. An edge whose endpoint depths STRADDLE the level (half-open span
// [zlo, zhi): a vertex sitting exactly on the level counts once) is crossed by that isobath; its
// plan turn is phiDeg. u30/u45 = kinks beyond the corner distance; u45m = the subset crossing
// MID-EDGE (t in [0.2, 0.8]) — near-endpoint crossings blend through the vertex and understate the
// turn, so u45m is the population that becomes stitched polyline turns.
struct KinkLevelCard
{
  double level = 0.0;
  int crossed = 0;
  int k30 = 0;
  int k45 = 0;
  int u30 = 0;
  int u45 = 0;
  int u45m = 0;
  double maxTurnDeg = 0.0;
  double meanTurnDeg = 0.0;
};

struct KinkEdgeStat
{
  int u = -1;
  int v = -1;
  double tau = 0.0;
  double phiDeg = 0.0;
  double dzM = 0.0;
  double dM = 0.0;
  double cornerM = -1.0; // distance to the nearest charted sharp corner (world m; -1 = no corners)
};

struct KinkAuditResult
{
  double energy = 0.0;
  double maxTau = 0.0;
  int edges = 0;  // counted free interior edges
  int kinked = 0; // counted edges with tau > 0
  std::vector<KinkLevelCard> cards;
  std::vector<KinkEdgeStat> worst; // tau-desc, worstMax entries
};

// Source contour direction-change points (world metres + degrees), built once per chart. Each turn
// carries the derived reach into the strip an edge lives in (#199): the allowance decays with the
// chart's own density, read off by IsoBreakField, not with a chosen constant.
class TurnField
{
public:
  void build(const SparseChart &chart, const Quantizer &quant, double cellM);

  [[nodiscard]] bool empty() const { return deg_.empty(); }

  // Largest derived radius in the field; callers cap their search at 3x this (beyond that the
  // exponential contributes less than 5 %).
  [[nodiscard]] double maxRadiusM() const { return maxRadius_; }

  // The charted strip that holds depth `z` (invalid outside the ladder or on a single-rung chart).
  [[nodiscard]] IsoStrip stripForDepth(double z) const { return breaks_.bracketStrip(z); }

  // Sum of source turning (degrees) within capM of (wx, wy), each weighted exp(-d/R) with R the reach
  // of that source vertex into `strip`; an invalid strip falls back to each vertex's larger reach.
  // `overrideR` > 0 replaces the derived R (an explicit experiment).
  [[nodiscard]] double sumWithinStrip(double wx, double wy, const IsoStrip &strip, double capM,
                                      double overrideR = 0.0) const;

private:
  // One stitched polyline's direction changes (>= 2 deg) into the field; `rung` indexes the chart
  // ladder inside the break field (-1 when the level is unknown).
  void appendPolylineTurns(const std::vector<Point> &poly, const Quantizer &quant, int rung);

  // Ladder index of a chart level inside the break field (-1 when the field does not hold it).
  [[nodiscard]] int rungOfLevel(double level) const;

  // Append one source turn with its per-side derived reaches and its bucket key.
  void pushTurn(const WorldPoint2 &at, double turnDeg, int rung);

  // Weighted contribution of one bucket (the inner loop of sumWithinStrip).
  [[nodiscard]] double bucketSum(std::size_t bucket, const WorldPoint2 &q, const IsoStrip &strip, double capM,
                                 double overrideR) const;

  // exp(-d/R) for one field vertex: the R that belongs to `strip`, or the larger reach when there is
  // no strip; returns false when this vertex is not evidence for the strip.
  [[nodiscard]] bool vertexRadius(std::size_t idx, const IsoStrip &strip, double overrideR, double &radiusM) const;

private:
  IsoBreakField breaks_;   // rung ladder + near radii of the chart
  double fallbackR_ = 0.0; // 2 x median contour link: only for a level the ladder does not hold
  double maxRadius_ = 0.0;
  std::vector<double> wx_;
  std::vector<double> wy_;
  std::vector<double> deg_;
  std::vector<int> rung_;            // ladder index per turn vertex (-1 = level not in the ladder)
  std::vector<double> reachShallow_; // distance to the next shallower rung (world m)
  std::vector<double> reachDeep_;    // distance to the next deeper rung
  std::vector<double> reachMax_;     // max of the two, else the chart's median-link fallback
  double cell_ = 1.0;
  std::vector<std::vector<std::size_t>> buckets_;
  std::vector<std::pair<std::int64_t, std::int64_t>> keys_;
};

// Full census: energy totals, per-level cards (chart ladder levels), worst edges. Deterministic
// (index-ordered traversal, map-keyed buckets); same inputs -> byte-identical results.
[[nodiscard]] KinkAuditResult kinkAudit(const TinField &tin, const Quantizer &quant, const SparseChart &chart,
                                        const KinkAuditParams &params = {});

} // namespace leadline
