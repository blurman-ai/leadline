#pragma once

#include <vector>

#include "chart.h"
#include "dcel.h"
#include "geomorph/contour_loop.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Bank/pit candidate by "flat face": 3 vertices of EQUAL level (one contour) → isobath doesn't cross it
// = false plateau (Ware 1998 + closed loop rule, Wood 1996). Sign by environment:
// isBank=environment DEEPER than level (plateau — local shoal/bank); else — pit. amp — rough amplitude
// |mean depth of environment − level| (precise — from soundings inside loop, next step 042 C/D).
struct FlatFeature
{
  int face = -1;
  double level = 0.0;
  bool isBank = false;
  double amp = 0.0;
};

// Find flat faces and classify bank/pit by mean depth of neighbor apexes (deterministic,
// iterate by face indices). Wall/constrained environment not counted (barrier). z compared
// EXACTLY (integer grid/contour levels), not epsilon.
[[nodiscard]] std::vector<FlatFeature> detectFlatFeatures(const TinField &tin, const Dcel &dcel);

// Bank/pit lift target (042 C/D, shoal-bias): flat face + contour level + TARGET depth from
// REAL sounding nearby (shallowest for bank / deepest for pit). If no sounding — feature NOT
// included (don't invent — IHO S-44 / leadline). amp — |target − level|.
struct BankLift
{
  int face = -1;
  double level = 0.0;
  double target = 0.0;
  bool isBank = false;
};

// Bank/pit detection + lift target from VISIBLE sounding (segment centroid→sounding doesn't cross any
// contour edge ⇒ one monotone strip, 059 B4). Among local visible soundings, target — SHOAL-BIAS
// extremum: bank → SHALLOWEST, pit → DEEPEST (not nearest, not mean — can't cut safe shoal:
// Calder & Mayer 2003 / IHO S-44). Visibility — by exact predicates (orient2d). Deterministic.
[[nodiscard]] std::vector<BankLift> detectBankLifts(const TinField &tin, const Dcel &dcel, const SparseChart &chart);

// One region query for visibleExtremumSoundings (#251): seed point, reference level, side,
// search radius (grid units, scale-relative) and an optional closed ring the sounding must
// lie inside (ring containment of the anchor, not of the visibility segment).
struct ExtremumQuery
{
  Point seed{0, 0};
  double level = 0.0;
  bool isBank = true;
  double radius = 0.0;
  const std::vector<Point> *ring = nullptr;
};

// Shoal-bias extremum among chart soundings VISIBLE from each query seed (the segment
// seed→sounding crosses no contour edge ⇒ one monotone strip, 059 B4) and within radius, on the
// correct side of level (bank: depth < level, pit: depth > level; shallowest / deepest wins).
// Returns one sounding index per query, or -1 when none. Neatline support is not an observation.
// This is the region-level counterpart of the per-face lift search above, not a replacement for
// it: detectBankLifts keeps its face-vertex visibility so existing lifts do not change.
// Deterministic.
[[nodiscard]] std::vector<int> visibleExtremumSoundings(const SparseChart &chart,
                                                        const std::vector<ExtremumQuery> &queries);

// Every sounding admissible for each query (correct side, local, visible, optional ring; neatline
// support excluded), most extreme first: bank -> shallowest, pit -> deepest, ties by sounding index.
// visibleExtremumSoundings returns the first entry per query. A caller that restricts the anchor to
// a support region filters this ordered list; it must not reject the winner after the fact, or the
// extremum inside the support is never considered.
[[nodiscard]] std::vector<std::vector<int>> visibleSoundingsByExtremeness(const SparseChart &chart,
                                                                          const std::vector<ExtremumQuery> &queries);

// "Sensible" vertices of bank/pit isobath (042 C/D, evidence-anchored): contour vertices of LEVEL level,
// VISIBLE from flat face (B4 — one monotone strip). Arc of partially-wrapping isobath around
// bank — input to dome shape (061). Deduplicated, deterministic.
[[nodiscard]] std::vector<Point> bankFootprint(const TinField &tin, const SparseChart &chart, int face, double level);

// Depth with bank/pit dome at point q of face lift.face: baseline(P1) + (target−baseline)·27·u·v·w
// (peak at centroid = target, 0 at edges → corners/edges exact, bracket to [target,level] holds).
[[nodiscard]] double bankDomeAt(const TinField &tin, const BankLift &lift, Point q);

// Dome of bank over REGION of closed isobath (061, region-lift): CONNECTED profile over whole region inside
// loop, not point-wise per-face bubble bankDomeAt. amp — shoal-bias amplitude (level−target for bank,
// >0); target = level − amp (shoal). Dome center — ring centroid. Profile radial: normalize ray
// center→q to distance center→boundary along same ray, t∈[0,1]; height = amp·(1−t²)² (flat
// peak, smooth to 0 at contour, zero derivative at t=0 and t=1 → no folds, 057/055).
struct RegionDome
{
  Point center{0, 0};
  double level = 0.0;
  double amp = 0.0; // >0; peak shallower than level by amp
};

// Build region dome for loop with amplitude amp (shoal-bias from 042: level−target, >0). center —
// integer centroid of ring. Deterministic.
[[nodiscard]] RegionDome buildRegionDome(const ContourLoop &loop, double amp);

// Depth at q under region dome: level − amp·(1−t²)², where t — normalized radial distance from
// center to loop boundary through q. q OUTSIDE loop or amp≤0 → level (flat, untouched). At boundary t=1 →
// level exact (bracket holds). q==center → peak level−amp. Loop visibility, etc. — filters above.
[[nodiscard]] double regionDomeAt(const RegionDome &dome, const std::vector<Point> &ring, Point q);

} // namespace leadline
