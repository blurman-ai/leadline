#pragma once

#include <array>
#include <vector>

#include "chart.h"
#include "geomorph/contour_graph.h"
#include "geomorph/segment_index.h"
#include "quantizer.h"

namespace leadline
{

// HSS-2003 shortest-distance contour profile (task 091). Method digest:
// docs/refs/HORMANN_2003_PROFILE_DIGEST.md (read from the full local PDF); verdict in ALGO_WIKI:
// ADOPT-AS-PRIOR between contours — the base surface where no sounding influence reaches — and
// NEVER a replacement for sounding anchoring (real-chart CV −16..−81% as a sounding-blind
// composite, measured 2026-07-11). LINEAR = eq. 2; C1 = eq. 4 (monotone rational Hermite of
// Gregory-Delbourgo) with contour slopes from eq. 5, closest-point interior assignment (the
// paper's Laplace refinement fixes C0 cracks at medial axes, not strip-interior accuracy). The
// monotone scheme keeps the estimate INSIDE the strip bracket by construction — no clamp needed.

// Chart isobaths stitched into lines and grouped by ladder rung (build once per chart). Each rung
// carries an R-tree over its segments (#150): rung distances and strip widths are queried per face
// per pass, and a linear segment scan on a 20k-vertex cell costs ~69 s.
struct LevelLines
{
  std::vector<double> levels; // ascending ladder
  std::vector<std::vector<ContourLine>> byLevel;
  std::vector<SegmentIndex> index; // per-level, over byLevel[i] segments (grid coordinates)

  // Nearest point on rung `i` (grid units); false when the rung has no geometry.
  [[nodiscard]] bool nearestOnRung(int i, const std::array<double, 2> &p, std::array<double, 2> &q) const;
};

// World distance (metres, at least 1e-3) from grid point `p` to the nearest point of ladder rung `i`,
// both snapped to the integer grid; false when the rung has no geometry. Feeds the strip-secant
// corridors of #227 (3x rung gap / this distance bounds a contour normal).
[[nodiscard]] bool rungDistanceM(const LevelLines &ll, int i, const std::array<double, 2> &p, const Quantizer &q,
                                 double &distanceM);

[[nodiscard]] LevelLines buildLevelLines(const SparseChart &chart);

struct HormannSample
{
  bool ok = false;  // strip bounded by two ladder rungs, both distances found
  double lin = 0.0; // eq. 2
  double c1 = 0.0;  // eq. 4 + eq. 5
  // Diagnostic inputs (what drives the estimate): the bracketing levels and the distances to them.
  double l1 = 0.0;
  double l2 = 0.0;
  double d1 = 0.0; // distance to the shallow (l1) contour
  double d2 = 0.0; // distance to the deep (l2) contour
};

// Profile sample at grid point p inside the strip [l1, l2]; both levels must be ladder rungs with
// stitched lines, else ok=false (datum/headroom strips are case-2/edge territory — mark, don't
// fabricate).
[[nodiscard]] HormannSample hormannAt(const LevelLines &ll, const std::array<double, 2> &p, double l1, double l2);

// Convenience: pick the strip from a reference depth (e.g. the P1 read at p) — the rung pair
// bracketing zRef; ok=false outside the ladder span.
[[nodiscard]] HormannSample hormannAtDepth(const LevelLines &ll, const std::array<double, 2> &p, double zRef);

// Lower rung of the ladder pair [i, i+1] that contains zRef; -1 outside the ladder span.
[[nodiscard]] int rungPairAt(const LevelLines &ll, double zRef);

// Profile height with the auto-C1 rule (shared by strip_refine / relax diagnostics):
// rational-Hermite C1 (eq. 4/5) where the caller wants C1 (interior strips — and anywhere when the
// caller forces C1); linear eq. 2 elsewhere (boundary/2-rung strips) — and everywhere with forceLin.
[[nodiscard]] double hormannPrior(const HormannSample &s, bool c1Wanted, bool forceLin);

} // namespace leadline
