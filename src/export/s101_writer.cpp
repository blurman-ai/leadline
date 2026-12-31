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

} // namespace
} // namespace leadline::s101
