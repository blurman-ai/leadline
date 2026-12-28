#pragma once

#include <vector>

#include "cdt_input.h"
#include "insert_sink.h"
#include "tin_field.h"

namespace leadline
{

// TIN densification between charted contours by Steiner vertex insertion (task 040, bridge Stage 3→4).
//
// Steiner point placed at CENTROID of candidate face — strictly inside (positive exact
// orient2d sign for 3 CCW edges, none zero; no constructed intersections, no snap beyond
// ≤1 cell v2-relax). Height — linear barycentric over CONTAINING face (sample.h baryDepth,
// §9.2/9.3 record: Farin/Möbius): z — convex combination of corner depths → structurally lies in bracket
// [min,max] of face. Originals immutable: coordinate and depth transferred to rebuild unchanged
// (ZERO deviation). Then TIN rebuilt via delaunayConstrained (public API, core untouched).
//
// Insertion criterion — reference-placeholder (needs-citation in 040): candidate face LARGE (mean-edge >
// maxMeanEdge — sparse charted contours). Subdividing large face between DIFFERENT levels gives
// centroid intermediate depth and removes some false terraces nearby.
//
// IMPORTANT (finding 040, verified on real chart): refineFlat does NOT remove flat "pockets". Centroid
// of FLAT face inherits same equal depth (convex combination of equals = same) → new faces again
// flat, their number GROWS. Pure-flat pocket at one level carries no gradient — can't be split geometrically;
// "finished" by Stage 4 depth interpolation (aniso/coons), not vertex insertion. Therefore
// refineFlat=false by default; flag kept for diagnostics/gate (show flat face growth).
// Error-driven / Rivara / Ruppert — separate sub-task after closing public citation.
// Determinism: faces traversed by index, centroid integer, dedup by node coordinate.

struct RefineParams
{
  // Threshold for "large" face: mean edge length of face (grid units) greater → candidate.
  double maxMeanEdge = 60000.0; // 0 → don't refine large faces
  bool refineFlat = false;      // diagnostics: refine flat faces (see finding above — does NOT help)
  int maxIterations = 1;        // insertion passes (each rebuilds TIN)
  // Greedily: per pass insert ONLY one point — centroid of LARGEST candidate face, then TIN
  // rebuilt and next point evaluated on new surface (not clustered). maxIterations
  // then = upper bound on point count. maxMeanEdge acts as stop threshold/min distance.
  bool greedyWorstFirst = false;
};

// Same refine() parameters as the viewer's silent upscale phase (main.cpp upscalePhasesToProbe) --
// single source of the numbers so "audit" and "viewer" are provably the SAME run, not a lookalike
// (#103 observability contract).
[[nodiscard]] RefineParams upscaleRefineParams();

struct RefineStats
{
  int flatBefore = 0;        // flat faces before refinement (flatFaceCount)
  int flatAfter = 0;         // flat faces after
  int inserted = 0;          // Steiner vertices inserted
  int rejected = 0;          // rejected (centroid not strictly inside / node duplicate)
  int bracketViolations = 0; // z of Steiner vertex outside bracket of containing face (target: 0)
  int iterations = 0;        // passes actually executed
};

// Rebuilt TIN with added Steiner nodes (originals immutable, constraints same).
struct RefineResult
{
  TinField tin;   // refined TIN
  CdtInput input; // input with added Steiner nodes (for subsequent stages)
  RefineStats stats;
};

// q STRICTLY inside face: exact orient2d sign positive for all 3 CCW edges, none zero (on
// edge/vertex → not inside). Shared insertion-safety predicate (refine, upscale_lab, point_probe).
[[nodiscard]] bool strictlyInsideFace(const TinField &tin, int face, const Point &q);

// Refine TIN. in.nodes/in.depth must align with tin by indices (as from cdtInputFromChart
// → delaunayConstrained → buildTinField). Returns rebuilt TIN. Deterministic.
[[nodiscard]] RefineResult refine(const TinField &tin, const CdtInput &in, const RefineParams &params);

// Hook variant (085): Steiner-point computation separated from insertion — each vertex goes through sink
// (decides: to node set only or also to probe). sink.io() must be initialized with base
// input (nodes/depth/constraints); after return io() contains refined input. Returns stats.
RefineStats refine(const TinField &tin, const RefineParams &params, InsertSink &sink);

} // namespace leadline
