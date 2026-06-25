#pragma once

#include <vector>

#include "dcel.h"
#include "geomorph/feature_label.h"
#include "tin_field.h"

namespace leadline
{

// A connected component of faces with the same BathyFeature label.
// Fields are public (data carrier); no trailing underscore.
struct LabelComponent
{
  int id = 0;
  BathyFeature label = BathyFeature::Unknown;
  int faces = 0;
  double bboxMinX = 0.0;
  double bboxMinY = 0.0;
  double bboxMaxX = 0.0;
  double bboxMaxY = 0.0;
  bool touchesDomainFrame = false; // component has a boundary half-edge
  bool touchesWall = false;        // component touches a chart wall/pier
  bool oneFaceWide = false;        // true if faces == 1
  double elongation = 0.0;         // longer bbox extent / shorter extent
};

// Group TIN faces into connected components by their feature label.
// Two faces are in the same component iff DCEL-adjacent (shared half-edge/twin) AND
// have the same label.
// faceLabels[f] = label of face f (must be sized to match tin.ct.mesh.triangles.size()).
// Components returned in deterministic id order.
[[nodiscard]] std::vector<LabelComponent> computeLabelComponents(const TinField &tin, const Dcel &dcel,
                                                                 const std::vector<BathyFeature> &faceLabels);

// The single connected component containing `face` (BFS from it). lc.id is set to `face` (ad-hoc,
// not a global index). Empty component (faces == 0) if face is out of range or sizes mismatch.
[[nodiscard]] LabelComponent componentAt(const TinField &tin, const Dcel &dcel,
                                         const std::vector<BathyFeature> &faceLabels, int face);

} // namespace leadline
