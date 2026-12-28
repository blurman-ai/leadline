#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "interpolate/height_evidence.h"
#include "tin_field.h"

namespace leadline
{

struct ChartForms;
class Quantizer;

// Parameters for the dense ODT TIN + tensioned continuous-curvature spline surface (Smith & Wessel
// 1990, Geophysics 55(3):293-305; Bobenko & Springborn 2007 cotangent Laplacian; Chen & Xu 2004 ODT).
struct TensionSurfaceParams
{
  double cellsPerSpacing = 6.0; // #288: cells of the even mesh to the local spacing of the soundings
  double formRefinement = 2.0;  // #288: how many times finer the cells are at the top of a bank and the bottom of a pit
  double densityFactor = 2.0;   // legacy density multiplier (kept for schema/API compatibility)
  double minSpacingM = 50.0;    // lower floor on free-vertex spacing (world m)
  double maxSpacingM = 350.0;   // upper cap on free-vertex spacing inside wide strips (world m)
  int maxFreeNodes = 0;         // cap on density vertices, 0: as many as the charted objects ask for (#288)
  int odtIters = 0;             // ODT passes on free vertices; after the refinement they only thin triangles (#288)
  int harmonicWarmIters = 150;  // harmonic warm-start sweeps before biharmonic PCG
  int pcgIters = 5000;          // preconditioned conjugate gradient iteration cap (#288: solve to tolerance)
  double tensionScale = 2.0;    // #288: tension length by the spacing of the soundings: it reaches past the next one
  bool depareClamp = true;      // tighten free-vertex brackets by containing DEPARE [DRVAL1, DRVAL2]
  bool navierContours = true;   // P1: zero curvature (Delta z = 0) at constrained contour vertices
  // #195: release contour vertices where the chart's own P1 slope continues across the contour. Off =
  // every constrained vertex is a hinge (Stage-4 behaviour). On = a contour vertex loses the hinge when
  // some incident chart-contour edge has a near-C1 P1 gradient across it (world-unit gradients).
  bool contourKinkHinges = false;
  double contourHingeKinkRatio = 0.5; // release when |g1 - g2| <= ratio * max(|g1|, |g2|) across an edge
  int amleIters = 0; // P12 (opt-in): Oberman (2005) / Almansa et al. (2002) AMLE relaxation passes after the solve
  double depthPower = 1.0;        // P2: Dean (1991) explicit power w = z^p (overrides adaptiveDepthPower when != 1)
  bool adaptiveDepthPower = true; // P10: estimate chart depthPower in [1.0, 1.7] from contour slope ratios
  double fcNormalWeight = 4.0;    // P1: Fritsch-Carlson (1980) monotone contour-normal penalty weight
  // #227 (opt-in): cap the Fritsch-Carlson contour-normal slope at 3x the strip secant of the strip the
  // neighbour feeds (rung spacing / strip width, Fritsch & Carlson 1980 sufficient monotone region).
  // Measured need: max-over-edge evidence exceeds a plain strip's secant by an order of magnitude at
  // steep-against-flat sites, and the Hermite profile then leaves the source strip (6.5-7 % of
  // vertex-strips on the tune charts; see backlog/glm/227/LEDGER.md).
  bool normalCorridorCap = false;
  double closedContourWeight = 4.0; // derivative continuation inside closed single-rung contour pockets
  // #227 (opt-in): for closed single-rung pockets with no interior chart evidence, replace the
  // derivative-continuation dome with a FLAT interior at the ring level. Chart reading: an empty
  // closed isobath supports a plateau at its level only -- a dome invents a crest/floor height the
  // chart does not show (and extra closed isobaths around it). Measured: 4-13 % of the tune charts'
  // rings <= 50 m are empty (backlog/glm/227/LEDGER.md).
  bool emptyPocketFlat = false;
  // #195 height contract: the depth-power estimate, the Fritsch-Carlson contour-slope penalty and the strip
  // clamp bracket read the original-chart TIN (barycentric P1 at free nodes), never scheduler proposal heights.
  // Proposal heights remain only the PCG initial guess.
  // Opt-in: it changes the canonical product solve, so the default flips only through #161.
  bool referenceFromOriginals = false;
  double planCurvGain = -0.5; // P3 (-0.5 open coast) / P9 (+0.5 river bend): signed plan-curvature modulation
  double anisoGain = 1.0;     // P8: Merwade et al. (2006) along-contour-strike cotangent conductance boost
  double bankWeight = 0.0;    // P5 (opt-in): Wood (1996) / IHO S-4 shoal-biased bank dome guidance weight
  // P6+P7 (#238, opt-in until the hold-out shape is not worse): conductance boost along the source-evidence
  // channel axes (geomorph/channel_axes) and the gate that keeps deep-bias pit lifts inside those channels.
  // Measured 2026-12-21: weight 0.5 improves sounding RMSE in channels by 1.5 % but creates spurious
  // hidden-rung fragments on US3EC08M/JP44MONC (wide corridors); see backlog/wip/238.
  double thalwegWeight = 0.0;
  // #258: put the bed of every channel between its walls (geomorph/channel_bed): a middle line of free nodes that no
  // edge from wall to wall can cross, pulled towards the depth that the channel's own soundings give it. Mesh-shape
  // field: it changes the prepared mesh.
  bool channelBeds = true;
  // #267: take out hollows and humps that hold no charted depth (interpolate/extremum_limiter).
  bool limitExtrema = true;
  // #288: the last stage: a slope at every vertex, so that a face is a cubic patch (interpolate/curved_tin).
  bool curvedFacets = true;
  int boundedProducts = 20000; // #280: products with the operator in one solve inside bounds, then it has failed
  // P6 corridor gate (opt-in, 0 = off): largest flat-corridor half-width (world m) that still earns the
  // thalweg axis boost / channel-pit lift. Wider corridors are treated as bay flats, not channels.
  double thalwegMaxCorridorM = 0.0;
  // #204 (opt-in, 0 = off): local tension length around a charted sounding whose own data patch is flat.
  // Within the sounding's own data spacing the harmonic term is boosted by up to this gain, so the surface
  // tends to the harmonic field there and cannot ring a closed fake isobath around the sounding (Smith &
  // Wessel 1990 tension length taken as a field; Ciarlet & Raviart 1973 maximum principle). A sounding on
  // a slope keeps the unchanged operator.
  double flatSoundingTension = 0.0;
  // #213 (opt-in): per-vertex biharmonic tension length L_t(x) = clamp(c * w(x), k_min * medianEdgeM,
  // k_max * medianEdgeM), where w(x) is the chart's local bracket-strip width at the vertex. The scalar
  // tensionScale keeps its meaning when this is off (the product default, #161).
  bool tensionScaleField = false;
  double tensionFieldC = 0.07; // c in L_t(x) = clamp(c * w(x), ...) when tensionScaleField is on
  // #212 (opt-in): bound each free node's departure from its original-chart TIN P1 height by half its own
  // chart bracket interval (the two contour rungs bracketing that P1 depth). Shape-preserving interpolation
  // (Fritsch & Carlson 1980) keeps a value inside its data bracket; this tightens the existing strip clamp
  // to the half-interval around P1 so a narrow chart-determined strip cannot be overshot by the spline.
  bool bracketDeviation = false;
};

struct TensionSurfaceStats
{
  int originalNodes = 0; // of the chart, numbered first
  int fixedNodes = 0;    // those and the vertices put on charted lines after them (#301)
  int freeNodes = 0;
  double curvedExtremaWorstM = 0.0; // #288 how far the worst of the next line stands out
  int curvedExtremaLeft = 0;        // #288 faces with a hollow or a hill of the patches that no round took out
  double medianEdgeM = 0.0;
  double usedDepthPower = 1.0;
  int pcgItersRun = 0;
  bool pcgHitCap = false; // #288: true when PCG stopped at pcgIters before reaching tolerance
  int bracketClamped = 0;
  int normalCorridorCapped = 0;    // #227 FC normal targets capped by the fed strip's secant corridor
  int bracketDeviationClamped = 0; // #212 free nodes clamped by the half-bracket deviation bound
  int depareClamped = 0;
  int extremumRounds = 0;            // #280 bounded solves after the first
  int extremaCutOnly = 0;            // #280 extrema that no solve took out
  int failedSolves = 0;              // #280 bounded solves without a sound answer: the last sound surface was kept
  int wallNodes = 0;                 // original nodes lying on wall constraints
  int coplanarFreeNodes = 0;         // final |z - zP1| <= 1 cm: resolution-only despite the solve
  int nonP1FreeNodes = 0;            // final heights measurably departing from coplanar P1
  int closedContourPockets = 0;      // closed single-rung pockets with consistent exterior-slope evidence
  int closedContourNodes = 0;        // free nodes receiving closed-contour derivative guidance
  int emptyPocketFlatNodes = 0;      // #227 guided nodes retargeted to the flat ring level
  int hingeReleasedVertices = 0;     // #195 contour vertices released from the hinge by the kink criterion
  int flatSoundingPins = 0;          // #204 soundings inside a flat patch of their own data (boosted)
  int flatSoundingSlopePins = 0;     // #204 soundings refused by the flat-patch gate (operator unchanged)
  int flatSoundingNodes = 0;         // #204 free nodes receiving the local tension boost
  int tensionFieldNodes = 0;         // #213 free nodes with a chart-bracketed local tension length
  int tensionFieldFallbackNodes = 0; // #213 free nodes outside the ladder keeping the scalar length
  double tensionFieldMinM = 0.0;
  double tensionFieldMedianM = 0.0;
  double tensionFieldMaxM = 0.0;
};

struct TensionSurfaceResult
{
  TinField tin;   // refined constrained TIN with tensioned-spline depths on free vertices
  CdtInput input; // original nodes/constraints untouched + appended free vertices/depths
  TensionSurfaceStats stats;
  std::vector<std::uint8_t> heightEvidence;
  std::vector<char> bedNode; // 1 for a vertex that came with the bed of a channel (#258); empty without beds
};

// Relative true residual of the tensioned-spline PCG (#204 diagnostic support). The ratio is defined only
// against a non-degenerate right-hand side: with `fcNormalWeight = 0` the solve has no harmonic/penalty RHS
// at all, so the printer used to report 1e+290 for a converged residual of 1e-10 because the denominator
// was clamped instead of being declared absent.
[[nodiscard]] std::optional<double> pcgRelativeResidual(double residualNorm, double rhsNorm);

struct TensionOdtCache
{
  CdtInput input;
  ConstrainedTriangulation ct;
  TinField initTin;
  // #258: soft depth of a free node on the bed of a channel, by node index; NaN or missing where there is none. Pulls
  // the solve like the closed-contour targets, never fixes a depth.
  std::vector<double> bedTarget;
  std::vector<double> bedMost;      // #262: deepest the soundings near that node allow; as long as bedTarget
  std::vector<char> bedMeshNode;    // geometry nodes on a bed line, including places with no depth target
  std::vector<double> nodeSpacingM; // #288 M1/M2/Step 4: local chart-object spacing D(x) per node (world m)
  int chartedConstraints = -1;      // constraints before bed edges: chart, restored isobaths and M3 splits
  int originalNodes = 0;            // of the chart, numbered first
  int fixedNodes = 0;               // those and the vertices put on charted lines after them (#301)
  int freeNodes = 0;
  int wallNodes = 0;
};

// Deterministic ODT/Lloyd relocation of free vertices only (indices >= origN); originals and constraints
// stay fixed. Each pass reads one shared triangulation and accepts a move only inside the vertex star kernel
// at an unoccupied grid point. Used by tension seeding and the #232 lab relocation test.
void odtRelocateFreeVertices(CdtInput &io, int origN, const Quantizer &q, int iters);

// One local ODT pass beside a channel bed. Chart nodes, hard-constraint vertices and bed nodes stay in place.
void odtRelocateBedAdjacentVertices(TensionOdtCache &cache, const Quantizer &q);

// Metres between soundings at every node of a mesh that begins with the nodes of the chart: the tension length is a
// multiple of it (#288).
[[nodiscard]] std::vector<double> soundingSpacingAt(const TinField &baseTin, const SparseChart &chart,
                                                    const CdtInput &mesh);

// The parameters prepareTensionMesh reads, as a cache key: two sets with the same key share a prepared mesh. PDE and
// geomorphology knobs are absent, so that moving one keeps the mesh.
[[nodiscard]] std::string tensionMeshKey(const TensionSurfaceParams &params);

// Phase 1 of buildTensionSurface: seed water free vertices, run ODT relaxation, and build the
// constrained Delaunay triangulation. Independent of PDE/geomorphology knobs so interactive callers
// can cache it across parameter updates. `forms` is the classification of this chart on `baseTin`.
[[nodiscard]] TensionOdtCache prepareTensionMesh(const TinField &baseTin, const CdtInput &baseIn,
                                                 const SparseChart &chart, const ChartForms &forms,
                                                 const TensionSurfaceParams &params = {});

// Phase 2 of buildTensionSurface: solve the tensioned biharmonic spline and clamp free vertices on
// a pre-built ODT/CDT mesh. Produces identical output to buildTensionSurface for the same params.
[[nodiscard]] TensionSurfaceResult solveTensionSurface(const TensionOdtCache &cache, const TinField &baseTin,
                                                       const SparseChart &chart, const ChartForms &forms,
                                                       const TensionSurfaceParams &params = {});

// Build a dense, regular constrained TIN over water and solve a tensioned biharmonic spline with
// exact Dirichlet boundary conditions at all original chart vertices (contours + SOUNDG).
// Deterministic; originals keep exact coordinates and depths; free vertices stay strictly in water
// and clamped within their strip [l1, l2] and DEPARE brackets.
[[nodiscard]] TensionSurfaceResult buildTensionSurface(const TinField &baseTin, const CdtInput &baseIn,
                                                       const SparseChart &chart, const ChartForms &forms,
                                                       const TensionSurfaceParams &params = {});

} // namespace leadline
