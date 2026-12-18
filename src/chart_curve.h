#pragma once

#include "chart.h"

namespace leadline
{

// What curveSourceIsobaths did, span by span (a span = one source segment between two source vertices).
struct CurveSourceStats
{
  int spans = 0;          // source spans of positive-level contours
  int curved = 0;         // spans replaced by a curve
  int endSpan = 0;        // left straight: first or last span of an open line (no neighbour to shape it)
  int flat = 0;           // left straight: the curve stays within the flatness tolerance of the span
  int nearQuay = 0;       // left straight: a quay lies closer than the span length
  int conflict = 0;       // left straight: the curve would cross or touch another chart line
  int sounding = 0;       // left straight: a sounding lies between the span and its curve
  int pointsAdded = 0;    // new vertices on the source isobaths
  int sourceVertices = 0; // vertices of the positive-level source isobaths before curving
  int densityCapped = 0;  // spans where the density guard stopped a split the tolerance asked for
};

// Opt-in (#231, DensifyParams::curvedSourceIsobaths; author 2026-12-18): returns the chart with every
// positive-level source isobath drawn as a centripetal Catmull-Rom curve through its ORIGINAL vertices
// (Barry & Goldman 1988; Yuksel, Schaefer & Keyser 2011, CAD 43(7)), densified on the chart grid. Original
// vertices, levels, soundings, walls and land are untouched; new vertices carry the exact level of their
// isobath. Points are placed by adaptive flattening: a span is split only where the curve departs from
// its chord by more than 2 % of the local source step (as in vector-graphics curve flattening). Density guard: no new
// sub-segment is shorter than half the local source step (median of the five source spans around it), so curving at
// most about doubles the local vertex density and only where the line turns; the point count is reported in the stats.
// A span stays straight when it is an end span of an open line, when the curve stays within tolerance, near a quay,
// when a curve point would cross or touch any other chart line (exact orient2d), or when a sounding lies inside the
// lens between the span and its curve. DEPARE boundary segments that coincide with a curved span follow it. Off by
// default; the product surface is unchanged unless asked. EXPERIMENTAL: if an artefact appears near a source isobath in
// a run with the flag on, rerun without it first.
// Lab-only options; the product (DensifyParams::curvedSourceIsobaths) always uses the defaults.
struct CurveOptions
{
  // #231 chord control: the same spans get the same number of new vertices, but every new vertex lies on the
  // straight chord (the geometry of the isobath is unchanged, only its vertex count). Isolates the effect of
  // the curve shape from the effect of the extra vertices.
  bool chordControl = false;
};

[[nodiscard]] SparseChart curveSourceIsobaths(const SparseChart &chart, CurveSourceStats *stats = nullptr,
                                              const CurveOptions &options = {});

} // namespace leadline
