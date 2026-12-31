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

} // namespace
} // namespace leadline::s101
