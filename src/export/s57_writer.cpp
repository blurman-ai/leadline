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
constexpr unsigned kMarks = 306;
constexpr unsigned kQuality = 308;
constexpr unsigned kDepthContour = 43;
constexpr unsigned kMetaCount = 3;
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

} // namespace
} // namespace leadline::s57
