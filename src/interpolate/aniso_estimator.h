#pragma once

#include <array>
#include <vector>

#include "dcel.h"
#include "geomorph/anisotropy.h"
#include "geomorph/slope.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Method for reconstructing depth inside face (choice of upscaling method; compared on C1-ruler 057).
enum class SurfaceMethod
{
  MlsC0,        // per-vertex MLS correction, barycentric blend — C0 (slope wrinkles)
  TangentBlend, // Σ λ_i (z_i + g_i·(q−p_i)) — blend of vertex tangent planes, gradient-consistent
  CloughTocher  // true C1 (reduced HCT, §9.4) — later
};

// Parameters of anisotropic interpolation (calibrated constants, see DECISIONS — stop-flag 030).
struct AnisoParams
{
  double aMax = 4.0; // max kernel stretch along structure at coherence=1
  int kRing = 2;     // neighborhood radius (hops on grid) for steering kernel
  // Kernel bandwidth multiplier over the mean incident edge length (117 flank finding: on a sparse
  // chart the mean edge ≈ feature width, so the quadratic's WINDOW-AVERAGE curvature smears the
  // trough onto the flanks; <1 localizes the fit). 1.0 = historical behavior.
  double hScale = 1.0;
  // Cell-declustered MLS weights (Journel 1983; GSLIB): divide each stencil node's weight by its
  // local multiplicity, so a dense contour chain counts as one curve, not its vertex count, and a
  // lone sounding keeps its vote. Off = historical behavior (123 investigation knob).
  bool declusterStencil = false;
  SurfaceMethod method = SurfaceMethod::MlsC0;
  bool tension = true; // tighten gradients against CT-ringing (063: user-controlled, fidelity↔ringing)
};

// Precomputation over grid: per-face gradients, per-vertex directions, incidence vertex→half-edges,
// per-vertex z-gradient (area-averaged over 1-ring, for TangentBlend/Clough-Tocher).
struct AnisoField
{
  std::vector<FaceSlope> grads;
  std::vector<DirectionField> dirs;
  std::vector<std::vector<int>> incident;   // incident[v] = half-edges with origin v
  std::vector<std::array<double, 2>> vgrad; // per-vertex (dz/dx, dz/dy) in grid-units
  std::vector<bool> wallNode;               // v incident to wall-edge: barrier for k-ring (054/§59)
  std::vector<bool> landNode;               // v with depth < 0 (backshore land behind the level-0
                                            // coastline): k-ring barrier like wallNode (130 — the MLS
                                            // stencil must not eat land across the coastline)
  // Optional per-vertex kernel bandwidth base (grid units; hScale still multiplies). Empty or <=0
  // entry -> default mean incident edge. Filled by callers that know the LOCAL feature scale
  // (117: e.g. distance to the nearest node of meaningfully different depth) — the sweep showed a
  // single global bandwidth does not transfer across charts (synthetic optimum lost on a fjord).
  std::vector<double> hLocal;
  AnisoParams params;
};

[[nodiscard]] AnisoField buildAnisoField(const TinField &tin, const Dcel &dcel, const AnisoParams &params = {});

// Nodes within k hops on grid from seeds, NOT crossing wall edges (steering kernel and
// quadratic fit support breaks at wall). Deterministic. Reused by curvature detector.
// blockWalls=true → wall nodes impassable (barrier): for DEPTH estimation stencil must not jump
// across break (054/§59). For curvature/membership barrier NOT needed (default false) — else false
// convexity at wall.
[[nodiscard]] std::vector<int> kRingNodes(const AnisoField &af, const Dcel &dcel, const std::array<int, 3> &seeds,
                                          int k, bool blockWalls = false);

// Steered depth estimation at point q (face contains it). At original vertex — its depth
// (hard-pin, originals-exact); else per-corner anisotropic-MLS corrections to naive P1, each
// clamped to its corner's K-RING depth range (NOT the face-corner span — stale doc fixed 117:
// the estimate may deepen past the face corners, but never past the deepest node within kRing
// hops), scaled by that corner's coherence, barycentrically blended.
[[nodiscard]] double anisoEstimateAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

// Introspection of ONE MlsC0 estimate (117: "why does a single geomorph point not land on the
// source relief?") — the same code path as anisoEstimateAt fills these fields when a trace is
// requested, so the numbers ARE the estimate, not a lookalike. Valid for the production default
// method MlsC0; TangentBlend/CloughTocher paths are not traced.
struct CornerTrace
{
  int vertex = -1;
  double coh = 0.0;    // coherence: scales the whole correction (0 -> corner contributes nothing)
  double h = 0.0;      // kernel bandwidth actually used, grid units (123: window-vs-feature scale)
  double baryW = 0.0;  // barycentric blend weight of this corner at q
  int ringNodes = 0;   // k-ring stencil size actually used
  double ringLo = 0.0; // clamp range: [min,max] depth over the k-ring nodes
  double ringHi = 0.0;
  bool haveMls = false;      // quadratic fit succeeded (enough non-degenerate nodes)
  double mlsRaw = 0.0;       // fit value BEFORE clamping
  double mlsClamped = 0.0;   // after clamping to [ringLo, ringHi]
  double contribution = 0.0; // baryW * coh * (mlsClamped - naive): what this corner adds, m
};

struct AnisoTrace
{
  double naive = 0.0;    // P1 baryDepth at q (the no-geomorph baseline)
  double estimate = 0.0; // == anisoEstimateAt(q) for MlsC0
  std::array<CornerTrace, 3> corner{};
};

[[nodiscard]] AnisoTrace anisoEstimateTrace(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face,
                                            Point q);

} // namespace leadline
