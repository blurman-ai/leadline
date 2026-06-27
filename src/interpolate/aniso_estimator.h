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
  AnisoParams params;
};

[[nodiscard]] AnisoField buildAnisoField(const TinField &tin, const Dcel &dcel, AnisoParams params = {});

// Nodes within k hops on grid from seeds, NOT crossing wall edges (steering kernel and
// quadratic fit support breaks at wall). Deterministic. Reused by curvature detector.
// blockWalls=true → wall nodes impassable (barrier): for DEPTH estimation stencil must not jump
// across break (054/§59). For curvature/membership barrier NOT needed (default false) — else false
// convexity at wall.
[[nodiscard]] std::vector<int> kRingNodes(const AnisoField &af, const Dcel &dcel, const std::array<int, 3> &seeds,
                                          int k, bool blockWalls = false);

// Steered depth estimation at point q (face contains it). At original vertex — its depth
// (hard-pin, originals-exact); else convex steered average over k-ring of original nodes,
// HARD-CLAMPED to [min,max] of corner depths (bracket preserved by construction).
[[nodiscard]] double anisoEstimateAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

} // namespace leadline
