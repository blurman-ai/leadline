#pragma once

#include <optional>
#include <utility>

#include "geomorph/wall_zdouble.h"
#include "stage4_mesh.h"

namespace leadline
{

// Self-diagnostics of surface quality (055): thin "needles" and CREASES on edges. Crease in geomorph
// surface on non-source (free) edge — artifact of per-face addition (wrinkle); on constrained/wall
// edge — legitimate discontinuity (wall/contour). Naive (P1) C0 → should have NO creases
// (check). Goal of future fix (per-vertex blending / flip): geomorphBadFolds -> 0.
struct SurfaceDiag
{
  int faces = 0;
  int slivers = 0;       // triangles with minimum angle < threshold
  int interiorEdges = 0; // interior edges (with twin)
  // Interior edges whose C0 fold was actually MEASURED (both faces non-sliver). On sliver-dominated
  // sparse meshes this collapses and fold counters go silently blind (117 finding: the 5 m quay
  // fault invisible on the base mesh) — report scope, not just counts.
  int measuredEdges = 0;
  int geomorphBadFolds = 0;          // geomorph jump > eps on free edge — ARTIFACT
  int geomorphOkFolds = 0;           // geomorph jump on constrained/wall edge — legitimate
  int wallFaultFolds = 0;            // of those, exactly on WALL edge (quay): side-dependent z-discontinuity (054)
  double worstWallJump = 0.0;        // m, max z-jump across wall edge — "wall height"
  int naiveBadFolds = 0;             // check: naive C0 → expect 0
  double worstGeomorphBadFold = 0.0; // m, max jump on free edge
  // C1-gauge (slope smoothness): dihedral angle between reconstructed surfaces of two
  // faces on FREE edge, degrees. *Folds measure only C0 (height step); this angle is
  // VISIBLE slope crease. Naive P1 is faceted baseline (NOT zero: P1 is C0, not C1). True C1
  // (Clough-Tocher) must lower geomorph-mean to small, not touch creases on wall/contour.
  double geomorphFreeDihedralMeanDeg = 0.0;
  double geomorphFreeDihedralWorstDeg = 0.0;
  double naiveFreeDihedralMeanDeg = 0.0; // faceted baseline for comparison
};

// minAngle — needle threshold (degrees); foldEps — crease threshold (m). Deterministic.
[[nodiscard]] SurfaceDiag surfaceDiagnostics(const Stage4Mesh &mesh, const WallField &wf, double minAngle,
                                             double foldEps);

// Dihedral angle {geomorph°, naive°} on INTERIOR edge h (one-sided gradients at edge midpoint,
// probe triangle pushed into face). nullopt on needle/degeneracy (finite difference unreliable).
// minAngle — needle threshold (deg); scale from mesh.quant. Per-edge raw for probe #103. Deterministic.
[[nodiscard]] std::optional<std::pair<double, double>> edgeDihedral(const Stage4Mesh &mesh, const WallField &wf, int h,
                                                                    double minAngle);

} // namespace leadline
