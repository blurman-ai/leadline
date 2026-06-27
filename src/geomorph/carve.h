#pragma once

#include <vector>

#include "cdt_input.h"
#include "dcel.h"
#include "geomorph/thalweg.h"
#include "tin_field.h"

namespace leadline
{

// Carving thalwegs (029, ANUDEM descending-chain, file §6.2/§6.4).
//
// Thalweg from 028 (traceNetworkPruned) goes ALONG existing TIN vertices/edges — this is a path by
// chart nodes, not a Steiner chain. At this stage carving = (1) mark thalweg edges as
// constrained immutable break-edges in output CdtInput so re-triangulation doesn't flip them
// (protection from Steiner explosion, §6.7); (2) force monotonic depth descent along line
// (descending chain). Sign: deeper bottom = lower, descent = DEPTH INCREASE (§6.7). Monotone target —
// running-max depth from source (shallower) to outlet (deeper); §6.2 ANUDEM.
//
// ZERO tolerance on source nodes: ALL thalweg vertices here are source chart nodes, can't move them.
// So carved-depth at source vertex is NOT applied to its depth (stays exact);
// monotonicity violations only DIAGNOSED (elimination — carveThalwegsSteiner below).
// filling forbidden (§6.7): don't reduce depth (don't shallow bottom). carved-target kept in
// DEPARE-bracket of source contours (12 m between 10/15 doesn't leave [10,15]).

// Monotone descent target at one thalweg vertex.
struct CarvePoint
{
  int vertex = -1;          // TIN vertex index (= node index in CdtInput)
  double origDepth = 0.0;   // source node depth (immutable, untouched)
  double targetDepth = 0.0; // monotone target (running-max along line, clamped to bracket)
  bool violated = false;    // origDepth < targetDepth: vertex shallower than monotone envelope (false barrier)
};

// One carved thalweg: ordered profile (source→outlet) + violation marks.
struct CarvedChain
{
  std::vector<CarvePoint> points;
};

// Result of carving across entire channel network.
struct CarveResult
{
  CdtInput input;                       // copy of input, thalweg edges marked constrained (immutable)
  std::vector<CarvedChain> chains;      // depth profiles (for gate/diagnostics), source→outlet
  int monotonicityViolationsBefore = 0; // monotonicity violations before carving (along lines)
  int monotonicityViolationsAfter = 0;  // violations AFTER (source nodes not moved → == before)
  int edgesMarked = 0;                  // thalweg edges added as constrained
  int bracketViolations = 0;            // carved-target outside DEPARE-bracket (keep target in bracket → 0)
};

// Carve network thalwegs as constrained break-edges + descending-chain diagnostics.
// in — source CdtInput (its nodes aligned with tin.ct.mesh.vertices by indices). levels —
// chart contour levels (sorted/unsorted) for DEPARE-bracket. Deterministic.
[[nodiscard]] CarveResult carveThalwegs(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &network,
                                        const CdtInput &in, const std::vector<double> &levels);

// --- Step 2 (029): actual ELIMINATION of false barriers via Steiner breach-around ----------------
//
// carveThalwegs only DIAGNOSES barriers (source nodes immutable). Here barrier is eliminated
// without moving source node: around shallow barrier node v on thalweg prev→v→next, two
// NEW Steiner vertices are inserted — s1 on edge (prev,v), s2 on edge (v,next) — and descending
// chain prev→s1→s2→next is conducted, BYPASSING v (ANUDEM §6.4 steps 5–6: chain of inserted vertices). On real
// (non-collinear) thalweg, segment s1–s2 doesn't touch v. Depth s1=s2 = monotone envelope in
// DEPARE-bracket (descending-chain target; no z_orig for INSERTED point → don't introduce its own numerical
// tolerance, Hutchinson 1989 §6.2). Steiner coordinate = edge midpoint, integer
// (snap ≤1 cell — v2-relax, DECISIONS 2026-06-22). TIN rebuilt via delaunayConstrained
// (public API, don't touch core). Breach giving crossing-constraint SKIPPED (barrier
// remains; don't force over-carving, §6.7). SOURCE nodes — ZERO deviation (coordinate+depth),
// filling forbidden (don't reduce depth). ONLY Steiner vertices descend. Deterministic.
struct SteinerCarveResult
{
  CdtInput input;                        // input with added Steiner nodes + constrained chain bypassing barriers
  std::vector<CarvedChain> chainsBefore; // profiles BEFORE (original geometry) — for gate
  std::vector<CarvedChain> chainsAfter;  // profiles AFTER (barrier bypassed by Steiner vertices)
  int violationsBefore = 0;              // monotonicity violations before insertion
  int violationsAfter = 0;               // after (target: 0; may remain if skipped)
  int steinerInserted = 0;               // inserted Steiner vertices (2 per ACCEPTED breach)
  int bracketViolations = 0;             // carved-target outside bracket (keep in bracket → 0)
};

[[nodiscard]] SteinerCarveResult carveThalwegsSteiner(const TinField &tin, const Dcel &dcel,
                                                      const std::vector<SurfacePath> &network, const CdtInput &in,
                                                      const std::vector<double> &levels);

} // namespace leadline
