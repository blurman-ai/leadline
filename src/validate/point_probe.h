#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/hormann_profile.h"
#include "point.h"
#include "stage4_mesh.h"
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
// --z <value>. Case1 (#123) = the measured composite: HSS c1 where the strip is genuinely
// bounded, naive on domes (inside a closed bracketing-rung line), flats and wall paths.
enum class ZRule : std::uint8_t
{
  P1,
  Geo,
  Hss,
  Case1,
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
// validate/iso_eye.cpp's subTinDepth); Case1 = case1Route(...).z; Explicit = explicitZ verbatim.
[[nodiscard]] double zByRule(const ProbeEnv &env, ZRule rule, int face, Point q, double explicitZ = 0.0);

// #123 introspection of the Case1 decision at (face, q) — zByRule(Case1) IS this route's z.
// The HSS between-contour prior is used EXCEPT: flat/wall territory, the strip refuses
// (hssOk=false), or a cartographic sounding in q's k-ring pokes shallower than the prior
// (shoalAnchored: a shoal the two bounding contours cannot express — the wiki's "soundings stay
// first-class anchors"), where naive (which carries that sounding node) wins.
struct Case1Route
{
  bool flat = false;
  bool wall = false;
  bool hssOk = false;
  bool shoalAnchored = false;
  bool bridged = false; // face escapes its strip bracket (coarse-TIN shore->channel bridge triangle)
  int shoalNodes = 0;   // cartographic soundings in the k-ring shallower than the HSS prior
  double z = 0.0;
};
[[nodiscard]] Case1Route case1Route(const ProbeEnv &env, int face, Point q);

// #123 face-escapes-strip: HSS interpolates strictly BETWEEN the two bracketing rungs [l1,l2], so
// its premise holds only where the face itself lies within that strip. A coarse-TIN bridge triangle
// spanning the shore (0 m) to the dredged channel (12 m) has a corner far OUTSIDE [l1,l2] — HSS on
// it is garbage (the v2 channel-wall/mouth tail the field eye exposed). The Dean slope faces, by
// contrast, lie inside their strip (span <= one interval), so they keep HSS. Margin absorbs the
// contour-snap tolerance at a legitimate rung corner. `naive` selects the strip (the rung interval
// containing it) — case1Route passes the query point's P1 depth; a whole-face audit (#139 L0)
// passes the face centroid's. Exported for tools/bridge_audit.cpp: Case1Route::bridged already
// carries this AND-ed with hssOk, so it cannot count the topology defect where HSS refuses.
[[nodiscard]] bool faceEscapesStrip(const ProbeEnv &env, int face, double naive);

// Chart-interval depth envelope for a face (HANDOFF §2 binding contract): the ladder rungs
// enclosing [faceLo, faceHi]; falls back to the face span where the ladder does not reach.
[[nodiscard]] std::pair<double, double> chartIntervalBracket(const LevelLines &ll, double faceLo, double faceHi);

// Is z inside the chart-interval bracket of face (the ladder rungs enclosing its corner-depth span,
// HANDOFF §2)? The BRIEF §7 bracket invariant, tested per estimate. Exported from the file-local
// predicate insertProbe already used (#131) so the scoreboard counts bracket violations per estimator.
[[nodiscard]] bool zInChartBracket(const ProbeEnv &env, int face, double z);

// Shared deterministic truth-node walk (#131, extracted from fieldAudit's own loop): visit every
// in-hull truth node in index order with a warm locateFace hint, calling fn(face, gridPoint, i, j);
// stride skips nodes (clamped to >=1). The one primitive behind fieldAudit and geo_scoreboard — a
// third hand-rolled copy of this loop is exactly the archcheck --duplication defect (#110).
void forEachInHullTruthNode(const Stage4Mesh &mesh, const TruthField &truth, int stride,
                            const std::function<void(int face, Point q, int i, int j)> &fn);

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

// #123 full-field eye: the 22-point battery is a SAMPLE; this walks EVERY truth node (stride to
// keep it cheap) and buckets it by the Case1 route's OWN decision (0=hss, 1=shoal->naive, 2=flat,
// 3=wall) — so "does case1 beat naive where it routes to HSS, and is it worse NOWHERE" is answered
// over the whole field, not a chosen sample. worseThanNaive counts nodes where |case1-truth|
// exceeds |naive-truth| by more than a visible margin (the worst-case guard, memory
// worst-case-not-average). Deterministic index-order walk.
struct FieldAuditRow
{
  int n = 0;
  double sumAbsNaive = 0.0;
  double sumAbsGeo = 0.0;
  double sumAbsCase1 = 0.0;
  double maxAbsCase1 = 0.0;
  int worseThanNaive = 0;  // |case1-truth| - |naive-truth| > kFieldWorseMarginM
  double worstRegr = 0.0;  // max (|case1-truth| - |naive-truth|): the worst case1 REGRESSION vs naive
  double worstX = 0.0;     // world coords of that worst-regression node (locating the tail)
  double worstY = 0.0;     //
  double worstTruth = 0.0; //
  double worstNaive = 0.0; //
  double worstCase1 = 0.0; //
};

[[nodiscard]] std::array<FieldAuditRow, 4> fieldAudit(const ProbeEnv &env, int stride);

// #125 per-cell worst-vs-naive probe: partition the truth-field extent into cellsX*cellsY
// rectangles; in each cell find the truth-grid node where naive (P1) is MAXIMALLY wrong, then
// report every estimator's VALUE at that one node (not pre-differenced errors — canon #100, the
// caller forms err = value - truth and the verdict). An average over the whole field is dominated
// by easy terrain where naive cannot lose (memory worst-case-not-average); this answers "where
// naive is worst in each region, does geomorph recover it" instead.
struct CellWorst
{
  int col = 0, row = 0;    // cell indices (col in x, row in y)
  int n = 0;               // truth nodes seen in this cell (0 => cell all land/outside hull)
  double x = 0.0, y = 0.0; // world coords of the worst-naive node
  double truth = 0.0, naive = 0.0;
  double absNaiveErr = 0.0;                 // = |naive - truth|, the per-cell maximum
  double geo = 0.0, hss = 0.0, case1 = 0.0; // estimator VALUES at that node
};

// Row-major, size cellsX*cellsY (col varies fastest); a cell with n==0 is still emitted
// (absNaiveErr=0) so the grid is complete. Cell bounds come from the truth field's own extent
// (worldX(0)..worldX(nx-1), same in y); a node is assigned to its cell by
// clamp((coord-origin)/cellSize, 0, cells-1). Single index-ordered walk with a warm locateFace
// hint, the same shape fieldAudit uses.
[[nodiscard]] std::vector<CellWorst> worstVsNaivePerCell(const ProbeEnv &env, int cellsX, int cellsY);

} // namespace leadline
