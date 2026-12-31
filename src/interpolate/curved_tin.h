#pragma once

#include <vector>

#include "tin_field.h"

namespace leadline
{

// #288: the solved surface is smooth, its triangles are flat, and every edge between them breaks an isobath. So a
// solved TIN gets a slope at every corner of every face, and a face is a cubic patch (reduced Clough-Tocher,
// clough_tocher.h). The vertices stay as they are. `baryDepth` (sample.h) reads the patch.
struct CurvingStats
{
  int limitedSlopes = 0;      // made gentler to stay in bounds
  int unlimited = 0;          // faces that no slope brings into bounds
  int extremaRounds = 0;      // passes that took out a top or a bottom of the patches
  int extremaLeft = 0;        // faces that still have one
  double extremaWorstM = 0.0; // how far the worst of those stands out
};

// How closely flat triangles have to follow the patches when a result is drawn.
struct DrawParams
{
  double turnDeg = 10.0; // cut a triangle in which an isobath turns this much away from the straight line
  int maxCuts = 2;       // times one face may be cut into four
  const std::vector<bool> *undrawn = nullptr; // faces without isobaths, such as land: the edges to them are not cut
};

// Fills tin.slope. The slope at a vertex is the mean of the facets around it (Max 1999), and none at a top or a
// bottom. Along a charted line the patch keeps the line; the two sides of an isobath share the slope across it
// (level_line_slope.h), those of a shore or a quay have one each. A slope that would carry a patch
// past a charted level is made gentler (Schumaker & Speleers 2010); depths are never clipped. Faces of `land` stay
// flat. A patch that would show a new top or bottom, drawn with `draw`, gets gentler and in the end is the plain
// triangle. `levels`: the charted ones, ascending. Deterministic.
CurvingStats curveTin(TinField &tin, const std::vector<bool> &land, const std::vector<double> &levels,
                      const DrawParams &draw = {});

// Flat triangles that show the surface, for whoever needs triangles: isobaths and 3D models. Made for one result and
// thrown away; its vertices lie on the patches and begin with those of `tin`. Charted segments and the rim are not cut.
struct DrawnTin
{
  TinField tin;
  std::vector<int> fromFace; // face of the source, by face
};

[[nodiscard]] DrawnTin drawTin(const TinField &tin, const DrawParams &params = {});

} // namespace leadline
