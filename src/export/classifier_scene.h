#pragma once

#include "debug/probe.h"
#include "stage4_mesh.h"

namespace leadline
{

// "Classifier" scene layer (#089/#103/#111): TIN faces colored by production feature label
// (feature_support::classifyAll, which applies the coherence filter) and split supported/uncertain
// (featureSupported — same criterion as the 2D map census/mapdump). 8 layers in fixed order
// (determinism): Channel/Channel(uncert.)/Ridge/Ridge(uncert.)/Bank/Pit/Slope(background)/Flat(background).
// Single source for BOTH the gallery and the interactive viewer, so they never diverge on a face's label
// (#111 — the viewer previously used a raw, non-coherent, Bank+Channel-only path). Wall is a separate
// layer drawn from chart walls (viewer_data.cpp addVerticalWallFaces), not from classifyAll.
void emitClassifierScene(Probe &probe, const Stage4Mesh &mesh);

} // namespace leadline
