#pragma once

#include <cstdint>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "tin_field.h"

namespace leadline
{

// Vertex provenance (#115): source chart vertices are Original (pinned forever — exact coordinates
// AND depths), refinement Steiner vertices are Inserted (free depth within the strip bracket).
enum class VertexOrigin : std::uint8_t
{
  Original,
  Inserted
};

// Parallel provenance vector for a mesh or CdtInput: index < originalNodeCount -> Original.
// Provenance is carried as a plain node COUNT because both the refined CdtInput and the rebuilt TIN
// keep the append-only node order (originals first, Steiner tail appended), so a single int answers
// "is this vertex a chart datum?" for viewer/diagnostic code (emitExtremaSoundings, strip tools).
[[nodiscard]] std::vector<VertexOrigin> vertexOrigins(int originalNodeCount, std::size_t total);

struct StripRelaxParams
{
  int originalNodeCount = 0; // vertices [0, count) are Original (pinned); the tail is Inserted
  int iterations = 24;       // synchronous Jacobi sweeps (15-30 per ticket)
  // Tether weight to the #146 prior, DECAYING with distance to the nearest charted sounding (the
  // ticket's distance-decaying option): alpha(v) = alphaNear + (1-alphaNear)*min(1, d/range) —
  // near a sounding the 1-ring laplace dominates (the pinned SOUNDG pulls), far away alpha -> 1 and
  // the #146 contour-profile prior is preserved untouched.
  double alphaNear = 0.30;
  double soundingRangeM = 0.0; // 0 -> max(0.65 x link, 0.5 x median sounding spacing), capped at 6 x link
  bool barrierLand = true;     // exclude depth<0 land neighbours across the level-0 coastline (130)
  // enc_breakthrough: intersect each Inserted vertex's clamp bracket with the containing DEPARE
  // [DRVAL1, DRVAL2] (depare_index.h) — charted data tightening the clamp; strip bracket wins on
  // contradiction. Once per vertex in the plan, applied every sweep.
  bool depareClamp = false;
};

struct StripRelaxStats
{
  int relaxed = 0;           // Inserted vertices updated by the relaxation
  int pinned = 0;            // Original vertices kept bit-exact
  int noBracket = 0;         // Inserted without an honest chart bracket: left at the #146 prior
  int bracketViolations = 0; // Inserted outside their bracket after the final clamp (target 0)
  int depareClamped = 0;     // vertices whose plan bracket was tightened by a DEPARE area
  int depareDisjoint = 0;    // DEPARE bracket disjoint from the strip bracket (strip kept)
  int iterations = 0;
  double maxPriorShift = 0.0; // max |z_final - z_prior| over Inserted (elastic displacement, m)
};

struct StripRelaxResult
{
  TinField tin;   // same topology as the input TIN, relaxed depths (no retriangulation)
  CdtInput input; // input with relaxed Steiner depths (originals bit-exact)
  StripRelaxStats stats;
};

// Sounding-aware elastic relaxation (#147; absorbs #115/#130/#136). Over the barrier-guarded TIN
// 1-ring (wall edges and depth<0 land behind the level-0 coastline are never crossed), Inserted
// vertices run a synchronous double-buffered (Jacobi) screened-Laplace relaxation: each sweep sets
// z = (1-alpha(v))*inverseDistanceLaplace + alpha(v)*z_prior (the #146 strip-profile height) with a
// per-vertex tether weight alpha(v) that decays with distance to the nearest charted sounding, then
// clamps strictly inside the vertex's chart bracket [L1, L2] (hormannAtDepth at the prior). Original
// chart vertices — contours AND soundings AND walls — are pinned: their depths are immutable, so a
// nearby interior SOUNDG pulls neighbouring Inserted depths toward the charted value through TIN
// edges while far-from-sounding regions keep #146's contour-bend recovery.
// Determinism: fixed vertex-index order, synchronous updates (no sequential in-place drift), no
// hash iteration; same input + flags -> byte-identical converged depths. tin must align with in by
// node index (as built by stripRefine / buildTinField).
[[nodiscard]] StripRelaxResult stripRelax(const TinField &tin, const CdtInput &in, const SparseChart &chart,
                                          const StripRelaxParams &params = {});

} // namespace leadline
