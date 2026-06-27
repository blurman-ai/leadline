#pragma once

#include <array>

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Local form by sign of morphology. Sign comes from plan-curvature; form (elongated ↔ closed) comes from
// closure PROFILE around point: channel/ridge closes along one axis, open along other; pit/bank closed
// all around (Wood 1996). Profile sampled in kCorridorDirs FIXED directions — independent of orientation
// (on sparse data structure tensor axis flips, probe #103).
enum class Corridor
{
  Slope,   // |kc|≤τ or does not close along any axis → transient slope, no synthesis
  Channel, // kc<0, closed across, open along → channel (elongated trough)
  Pit,     // kc<0 and closed all around → pit/depression
  Ridge,   // kc>0, closed across, open along → ridge (elongated shoal)
  Bank     // kc>0 and closed all around → bank/shoal
};

// Number of closure-profile directions (full circle). Even — to split into opposite pairs.
constexpr int kCorridorDirs = 8;

// Calibrated classifier thresholds (DECISIONS, stop-flag 051).
struct CorridorParams
{
  double tau = 0.05;      // |kc| below → slope
  double probe = 1.5;     // probe distance = probe × mean face-edge length (adaptive scale)
  double closeFrac = 0.2; // pair of axes "closed" if both probes > closeFrac × strongest closure
  double roundness = 0.3; // pit/bank: ALL pairs closed AND min/max closure ≥ roundness (else elongated)
  int minPairsJudge = 2;  // < this many well-defined pairs (rest outside hull) → cannot judge, slope
  int minPairsClosed = 3; // "closed all around" requires at least this many closed pairs (of 4)
};

// Immutable view on mesh + anisotropy field — to avoid carrying three refs separately.
struct CorridorView
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
};

// Classify face at point q. Signed plan-curvature gives candidate (concave kc<0 / convex kc>0);
// closure profile in kCorridorDirs directions separates closed form (pit/bank) from elongated
// (channel/ridge) and from slope. Source: Wood 1996 (morphometric classification by local form),
// Peckham 2011 (consistent sign of isoline pair). See DECISIONS 051.
[[nodiscard]] Corridor classifyCorridor(const CorridorView &view, int face, Point q, const CorridorParams &params = {});

// Raw data behind label: signed curvature, center, probe distance and closure-drop in each of kCorridorDirs
// directions (NAN = direction outside convex hull). drop>0 — surface "closes" in that direction (shallows
// at kc<0 / deepens at kc>0). Exposed for probe #103 — judge by numbers, don't trust enum. Direction k at
// angle 2π·k/kCorridorDirs from X axis.
struct CorridorProbe
{
  double kc;   // plan-curvature at q
  double zc;   // center depth (baryDepth)
  double step; // probe distance (grid units)
  std::array<double, kCorridorDirs> drop;
  Corridor label;
};

// Same classification but returns measurements (single source of truth: classifyCorridor =
// classifyCorridorProbe(...).label).
[[nodiscard]] CorridorProbe classifyCorridorProbe(const CorridorView &view, int face, Point q,
                                                  const CorridorParams &params = {});

// Aggregates of closure profile — for decision and probe printing (single source, no logic duplication).
struct ClosureStats
{
  int nValid;       // directions inside hull
  int nPairs;       // opposite pairs both probes defined
  int nClosedPairs; // of which pairs closed both sides (> closeFrac × max)
  double minDrop;   // weakest drop among valid
  double maxDrop;   // strongest drop
  double aniso;     // minDrop/maxDrop (≈1 — closed all around, ≈0/<0 — elongated/open)
};

[[nodiscard]] ClosureStats closureStats(const CorridorProbe &p, double closeFrac = 0.2);

} // namespace leadline
