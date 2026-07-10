#pragma once

#include <vector>

#include "chart.h"
#include "dcel.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Contour skeleton (medial axis) segment inside one face-"channel": connects midpoints of two
// CHORDS of the face. Chord = interior (not constrained, has neighbor) edge between two contour vertices.
// Coordinates — midpoints of integer edges, snap-rounded to integer grid (≤0.5 cell, v2-relax). face —
// container face: segment lies inside it by convexity (for exact-orient2d containment test).
struct AxisSegment
{
  Point a;
  Point b;
  int face = -1;
};

// Contour skeleton of corridor by Chordal Axis Transform (Prasad 1997; robust TIN-native implementation
// of medial axis Thibault-Gold 2000 from our Delaunay — chord midpoints, NOT Voronoi centers which fly
// outside corridor for obtuse faces). For each "channel" face (exactly two chords) emits axis segment
// midpoint-to-midpoint. Junction faces (three chords, branching/pocket) and terminal (one) produce no
// segments in this slicing — next step. Soundings not in axis (chord — contour↔contour). Height along
// axis NOT assigned here (constant-slope/sounding-anchor — separate slices B/C). Orphan pruning — separate
// step pruneSkeletonComponents. Deterministic (traversal by face index).
[[nodiscard]] std::vector<AxisSegment> contourSkeleton(const TinField &tin, const Dcel &dcel);

// Pruning by CONNECTED COMPONENTS (branch significance, not individual edge): segments grouped by shared
// endpoints (chord midpoints coincide exactly), component of total length < minLength discarded. Channel —
// one long connected axis (kept); "orphans" in flat places — tiny isolated components (cut). This is
// "skeleton not naively on all edges." Per-segment metric (width/contour-edge) REJECTED: gate showed it
// breaks real channel narrow spots and keeps orphans. Deterministic (segment order).
// Source: Bai, Latecki & Lee 2007 (skeleton pruning by branch significance); Prasad 1997 (CAT twig pruning).
[[nodiscard]] std::vector<AxisSegment> pruneSkeletonComponents(const std::vector<AxisSegment> &segments,
                                                               double minLength);

// Stitch skeleton segments into ORDERED polylines (chains between degree-!=2 nodes — ends/branches) and
// thin each by Douglas-Peucker with tolerance tol (grid-units). Goal — NOT place skeleton vertex on every
// chord crossing (over-discretization → jagged axis and Steiner explosion on carve), but thin axis to
// contour scale; tol ~= contour link length. Pure cycles (all degree 2) not covered (rare for channels).
// Deterministic (segment order). Source: Douglas & Peucker 1973 (line simplification).
[[nodiscard]] std::vector<std::vector<Point>> skeletonPolylines(const std::vector<AxisSegment> &segments, double tol);

// Classify every flat face as channel-bottom pit (1) or shoal bank (2), else 0. Index = face.
// Component-level: each connected flat pocket (flooded inside its bounding isobaths/walls) gets ONE
// verdict from the apex depths across its bounding contour edges — shallower outside = pit, deeper =
// bank, no contour rim = 0 (don't fabricate). Interior soundings carry no vote (a deeper mark inside
// a dredged bed is the pocket's own deep anchor, not environment — v2 fixture промер 2026-07-10).
// Deterministic (face-index order).
[[nodiscard]] std::vector<int> floodFlatClass(const TinField &tin, const Dcel &dcel);

// Restrict a raw contour skeleton to CHANNEL-BOTTOM flats: keep only segments whose container face is
// a flat pocket deeper than its surroundings (floodFlatClass == pit). This turns the raw medial
// axis — which has one axis per inter-contour strip (parallel lines) plus bank-top ridges — into the
// single thalweg line on the flat channel bottom. Author steer 2026-07-07: a thalweg is a skeleton
// BUILT on the flat, so keep it where the flat actually is (the deep pocket), not on the slopes
// between contours nor on shallow bank tops. Also drops WALL-BASE false pockets: a pit component that
// touches a quay wall anywhere is the wall's own depth step (severed environment reads as a pit), not a
// navigable channel bottom — the whole tainted component is excluded. Deterministic (segment order).
[[nodiscard]] std::vector<AxisSegment> thalwegOnFlats(const TinField &tin, const Dcel &dcel,
                                                      const std::vector<AxisSegment> &segments);

// Thalweg on the soundings-free SCAFFOLD (#120): medial axis BUILT from the bounding contours and
// walls ALONE. On the product mesh every interior sounding fans edges that leave the CAT without
// chords (measured 2026-07-10: fairway soundings cut v2-fixture coverage to 4/20 bins; US5NY1CM —
// 0 axes survive pruning), so the axis is built on a scaffold CDT of the chart WITHOUT soundings.
// The scaffold is a geometry layer only — never the product TIN; depth along the axis is the depth
// pass's job (#118, deep anchors 042) and stays with the product mesh. Deterministic.
[[nodiscard]] std::vector<AxisSegment> thalwegFromChart(const SparseChart &chart);

} // namespace leadline
