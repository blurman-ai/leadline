#include "export/s101_writer.h"

#include <algorithm>
#include <initializer_list>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "export/iso8211.h"
#include "export/s101_schema.h"

namespace leadline::s101
{
namespace
{
using iso8211::appendInteger;
using iso8211::appendText;
using iso8211::Fields;
using iso8211::record;

constexpr std::size_t kMaxCurveEdges = 2048;
constexpr std::size_t kMaxCellBytes = 10000000;
constexpr auto kWarning =
    "Computed isobaths. Advisory reconstruction for simulation and appraisal. Not for navigation.";

std::string pack(std::initializer_list<std::pair<std::uint64_t, unsigned>> values)
{
  std::string result;
  for (const auto &[value, width] : values)
    appendInteger(result, value, width);
  return result;
}

std::string version() { return pack({{1, 2}, {1, 1}}); }
std::string reference(unsigned kind, std::uint32_t id) { return pack({{kind, 1}, {id, 4}}); }

std::string descriptor()
{
  Fields fields;
  std::string tree = "0000;&   ";
  tree += iso8211::kUnit;
  for (const auto &desc : kSchema)
  {
    if (*desc.parent)
      tree += std::string(desc.parent) + desc.tag;
    std::string field = desc.controls;
    appendText(field, desc.name);
    appendText(field, desc.labels);
    field += desc.format;
    fields.emplace_back(desc.tag, std::move(field));
  }
  fields.insert(fields.begin(), {"0000", tree + "FRIDATTR"});
  return record(fields, true);
}

std::string dictionary(std::initializer_list<std::string_view> names)
{
  std::string result;
  unsigned id = 1;
  for (const auto &name : names)
  {
    appendText(result, name);
    appendInteger(result, id++, 2);
  }
  return result;
}

std::string identification(std::string_view filename)
{
  std::string result = reference(10, 1);
  for (const std::string_view value : {"S-100 Part 10a", "5.2", "INT.IHO.S-101.2.0", "2.0", "1"})
    appendText(result, value);
  appendText(result, filename);
  appendText(result, kWarning);
  result += "20270101";
  for (const std::string_view value : {"EN", "", "1"})
    appendText(result, value);
  return result + pack({{14, 1}, {18, 1}});
}

std::string general(std::string_view name, std::size_t nodes, std::size_t contours)
{
  std::string structure(24, '\0'); // IEEE 754 positive zero for all three coordinate origins.
  for (const std::size_t count : {std::size_t{kEncFactor}, std::size_t{kEncFactor}, std::size_t{10}, std::size_t{1},
                                  nodes, std::size_t{0}, contours + 1, std::size_t{0}, std::size_t{1}, contours + 1})
    appendInteger(structure, count, 4);
  return record(
      {{"DSID", identification(name)},
       {"DSSI", structure},
       {"ATCS", dictionary({"valueOfDepthContour", "information", "language", "text", "qualityOfHorizontalMeasurement",
                            "maximumDisplayScale", "minimumDisplayScale", "optimumDisplayScale"})},
       {"ITCS", dictionary({"SpatialQuality"})},
       {"FTCS", dictionary({"DepthContour", "DataCoverage"})},
       {"IACS", dictionary({"SpatialAssociation"})},
       {"ARCS", dictionary({"theQualityInformation"})}});
}

std::string horizontalCrs()
{
  std::string header(3, '\1'); // CRS index, geographic 2D, ellipsoidal CS.
  appendText(header, "WGS84");
  appendText(header, "4326");
  header += '\2'; // EPSG.
  appendText(header, "");
  return record({{"CSID", reference(15, 1) + '\1'}, {"CRSH", header}});
}

std::string attribute(unsigned code, std::string_view value, unsigned parent = 0, unsigned index = 1)
{
  std::string result = pack({{code, 2}, {index, 2}, {parent, 2}, {1, 1}});
  appendText(result, value);
  return result;
}

std::string approximate()
{
  return record({{"IRID", reference(150, 1) + pack({{1, 2}}) + version()}, {"ATTR", attribute(5, "4")}});
}

using PointIds = std::map<std::pair<std::int64_t, std::int64_t>, std::uint32_t>;
using VertexIterator = std::vector<Point>::const_iterator;
using ConfidenceIterator = std::vector<EncConfidence>::const_iterator;

struct Curve
{
  VertexIterator first;
  VertexIterator last; // Inclusive, so consecutive chunks share the boundary coordinate.
};

std::pair<std::int64_t, std::int64_t> key(Point p) { return {p.x, p.y}; }

std::string tuple(Point p)
{
  return pack({{static_cast<std::uint32_t>(p.y), 4}, {static_cast<std::uint32_t>(p.x), 4}});
}

std::string pointRecord(Point p, std::uint32_t id)
{
  return record({{"PRID", reference(110, id) + version()}, {"C2IT", tuple(p)}});
}

std::string curveRecord(Curve curve, const PointIds &points, std::uint32_t id, bool computed)
{
  const auto start = points.at(key(*curve.first));
  const auto end = points.at(key(*curve.last));
  const std::string nodes =
      start == end ? reference(110, start) + '\3' : reference(110, start) + '\1' + reference(110, end) + '\2';
  std::string coords;
  // PTAS identifies the nodes; C2IL also carries the endpoint coordinates.
  for (auto p = curve.first; p <= curve.last; ++p)
    coords += tuple(*p);
  Fields fields{{"CRID", reference(120, id) + version()}};
  if (computed)
    fields.emplace_back("INAS", reference(150, 1) + pack({{1, 2}, {1, 2}, {1, 1}}));
  fields.emplace_back("PTAS", nodes);
  fields.emplace_back("SEGH", "\4"); // S-101 Annex B.5: loxodromic.
  fields.emplace_back("C2IL", std::move(coords));
  return record(fields);
}

std::string decimal(double value)
{
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::fixed << std::setprecision(16) << value;
  std::string result = out.str();
  result.erase(result.find_last_not_of('0') + 1);
  if (result.back() == '.')
    result.pop_back();
  return result == "-0" ? "0" : result;
}

std::string information(std::string_view text, unsigned parent, unsigned index = 1)
{
  return attribute(2, "", 0, index) + attribute(3, "eng", parent) + attribute(4, text, parent);
}

std::string confidenceRow(const EncConfidence &confidence)
{
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::fixed << std::setprecision(6) << ' ' << confidence.mean << ',' << confidence.minimum << ','
      << evidenceName(confidence.evidence);
  return out.str();
}

std::string contourAttributes(double depth, ConfidenceIterator first, ConfidenceIterator last)
{
  std::string attributes = attribute(1, decimal(depth)) + information(kWarning, 2);
  constexpr std::size_t kRowsPerText = 8; // The catalogue limits each text value to 300 characters.
  unsigned index = 2;
  for (auto row = first; row != last; ++index)
  {
    std::string text = "Edge " + std::to_string(1 + row - first) + " (mean,minimum,evidence):";
    const auto count = std::min(static_cast<std::size_t>(last - row), kRowsPerText);
    for (std::size_t i = 0; i < count; ++i, ++row)
      text += confidenceRow(*row);
    attributes += information(text, 3 * index - 1, index);
  }
  return attributes;
}

std::string feature(unsigned type, std::uint32_t id, const std::string &attributes, const std::string &spatial)
{
  return record({{"FRID", reference(100, id) + pack({{type, 2}}) + version()},
                 {"FOID", pack({{0, 2}, {id, 4}, {1, 2}})},
                 {"ATTR", attributes},
                 {"SPAS", spatial + pack({{1, 1}, {0xffffffff, 4}, {0xffffffff, 4}, {1, 1}})}});
}

std::vector<Point> bounds(const std::vector<EncContour> &contours)
{
  Point low = contours.front().vertices.front();
  Point high = low;
  for (const auto &line : contours)
    for (const Point p : line.vertices)
    {
      low = {std::min(low.x, p.x), std::min(low.y, p.y)};
      high = {std::max(high.x, p.x), std::max(high.y, p.y)};
    }
  if (high.x - low.x >= 180LL * kEncFactor)
    throw std::invalid_argument("S-101 export: contour bounds cross the antimeridian or span 180 degrees");
  if (high.x == low.x)
    low.x == 180LL * kEncFactor ? --low.x : ++high.x;
  if (high.y == low.y)
    low.y == 90LL * kEncFactor ? --low.y : ++high.y;
  return {low, {low.x, high.y}, high, {high.x, low.y}, low};
}

struct FeatureCurve
{
  Curve vertices;
  ConfidenceIterator confidence;
  double depth;
};

std::vector<FeatureCurve> split(const std::vector<EncContour> &contours)
{
  std::vector<FeatureCurve> out;
  for (const auto &line : contours)
  {
    for (std::size_t i = 0; i < line.confidence.size(); i += kMaxCurveEdges)
    {
      const std::size_t end = std::min(i + kMaxCurveEdges, line.confidence.size());
      const auto first = line.vertices.begin();
      out.push_back({{first + i, first + end}, line.confidence.begin() + i, line.depth});
    }
  }
  return out;
}

void writePoints(std::string &data, PointIds &points)
{
  std::uint32_t id = 0;
  for (auto &[xy, pointId] : points)
  {
    pointId = ++id;
    data += pointRecord({xy.first, xy.second}, id);
  }
}

void writeCurves(std::string &data, const std::vector<FeatureCurve> &curves, Curve coverage, const PointIds &points)
{
  std::uint32_t id = 1;
  data += curveRecord(coverage, points, id, false);
  for (const auto &curve : curves)
    data += curveRecord(curve.vertices, points, ++id, true);
}

void writeFeatures(std::string &data, const std::vector<FeatureCurve> &curves)
{
  data += record({{"SRID", reference(130, 1) + version()}, {"RIAS", reference(120, 1) + "\1\1\1"}});
  const std::string scales = attribute(6, "12000") + attribute(7, "45000") + attribute(8, "22000");
  data += feature(2, 1, scales + information(kWarning, 4), reference(130, 1));
  std::uint32_t id = 1;
  for (const auto &curve : curves)
  {
    ++id;
    const auto edges = curve.vertices.last - curve.vertices.first;
    const auto attributes = contourAttributes(curve.depth, curve.confidence, curve.confidence + edges);
    data += feature(1, id, attributes, reference(120, id));
  }
}
} // namespace

std::string encode(const std::vector<EncContour> &contours, std::string_view filename)
{
  if (contours.empty())
    throw std::invalid_argument("S-101 export: no contours");
  const std::vector<Point> box = bounds(contours);
  const auto curves = split(contours);
  PointIds points{{key(box.front()), 0}};
  for (const auto &curve : curves)
  {
    points.try_emplace(key(*curve.vertices.first), 0);
    points.try_emplace(key(*curve.vertices.last), 0);
  }
  std::string data = descriptor() + general(filename, points.size(), curves.size()) + horizontalCrs() + approximate();
  writePoints(data, points);
  writeCurves(data, curves, {box.begin(), box.end() - 1}, points);
  writeFeatures(data, curves);
  if (data.size() > kMaxCellBytes)
    throw std::invalid_argument("S-101 export: base cell exceeds 10 MB; use a larger contour interval");
  return data;
}
} // namespace leadline::s101
