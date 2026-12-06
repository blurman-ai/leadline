#pragma once

#include "cdt_input.h"
#include "chart.h"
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
};

struct TensionSurfaceStats
{
  int originalNodes = 0;
  int freeNodes = 0;
  double medianEdgeM = 0.0;
  int pcgItersRun = 0;
  int bracketClamped = 0;
  int depareClamped = 0;
};

struct TensionSurfaceResult
{
  TinField tin;   // refined constrained TIN with tensioned-spline depths on free vertices
  CdtInput input; // original nodes/constraints untouched + appended free vertices/depths
  TensionSurfaceStats stats;
};

// Build a dense, regular constrained TIN over water and solve a tensioned biharmonic spline with
// exact Dirichlet boundary conditions at all original chart vertices (contours + SOUNDG).
// Deterministic; originals keep exact coordinates and depths; free vertices stay strictly in water
// and clamped within their strip [l1, l2] and DEPARE brackets.
[[nodiscard]] TensionSurfaceResult buildTensionSurface(const TinField &baseTin, const CdtInput &baseIn,
                                                       const SparseChart &chart,
                                                       const TensionSurfaceParams &params = {});

} // namespace leadline
