#include "params/param_schema.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <type_traits>

#ifndef LEADLINE_GIT_DESCRIBE
#define LEADLINE_GIT_DESCRIBE "unknown"
#endif

namespace leadline::params
{
namespace
{

static_assert(std::is_standard_layout<DensifyParams>::value, "schema offsets require standard layout");
static_assert(std::is_standard_layout<SchedulerParams>::value, "schema offsets require standard layout");
static_assert(std::is_standard_layout<TensionSurfaceParams>::value, "schema offsets require standard layout");

// Defaults live in the parameter structs. Entries below add metadata and validation only; no default
// value is repeated, which is the single-source invariant of this module.
const std::vector<ParamSpec> kSchema = {
    {"interval", "--densify-interval", "", "m", "base depth step inserted between adjacent charted contour levels",
     "project:082", "", ParamType::Double, ParamGroup::Densify, offsetof(DensifyParams, interval), 1e-9, 1000.0, false,
     0.0, 0.0, 0.0, 0},
    {"maxDepth", "--densify-max-depth", "", "m", "deepest synthetic isobath level emitted by densify", "project:082",
     "", ParamType::Double, ParamGroup::Densify, offsetof(DensifyParams, maxDepth), 0.0, 12000.0, false, 0.0, 0.0, 0.0,
     0},
    {"denseEdgeM", "--densify-dense-edge", "", "m",
     "mean TIN edge length at or below which full-density levels are kept", "project:082", "", ParamType::Double,
     ParamGroup::Densify, offsetof(DensifyParams, denseEdgeM), 1e-9, 100000.0, false, 0.0, 0.0, 0.0, 0},
    {"sparseEdgeM", "--densify-sparse-edge", "", "m",
     "mean TIN edge length at or above which maximum level thinning applies", "project:082", "", ParamType::Double,
     ParamGroup::Densify, offsetof(DensifyParams, sparseEdgeM), 1e-9, 1000000.0, false, 0.0, 0.0, 0.0, 0},
    {"maxStride", "--densify-max-stride", "", "x", "largest whole-level stride used in density-adaptive thinning",
     "project:082", "", ParamType::Int, ParamGroup::Densify, offsetof(DensifyParams, maxStride), 1.0, 128.0, false, 0.0,
     0.0, 0.0, 0},
    {"adaptive", "--densify-adaptive", "", "bool",
     "thin whole isobath levels in proportion to local source-data density", "project:082", "", ParamType::Bool,
     ParamGroup::Densify, offsetof(DensifyParams, adaptive), 0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
    {"curvedSourceIsobaths", "--curved-source-isobaths", "", "bool",
     "EXPERIMENTAL: draw source isobaths as curves through their original vertices before the surface "
     "is built; suspect it first if an artefact appears near a source isobath",
     "project:231", "", ParamType::Bool, ParamGroup::Densify, offsetof(DensifyParams, curvedSourceIsobaths), 0.0, 1.0,
     false, 0.0, 0.0, 0.0, 0},
    {"c1ExactHaloDepth", "--c1-exact-halo", "", "rings",
     "EXPERIMENTAL #229: extend the P1 symbolic contour from exact-level TIN faces to one face-edge ring "
     "around them in the C1 contour; 0 keeps the frozen C1 behaviour",
     "project:229", "", ParamType::Int, ParamGroup::Densify, offsetof(DensifyParams, c1ExactHaloDepth), 0.0, 1.0, false,
     0.0, 0.0, 0.0, 0},

    {"budget", "--sched-budget", "", "vertices", "hard cap on insertion-scheduler vertices", "project:153", "",
     ParamType::Int, ParamGroup::Scheduler, offsetof(SchedulerParams, budget), 0.0, 10000000.0, false, 0.0, 0.0, 0.0,
     0},
    {"targetLinkFactor", "--sched-link", "", "x", "resolution-score target as a factor of the median contour link",
     "project:153", "", ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, targetLinkFactor), 0.0,
     100.0, false, 0.0, 0.0, 0.0, 0},
    {"targetWidthFactor", "--sched-width", "", "x", "resolution-score target as a factor of local strip width",
     "project:153", "", ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, targetWidthFactor), 0.0,
     10.0, false, 0.0, 0.0, 0.0, 0},
    {"spacingWidthFactor", "--sched-spacing-width", "", "x", "minimum insertion spacing as a factor of strip width",
     "project:153", "", ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, spacingWidthFactor), 0.0,
     10.0, false, 0.0, 0.0, 0.0, 0},
    {"spacingLinkFactor", "--sched-spacing-link", "", "x",
     "minimum insertion spacing as a factor of median contour link", "project:153", "", ParamType::Double,
     ParamGroup::Scheduler, offsetof(SchedulerParams, spacingLinkFactor), 0.0, 100.0, false, 0.0, 0.0, 0.0, 0},
    {"soundingGuardTheta", "--sched-guard", "", "x", "flat-ear veto threshold as a fraction of the local depth bracket",
     "project:153", "", ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, soundingGuardTheta), 0.0,
     10.0, false, 0.0, 0.0, 0.0, 0},
    {"localSourceScale", "--sched-local-scale", "", "bool",
     "EXPERIMENTAL #231: link terms use the source chart's local TIN spacing, not one median link", "project:231", "",
     ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, localSourceScale), 0.0, 1.0, false, 0.0, 0.0,
     0.0, 0},
    {"earsOnly", "--sched-ears-only", "", "bool", "run only the flat-ear evidence source", "project:153", "",
     ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, earsOnly), 0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
    {"coarseOnly", "--sched-coarse-only", "", "bool", "run only the coarse-face evidence source", "project:153", "",
     ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, coarseOnly), 0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
    {"profileSpanning", "--sched-profile", "", "bool", "use calibrated strip-profile heights for spanning insertions",
     "dean-1991", "", ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, profileSpanning), 0.0, 1.0,
     false, 0.0, 0.0, 0.0, 0},
    {"profileWarp", "--sched-profile-warp", "", "bool",
     "experimental positional monotone warp of strip-profile heights through local sounding evidence", "project:195",
     "", ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, profileWarp), 0.0, 1.0, false, 0.0, 0.0, 0.0,
     0},
    {"profileWarpRadiusFactor", "--sched-profile-warp-radius", "", "x",
     "positional warp support radius as a factor of max(strip width, 2x sounding spacing)", "project:195", "",
     ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, profileWarpRadiusFactor), 0.0, 10.0, false,
     0.0, 0.0, 0.0, 0},
    {"localRelax", "--sched-local-relax", "", "bool",
     "relax the touched neighbourhood after each insertion and choose the next candidate on that surface",
     "project:200", "", ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, localRelax), 0.0, 1.0, false,
     0.0, 0.0, 0.0, 0},
    {"localRelaxRadiusM", "--sched-local-relax-radius", "", "m",
     "relaxation length of the in-loop relaxation: neighbourhood radius in world metres", "project:200", "",
     ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, localRelaxRadiusM), 1.0, 100000.0, false, 0.0,
     0.0, 0.0, 0},
    {"localRelaxSweeps", "--sched-local-relax-sweeps", "", "sweeps",
     "relaxation iterations per insertion (Jacobi sweeps, or CG cap in biharmonic mode)", "project:200", "",
     ParamType::Int, ParamGroup::Scheduler, offsetof(SchedulerParams, localRelaxSweeps), 1.0, 100.0, false, 0.0, 0.0,
     0.0, 0},
    {"localRelaxTension", "--sched-local-relax-tension", "", "x",
     "damped biharmonic correction added to each in-loop relaxation sweep (0 = harmonic elastic only)", "project:203",
     "", ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, localRelaxTension), 0.0, 10.0, false, 0.0,
     0.0, 0.0, 0},
    {"localRelaxBiharmonic", "--sched-local-relax-biharmonic", "", "bool",
     "solve the local biharmonic ball system (active-set CG) instead of explicit Jacobi sweeps", "project:215", "",
     ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, localRelaxBiharmonic), 0.0, 1.0, false, 0.0, 0.0,
     0.0, 0},
    {"localRelaxChartBracket", "--sched-local-relax-chart-bracket", "", "bool",
     "widen the in-loop relaxation bracket to the chart rung interval bracketing the proposal height", "project:215",
     "", ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, localRelaxChartBracket), 0.0, 1.0, false,
     0.0, 0.0, 0.0, 0},
    {"localRelaxQp", "--sched-local-relax-qp", "", "bool",
     "cascadic k-ring Schwarz + cotangent M-matrix + L_t(x) + Fritsch-Carlson slope targets + PDAS local relaxer",
     "project:216", "", ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, localRelaxQp), 0.0, 1.0,
     false, 0.0, 0.0, 0.0, 0},
    {"postLoopHeightSolve", "--sched-post-loop-height", "", "bool",
     "EXPERIMENTAL #228: order-independent global tensioned-biharmonic QP height solve on the final mesh",
     "project:228", "", ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, postLoopHeightSolve), 0.0,
     1.0, false, 0.0, 0.0, 0.0, 0},
    {"needGain", "--sched-need-gain", "", "x",
     "rank a candidate by max(measured isobath defect, gain x the isobath length its face cannot resolve); "
     "0 keeps the defect-only order",
     "project:204", "", ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, needGain), 0.0, 1000.0,
     false, 0.0, 0.0, 0.0, 0},
    {"placementLaw", "--sched-placement-law", "", "mode",
     "EXPERIMENTAL #228: 0 centroid scheduler; 1 graded isotropic quality, 2 anisotropic along isobaths, 3 cavity "
     "overlap (shape-ranked); 4/5 same point choice with #161 height ranking; 6 height ranking with "
     "chart contour-skeleton medial-axis point; 7 hybrid cavity point guarded by centroid child-shape bounds; "
     "8 mode-7 point with centroid scheduler-admission parity; 9 mode-8 point also guarded by the local "
     "strip-profile height-sampling error of the split; 10 mode-0 centroid plus #232 forced vertex at "
     "exact-level sounding plateau corners; 11 mode-9 point only near a chart contour or sounding, "
     "centroid mid-strip; 12 mode-0 centroid plus #232 poll forced vertex on the chart-scale angle bisector "
     "of the above-side face at sharp exact-level plateau corners; 13 mode-11 near-source placement combined "
     "with the mode-12 forced plateau poll",
     "project:228", "", ParamType::Int, ParamGroup::Scheduler, offsetof(SchedulerParams, placementLaw), 0.0, 13.0,
     false, 0.0, 0.0, 0.0, 0},
    {"placementAngleDeg", "--sched-placement-angle", "", "deg",
     "EXPERIMENTAL #228: maximum triangle angle bound of the placement law metric", "project:228", "",
     ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, placementAngleDeg), 60.0, 179.0, false, 0.0,
     0.0, 0.0, 0},
    {"placementAspect", "--sched-placement-aspect", "", "x",
     "EXPERIMENTAL #228: law-2 target elongation along the isobath / across the strip", "project:228", "",
     ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, placementAspect), 1.0, 50.0, false, 0.0, 0.0,
     0.0, 0},
    {"placementGrade", "--sched-placement-grade", "", "x",
     "EXPERIMENTAL #228: target-size growth rate per world metre away from nearest contour or sounding", "project:228",
     "", ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, placementGrade), 0.0, 10.0, false, 0.0,
     0.0, 0.0, 0},
    {"slopeWeight", "--sched-slope-weight", "", "x",
     "EXPERIMENTAL #232: weight of the Fritsch-Carlson contour-normal slope penalty (default 2)", "project:232", "",
     ParamType::Double, ParamGroup::Scheduler, offsetof(SchedulerParams, slopeWeight), 0.0, 1000.0, false, 0.0, 0.0,
     0.0, 0},
    {"slopeTargetMode", "--sched-slope-target-mode", "", "mode",
     "EXPERIMENTAL #232: contour slope target magnitude rule: 0 steeper side (default), 1 harmonic, 2 shallow, "
     "3 arithmetic, 4 geometric",
     "project:232", "", ParamType::Int, ParamGroup::Scheduler, offsetof(SchedulerParams, slopeTargetMode), 0.0, 4.0,
     false, 0.0, 0.0, 0.0, 0},
    {"postLoopOdtIters", "--sched-post-loop-odt-iters", "", "passes",
     "EXPERIMENTAL #232: deterministic ODT relocation passes on free vertices after the loop; 0 keeps the default off",
     "project:232", "", ParamType::Int, ParamGroup::Scheduler, offsetof(SchedulerParams, postLoopOdtIters), 0.0, 10.0,
     false, 0.0, 0.0, 0.0, 0},
    {"correctionLoopMode", "--sched-correction-loop", "", "mode",
     "EXPERIMENTAL #232: 0 off; 1 base+final local DDT free-edge swaps; 2 swaps plus forced vertex at remaining "
     "constrained thin-fan sites (counted in the budget); 3 restricted base+final swaps (new-face angle floor with "
     "high-stress ABN exception); 4 swaps plus forced vertex at chart-TIN slice break sites with local-slice bracket",
     "project:232", "", ParamType::Int, ParamGroup::Scheduler, offsetof(SchedulerParams, correctionLoopMode), 0.0, 4.0,
     false, 0.0, 0.0, 0.0, 0},

    {"depthPower", "--tension-power", "", "x",
     "explicit exponent of the depth-power solve when adaptive estimation is off", "P2", "Primary geomorphology",
     ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, depthPower), 0.1, 4.0, true, 0.8, 2.0, 0.05,
     2},
    {"adaptiveDepthPower", "--tension-adaptive-power", "", "bool",
     "estimate the depth-power exponent from chart contour slopes", "P10", "Primary geomorphology", ParamType::Bool,
     ParamGroup::Tension, offsetof(TensionSurfaceParams, adaptiveDepthPower), 0.0, 1.0, true, 0.0, 1.0, 1.0, 0},
    {"fcNormalWeight", "--tension-fc-normal", "", "x", "Fritsch-Carlson monotone contour-normal penalty weight", "P1",
     "Primary geomorphology", ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, fcNormalWeight),
     0.0, 1000.0, true, 0.0, 8.0, 0.5, 1},
    {"slopeCorridorCap", "--sched-slope-corridor-cap", "", "bool",
     "cap the QP slope-target projection at 3x the fed strip's secant (Fritsch & Carlson 1980 monotone region)", "P1",
     "Primary geomorphology", ParamType::Bool, ParamGroup::Scheduler, offsetof(SchedulerParams, slopeCorridorCap), 0.0,
     1.0, false, 0.0, 0.0, 0.0, 0},
    {"normalCorridorCap", "--tension-corridor-cap", "", "bool",
     "cap the FC contour-normal slope at 3x the strip secant of the strip the neighbour feeds (Fritsch & Carlson "
     "1980 sufficient monotone region; guards steep-against-flat sites)",
     "P1", "Primary geomorphology", ParamType::Bool, ParamGroup::Tension,
     offsetof(TensionSurfaceParams, normalCorridorCap), 0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
    {"closedContourWeight", "--tension-closed-contour", "", "x",
     "derivative continuation inside closed single-rung contour pockets", "project:191", "Primary geomorphology",
     ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, closedContourWeight), 0.0, 1000.0, true,
     0.0, 8.0, 0.5, 1},
    {"emptyPocketFlat", "--tension-empty-pocket-flat", "", "bool",
     "closed single-rung pockets with no interior evidence read as a plateau at the ring level instead of a "
     "continued dome (no invented crest/floor height)",
     "P1", "Primary geomorphology", ParamType::Bool, ParamGroup::Tension,
     offsetof(TensionSurfaceParams, emptyPocketFlat), 0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
    {"referenceFromOriginals", "--tension-ref-originals", "", "bool",
     "depth power, contour-slope penalty and clamp bracket read original-TIN P1, not scheduler proposal heights",
     "project:195", "", ParamType::Bool, ParamGroup::Tension, offsetof(TensionSurfaceParams, referenceFromOriginals),
     0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
    {"navierContours", "--tension-navier-contours", "", "bool", "zero normal curvature at constrained contour vertices",
     "P1", "Primary geomorphology", ParamType::Bool, ParamGroup::Tension,
     offsetof(TensionSurfaceParams, navierContours), 0.0, 1.0, true, 0.0, 1.0, 1.0, 0},
    {"contourKinkHinges", "--tension-contour-kink-hinges", "", "bool",
     "keep contour hinges only where the original-TIN P1 kink across a contour edge is sharp (#195)", "project:195", "",
     ParamType::Bool, ParamGroup::Tension, offsetof(TensionSurfaceParams, contourKinkHinges), 0.0, 1.0, false, 0.0, 0.0,
     0.0, 0},
    {"contourHingeKinkRatio", "--tension-contour-kink-ratio", "", "x",
     "release a contour vertex when |g1-g2| <= ratio * max(|g1|,|g2|) holds across some incident contour edge (#195)",
     "project:195", "", ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, contourHingeKinkRatio),
     0.0, 10.0, false, 0.0, 1.0, 0.05, 2},
    {"anisoGain", "--tension-aniso", "", "x", "along-contour-strike cotangent conductance boost", "P8",
     "Primary geomorphology", ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, anisoGain), 0.0,
     100.0, true, 0.0, 3.0, 0.25, 2},
    {"planCurvGain", "--tension-curv-gain", "", "x", "signed plan-curvature modulation of the tensioned surface",
     "P3/P9", "Primary geomorphology", ParamType::Double, ParamGroup::Tension,
     offsetof(TensionSurfaceParams, planCurvGain), -10.0, 10.0, true, -1.0, 1.0, 0.1, 1},
    {"tensionScale", "--tension-scale", "", "x", "tension length as a factor of the median mesh edge",
     "smith-wessel-1990", "Primary geomorphology", ParamType::Double, ParamGroup::Tension,
     offsetof(TensionSurfaceParams, tensionScale), 0.01, 100.0, true, 0.5, 10.0, 0.5, 1},
    {"bankWeight", "--tension-bank", "", "x", "shoal-biased bank dome guidance weight", "P5", "Optional geomorphology",
     ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, bankWeight), 0.0, 100.0, true, 0.0, 2.0,
     0.1, 1},
    {"thalwegWeight", "--tension-thalweg", "", "x", "channel-axis guidance weight (#238 source-evidence axes)", "P6+P7",
     "Optional geomorphology", ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, thalwegWeight),
     0.0, 100.0, true, 0.0, 2.0, 0.1, 1},

    {"densityFactor", "--tension-density", "", "x", "target free-vertex density multiplier over local source spacing",
     "project:158", "", ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, densityFactor), 0.0,
     32.0, false, 0.0, 0.0, 0.0, 0},
    {"minSpacingM", "--tension-min-spacing", "", "m", "lower floor on free-vertex spacing", "project:158", "",
     ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, minSpacingM), 0.0, 1000000.0, false, 0.0,
     0.0, 0.0, 0},
    {"maxSpacingM", "--tension-max-spacing", "", "m", "upper cap on free-vertex spacing in wide strips", "project:158",
     "", ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, maxSpacingM), 0.0, 1000000.0, false,
     0.0, 0.0, 0.0, 0},
    {"maxFreeNodes", "--tension-max-free", "", "vertices", "global cap on inserted free vertices", "project:158", "",
     ParamType::Int, ParamGroup::Tension, offsetof(TensionSurfaceParams, maxFreeNodes), 0.0, 10000000.0, false, 0.0,
     0.0, 0.0, 0},
    {"odtIters", "--tension-odt", "", "sweeps", "ODT/Lloyd relocation passes on free vertices", "project:158", "",
     ParamType::Int, ParamGroup::Tension, offsetof(TensionSurfaceParams, odtIters), 0.0, 1000.0, false, 0.0, 0.0, 0.0,
     0},
    {"harmonicWarmIters", "--tension-warm", "", "sweeps", "harmonic warm-start sweeps before the biharmonic solve",
     "smith-wessel-1990", "", ParamType::Int, ParamGroup::Tension, offsetof(TensionSurfaceParams, harmonicWarmIters),
     0.0, 1000000.0, false, 0.0, 0.0, 0.0, 0},
    {"pcgIters", "--tension-pcg", "", "iterations", "preconditioned conjugate-gradient iteration cap",
     "smith-wessel-1990", "", ParamType::Int, ParamGroup::Tension, offsetof(TensionSurfaceParams, pcgIters), 0.0,
     1000000.0, false, 0.0, 0.0, 0.0, 0},
    {"depareClamp", "--tension-depare-clamp", "--tension-no-depare", "bool",
     "tighten inserted depths by containing DEPARE brackets", "iho-s57", "", ParamType::Bool, ParamGroup::Tension,
     offsetof(TensionSurfaceParams, depareClamp), 0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
    {"amleIters", "--tension-amle", "", "sweeps", "opt-in absolutely minimizing Lipschitz extension relaxation passes",
     "oberman-2005", "", ParamType::Int, ParamGroup::Tension, offsetof(TensionSurfaceParams, amleIters), 0.0, 100000.0,
     false, 0.0, 0.0, 0.0, 0},
    {"thalwegMaxCorridorM", "--tension-thalweg-max-width", "", "m",
     "largest flat-corridor width receiving thalweg guidance", "thibault-gold-2000", "", ParamType::Double,
     ParamGroup::Tension, offsetof(TensionSurfaceParams, thalwegMaxCorridorM), 0.0, 1000000.0, false, 0.0, 0.0, 0.0, 0},
    {"flatSoundingTension", "--tension-flat-sounding-tension", "", "x",
     "local tension boost around a sounding whose own data patch is flat (harmonises the surface there)",
     "smith-wessel-1990", "", ParamType::Double, ParamGroup::Tension,
     offsetof(TensionSurfaceParams, flatSoundingTension), 0.0, 1000.0, false, 0.0, 0.0, 0.0, 0},
    {"tensionScaleField", "--tension-scale-field", "", "bool",
     "per-vertex tension length from the chart's local bracket-strip width instead of the global scalar", "project:213",
     "", ParamType::Bool, ParamGroup::Tension, offsetof(TensionSurfaceParams, tensionScaleField), 0.0, 1.0, false, 0.0,
     0.0, 0.0, 0},
    {"tensionFieldC", "--tension-field-c", "", "x",
     "field coefficient c in L_t(x)=clamp(c*w(x), k_min*medianEdgeM, k_max*medianEdgeM)", "project:213", "",
     ParamType::Double, ParamGroup::Tension, offsetof(TensionSurfaceParams, tensionFieldC), 0.0, 100.0, false, 0.0, 0.0,
     0.0, 0},
    {"bracketDeviation", "--tension-bracket-deviation", "", "bool",
     "bound each free node within half its chart bracket interval of the original-TIN P1 height",
     "fritsch-carlson-1980", "", ParamType::Bool, ParamGroup::Tension, offsetof(TensionSurfaceParams, bracketDeviation),
     0.0, 1.0, false, 0.0, 0.0, 0.0, 0},
};

void *groupBase(SurfaceParams &params, ParamGroup group)
{
  switch (group)
  {
  case ParamGroup::Densify:
    return &params.densify;
  case ParamGroup::Scheduler:
    return &params.scheduler;
  case ParamGroup::Tension:
    return &params.tension;
  }
  return nullptr;
}

const void *defaultGroupBase(ParamGroup group)
{
  static const DensifyParams densify;
  static const SchedulerParams scheduler;
  static const TensionSurfaceParams tension;
  switch (group)
  {
  case ParamGroup::Densify:
    return &densify;
  case ParamGroup::Scheduler:
    return &scheduler;
  case ParamGroup::Tension:
    return &tension;
  }
  return nullptr;
}

const char *byteAt(const void *base, const ParamSpec &spec) { return static_cast<const char *>(base) + spec.offset; }

bool readBool(const void *base, const ParamSpec &spec);

template <typename T> T readPOD(const void *base, const ParamSpec &spec)
{
  T value{};
  std::memcpy(&value, byteAt(base, spec), sizeof(T));
  return value;
}

double readNumber(const void *base, const ParamSpec &spec)
{
  if (spec.type == ParamType::Double)
    return readPOD<double>(base, spec);
  if (spec.type == ParamType::Int)
    return static_cast<double>(readPOD<int>(base, spec));
  return readBool(base, spec) ? 1.0 : 0.0;
}

bool readBool(const void *base, const ParamSpec &spec) { return readPOD<bool>(base, spec); }

bool inRange(double value, const ParamSpec &spec)
{
  return std::isfinite(value) && value >= spec.minValue && value <= spec.maxValue;
}

template <typename T> void writePOD(void *base, const ParamSpec &spec, const T &value)
{
  std::memcpy(static_cast<char *>(base) + spec.offset, &value, sizeof(T));
}

void writeNumber(void *base, const ParamSpec &spec, double value)
{
  if (spec.type == ParamType::Double)
    writePOD(base, spec, value);
  else
    writePOD(base, spec, static_cast<int>(value));
}

void writeBool(void *base, const ParamSpec &spec, bool value) { writePOD(base, spec, value); }

std::string keyOf(const ParamSpec &spec) { return std::string(spec.key); }

bool parseDoubleStrict(std::string_view text, double &out)
{
  const std::string copy(text);
  char *end = nullptr;
  errno = 0;
  out = std::strtod(copy.c_str(), &end);
  return end != copy.c_str() && *end == '\0' && errno != ERANGE && std::isfinite(out);
}

bool parseIntStrict(std::string_view text, double &out)
{
  const std::string copy(text);
  char *end = nullptr;
  errno = 0;
  const long long value = std::strtoll(copy.c_str(), &end, 10);
  out = static_cast<double>(value);
  return end != copy.c_str() && *end == '\0' && errno != ERANGE;
}

std::string rangeError(const ParamSpec &spec, double value)
{
  std::ostringstream out;
  out << spec.key << " value " << value << " outside [" << spec.minValue << ',' << spec.maxValue << ']';
  return out.str();
}

bool applyNumber(void *base, const ParamSpec &spec, double value, std::string &error)
{
  if (!inRange(value, spec))
  {
    error = rangeError(spec, value);
    return false;
  }
  if (spec.type == ParamType::Int && std::floor(value) != value)
  {
    error = keyOf(spec) + " requires an integer";
    return false;
  }
  writeNumber(base, spec, value);
  return true;
}

bool applyNumberText(void *base, const ParamSpec &spec, std::string_view text, std::string &error)
{
  double value = 0.0;
  const bool parsed = spec.type == ParamType::Int ? parseIntStrict(text, value) : parseDoubleStrict(text, value);
  if (!parsed)
  {
    error = keyOf(spec) + " has malformed numeric value: " + std::string(text);
    return false;
  }
  return applyNumber(base, spec, value, error);
}

std::string canonicalDouble(double value)
{
  if (value == 0.0)
    value = 0.0;
  std::ostringstream out;
  out << std::setprecision(17) << value;
  return out.str();
}

void writeEscaped(std::ostream &out, std::string_view text)
{
  out << '"';
  for (const char c : text)
  {
    if (c == '"' || c == '\\')
      out << '\\' << c;
    else if (c == '\n')
      out << "\\n";
    else if (c == '\r')
      out << "\\r";
    else if (c == '\t')
      out << "\\t";
    else
      out << c;
  }
  out << '"';
}

std::vector<const ParamSpec *> sortedGroup(ParamGroup group)
{
  std::vector<const ParamSpec *> out;
  for (const ParamSpec &spec : schema())
  {
    if (spec.group == group)
      out.push_back(&spec);
  }
  std::sort(out.begin(), out.end(), [](const ParamSpec *a, const ParamSpec *b) { return a->key < b->key; });
  return out;
}

void writeCanonicalScalar(std::ostream &out, const void *base, const ParamSpec &spec)
{
  if (spec.type == ParamType::Bool)
    out << (readBool(base, spec) ? "true" : "false");
  else if (spec.type == ParamType::Int)
    out << static_cast<int>(readNumber(base, spec));
  else
    out << canonicalDouble(readNumber(base, spec));
}

std::string canonicalGroupJson(ParamGroup group, const void *base)
{
  std::ostringstream out;
  out << '{';
  const std::vector<const ParamSpec *> specs = sortedGroup(group);
  for (std::size_t i = 0; i < specs.size(); ++i)
  {
    out << (i ? "," : "");
    writeEscaped(out, specs[i]->key);
    out << ':';
    writeCanonicalScalar(out, base, *specs[i]);
  }
  out << '}';
  return out.str();
}

class JsonParser
{
public:
  explicit JsonParser(std::string_view text) : text_(text) {}

  JsonValue parse()
  {
    JsonValue value = parseValue();
    skipWs();
    if (pos_ != text_.size())
      fail("trailing characters");
    return value;
  }

private:
  std::string_view text_;
  std::size_t pos_ = 0;

  void skipWs()
  {
    while (pos_ < text_.size() &&
           (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\r' || text_[pos_] == '\n'))
      ++pos_;
  }

  [[noreturn]] void fail(const std::string &what) const
  {
    throw std::invalid_argument("json parse error at byte " + std::to_string(pos_) + ": " + what);
  }

  char take()
  {
    if (pos_ >= text_.size())
      fail("unexpected end");
    return text_[pos_++];
  }

  void expect(char c)
  {
    if (take() != c)
      fail(std::string("expected '") + c + "'");
  }

  JsonValue parseValue()
  {
    skipWs();
    const char c = take();
    if (c == '{')
      return parseObject();
    if (c == '[')
      return parseArray();
    if (c == '"')
      return parseStringValue();
    if (c == 't' || c == 'f')
      return parseBool(c);
    if (c == 'n')
      return parseNull();
    --pos_;
    return parseNumber();
  }

  JsonValue parseBool(char first)
  {
    const std::string word = first == 't' ? "true" : "false";
    for (std::size_t i = 1; i < word.size(); ++i)
    {
      if (take() != word[i])
        fail("bad boolean literal");
    }
    JsonValue v;
    v.kind = JsonKind::Bool;
    v.boolean = first == 't';
    return v;
  }

  JsonValue parseNull()
  {
    for (const char c : std::string("ull"))
    {
      if (take() != c)
        fail("bad null literal");
    }
    return JsonValue{};
  }

  JsonValue parseNumber()
  {
    const std::size_t start = pos_;
    if (pos_ < text_.size() && text_[pos_] == '-')
      ++pos_;
    consumeDigits();
    if (pos_ < text_.size() && text_[pos_] == '.')
    {
      ++pos_;
      consumeDigits();
    }
    consumeExponent();
    double value = 0.0;
    if (!parseDoubleStrict(text_.substr(start, pos_ - start), value))
      fail("bad number");
    JsonValue v;
    v.kind = JsonKind::Number;
    v.number = value;
    return v;
  }

  void consumeDigits()
  {
    const std::size_t start = pos_;
    while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9')
      ++pos_;
    if (pos_ == start)
      fail("expected digit");
  }

  void consumeExponent()
  {
    if (pos_ >= text_.size() || (text_[pos_] != 'e' && text_[pos_] != 'E'))
      return;
    ++pos_;
    if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-'))
      ++pos_;
    consumeDigits();
  }

  JsonValue parseObject()
  {
    JsonValue v;
    v.kind = JsonKind::Object;
    skipWs();
    if (pos_ < text_.size() && text_[pos_] == '}')
    {
      ++pos_;
      return v;
    }
    while (true)
    {
      skipWs();
      expect('"');
      const std::string key = parseStringBody();
      skipWs();
      expect(':');
      v.object.emplace(key, parseValue());
      skipWs();
      const char c = take();
      if (c == '}')
        return v;
      if (c != ',')
        fail("expected ',' or '}'");
    }
  }

  JsonValue parseArray()
  {
    JsonValue v;
    v.kind = JsonKind::Array;
    skipWs();
    if (pos_ < text_.size() && text_[pos_] == ']')
    {
      ++pos_;
      return v;
    }
    while (true)
    {
      v.array.push_back(parseValue());
      skipWs();
      const char c = take();
      if (c == ']')
        return v;
      if (c != ',')
        fail("expected ',' or ']'");
    }
  }

  JsonValue parseStringValue()
  {
    JsonValue v;
    v.kind = JsonKind::String;
    v.string = parseStringBody();
    return v;
  }

  std::string parseStringBody()
  {
    std::string out;
    while (true)
    {
      const char c = take();
      if (c == '"')
        return out;
      if (c == '\\')
        appendEscape(out);
      else
        out.push_back(c);
    }
  }

  void appendEscape(std::string &out)
  {
    const char c = take();
    if (c == '"' || c == '\\' || c == '/')
      out.push_back(c);
    else if (c == 'b')
      out.push_back('\b');
    else if (c == 'f')
      out.push_back('\f');
    else if (c == 'n')
      out.push_back('\n');
    else if (c == 'r')
      out.push_back('\r');
    else if (c == 't')
      out.push_back('\t');
    else if (c == 'u')
      appendUnicode(out);
    else
      fail("bad string escape");
  }

  void appendUnicode(std::string &out)
  {
    unsigned code = 0;
    for (int i = 0; i < 4; ++i)
    {
      const char c = take();
      code *= 16;
      if (c >= '0' && c <= '9')
        code += static_cast<unsigned>(c - '0');
      else if (c >= 'a' && c <= 'f')
        code += static_cast<unsigned>(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F')
        code += static_cast<unsigned>(c - 'A' + 10);
      else
        fail("bad unicode escape");
    }
    appendUtf8(out, code);
  }

  void appendUtf8(std::string &out, unsigned code)
  {
    if (code < 0x80)
      out.push_back(static_cast<char>(code));
    else if (code < 0x800)
    {
      out.push_back(static_cast<char>(0xc0 | (code >> 6)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    }
    else
    {
      out.push_back(static_cast<char>(0xe0 | (code >> 12)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    }
  }
};

void writeDefaultScalar(std::ostream &out, const ParamSpec &spec)
{
  writeCanonicalScalar(out, defaultGroupBase(spec.group), spec);
}

void writeUiJson(std::ostream &out, const ParamSpec &spec)
{
  out << ",\"ui\":{\"group\":";
  writeEscaped(out, spec.uiGroup);
  out << ",\"min\":" << canonicalDouble(spec.uiMinValue) << ",\"max\":" << canonicalDouble(spec.uiMaxValue)
      << ",\"step\":" << canonicalDouble(spec.uiStep) << ",\"decimals\":" << spec.uiDecimals << '}';
}

void writeSpecJson(std::ostream &out, const ParamSpec &spec)
{
  out << "{\"key\":";
  writeEscaped(out, spec.key);
  out << ",\"cli\":";
  writeEscaped(out, spec.cli);
  out << ",\"type\":";
  writeEscaped(out, typeName(spec.type));
  out << ",\"default\":";
  writeDefaultScalar(out, spec);
  out << ",\"min\":" << canonicalDouble(spec.minValue) << ",\"max\":" << canonicalDouble(spec.maxValue) << ",\"unit\":";
  writeEscaped(out, spec.unit);
  out << ",\"meaning\":";
  writeEscaped(out, spec.meaning);
  out << ",\"citation\":";
  writeEscaped(out, spec.citation);
  if (spec.uiVisible)
    writeUiJson(out, spec);
  out << '}';
}

void writeGroupJson(std::ostream &out, ParamGroup group)
{
  writeEscaped(out, groupName(group));
  out << ":[";
  bool first = true;
  for (const ParamSpec &spec : schema())
  {
    if (spec.group != group)
      continue;
    out << (first ? "" : ",");
    first = false;
    writeSpecJson(out, spec);
  }
  out << ']';
}

void requireKind(const JsonValue &value, JsonKind kind, const ParamSpec &spec)
{
  if (value.kind != kind)
    throw std::invalid_argument(keyOf(spec) + " has the wrong JSON type");
}

void applyJsonScalar(void *base, const ParamSpec &spec, const JsonValue &value)
{
  std::string error;
  if (spec.type == ParamType::Bool)
  {
    requireKind(value, JsonKind::Bool, spec);
    writeBool(base, spec, value.boolean);
    return;
  }
  requireKind(value, JsonKind::Number, spec);
  if (!applyNumber(base, spec, value.number, error))
    throw std::invalid_argument(error);
}

} // namespace

const std::vector<ParamSpec> &schema() { return kSchema; }

const ParamSpec *findParam(ParamGroup group, std::string_view key)
{
  for (const ParamSpec &spec : schema())
  {
    if (spec.group == group && spec.key == key)
      return &spec;
  }
  return nullptr;
}

const ParamSpec *findCliParam(const std::string &flag, bool &negated)
{
  negated = false;
  for (const ParamSpec &spec : schema())
  {
    if (!spec.cli.empty() && flag == spec.cli)
      return &spec;
    if (spec.type != ParamType::Bool || spec.cli.empty())
      continue;
    const std::string off = "--no-" + std::string(spec.cli.substr(2));
    if (flag == off || (!spec.cliOff.empty() && flag == spec.cliOff))
    {
      negated = true;
      return &spec;
    }
  }
  return nullptr;
}

std::string_view groupName(ParamGroup group)
{
  switch (group)
  {
  case ParamGroup::Densify:
    return "densify";
  case ParamGroup::Scheduler:
    return "scheduler";
  case ParamGroup::Tension:
    return "tension";
  }
  return "unknown";
}

std::string_view typeName(ParamType type)
{
  switch (type)
  {
  case ParamType::Double:
    return "double";
  case ParamType::Int:
    return "int";
  case ParamType::Bool:
    return "bool";
  }
  return "unknown";
}

std::string_view gitDescribe() { return LEADLINE_GIT_DESCRIBE; }

void applyBoolCliParam(void *base, const ParamSpec &spec, bool negated, const std::string *value,
                       CliParamResult &result)
{
  bool fieldValue = !negated;
  if (!negated && value != nullptr)
  {
    const std::string &text = *value;
    if (text == "on" || text == "true" || text == "1")
    {
      result.consumedValue = true;
    }
    else if (text == "off" || text == "false" || text == "0")
    {
      fieldValue = false;
      result.consumedValue = true;
    }
  }
  writeBool(base, spec, fieldValue);
}

CliParamResult applySurfaceCliParam(SurfaceParams &params, const std::string &flag, const std::string *value)
{
  bool negated = false;
  const ParamSpec *spec = findCliParam(flag, negated);
  if (spec == nullptr)
    return CliParamResult{};
  CliParamResult result;
  result.matched = true;
  if (spec->type == ParamType::Bool)
  {
    applyBoolCliParam(groupBase(params, spec->group), *spec, negated, value, result);
    return result;
  }
  result.consumedValue = true;
  if (value == nullptr)
  {
    result.ok = false;
    result.error = flag + " requires a value";
    return result;
  }
  result.ok = applyNumberText(groupBase(params, spec->group), *spec, *value, result.error);
  return result;
}

bool applyParamText(SurfaceParams &params, ParamGroup group, std::string_view key, std::string_view text,
                    std::string &error)
{
  const ParamSpec *spec = findParam(group, key);
  if (spec == nullptr)
  {
    error = "unknown " + std::string(groupName(group)) + " parameter: " + std::string(key);
    return false;
  }
  if (spec->type == ParamType::Bool)
  {
    error = keyOf(*spec) + " is boolean and cannot take a numeric positional value";
    return false;
  }
  return applyNumberText(groupBase(params, group), *spec, text, error);
}

JsonValue parseJson(std::string_view text) { return JsonParser(text).parse(); }

void applyParamsJson(SurfaceParams &params, ParamGroup group, const JsonValue &object)
{
  if (object.kind != JsonKind::Object)
    throw std::invalid_argument(std::string(groupName(group)) + " params must be a JSON object");
  for (const auto &entry : object.object)
  {
    const ParamSpec *spec = findParam(group, entry.first);
    if (spec == nullptr)
      throw std::invalid_argument("unknown " + std::string(groupName(group)) + " parameter: " + entry.first);
    applyJsonScalar(groupBase(params, group), *spec, entry.second);
  }
}

void writeSchemaJson(std::ostream &out)
{
  out << "{\"schema_version\":1,\"git_describe\":";
  writeEscaped(out, gitDescribe());
  out << ",\"groups\":{";
  writeGroupJson(out, ParamGroup::Densify);
  out << ',';
  writeGroupJson(out, ParamGroup::Scheduler);
  out << ',';
  writeGroupJson(out, ParamGroup::Tension);
  out << "}}";
}

std::string canonicalParamsJson(const DensifyParams &params)
{
  return canonicalGroupJson(ParamGroup::Densify, &params);
}

std::string canonicalParamsJson(const SchedulerParams &params)
{
  return canonicalGroupJson(ParamGroup::Scheduler, &params);
}

std::string canonicalParamsJson(const TensionSurfaceParams &params)
{
  return canonicalGroupJson(ParamGroup::Tension, &params);
}

std::string canonicalSurfaceParamsJson(surface::SurfaceMethod method, const SurfaceParams &params)
{
  std::ostringstream out;
  out << "{\"densify\":" << canonicalParamsJson(params.densify);
  if (method == surface::SurfaceMethod::Canonical || method == surface::SurfaceMethod::CloughTocher)
    out << ",\"scheduler\":" << canonicalParamsJson(params.scheduler);
  // Canonical heights are solved by the tension surface on the scheduler topology (#191), so its
  // provenance must cover the tension group too; otherwise different height solves share one hash.
  if (method == surface::SurfaceMethod::Canonical || method == surface::SurfaceMethod::Tension ||
      method == surface::SurfaceMethod::CloughTocher)
    out << ",\"tension\":" << canonicalParamsJson(params.tension);
  if (method == surface::SurfaceMethod::CloughTocher && params.c1.variant != 0)
    out << ",\"c1Variant\":" << params.c1.variant;
  if (method == surface::SurfaceMethod::CloughTocher && params.c1.exactOppositeCubic)
    out << ",\"c1ExactOppositeCubic\":true";
  if (method == surface::SurfaceMethod::CloughTocher && params.c1.microPairFix)
    out << ",\"c1MicroPairFix\":true";
  if (method == surface::SurfaceMethod::CloughTocher && params.c1.bridgeConstrained)
    out << ",\"c1BridgeConstrained\":true";
  out << '}';
  return out.str();
}

std::uint64_t stableHash64(std::string_view text)
{
  std::uint64_t hash = 14695981039346656037ull;
  for (const unsigned char c : text)
  {
    hash ^= c;
    hash *= 1099511628211ull;
  }
  return hash;
}

std::string canonicalSurfaceParamsHash(surface::SurfaceMethod method, const SurfaceParams &params)
{
  std::ostringstream out;
  out << std::hex << std::setfill('0') << std::setw(16) << stableHash64(canonicalSurfaceParamsJson(method, params));
  return out.str();
}

OutputProvenance makeOutputProvenance(surface::SurfaceMethod method, const SurfaceParams &params)
{
  OutputProvenance out;
  out.method = surfaceMethodInfo(method).name;
  out.paramsHash = canonicalSurfaceParamsHash(method, params);
  out.gitDescribe = std::string(gitDescribe());
  return out;
}

} // namespace leadline::params
