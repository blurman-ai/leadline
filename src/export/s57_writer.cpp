#include "export/s57_writer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "export/iso8211.h"
#include "export/s57_schema.h"

namespace leadline::s57
{
namespace
{
using iso8211::appendInteger;
using iso8211::appendText;
using iso8211::Fields;

constexpr std::size_t kMaxCellBytes = 5000000;
constexpr std::size_t kTextEdges = 24; // Keeps even the longest confidence rows within 300 ASCII bytes.
constexpr unsigned kCoverage = 302;
constexpr unsigned kMarks = 17018; // Inland m_nsys.
constexpr unsigned kQuality = 308;
constexpr unsigned kDepthContour = 43;
constexpr unsigned kMetaCount = 3;
constexpr unsigned kOverlayUsage = 128 + 4 * 10 + 6; // IEHG 2.5 §5.6.3: overlay for usages 4 through 6.
constexpr unsigned kInlandProduct = 10;
constexpr const char *kAdvisory = "Computed isobaths for simulation and appraisal. Not for navigation.";

std::string pack(std::initializer_list<std::pair<std::uint64_t, unsigned>> fields)
{
  std::string result;
  for (const auto &[value, width] : fields)
    appendInteger(result, value, width);
  return result;
}

std::string reference(unsigned name, std::size_t id) { return pack({{name, 1}, {id, 4}}); }

std::string descriptor()
{
  Fields fields = {{"0000",
                    "0000;&   \x1f"
                    "0001DSIDDSIDDSSI0001DSPM0001VRIDVRIDATTVVRIDVRPTVRIDSG2D0001FRIDFRIDFOIDFRIDATTFFRIDFSPT"}};
  for (const auto &desc : kSchema)
  {
    std::string field = desc.control;
    appendText(field, desc.name);
    appendText(field, desc.labels);
    field += desc.format;
    fields.emplace_back(desc.tag, std::move(field));
  }
  return iso8211::record(fields, true);
}

class Cell
{
public:
  void add(Fields fields)
  {
    if (++sequence_ > 65535)
      throw std::invalid_argument("S-57 export: too many ISO 8211 records; use a larger contour interval");
    fields.insert(fields.begin(), {"0001", pack({{sequence_, 2}})});
    bytes += iso8211::record(fields);
    if (bytes.size() > kMaxCellBytes)
      throw std::invalid_argument("S-57 export: base cell exceeds 5 MB; use a larger contour interval");
  }

  std::string bytes = descriptor();

private:
  std::size_t sequence_ = 0;
};

void metadata(Cell &cell, const std::string_view name, std::size_t nodes, std::size_t edges)
{
  std::string id = reference(10, 1) + pack({{1, 1}, {kOverlayUsage, 1}});
  appendText(id, name);
  appendText(id, "1");
  appendText(id, "0");
  id += "202701012027010103.1";
  appendInteger(id, kInlandProduct, 1);
  appendText(id, "");
  appendText(id, "2.5");
  id += pack({{1, 1}, {0, 2}}); // New cell; no registered producer claim.
  appendText(id, kAdvisory);
  const std::string counts = pack({{2, 1},
                                   {1, 1},
                                   {0, 1},
                                   {kMetaCount, 4},
                                   {0, 4},
                                   {edges - 1, 4},
                                   {0, 4},
                                   {0, 4},
                                   {nodes, 4},
                                   {edges, 4},
                                   {0, 4}});
  cell.add({{"DSID", std::move(id)}, {"DSSI", counts}});

  std::string params =
      reference(20, 1) +
      pack({{2, 1}, {255, 1}, {255, 1}, {12000, 4}, {1, 1}, {1, 1}, {1, 1}, {1, 1}, {kEncFactor, 4}, {10, 4}});
  appendText(params, "Nominal display scale. Depths use source chart datum; datum code unavailable.");
  cell.add({{"DSPM", std::move(params)}});
}

using Vertices = std::vector<Point>::const_iterator;
using Confidence = std::vector<EncConfidence>::const_iterator;
using Nodes = std::map<std::pair<std::int64_t, std::int64_t>, std::size_t>;

struct Curve
{
  Vertices first;
  Vertices last; // Inclusive; shared with the adjacent stretch.
};

struct Stretch
{
  Curve curve;
  double depth;
  Confidence confidence;
};

std::pair<std::int64_t, std::int64_t> key(Point p) { return {p.x, p.y}; }

std::string tuple(Point p)
{
  return pack({{static_cast<std::uint32_t>(p.y), 4}, {static_cast<std::uint32_t>(p.x), 4}});
}

std::string attr(unsigned code, std::string_view value)
{
  std::string result = pack({{code, 2}});
  appendText(result, value);
  return result;
}

void node(Cell &cell, Point p, std::size_t id)
{
  cell.add({{"VRID", reference(120, id) + pack({{1, 2}, {1, 1}})}, {"SG2D", tuple(p)}});
}

void edge(Cell &cell, Curve curve, const Nodes &nodes, std::size_t id, bool computed)
{
  std::string pointers = reference(120, nodes.at(key(*curve.first))) + "\xff\xff\1\xff" +
                         reference(120, nodes.at(key(*curve.last))) + "\xff\xff\2\xff";
  Fields fields{{"VRID", reference(130, id) + pack({{1, 2}, {1, 1}})}};
  if (computed)
    fields.emplace_back("ATTV", attr(402, "4")); // QUAPOS approximate, on the edge.
  fields.emplace_back("VRPT", std::move(pointers));
  if (curve.last - curve.first > 1)
  {
    std::string coordinates;
    for (auto p = curve.first + 1; p < curve.last; ++p)
      coordinates += tuple(*p); // Referenced nodes carry both endpoints.
    fields.emplace_back("SG2D", std::move(coordinates));
  }
  cell.add(std::move(fields));
}

void feature(Cell &cell, std::size_t id, unsigned object, std::string attributes, std::size_t edgeId)
{
  const bool area = object != kDepthContour;
  const auto frid = reference(100, id) + pack({{area ? 3U : 2U, 1}, {2, 1}, {object, 2}, {1, 2}, {1, 1}});
  const auto spatial = reference(130, edgeId) + pack({{1, 1}, {area ? 1U : 255U, 1}, {2, 1}});
  cell.add(
      {{"FRID", frid}, {"FOID", pack({{0, 2}, {id, 4}, {1, 2}})}, {"ATTF", std::move(attributes)}, {"FSPT", spatial}});
}

std::string depthValue(double depth)
{
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::setprecision(17) << depth;
  return out.str();
}

std::string information(const Stretch &s)
{
  std::string text = "Computed. Not for navigation. Mean/min %, a assumed, b bounded, m measured, l land:";
  const auto count = s.curve.last - s.curve.first;
  for (std::ptrdiff_t i = 0; i < count; ++i)
  {
    const EncConfidence &c = s.confidence[i];
    text += " " + std::to_string(std::lround(c.mean * 100)) + "/" + std::to_string(std::lround(c.minimum * 100)) +
            std::string_view("abml").at(static_cast<unsigned>(c.evidence));
  }
  if (text.size() > 300)
    throw std::invalid_argument("S-57 export: confidence text exceeds 300 bytes");
  return text;
}

std::vector<Stretch> split(const std::vector<EncContour> &contours)
{
  std::vector<Stretch> result;
  for (const auto &line : contours)
  {
    for (std::size_t i = 0; i < line.confidence.size(); i += kTextEdges)
    {
      const std::size_t last = std::min(i + kTextEdges, line.confidence.size());
      result.push_back(
          {{line.vertices.begin() + i, line.vertices.begin() + last}, line.depth, line.confidence.begin() + i});
    }
  }
  return result;
}

std::vector<Point> boundary(const std::vector<EncContour> &contours)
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
    throw std::invalid_argument("S-57 export: contour bounds cross the antimeridian or span 180 degrees");
  if (high.x == low.x)
    low.x == 180LL * kEncFactor ? --low.x : ++high.x;
  if (high.y == low.y)
    low.y == 90LL * kEncFactor ? --low.y : ++high.y;
  return {low, {low.x, high.y}, high, {high.x, low.y}, low};
}

void writeNodes(Cell &cell, Nodes &nodes)
{
  std::size_t id = 0;
  for (auto &[xy, nodeId] : nodes)
  {
    nodeId = ++id;
    node(cell, {xy.first, xy.second}, id);
  }
}

void writeFeatures(Cell &cell, const std::vector<Stretch> &lines)
{
  feature(cell, 1, kCoverage, attr(18, "1") + attr(102, kAdvisory), 1);
  feature(cell, 2, kQuality,
          attr(72, "6") + attr(102, "Model confidence only. Hydrographic survey quality unassessed."), 1);
  feature(cell, 3, kMarks, attr(17009, ""), 1); // Inland marsys, unknown.
  for (std::size_t i = 0; i < lines.size(); ++i)
    feature(cell, i + kMetaCount + 1, kDepthContour,
            attr(174, depthValue(lines[i].depth)) + attr(102, information(lines[i])), i + 2);
}
} // namespace

std::string encode(const std::vector<EncContour> &contours, std::string_view filename)
{
  if (contours.empty())
    throw std::invalid_argument("S-57 export: no contours");
  const auto lines = split(contours);
  const auto box = boundary(contours);
  Nodes nodes{{key(box.front()), 0}};
  for (const auto &line : lines)
  {
    nodes.try_emplace(key(*line.curve.first), 0);
    nodes.try_emplace(key(*line.curve.last), 0);
  }
  Cell cell;
  metadata(cell, filename, nodes.size(), lines.size() + 1);
  writeNodes(cell, nodes);
  edge(cell, {box.begin(), box.end() - 1}, nodes, 1, false);
  for (std::size_t i = 0; i < lines.size(); ++i)
    edge(cell, lines[i].curve, nodes, i + 2, true);
  writeFeatures(cell, lines);
  return std::move(cell.bytes);
}
} // namespace leadline::s57
