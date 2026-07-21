#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/hormann_profile.h"
#include "point.h"
#include "seabed.h"
#include "seabed_verif.h"
#include "validate/iso_eye.h"
#include "validate/lab_scene.h"

namespace leadline
{

// Per-node geomorphological category (backlog #131) — the ROW axis of the scoreboard, materializing
// BRIEF §7's "per region (channel/bank/slope/flat)" and extending it (thalweg/wall/pit/escarp/
// nearshore/land). Enum order = the printed table order. On the v2 fixture the label is ANALYTIC
// (categorizeV2Node reads the scene's own geometry); real charts plug a different categorizer into
// the same scoreboard through the NodeCategorizer seam (a later task).
enum class GeoCat : std::uint8_t
{
  Channel,     // dredged-cut 1V:3H side slopes
  Slope,       // regional background (Dean shelf + deep terrace) — the HSS home regime
  ThalwegAxis, // the flat-bed axis band (the held-out thalweg промер line)
  Wall,        // quay discontinuity apron (v1; n=0 on v2)
  Bank,        // Gaussian shoal, within 2.5σ
  Pit,         // Gaussian hole, within 2.5σ
  Escarpment,  // tanh shelf-break band
  Flat,        // horizontal dredged bed at projectDepth, off the axis band
  Nearshore,   // Dean sounding-free strip
  Land         // shoreward of the shoreline
};
constexpr int kGeoCatCount = 10;

// Human-readable tag for a category (CLI row label).
[[nodiscard]] const char *geoCatName(GeoCat c);

// Analytic category of a world point on the v2 verification scene. Priority chain (overlaps resolve
// "most local feature wins", as the analytic scene itself composes features): Land → Channel-family
// (exact cut-wins-max predicate, sub-split by axis offset into ThalwegAxis/Flat/Channel) → Bank →
// Pit → Escarpment → Nearshore → Slope. Band widths justified in scoreboard.cpp.
[[nodiscard]] GeoCat categorizeV2Node(const VerifSeabedParams &p, double x, double y);

// Analytic category on the v1 headline scene (SeabedParams): Wall apron → ThalwegAxis → Channel →
// Bank → Slope. Land/Nearshore/Pit/Escarpment/Flat have no v1 analog and report n=0.
[[nodiscard]] GeoCat categorizeV1Node(const SeabedParams &p, double x, double y);

// The scoreboard's working bundle (CLAUDE.md params>4 → struct): the lab scene plus its wall field
// and contour ladder (built once by the caller). `sc` is a reference and stays mutable through a
// const ScoreCtx BY DESIGN — the geo columns toggle sc.mesh.af.params.method (the case1_profile
// geoWith pattern); the audit saves and restores the entry method around the walk.
struct ScoreCtx
{
  LabScene &sc;
  const WallField &wf;
  const LevelLines &ll;
};

// Estimator columns of the scoreboard — the comparison axis within each category row.
enum class EstCol : std::uint8_t
{
  Naive,
  Mls,
  Tangent,
  Ct,
  Hss,
  Case1
};
constexpr int kEstColCount = 6;

// One estimator's depth at (face, q): Naive = baryDepth; Mls/Tangent/Ct = geomorphDepthAt with the
// matching SurfaceMethod toggled on sc.mesh.af (the caller restores the entry method); Hss/Case1 =
// zByRule. The geo columns MUTATE sc.mesh.af.params.method, so this is single-thread by construction.
[[nodiscard]] double estimatorValue(const ScoreCtx &ctx, EstCol est, int face, Point q);

// The category-source seam (#131): maps a world point to its GeoCat. v2/v1 analytic closures today;
// real charts plug a classifyAll+Case1Route factory here with zero change to the walk or printers.
using NodeCategorizer = std::function<GeoCat(double wx, double wy)>;

// One (category × estimator) cell — VALUES only; the caller forms err = value − truth and any
// verdict (canon #100: the instrument never prints "better/worse").
struct CatEstStat
{
  int n = 0;
  double sumAbs = 0.0;                     // Σ|est − truth|; the printer emits mean = sumAbs/n
  double worstAbs = 0.0;                   // max |est − truth| in the category
  double worstX = 0.0, worstY = 0.0;       // world coords of that worst node
  double worstTruth = 0.0, worstEst = 0.0; // caller forms the signed worst err = worstEst − worstTruth
  int bracketViol = 0;                     // nodes where !zInChartBracket(est) — the BRIEF §7 invariant
};

struct ScoreboardSpec
{
  int stride = 2;
  std::array<bool, kEstColCount> methods{}; // which estimator columns to fill (default none → caller fills)
  NodeCategorizer categorize;
};

// Row-major [category][estimator]. One deterministic truth-node walk; every in-hull node falls in
// exactly one category and updates each ENABLED estimator's cell there. Saves and restores the entry
// SurfaceMethod around the walk (the geo columns toggle it).
using ScoreboardGrid = std::array<std::array<CatEstStat, kEstColCount>, kGeoCatCount>;
[[nodiscard]] ScoreboardGrid scoreboardAudit(const ScoreCtx &ctx, const ScoreboardSpec &spec);

// Which reconstructed surface a smoothness family marches (the isobath-quality axis of the board).
enum class SurfFamily : std::uint8_t
{
  Naive,
  GeoMls,
  GeoTangent,
  GeoCt,
  Hss
};

struct FamilySpec
{
  SurfFamily family = SurfFamily::Naive;
  int k = 4; // sub-TIN barycentric lattice size (point_lab default); ignored for Naive
};

// The marchable surface of one family, built ONCE (Naive = the base TIN; geo/hss = a sampled sub-TIN
// over all faces). Toggles and restores the entry SurfaceMethod for the geo variants.
[[nodiscard]] TinField familySurface(const ScoreCtx &ctx, const FamilySpec &spec);

// isoStats over only the segments whose midpoint categorizes into cat. The categorizer here sees the
// segments' OWN coordinate space (grid units) — the CLI wraps a world categorizer with the quantizer.
[[nodiscard]] IsoStats isoStatsInCategory(const std::vector<Segment> &segs, double scale, GeoCat cat,
                                          const NodeCategorizer &categorize);

// Per-face category label (centroid → categorize, WORLD coords). The face subset behind the
// category dihedral (and the ready seam for face-restricted sampling).
[[nodiscard]] std::vector<GeoCat> faceCategories(const Stage4Mesh &mesh, const NodeCategorizer &categorize);

// Per-face cross-tab of the PRODUCTION classifier's label against an analytic category (#139 L2,
// author 2026-07-18 "убедись сначала, что ты правильно определяешь синтетический канал"): rows =
// BathyFeature (8, enum order), columns = GeoCat. The FACE CENTROID decides both labels, so the two
// always describe the same triangle. Counts only — the caller judges (canon #100). Deterministic.
using ClassifierConfusion = std::array<std::array<int, kGeoCatCount>, 8>;
[[nodiscard]] ClassifierConfusion classifierConfusion(const Stage4Mesh &mesh, const NodeCategorizer &categorize);

struct CatDihedral
{
  double geoMeanDeg = 0.0, geoWorstDeg = 0.0;
  double naiveMeanDeg = 0.0, naiveWorstDeg = 0.0;
  int edges = 0;     // free interior edges with BOTH faces in-category AND measurable
  int abstained = 0; // edgeDihedral nullopt (sliver-blind) — reported, not silently zero (#117 lesson)
};

// Free-edge dihedral over the edges whose BOTH faces are in cat, for the CURRENT SurfaceMethod on
// ctx.sc.mesh (the caller toggles for per-method rows); the naive pair comes free from edgeDihedral.
[[nodiscard]] CatDihedral categoryDihedral(const ScoreCtx &ctx, const std::vector<GeoCat> &faceCat, GeoCat cat);

// The live AnisoParams sweep axis (backlog #132, §2): the CLI's --sweep argument names one of
// these. kRing/decluster/tension truncate the swept double (kRing → int; decluster/tension →
// value != 0.0); aMax/hScale use it directly.
enum class SweepKnob : std::uint8_t
{
  AMax,
  KRing,
  HScale,
  Decluster,
  Tension
};

// Writes ONE field of params from a sweep value; the caller owns snapshot/restore (runSweep does).
void setSweepKnob(AnisoParams &params, SweepKnob knob, double value);

struct SweepSpec
{
  SweepKnob knob;
  std::vector<double> values; // one scoreboardAudit run per value, in this order
  ScoreboardSpec board;       // stride/methods/categorize — same shape as the errors block
};

struct SweepResult
{
  ScoreboardGrid baseline;              // scoreboardAudit at the ENTRY params (knob untouched)
  std::vector<ScoreboardGrid> perValue; // grid[i] = board run with the knob set to spec.values[i]
};

// Runs the baseline once at the entry AnisoField, then one scoreboardAudit per swept value with
// ONLY the named knob changed from entry params (a FULL AnisoField rebuild via buildAnisoField,
// not a params-only mutation — `tension` is baked into vgrad at construction and never re-read
// per query, so a params-only write would silently no-op it; the other knobs are read live and
// pay only the extra rebuild cost). Restores ctx.sc.mesh.af to the exact entry snapshot before
// returning — no knob, and no rebuilt field, leaks past this call.
[[nodiscard]] SweepResult runSweep(const ScoreCtx &ctx, const SweepSpec &spec);

// One (category × estimator) cell of a DELTA block — swept run minus baseline. VALUES only, same
// canon #100 rule as CatEstStat: the CLI forms no verdict here, the agent does in the task's §6.
struct CatEstDelta
{
  double dMean = 0.0;      // Δ mean|err| = sweptMean − baselineMean (0 when both n==0)
  double dWorst = 0.0;     // Δ worst|err| = swept.worstAbs − baseline.worstAbs
  bool worstMoved = false; // true iff the (x,y) of the worst node differs from the baseline's
  int dBracketViol = 0;    // Δ bracket violations
};
using DeltaGrid = std::array<std::array<CatEstDelta, kEstColCount>, kGeoCatCount>;

// Per (category × estimator) delta of swept vs baseline — pure subtraction, no I/O.
[[nodiscard]] DeltaGrid sweepDelta(const ScoreboardGrid &baseline, const ScoreboardGrid &swept);

} // namespace leadline
