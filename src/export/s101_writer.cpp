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

} // namespace
} // namespace leadline::s101
