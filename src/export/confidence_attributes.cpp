#include "export/confidence_attributes.h"

#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "contour_tin.h"
#include "debug/probe.h"
#include "export/support_midpoints.h"
#include "geomorph/confidence.h"

namespace leadline
{

void setConfidence(Surface &surface, const ConfidenceLayer &layer)
{
  for (std::vector<double> *values :
       {&surface.confidence, &surface.support, &surface.evidence, &surface.faceConfidence, &surface.faceEvidence})
  {
    values->clear();
  }
  for (const PlaceConfidence &v : layer.vertices)
  {
    surface.confidence.push_back(v.value);
    surface.support.push_back(v.support);
    surface.evidence.push_back(static_cast<double>(v.evidence));
  }
  for (const PlaceConfidence &f : layer.faces)
  {
    surface.faceConfidence.push_back(f.value);
    surface.faceEvidence.push_back(static_cast<double>(f.evidence));
  }
}

void setConfidence(Surface &surface, const ConfidenceField &field, const TinField &tin,
                   const std::vector<LandArea> &land)
{
  const ConfidenceLayer layer = field.layer(tin, land);
  setConfidence(surface, layer);
  surface.supportMidpoints = supportMidpoints(field, tin, layer);
}

namespace
{

struct DrawnSegments
{
  std::vector<Vec3> points;
  SegmentConfidence confidence;
};

void append(DrawnSegments &out, const IsoSeg &s, double level, const Quantizer &q)
{
  out.points.push_back(Vec3{gridToWorldX(q, s.ax), gridToWorldY(q, s.ay), level});
  out.points.push_back(Vec3{gridToWorldX(q, s.bx), gridToWorldY(q, s.by), level});
  out.confidence.mean.push_back(s.meanConfidence);
  out.confidence.min.push_back(s.minConfidence);
  out.confidence.evidence.push_back(static_cast<double>(s.evidence));
}

} // namespace

void addIsobaths(Probe &probe, const std::vector<IsoLevel> &isobaths, const Quantizer &q, const std::string &supported)
{
  DrawnSegments sure;
  DrawnSegments weak;
  for (const IsoLevel &level : isobaths)
  {
    for (const IsoSeg &s : level.segs)
    {
      append(s.evidence == EvidenceClass::Assumed ? weak : sure, s, level.level, q);
    }
  }
  for (const auto &[name, drawn] : {std::pair{supported, &sure}, std::pair{std::string("synthetic/assumed"), &weak}})
  {
    if (!drawn->points.empty())
    {
      probe.addSegments(drawn->points, Attr{name, "#38bdf8", 0.0, {}}, drawn->confidence);
    }
  }
}

} // namespace leadline
