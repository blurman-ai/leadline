#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "chart_reader.h"
#include "cli/export_cmd.h"
#include "export/s101_writer.h"
#include "export/s57_writer.h"
#include "test_harness.h"
#include "test_scratch.h"

namespace
{
using namespace leadline;

std::size_t natural(std::string_view field) { return std::stoul(std::string(field)); }

std::uint32_t binary(std::string_view field, std::size_t pos, unsigned width = 4)
{
  std::uint32_t result = 0;
  for (unsigned i = 0; i < width; ++i)
    result |= static_cast<std::uint32_t>(static_cast<unsigned char>(field.at(pos + i))) << (8 * i);
  return result;
}

Point coordinate(std::string_view field, std::size_t offset)
{
  return {static_cast<std::int32_t>(binary(field, offset + 4)), static_cast<std::int32_t>(binary(field, offset))};
}

using Record = std::map<std::string_view, std::string_view>;

Record directory(std::string_view bytes)
{
  const auto base = natural(bytes.substr(12, 5));
  const auto lengthSize = natural(bytes.substr(20, 1));
  const auto offsetSize = natural(bytes.substr(21, 1));
  Record fields;
  for (std::size_t cursor = 24; cursor < base - 1; cursor += 4 + lengthSize + offsetSize)
  {
    const auto size = natural(bytes.substr(cursor + 4, lengthSize));
    const auto start = natural(bytes.substr(cursor + 4 + lengthSize, offsetSize));
    CHECK(bytes.at(base + start + size - 1) == '\x1e');
    fields.emplace(bytes.substr(cursor, 4), bytes.substr(base + start, size - 1));
  }
  return fields;
}

struct ReadContour
{
  double depth;
  std::vector<Point> vertices;
  std::string description;
};

std::vector<ReadContour> readContours(std::string_view bytes)
{
  std::map<std::uint32_t, Point> nodes;
  std::map<std::uint32_t, std::vector<Point>> curves;
  std::vector<ReadContour> features;
  for (std::size_t pos = natural(bytes.substr(0, 5)); pos < bytes.size();)
  {
    const auto size = natural(bytes.substr(pos, 5));
    if (size < 24 || size > bytes.size() - pos)
      throw std::runtime_error("bad ISO 8211 record length");
    const Record fields = directory(bytes.substr(pos, size));
    if (fields.count("PRID"))
      nodes.emplace(binary(fields.at("PRID"), 1), coordinate(fields.at("C2IT"), 0));
    if (fields.count("CRID"))
    {
      const auto joins = fields.at("PTAS");
      std::vector<Point> vertices;
      const auto coords = fields.at("C2IL");
      for (std::size_t i = 0; i < coords.size(); i += 8)
        vertices.push_back(coordinate(coords, i));
      CHECK(vertices.front() == nodes.at(binary(joins, 1)));
      CHECK(vertices.back() == nodes.at(binary(joins, joins.size() == 6 ? 1 : 7)));
      curves.emplace(binary(fields.at("CRID"), 1), std::move(vertices));
    }
    if (fields.count("FRID") && binary(fields.at("FRID"), 5, 2) == 1)
    {
      const auto attributes = fields.at("ATTR");
      CHECK(binary(attributes, 0, 2) == 1);
      const double z = std::stod(std::string(attributes.substr(7)));
      features.push_back({z, curves.at(binary(fields.at("SPAS"), 1)), std::string(attributes)});
    }
    pos += size;
  }
  return features;
}

const std::string kFixture = std::string(LEADLINE_FIXTURES_DIR) + "/synthetic/landform/ordinary_even_slope.chart";
} // namespace

LL_TEST(s101_byte_stable_and_split_round_trip)
{
  EncContour input{7.125, {}, {}};
  for (int x = 0; x <= 14000; ++x)
    input.vertices.push_back({-799200000 + x, 329300000 + x});
  input.confidence.resize(input.vertices.size() - 1, {0.66, 0.25, EvidenceClass::Bounded});
  const std::string bytes = s101::encode({input}, "1010TSTTEST.000");
  CHECK(bytes == s101::encode({input}, "1010TSTTEST.000"));
  const auto output = readContours(bytes);
  REQUIRE(output.size() > 1);
  REQUIRE(output.front().vertices.front() == input.vertices.front());
  std::vector<Point> unfolded{output.front().vertices.front()};
  for (const ReadContour &line : output)
  {
    REQUIRE(line.vertices.front() == unfolded.back());
    CHECK(line.depth == input.depth);
    CHECK(line.description.find("0.660000,0.250000,bounded") != std::string::npos);
    unfolded.insert(unfolded.end(), line.vertices.begin() + 1, line.vertices.end());
  }
  CHECK(unfolded == input.vertices);
}

LL_TEST(s101_export_georef_required)
{
  cli::ExportOptions options;
  options.format = cli::ExportFormat::S101;
  SparseChart chart = readChart(kFixture);
  const std::string root = lltest::scratchDir("s101");
  const std::string cell = root + "/1010TSTSLOPE.000";
  std::remove(cell.c_str());
  CHECK(cli::runExport(chart, root + "/slope", options) != 0);
  CHECK(!std::ifstream(cell).good());

  chart.georef = {true, -799000000, 330000000, 93000, 111320};
  REQUIRE(cli::runExport(chart, root + "/slope", options) == 0);
  std::ifstream file(cell, std::ios::binary);
  const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  const auto features = readContours(bytes);
  REQUIRE(!features.empty());
  for (const ReadContour &line : features)
  {
    CHECK(line.depth > 5 && line.depth < 20);
    CHECK(line.depth != 10 && line.depth != 15);
    for (const Point p : line.vertices)
    {
      CHECK(p.x >= -799020000 && p.x <= -798820000);
      CHECK(p.y >= 329980000 && p.y <= 330160000);
    }
  }
  CHECK(cli::runExport(chart, root + "/slope", options) != 0); // Exclusive create preserves the first cell.
}

LL_TEST(s101_rejects_crossings_introduced_by_coordinate_rounding)
{
  SparseChart chart;
  chart.georef = {true, 0, 0, kEncFactor, kEncFactor};
  const IsoLevel one{1, {{0.49, 0.49, 3.51, 2.51, 0, 0.5, 0.4, true, EvidenceClass::Bounded}}};
  const IsoLevel two{2, {{1.49, 2.49, 2.51, 2.49, 0, 0.5, 0.4, true, EvidenceClass::Bounded}}};
  try
  {
    static_cast<void>(encContours(chart, {one, two}));
    CHECK(false);
  }
  catch (const std::invalid_argument &e)
  {
    CHECK(std::string_view(e.what()).find("cross") != std::string_view::npos);
  }
}

LL_TEST(s57_round_trips_connected_geometry_and_spatial_quality)
{
  EncContour input{7.125, {}, {}};
  for (int x = 0; x <= 53; ++x)
    input.vertices.push_back({-799200000 + x, 329300000 + x * x});
  input.confidence.resize(input.vertices.size() - 1, {0.66, 0.25, EvidenceClass::Bounded});
  const std::string bytes = s57::encode({input}, "0TATEST1.000");
  CHECK(bytes == s57::encode({input}, "0TATEST1.000"));

  std::map<std::uint32_t, Point> nodes;
  std::map<std::uint32_t, std::vector<Point>> edges;
  std::vector<Point> unfolded;
  std::size_t sequences = 0;
  std::size_t meta = 0;
  bool inlandMarks = false;
  const std::string_view view(bytes);
  for (std::size_t pos = natural(view.substr(0, 5)); pos < view.size();)
  {
    const auto size = natural(view.substr(pos, 5));
    REQUIRE(size >= 24 && size <= view.size() - pos);
    const auto fields = directory(view.substr(pos, size));
    CHECK(binary(fields.at("0001"), 0, 2) == ++sequences);
    if (fields.count("VRID"))
    {
      const auto id = fields.at("VRID");
      if (binary(id, 0, 1) == 120)
        nodes.emplace(binary(id, 1), coordinate(fields.at("SG2D"), 0));
      else if (fields.count("ATTV"))
      {
        CHECK(binary(fields.at("ATTV"), 0, 2) == 402);
        CHECK(fields.at("ATTV").substr(2) == "4\x1f");
        const auto pointers = fields.at("VRPT");
        std::vector<Point> vertices{nodes.at(binary(pointers, 1))};
        if (fields.count("SG2D"))
        {
          const auto coords = fields.at("SG2D");
          for (std::size_t i = 0; i < coords.size(); i += 8)
            vertices.push_back(coordinate(coords, i));
        }
        vertices.push_back(nodes.at(binary(pointers, 10)));
        edges.emplace(binary(id, 1), std::move(vertices));
      }
    }
    if (fields.count("FRID"))
    {
      CHECK(binary(fields.at("FRID"), 6, 1) == 2);
      if (binary(fields.at("FRID"), 7, 2) == 43)
      {
        const auto attributes = fields.at("ATTF");
        CHECK(binary(attributes, 0, 2) == 174);
        CHECK(std::stod(std::string(attributes.substr(2))) == input.depth);
        CHECK(attributes.find("66/25b") != std::string_view::npos);
        const auto &vertices = edges.at(binary(fields.at("FSPT"), 1));
        if (unfolded.empty())
          unfolded.push_back(vertices.front());
        CHECK(unfolded.back() == vertices.front());
        unfolded.insert(unfolded.end(), vertices.begin() + 1, vertices.end());
      }
      else
      {
        ++meta;
        if (binary(fields.at("FRID"), 7, 2) == 17018)
        {
          inlandMarks = true;
          CHECK(binary(fields.at("ATTF"), 0, 2) == 17009);
          CHECK(fields.at("ATTF").substr(2) == "\x1f");
        }
      }
    }
    pos += size;
  }
  CHECK(edges.size() >= 2);
  CHECK(meta == 3);
  CHECK(inlandMarks);
  CHECK(unfolded == input.vertices);
}

LL_TEST(s57_cli_writes_an_inland_overlay_with_a_matching_dsid)
{
  cli::ExportOptions options;
  options.format = cli::ExportFormat::S57;
  SparseChart chart = readChart(kFixture);
  const std::string root = lltest::scratchDir("s57");
  const std::string cell = root + "/0TASLOPE.000";
  CHECK(cli::runExport(chart, root + "/slope", options) != 0);
  CHECK(!std::ifstream(cell).good());
  chart.georef = {true, -799000000, 330000000, 93000, 111320};
  CHECK(cli::runExport(chart, root + "/slop", options) != 0);
  REQUIRE(cli::runExport(chart, root + "/slope", options) == 0);
  std::ifstream file(cell, std::ios::binary);
  const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  const std::string_view view(bytes);
  const auto offset = natural(view.substr(0, 5));
  const auto fields = directory(view.substr(offset, natural(view.substr(offset, 5))));
  const auto id = fields.at("DSID");
  CHECK(binary(id, 6, 1) == 174);
  CHECK(id.substr(7, 12) == "0TASLOPE.000");
  CHECK(id.substr(44, 6) == "\x0a\x1f"
                            "2.5\x1f");
}

LL_TEST(s57_enforces_cell_size_with_maximum_width_confidence_text)
{
  EncContour input{7, {}, {}};
  for (int x = 0; x <= 220000; ++x)
    input.vertices.push_back({-799200000 + x, 329300000});
  input.confidence.resize(input.vertices.size() - 1, {1.0, 1.0, EvidenceClass::Measured});
  try
  {
    static_cast<void>(s57::encode({input}, "0TALIMIT.000"));
    CHECK(false);
  }
  catch (const std::invalid_argument &e)
  {
    CHECK(std::string_view(e.what()).find("base cell exceeds 5 MB") != std::string_view::npos);
  }
}
