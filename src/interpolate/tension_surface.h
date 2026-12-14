#pragma once

#include <cstdint>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "interpolate/height_evidence.h"
#include "tin_field.h"

namespace leadline
{

// Parameters for the dense ODT TIN + tensioned continuous-curvature spline surface (Smith & Wessel
// 1990, Geophysics 55(3):293-305; Bobenko & Springborn 2007 cotangent Laplacian; Chen & Xu 2004 ODT).
struct TensionSurfaceParams
{
  double densityFactor = 2.0;  // target linear density multiplier over local source chart spacing
  double minSpacingM = 50.0;   // lower floor on free-vertex spacing (world m)
  double maxSpacingM = 350.0;  // upper cap on free-vertex spacing inside wide strips (world m)
  int maxFreeNodes = 40000;    // global cap on inserted free vertices (scales spacing up if exceeded)
  int odtIters = 3;            // ODT/Lloyd vertex-relocation passes on free vertices only
  int harmonicWarmIters = 150; // harmonic warm-start sweeps before biharmonic PCG
  int pcgIters = 250;          // preconditioned conjugate gradient iterations for tensioned spline
  double tensionScale = 2.5;   // dimensionless tension length L_t = tensionScale * medianEdgeM
  bool depareClamp = true;     // tighten free-vertex brackets by containing DEPARE [DRVAL1, DRVAL2]
  bool navierContours = true;  // P1: zero curvature (Delta z = 0) at constrained contour vertices
  // #195: release contour vertices where the chart's own P1 slope continues across the contour. Off =
  // every constrained vertex is a hinge (Stage-4 behaviour). On = a contour vertex loses the hinge when
  // some incident chart-contour edge has a near-C1 P1 gradient across it (world-unit gradients).
  bool contourKinkHinges = false;
  double contourHingeKinkRatio = 0.5; // release when |g1 - g2| <= ratio * max(|g1|, |g2|) across an edge
  int amleIters = 0;                  // P12 (opt-in): Oberman (2005) / Almansa et al. (2002) AMLE relaxation passes
  bool slopeAdaptiveFc = false;       // #195 H6 (opt-in): scale fcNormalWeight locally by original-TIN contour slope
  double crestTangent = 0.0;          // #195 H11 (opt-in): Hermite horizontal-tangent weight (dz/dr=0) on downslope side of shoal soundings
  double shoalContourLiftM = 0.0;     // DECISIONS 2026-12-13 (opt-in): lift isolated SOUNDG == enclosing DEPARE zmax shoalward (e.g. 0.1 m)
  double stressFairWeight = 0.0;      // #195 H12 (opt-in): IRLS L4 bending-stress reweighting of L^T M^-1 L on free vertices
  double ddtMinGain = 0.0;            // #195 W2.2 (opt-in): Dyn-Levin-Rippa (1990) ABN edge-flip min gain (0 = off)
  double curvOdtAlpha = 0.0;          // #195 W2.2 (opt-in): curvature-weighted ODT monitor density alpha (0 = off)
  double kinkSplitFrac = 0.0;         // #195 W2.2 (opt-in): two-pass kink-adaptive h-split budget fraction (0 = off)
  double strikeFairWeight = 0.0;      // #195 W2.3 (opt-in): Weickert (1998) implicit along-strike diffusion tau (0 = off)
  double depthPower = 1.0;            // P2: Dean (1991) explicit power w = z^p (overrides adaptiveDepthPower when != 1)
  bool adaptiveDepthPower = true;     // P10: estimate chart depthPower in [1.0, 1.7] from contour slope ratios
  double fcNormalWeight = 4.0;        // P1: Fritsch-Carlson (1980) monotone contour-normal penalty weight
  double closedContourWeight = 4.0;   // derivative continuation inside closed single-rung contour pockets
  double profileWarpWeight = 0.0;     // experimental #195 soft target for monotone positional strip-warp heights
  // #195 height contract: the depth-power estimate, the Fritsch-Carlson contour-slope penalty and the strip
  // clamp bracket read the original-chart TIN (barycentric P1 at free nodes), never scheduler proposal heights.
  // Proposal heights remain only the PCG initial guess and the explicit opt-in profile-warp soft target.
  bool referenceFromOriginals = true;
  double planCurvGain = -0.5; // P3 (-0.5 open coast) / P9 (+0.5 river bend): signed plan-curvature modulation
  double anisoGain = 1.0;     // P8: Merwade et al. (2006) along-contour-strike cotangent conductance boost
  double bankWeight = 0.0;    // P5 (opt-in): Wood (1996) / IHO S-4 shoal-biased bank dome guidance weight
  double thalwegWeight = 0.0; // P6+P7 (opt-in): Thibault & Gold (2000) / Prasad (1997) skeleton axis guidance
  // P6 corridor gate (opt-in, 0 = off): largest flat-corridor half-width (world m) that still earns the
  // thalweg axis boost / channel-pit lift. Wider corridors are treated as bay flats, not channels.
  double thalwegMaxCorridorM = 0.0;
};

struct TensionSurfaceStats
{
  int originalNodes = 0;
  int freeNodes = 0;
  double medianEdgeM = 0.0;
  double usedDepthPower = 1.0;
  int pcgItersRun = 0;
  int bracketClamped = 0;
  int depareClamped = 0;
  int wallNodes = 0;             // original nodes lying on wall constraints
  int coplanarFreeNodes = 0;     // final |z - zP1| <= 1 cm: resolution-only despite the solve
  int nonP1FreeNodes = 0;        // final heights measurably departing from coplanar P1
  int closedContourPockets = 0;  // closed single-rung pockets with consistent exterior-slope evidence
  int closedContourNodes = 0;    // free nodes receiving closed-contour derivative guidance
  int hingeReleasedVertices = 0; // #195 contour vertices released from the hinge by the kink criterion
  int shoalLiftedSoundings = 0;  // DECISIONS 2026-12-13: isolated SOUNDG == enclosing DEPARE zmax lifted shoalward
};

struct TensionSurfaceResult
{
  TinField tin;   // refined constrained TIN with tensioned-spline depths on free vertices
  CdtInput input; // original nodes/constraints untouched + appended free vertices/depths
  TensionSurfaceStats stats;
  std::vector<std::uint8_t> heightEvidence;
};

struct TensionOdtCache
{
  CdtInput input;
  ConstrainedTriangulation ct;
  TinField initTin;
  int originalNodes = 0;
  int freeNodes = 0;
  int wallNodes = 0;
  std::vector<std::uint8_t> heightEvidence; // optional source bits carried by a canonical topology cache
};

// Phase 1 of buildTensionSurface: seed water free vertices, run ODT relaxation, and build the
// constrained Delaunay triangulation. Independent of PDE/geomorphology knobs so interactive callers
// can cache it across parameter updates.
[[nodiscard]] TensionOdtCache prepareTensionMesh(const TinField &baseTin, const CdtInput &baseIn,
                                                 const SparseChart &chart, const TensionSurfaceParams &params = {});

// Phase 2 of buildTensionSurface: solve the tensioned biharmonic spline and clamp free vertices on
// a pre-built ODT/CDT mesh. Produces identical output to buildTensionSurface for the same params.
[[nodiscard]] TensionSurfaceResult solveTensionSurface(const TensionOdtCache &cache, const TinField &baseTin,
                                                       const SparseChart &chart,
                                                       const TensionSurfaceParams &params = {});

// Build a dense, regular constrained TIN over water and solve a tensioned biharmonic spline with
// exact Dirichlet boundary conditions at all original chart vertices (contours + SOUNDG).
// Deterministic; originals keep exact coordinates and depths; free vertices stay strictly in water
// and clamped within their strip [l1, l2] and DEPARE brackets.
[[nodiscard]] TensionSurfaceResult buildTensionSurface(const TinField &baseTin, const CdtInput &baseIn,
                                                       const SparseChart &chart,
                                                       const TensionSurfaceParams &params = {});

} // namespace leadline
