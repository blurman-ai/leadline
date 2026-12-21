// #243: GEOREF preservation and the product GIS/3D export command. One real ENC fixture is exported
// in every format; the WGS84 bounds must land in New York Harbor, confidence must stay in (0, 1], the
// advisory framing must travel in every format, and a repeated export must be byte-identical.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "chart.h"
#include "chart_reader.h"
#include "chart_writer.h"
#include "cli/export_cmd.h"
#include "georef.h"
#include "test_harness.h"
#include "test_scratch.h"

using leadline::ChartGeoref;
using leadline::SparseChart;

namespace
{

const std::string kRealChart = std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart";

// The fixture's documented NOAA source cell corner (tests/fixtures/real/SOURCE.md): the GEOREF
// anchor is only for transport tests, the depths are unchanged.
ChartGeoref newYorkGeoref()
{
  ChartGeoref g;
  g.present = true;
  g.lon0Int = -740450000;
  g.lat0Int = 406600000;
  g.mx = 84454.3;
  g.my = 111320.0;
  return g;
}

std::string slurp(const std::string &path)
{
  std::ifstream in(path, std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

std::string firstLine(const std::string &path)
{
  std::ifstream in(path);
  std::string line;
  std::getline(in, line);
  return line;
}

// All [x,y] pairs of a GeoJSON text (coordinates arrays are the only pair arrays written).
std::vector<std::array<double, 2>> coordinates(const std::string &json)
{
  std::vector<std::array<double, 2>> out;
  for (std::size_t i = 0; i < json.size(); ++i)
  {
    if (json[i] != '[')
      continue;
    double x = 0.0;
    double y = 0.0;
    if (std::sscanf(json.c_str() + i, "[%lf,%lf]", &x, &y) == 2)
      out.push_back({x, y});
  }
  return out;
}

std::vector<double> numericProperty(const std::string &json, const char *key)
{
  std::vector<double> out;
  const std::string needle = std::string("\"") + key + "\":";
  for (std::size_t pos = json.find(needle); pos != std::string::npos; pos = json.find(needle, pos + needle.size()))
    out.push_back(std::strtod(json.c_str() + pos + needle.size(), nullptr));
  return out;
}

std::uint32_t littleEndian32(const std::string &bytes, std::size_t offset)
{
  return static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset])) |
         static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + 1])) << 8 |
         static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + 2])) << 16 |
         static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[offset + 3])) << 24;
}

void checkGeorefBounds(const std::string &geojson)
{
  const std::vector<std::array<double, 2>> pts = coordinates(geojson);
  REQUIRE(!pts.empty());
  for (const std::array<double, 2> &p : pts)
  {
    CHECK(p[0] > -74.1 && p[0] < -73.9);
    CHECK(p[1] > 40.5 && p[1] < 40.8);
  }
}

void checkConfidence(const std::string &geojson)
{
  const std::vector<double> mean = numericProperty(geojson, "mean_confidence");
  const std::vector<double> min = numericProperty(geojson, "min_confidence");
  REQUIRE(!mean.empty());
  REQUIRE(mean.size() == min.size());
  for (std::size_t i = 0; i < mean.size(); ++i)
  {
    CHECK(std::isfinite(mean[i]) && mean[i] > 0.0 && mean[i] <= 1.0);
    CHECK(std::isfinite(min[i]) && min[i] > 0.0 && min[i] <= 1.0);
  }
}

void checkFormats(const std::string &prefix)
{
  const std::string isobaths = slurp(prefix + ".isobaths.geojson");
  const std::string channels = slurp(prefix + ".channels.geojson");
  CHECK(isobaths.find("\"coord_frame\":\"wgs84\"") != std::string::npos);
  CHECK(channels.find("\"coord_frame\":\"wgs84\"") != std::string::npos);
  CHECK(isobaths.find("Advisory reconstruction layer for simulation and appraisal") != std::string::npos);
  checkGeorefBounds(isobaths);
  checkGeorefBounds(channels);
  checkConfidence(isobaths);

  const std::string fgb = slurp(prefix + ".isobaths.fgb");
  CHECK(fgb.rfind("fgb\x03", 0) == 0);
  CHECK(fgb.find("advisory") != std::string::npos);
  const std::string glb = slurp(prefix + ".surface.glb");
  CHECK(glb.rfind("glTF", 0) == 0);
  CHECK(littleEndian32(glb, 4) == 2);
  CHECK(glb.find("advisory") != std::string::npos);
}

} // namespace

LL_TEST(georef_round_trips_and_absent_stays_absent)
{
  const std::string plainPath = lltest::scratchPath("export_plain.chart");
  leadline::writeChart(leadline::readChart(kRealChart), plainPath);
  CHECK(firstLine(plainPath) == "# leadline sparse chart v1");
  CHECK(!leadline::readChart(plainPath).georef.present);

  SparseChart chart = leadline::readChart(kRealChart);
  chart.georef = newYorkGeoref();
  const std::string georefPath = lltest::scratchPath("export_georef.chart");
  leadline::writeChart(chart, georefPath);
  CHECK(firstLine(georefPath).find("GEOREF lon0=-740450000 lat0=406600000") != std::string::npos);
  CHECK(leadline::readChart(georefPath).georef == chart.georef);
}

LL_TEST(product_export_all_formats_deterministic)
{
  SparseChart chart = leadline::readChart(kRealChart);
  chart.georef = newYorkGeoref();
  const std::string chartPath = lltest::scratchPath("export_input.chart");
  leadline::writeChart(chart, chartPath);
  const SparseChart input = leadline::readChart(chartPath);

  const std::string prefixA = lltest::scratchPath("export_a");
  const std::string prefixB = lltest::scratchPath("export_b");
  const leadline::cli::ExportOptions options;
  REQUIRE(leadline::cli::runExport(input, prefixA, options) == 0);
  REQUIRE(leadline::cli::runExport(input, prefixB, options) == 0);
  checkFormats(prefixA);
  for (const char *suffix : {".isobaths.geojson", ".channels.geojson", ".isobaths.fgb", ".surface.glb"})
    CHECK(slurp(prefixA + suffix) == slurp(prefixB + suffix));
}

LL_TEST(product_export_without_georef_stays_chart_local)
{
  const SparseChart chart = leadline::readChart(kRealChart);
  const std::string prefix = lltest::scratchPath("export_local");
  leadline::cli::ExportOptions options;
  options.format = leadline::cli::ExportFormat::GeoJson;
  REQUIRE(leadline::cli::runExport(chart, prefix, options) == 0);
  const std::string geojson = slurp(prefix + ".isobaths.geojson");
  CHECK(geojson.find("\"coord_frame\":\"chart_local_m\"") != std::string::npos);
}
