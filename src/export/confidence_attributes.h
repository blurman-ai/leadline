#pragma once

#include <string>
#include <vector>

namespace leadline
{

class Probe;
class Quantizer;
class ConfidenceField;
struct ConfidenceLayer;
struct IsoLevel;
struct LandArea;
struct Surface;
struct TinField;

// Copy the confidence layer into the scalar attributes of a scene surface with the same vertices and triangles.
void setConfidence(Surface &surface, const ConfidenceLayer &layer);

// The layer of `field` on the surface `tin`, with the midpoints that the support needs between far vertices.
void setConfidence(Surface &surface, const ConfidenceField &field, const TinField &tin,
                   const std::vector<LandArea> &land);

// Isobaths that carry their confidence, as two layers of segments: `supported` by the chart, and "synthetic/assumed"
// for those drawn through assumed depths. An empty layer is left out.
void addIsobaths(Probe &probe, const std::vector<IsoLevel> &isobaths, const Quantizer &q, const std::string &supported);

} // namespace leadline
