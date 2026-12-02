#pragma once

#include <cstddef>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "quantizer.h"
#include "tin_field.h"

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
  double allowR = 0.0;       // allowance decay radius, world m; 0 -> 2 x median contour link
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

// Source contour direction-change points (world metres + degrees), built once per chart.
class TurnField
{
public:
  void build(const SparseChart &chart, const Quantizer &quant, double cellM);

  [[nodiscard]] bool empty() const { return deg_.empty(); }

private:
  // One stitched polyline's direction changes (>= 2 deg) into the field.
  void appendPolylineTurns(const std::vector<Point> &poly, const Quantizer &quant);

public:
  // Sum of source turning (degrees) within radiusM of (wx, wy), each weighted by exp(-d/radius).
  [[nodiscard]] double sumWithinM(double wx, double wy, double radiusM) const;

private:
  std::vector<double> wx_;
  std::vector<double> wy_;
  std::vector<double> deg_;
  double cell_ = 1.0;
  std::vector<std::vector<std::size_t>> buckets_;
  std::vector<std::pair<std::int64_t, std::int64_t>> keys_;
};

// Full census: energy totals, per-level cards (chart ladder levels), worst edges. Deterministic
// (index-ordered traversal, map-keyed buckets); same inputs -> byte-identical results.
[[nodiscard]] KinkAuditResult kinkAudit(const TinField &tin, const Quantizer &quant, const SparseChart &chart,
                                        const KinkAuditParams &params = {});

} // namespace leadline
