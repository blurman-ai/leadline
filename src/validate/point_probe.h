#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/hormann_profile.h"
#include "point.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/geometry_snapshot.h"
#include "validate/iso_eye.h"

namespace leadline
{

// Point-insertion microscope (#122): insert ONE point with a chosen z-rule, score a local window
// against truth, report the same decision-time context the estimator itself used. Library core —
// tools/point_lab.cpp is a thin CLI over these functions (§4.2/§4.3 of backlog #122).

// Which z the inserted point takes — the microscope's experiment ladder (#122 §6): L1 = P1
// (production insertion today), L2 = Geo, L3 = Hss; Explicit is the escape hatch for tests/CLI
// --z <value>.
enum class ZRule : std::uint8_t
{
  P1,
  Geo,
  Hss,
  Explicit
};

// WHERE to insert: containing face + integer grid point. face<0 marks a rejected/invalid pick
// (outside hull, not strictly inside its face, or a production step that inserted nothing).
struct PointPick
{
  int face = -1;
  Point q;
};

// Everything one microscope step reads, bundled (CLAUDE.md: params > 4 → struct): the BEFORE mesh
// with its wall field and contour ladder, plus the held-out truth. All members must belong to the
// same scene; wf/ll are the caller's buildWallField/buildLevelLines over that same mesh.
struct ProbeEnv
{
  const Stage4Mesh &mesh;
  const WallField &wf;
  const LevelLines &ll;
  const TruthField &truth;
};

// z by rule at (face, q) on env.mesh (the BEFORE mesh): P1 = baryDepth (naive); Geo =
// geomorphDepthAt (production Stage-4 read, wall-aware); Hss = hormannAtDepth with zRef = naive,
// falling back to P1 when the profile refuses (the isobath_gate convention — see
// validate/iso_eye.cpp's subTinDepth); Explicit = explicitZ verbatim.
[[nodiscard]] double zByRule(const ProbeEnv &env, ZRule rule, int face, Point q, double explicitZ = 0.0);

// Locate the face containing world point (wx, wy). face<0 if outside the hull, not strictly
// inside its face (interpolate/refine.h's strictlyInsideFace), or the grid point duplicates an
// existing node — mirrors interpolate/refine.cpp's own centroid insertion-safety dedup.
[[nodiscard]] PointPick pickAtWorld(const Stage4Mesh &mesh, double wx, double wy);

// The production pick: runs the SAME code path as the real insertion (runUpscaleAudit with
// upscaleRefineParams() overridden to maxIterations=1) — not a lookalike. face<0 if that step
// inserted nothing.
[[nodiscard]] PointPick pickNextProduction(const Stage4Mesh &mesh);

// Decision-time context at (face, q), read on the BEFORE mesh (#115 vertex provenance is
// deliberately DEFERRED — backlog #122 §8: pollution only affects AFTER-reads, which
// scoreWindow's rmseGeo measures): the same anisoEstimateTrace the estimator itself computes,
// flat/wall-path flags, the HSS profile sample (zRef = naive), the face's P1 gradient, the mean
// hLocal (contour-correspondence spacing) over the face's 3 corners, and truth at the nearest
// dense-truth grid node.
struct ProbeContext
{
  AnisoTrace trace;
  bool flat = false;
  bool wallPath = false;
  HormannSample hss;
  std::array<double, 2> grad{0.0, 0.0}; // world (per-meter) gradient, not raw per-grid-unit
  double hLocalMean = 0.0;              // grid units; mean correspondence spacing, 0-sentinels skipped
  bool hLocalFromEstimator = false;     // false = af.hLocal empty, estimator used meanIncidentLen instead
  double zTruth = 0.0;
};

[[nodiscard]] ProbeContext probeContext(const ProbeEnv &env, int face, Point q);

// Local-window score: RMSE of the naive (P1) and geomorph surfaces against truth over the dense
// truth nodes inside the window (deterministic index-order walk), C0/dihedral wrinkle
// (validate/surface_diag.h's edgeDihedral) over free interior edges whose midpoint falls in the
// window, and mid-isobath stats at midLevel (N = naive TIN, G = k-subdivided geomorph sub-TIN,
// both via validate/iso_eye.h's isoStats, segments clipped to the window — commit 8). Window =
// square [centerQ ± sideGrid] (grid units, sideGrid = half-width).
struct LocalScore
{
  double rmseP1 = 0.0;
  double rmseGeo = 0.0;
  int n = 0;
  double dihedralMeanDeg = 0.0;
  double dihedralWorstDeg = 0.0;
  int badFolds = 0;
  int windowFreeEdges = 0; // free interior edges whose midpoint is in the window (dihedral candidates)
  int measuredEdges = 0;   // of those, ones edgeDihedral could measure (the rest are sliver-blind)
  IsoStats isoN;
  IsoStats isoG;
};

[[nodiscard]] LocalScore scoreWindow(const ProbeEnv &env, Point centerQ, double sideGrid, double midLevel, int k);

// Chart-rung pair bracketing z (same rung-pair search as upscale_lab's private chartBracket,
// WITHOUT its clamping — only the midpoint is wanted here, nothing gets clamped to it): the
// mid-isobath level scoreWindow marches for its N/G families. levels must be ascending
// (chartLevelsUnique's own contract).
[[nodiscard]] double midChartLevel(const std::vector<double> &levels, double z);

// One point insertion at an EXPLICIT pick: append (alignedChartInput(mesh) + one node at pick.q
// with z = zByRule(rule, ...)) -> rebuild via buildMeshFromCdtInput -> diffSnapshots against a
// window LocalityBox = pick.q ± sideGrid (grid units, half-width). inBracket mirrors
// interpolate/refine.cpp's inBracket predicate (z within the containing face's corner-depth
// span). The returned `after` mesh carries its OWN rebuilt AnisoField (buildMeshFromCdtInput
// always rebuilds it); the caller must build its own WallField via buildWallField(after.dcel,
// after.tin) — the after-GEO read is deliberately the (possibly stencil-polluted) production
// field on the rebuilt mesh, not specially cased away (backlog #122 §8).
struct InsertOutcome
{
  Stage4Mesh after;
  double zInserted = 0.0;
  bool inBracket = false;
  MeshDiff diff;
};

[[nodiscard]] InsertOutcome insertProbe(const ProbeEnv &env, const PointPick &pick, ZRule rule, double explicitZ,
                                        double sideGrid);

} // namespace leadline
