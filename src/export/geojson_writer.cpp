#include "export/geojson_writer.h"

#include <cstddef>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "advisory.h"
#include "chart_quantizer.h"
#include "export/json_util.h"

namespace leadline
{
namespace
{

std::string number(double v, int precision)
{
  std::ostringstream s;
  s << std::fixed << std::setprecision(precision) << (v == 0.0 ? 0.0 : v);
  return s.str();
}

int coordPrecision(const ChartGeoref &georef) { return georef.present ? 7 : 3; }

void writePoint(std::ostream &out, const ChartGeoref &georef, double wx, double wy)
{
  const int precision = coordPrecision(georef);
  if (georef.present)
  {
    const LonLat ll = worldToLonLat(georef, wx, wy);
    out << '[' << number(ll.lon, precision) << ',' << number(ll.lat, precision) << ']';
  }
  else
  {
    out << '[' << number(wx, precision) << ',' << number(wy, precision) << ']';
  }
}

void writePreamble(std::ostream &out, const char *name, const ChartGeoref &georef, const OutputProvenance &p)
{
  out << "{\"type\":\"FeatureCollection\",\"name\":\"" << name << "\",\"coord_frame\":\""
      << (georef.present ? "wgs84" : "chart_local_m") << "\",\"advisory_disclaimer\":\""
      << jsonEscape(kAdvisoryDisclaimer) << "\",\"provenance\":{\"method\":\"" << jsonEscape(p.method)
      << "\",\"params_hash\":\"" << jsonEscape(p.paramsHash) << "\",\"git_describe\":\"" << jsonEscape(p.gitDescribe)
      << "\"},\"features\":[";
}

void writeIsobathFeature(std::ostream &out, const IsoLevel &level, const IsoSeg &seg, const Quantizer &quant,
                         const ChartGeoref &georef)
{
  if (!seg.hasConfidence)
    throw std::invalid_argument("GeoJSON isobath export: segment carries no confidence");
  out << "{\"type\":\"Feature\",\"geometry\":{\"type\":\"LineString\",\"coordinates\":[";
  writePoint(out, georef, gridToWorldX(quant, seg.ax), gridToWorldY(quant, seg.ay));
  out << ',';
  writePoint(out, georef, gridToWorldX(quant, seg.bx), gridToWorldY(quant, seg.by));
  out << "]},\"properties\":{\"level\":" << number(level.level, 4)
      << ",\"synthetic\":true,\"mean_confidence\":" << number(seg.meanConfidence, 6)
      << ",\"min_confidence\":" << number(seg.minConfidence, 6) << ",\"evidence\":\"" << evidenceName(seg.evidence)
      << "\",\"advisory\":true}}";
}

void writeAxisFeature(std::ostream &out, const channels::ChannelAxis &axis, const ChartGeoref &georef)
{
  out << "{\"type\":\"Feature\",\"geometry\":{\"type\":\"LineString\",\"coordinates\":[";
  for (std::size_t k = 0; k < axis.points.size(); ++k)
  {
    out << (k ? "," : "");
    writePoint(out, georef, axis.points[k][0], axis.points[k][1]);
  }
  std::size_t supported = 0;
  for (const channels::SectionEvidence &e : axis.evidence)
    supported += e.status == channels::SectionStatus::Supported ? 1 : 0;
  double widthSum = 0.0;
  for (const double w : axis.widthM)
    widthSum += w;
  out << "]},\"properties\":{\"mean_width_m\":"
      << (axis.widthM.empty() ? "null" : number(widthSum / static_cast<double>(axis.widthM.size()), 3))
      << ",\"supported_sections\":" << supported << ",\"total_sections\":" << axis.points.size()
      << ",\"advisory\":true}}";
}

} // namespace

void writeIsobathGeoJson(std::ostream &out, const std::vector<IsoLevel> &isobaths, const Quantizer &quant,
                         const ChartGeoref &georef, const OutputProvenance &provenance)
{
  writePreamble(out, "isobaths", georef, provenance);
  bool first = true;
  for (const IsoLevel &level : isobaths)
  {
    for (const IsoSeg &seg : level.segs)
    {
      out << (first ? "" : ",");
      writeIsobathFeature(out, level, seg, quant, georef);
      first = false;
    }
  }
  out << "]}\n";
}

void writeChannelAxesGeoJson(std::ostream &out, const std::vector<channels::ChannelAxis> &axes,
                             const ChartGeoref &georef, const OutputProvenance &provenance)
{
  writePreamble(out, "channel_axes", georef, provenance);
  for (std::size_t i = 0; i < axes.size(); ++i)
  {
    out << (i ? "," : "");
    writeAxisFeature(out, axes[i], georef);
  }
  out << "]}\n";
}

} // namespace leadline
