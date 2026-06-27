#pragma once

#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "point.h"

namespace leadline
{

// Steiner candidates for sliver splitting: midpoint of LONGEST edge of each face with minimum
// angle < minAngleDeg. Integer, deduplicated. These are FLOATING points (Z assigned later from
// geomorph line — task 072); XY-positions only here. Does NOT mutate triangulation (detect + place).
// Source: Delaunay refinement (Ruppert 1995, Shewchuk) to eliminate skinny triangles; deferred geomorph
// height — original idea (072, no direct source). Deterministic (traversal by face indices).
[[nodiscard]] std::vector<Point> sliverSteiner(const Triangulation &mesh, double minAngleDeg);

// Count of sliver faces (minimum angle < minAngleDeg). For measuring quality before/after refinement.
[[nodiscard]] int sliverCount(const Triangulation &mesh, double minAngleDeg);

// Split CONTOUR (constrained, not-wall) long edges of slivers: insert midpoint node and replace constraint
// (u,v) → (u,m),(m,v). On contour edge both ends at ONE level → Z of midpoint = level (NOT floating,
// exactly determined). Interior edges (floating-Z) untouched — separate step 072. Returns augmented
// CdtInput for re-running delaunayConstrained. Deterministic. Source: Ruppert 1995 (segment splitting).
[[nodiscard]] CdtInput refineSliverConstraints(const CdtInput &in, const Triangulation &mesh, double minAngleDeg);

// Case 2 (DISPROVEN on real data, JOURNEY 41): inserting midpoint of INTERIOR long edges of slivers
// WORSENS — slivers 794→1069 (new point breeds new thin faces). Edge-midpoint — NOT the right Steiner place;
// literature (Ruppert) requires CIRCUMCENTER, but it's a constructed point OUTSIDE grid (forbidden v1:
// no constructed points / snap-rounding). Left as MEASURED DEAD-END (test documents it), NOT for production.
// Removal of interior slivers in v1 blocked → currently workaround in metrics.
[[nodiscard]] CdtInput refineSliversInterior(const CdtInput &in, const Triangulation &mesh, double minAngleDeg);

// Author idea (GRID-SAFE, without Shewchuk): group of slivers "FAN" around ONE vertex — that's a FAT region (unlike
// one thin sliver), it HAS interior integer points. Insert ONE integer point at FAN CENTROID (centroid of its
// vertices), Delaunay rebuilds around it. minSliverTris — min sliver count at vertex to call it a fan (≈ angle
// threshold, tunable). kMargin — barycentric offset from CONSTRAINED edge (>0, invariant: don't approach fixed edges
// closely). Z — placeholder (depth average), from geomorph line later.
[[nodiscard]] CdtInput refineSliverFans(const CdtInput &in, const Triangulation &mesh, double minAngleDeg,
                                        int minSliverTris, double kMargin = 0.15);

// Iterative fan refinement: repeats {refineSliverFans → rebuild CDT} for maxPasses passes or until
// fixed point (no new points added). Each pass sees NEW fans arising after retriangulation — one pass
// insufficient (real seabed has slivers). Rebuilds CDT inside. Deterministic, grid-safe. Defaults tuned
// by sweep (tools/sliver_probe): k=3 — ONLY converging (k=2 diverges: slivers breed without fixed point),
// margin=0.05 — best converging (794→406, −49% on analytics). Floor ≈400 — slivers pressed to CONSTRAINED
// edges (77% of remainder): margin forbids moving them (motivates v2-circumcenter).
[[nodiscard]] CdtInput refineSliverFansIter(const CdtInput &in, double minAngleDeg, int minSliverTris = 3,
                                            double kMargin = 0.05, int maxPasses = 12);

// Count of DEPTH-SPANNING slivers: sliver face (minimum angle < minAngleDeg) where vertex depth span
// (max−min from in.depth) > kSpanEps. This is the ONLY target of task 077 (flat = invalid-flat, separate).
// in.depth must match mesh.vertices by indices. For measuring before/after refinement.
[[nodiscard]] int spanningSliverCount(const Triangulation &mesh, const CdtInput &in, double minAngleDeg);

// Unified sliver refinement (077, generalization of refineSliverFans to N=1..N). Targets ONLY depth-spanning slivers;
// skips flat (invalid-flat). Around each vertex grows CLUSTER of angle-adjacent slivers within angular span ≤
// maxSpanDeg (separated by large angle — NOT one fan, cut into separate singles). Cluster center: vertex centroid at
// N≥2; CIRCUMCENTER (snap ≤1 cell, v2-relax) at N=1 — thin face centroid would land on long edge, circumcenter
// equidistant. Encroachment (Ruppert): if center in diametral circle of CONSTRAINED subsegment — don't insert center,
// split that subsegment at integer point instead. Z = surface at point, clamped to [min,max] of face depths (bracket).
// Deterministic (traversal by indices). CDT rebuild — outside (delaunayConstrained). Source: Ruppert 1995 (circumcenter
// + segment split); fan-cluster — 072.
[[nodiscard]] CdtInput refineSliverClusters(const CdtInput &in, const Triangulation &mesh, double minAngleDeg,
                                            double maxSpanDeg = 30.0, double kMargin = 0.05);

// Iterative cluster refinement: {refineSliverClusters → rebuild CDT} to maxPasses or fixed point.
// Sees new slivers after retriangulation. Deterministic, grid-safe. Analog of refineSliverFansIter for 077.
[[nodiscard]] CdtInput refineSliverClustersIter(const CdtInput &in, double minAngleDeg, double maxSpanDeg = 30.0,
                                                double kMargin = 0.05, int maxPasses = 12);

} // namespace leadline
