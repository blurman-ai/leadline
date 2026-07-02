#pragma once

#include <vector>

#include "dcel.h"
#include "geomorph/flow_accum.h"
#include "interpolate/aniso_estimator.h"
#include "tin_field.h"

namespace leadline
{

enum class CriticalKind
{
  Regular,
  Pit,  // local elevation minimum (= max depth) — streambed bottom, thalweg source
  Peak, // local elevation maximum (= min depth) — ridge/bank top
  Saddle
};

struct CriticalPoint
{
  int vertex = -1;
  CriticalKind kind = CriticalKind::Regular;
};

// Critical relief points (Morse) by traversing 1-ring of half-edge: sign-alternation count of neighbor elevations
// (elevation = −depth; tie-break by vertex index = simulation of simplicity, no zero signs).
// Sign flips around ring: 0 → extremum (Pit if all neighbors higher / Peak if lower); 2 → Regular;
// ≥4 → Saddle. Boundary vertices (open half-edge fan) → Regular. Deterministic.
// Source: Peucker & Douglas (1975), surface-specific points; critical points on PL-surfaces.
[[nodiscard]] std::vector<CriticalPoint> classifyCritical(const TinField &tin, const Dcel &dcel);

// Thalweg line (channel, isChannel=true) or ridge (false) as vertex path on TIN.
struct SurfacePath
{
  std::vector<int> vertices;
  bool isChannel = true;
};

// Network of thalwegs/ridges: from each saddle — slope line by traversing TIN EDGES (steepest descent to pit = channel,
// steepest ascent to peak = ridge). Coarse edge-based network (Pfaltz 1976, surface network); smooth
// face-based tracing (Orlandini-Moretti 2014, no artifacts) — next step (028b-smooth). Deterministic.
[[nodiscard]] std::vector<SurfacePath> traceNetwork(const TinField &tin, const Dcel &dcel);

// traceNetwork with trimming ENDS of each line to segment passing DUAL type-gate: local
// transverse convexity (lowerFrac: ridge — local max, channel — min; Peucker-Douglas 1975,
// proxy for dispersal/drainage-area instead of not-yet-implemented 025) AND sign of plan curvature (κc<0 channel,
// κc>0 ridge; Hooshyar 2016). This cuts spurious tail: ascending separatrices of channel saddles climb
// WALLS — their start-vertices are local lows, gate cuts them. Line discarded if core
// < minCoreVertices. Deterministic. af — same field as Stage 4 surface.
[[nodiscard]] std::vector<SurfacePath> traceNetworkPruned(const TinField &tin, const Dcel &dcel, const AnisoField &af,
                                                          int minCoreVertices = 3);

// Smooth (non-dispersive) slope line trace: polyline of points, each on face edge or strictly inside it.
// Parallel to original SurfacePath vertices: face[k] — face containing segment to pts[k] (for
// containment-check via exact orient2d).
struct SmoothPath
{
  std::vector<Point> pts;
  std::vector<int> face; // face.size() == pts.size(); face[k] — container face of point pts[k]
  bool isChannel = true;
};

// Face-based slope line over vertex-path: instead of vertex-to-vertex jumps (dispersive D8-artifacts) guides point
// OVER FACES in direction of true slope (faceFlowDirection), crossing edges. Selects crossing point on edge by
// minimizing ACCUMULATED transverse deviation Σ|TD| from slope line — non-dispersive D8-LTD tracing
// (Orlandini & Moretti 2014, analytical foundation of DEM slope lines; dossier §6.2). New points —
// strictly inside faces / on edges (snap-round to grid ≤1 cell, exact orient2d containment); originals
// (endpoint-vertices of path) immutable. Deterministic.
[[nodiscard]] std::vector<SmoothPath> smoothNetwork(const TinField &tin, const Dcel &dcel,
                                                    const std::vector<SurfacePath> &net);

// Per-vertex accumulation = max over incident faces (af.incident). From flowAccumulate on DIRECT surface
// = drainage-area; on INVERTED depth = dispersal-area.
[[nodiscard]] std::vector<double> vertexAccum(const FlowAccum &fa, const AnisoField &af);

// Network pruning by significance (Moretti & Orlandini 2023): keep channel if drainage-area along line
// (median over interior vertices) ≥ minArea; ridge if dispersal-area ≥ minArea. Replaces
// prominence proxy from traceNetworkPruned with REAL measure — removes flank slope-lines (low
// dispersal-area) that prominence missed (JOURNEY §50). drainageVert/dispersalVert — from vertexAccum.
[[nodiscard]] std::vector<SurfacePath> pruneBySignificance(const std::vector<SurfacePath> &net,
                                                           const std::vector<double> &drainageVert,
                                                           const std::vector<double> &dispersalVert, double minArea);

// Simplified Morse-Smale channel/ridge network (#108) via persistence cancellation. The raw traceNetwork
// emits two arcs per saddle, so a single deep basin collects a whole fan of arcs from every col that pours
// into it. Persistence (the #113 flooding merge tree: depth drop from an extremum to the merge saddle where
// its branch joins a more extreme one — Edelsbrunner 2003 / Bremer 2004) ranks basins/crests by dynamic
// range; a branch below minPersistence is noise. Keeping ONE representative arc per significant branch (its
// main stem: deepest col -> pit, or highest col -> peak) is exactly the persistence-cancelled complex — a
// connected network of tens, not the thousands of raw arcs. minPersistence is in depth units. Deterministic.
[[nodiscard]] std::vector<SurfacePath> persistentNetwork(const TinField &tin, const Dcel &dcel, double minPersistence);

} // namespace leadline
