#pragma once

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Signed plan-curvature of surface at point q (face contains it). Local quadratic fit over k-ring
// (isotropic weights) → second derivatives → kc. SIGN distinguishes what structure tensor confuses
// (g·gᵀ loses sign): kc<0 CHANNEL (deeper in corridor center), kc>0 RIDGE/bank (shallower), |kc|→0
// transient slope (no synthesis). Flat face / no gradient → 0. Source: Peckham 2011,
// Mitasova-Hofierka 1993 (DECISIONS, case file).
[[nodiscard]] double planCurvatureAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

// Multi-scale fuzzy membership of point to "bank/ridge" (convex peak/ridge), ∈[0,1].
// Single-scale plan-curvature does NOT localize bank: strong kc scattered over channel/meander shoulders
// (JOURNEY 29, test bank_membership_singlescale_does_not_localize). Real peak is convex over RANGE
// of smoothing scales, noise/shoulder only at one. Compute signed plan-curvature at several k-ring
// radii (1..kMax) with proportionally growing Gaussian weight scale and aggregate fraction of scales
// with kc>0 as fuzzy membership. Sources: Wood 1996 (morphometry of peak/pit/… by quadric);
// Fisher, Wood & Cheng 2004 "Where is Helvellyn?" (summing boolean memberships across scales into
// fuzzy peak-membership); Lecours et al. 2016 (multi-scale for marine geomorphometry). DECISIONS.
[[nodiscard]] double bankMembershipAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

} // namespace leadline
